/* SPDX-License-Identifier: LGPL-2.0-or-later */
/*
 * WP-14: Optional UI-thread completion marshalling API.
 *
 * Worker threads enqueue independently owned result records into a
 * mutex-protected FIFO queue and ring a non-blocking 1-byte self-pipe
 * doorbell registered with XtAppAddInput on the owning XtAppContext.
 *
 * Strict invariants:
 *   1. No worker thread path ever touches Xt, Xlib, or Widget structures.
 *   2. Every delivery callback and every library-driven result destructor runs
 *      exclusively on the owning Xt UI thread, with no internal mutexes held.
 *   3. No two internal mutexes are ever held simultaneously (zero lock-order
 *      inversion / deadlock cycles).
 *   4. Ownership transfer is atomic with XmCompletionChannelPost(): if Post
 *      returns XmCOMPLETION_OK, the channel owns `result` and guarantees either
 *      delivery or destruction on the UI thread; otherwise the caller retains
 *      ownership of `result`.
 */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <Xm/Completion.h>
#include <Xm/Xm.h>
#include <X11/IntrinsicP.h>
#include <X11/ObjectP.h>

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>

struct _XmCompletionTokenRec {
    atomic_uint refcount;
    atomic_int cancelled;
};

struct _XmCompletionTargetRec {
    atomic_uint refcount;
    atomic_int alive;
    pthread_mutex_t mutex;
    pthread_t ui_thread;
    Widget widget;
    Boolean callback_registered;
};

typedef struct _XmCompletionItem {
    struct _XmCompletionItem *next;
    uint64_t seq;
    XmCompletionToken token;
    XmCompletionTarget target;
    void *result;
    XmCompletionDestroyProc destroy_result;
    XmCompletionDeliverProc deliver_proc;
    XtPointer client_data;
} XmCompletionItem;

struct _XmCompletionChannelRec {
    atomic_uint refcount;
    atomic_int closed;
    pthread_mutex_t mutex;
    pthread_t ui_thread;
    XtAppContext app_context;
    XtInputId input_id;
    int wake_read_fd;
    int wake_write_fd;
    Boolean wakeup_pending;
    uint64_t next_seq;
    Cardinal pending_count;
    XmCompletionItem *head;
    XmCompletionItem *tail;
};

static Boolean
retain_refcount(atomic_uint *refcount)
{
    unsigned int current = atomic_load_explicit(refcount, memory_order_relaxed);
    while (current > 0U && current < UINT_MAX) {
        if (atomic_compare_exchange_weak_explicit(
                refcount, &current, current + 1U,
                memory_order_relaxed, memory_order_relaxed))
            return True;
    }
    return False;
}

static Boolean
configure_pipe_fd(int fd)
{
    int flags;

    if (fcntl(fd, F_SETFD, FD_CLOEXEC) < 0)
        return False;
    flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0)
        return False;
    return True;
}

static void
drain_wakeup_pipe_locked(XmCompletionChannel channel)
{
    unsigned char buffer[64];

    if (channel->wake_read_fd < 0)
        return;
    for (;;) {
        ssize_t count = read(channel->wake_read_fd, buffer, sizeof(buffer));
        if (count > 0)
            continue;
        if (count < 0 && errno == EINTR)
            continue;
        break;
    }
    channel->wakeup_pending = False;
}

static Boolean
signal_wakeup_pipe_locked(XmCompletionChannel channel)
{
    unsigned char byte = 1U;

    if (atomic_load_explicit(&channel->closed, memory_order_acquire) != 0 ||
        channel->wake_write_fd < 0)
        return False;
    if (channel->wakeup_pending)
        return True;
    for (;;) {
        ssize_t written = write(channel->wake_write_fd, &byte, 1U);
        if (written == 1) {
            channel->wakeup_pending = True;
            return True;
        }
        if (written < 0 && errno == EINTR)
            continue;
        if (written < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            /* Pipe buffer is already full, so the reader is already woken. */
            channel->wakeup_pending = True;
            return True;
        }
        return False;
    }
}

static Boolean
widget_being_destroyed(Widget widget)
{
    return (widget == NULL || ((Object)widget)->object.being_destroyed)
               ? True
               : False;
}

static void
dispose_item_ui(XmCompletionItem *item)
{
    XmCompletionDestroyProc destroy_proc;
    void *result;

    if (item == NULL)
        return;
    destroy_proc = item->destroy_result;
    result = item->result;
    if (item->token != NULL)
        XmCompletionTokenUnref(item->token);
    if (item->target != NULL)
        XmCompletionTargetUnref(item->target);
    free(item);
    if (destroy_proc != NULL)
        destroy_proc(result);
}

static Cardinal
dispatch_items_ui(XmCompletionChannel channel)
{
    uint64_t cutoff;
    Cardinal processed = 0U;

    if (channel == NULL || !pthread_equal(pthread_self(), channel->ui_thread))
        return 0U;
    if (XmCompletionChannelRef(channel) == NULL)
        return 0U;

    pthread_mutex_lock(&channel->mutex);
    if (atomic_load_explicit(&channel->closed, memory_order_acquire) != 0) {
        pthread_mutex_unlock(&channel->mutex);
        XmCompletionChannelUnref(channel);
        return 0U;
    }
    drain_wakeup_pipe_locked(channel);
    cutoff = channel->next_seq;
    pthread_mutex_unlock(&channel->mutex);

    for (;;) {
        XmCompletionItem *item = NULL;
        Boolean cancelled = False;
        Boolean target_dead = False;
        Widget target_widget = NULL;

        pthread_mutex_lock(&channel->mutex);
        if (atomic_load_explicit(&channel->closed, memory_order_acquire) != 0) {
            pthread_mutex_unlock(&channel->mutex);
            break;
        }
        if (channel->head == NULL || channel->head->seq >= cutoff) {
            if (channel->head != NULL)
                (void)signal_wakeup_pipe_locked(channel);
            pthread_mutex_unlock(&channel->mutex);
            break;
        }
        item = channel->head;
        channel->head = item->next;
        if (channel->head == NULL)
            channel->tail = NULL;
        item->next = NULL;
        if (channel->pending_count > 0U)
            --channel->pending_count;
        pthread_mutex_unlock(&channel->mutex);

        if (item->token != NULL && XmCompletionTokenIsCancelled(item->token))
            cancelled = True;
        if (!cancelled && item->target != NULL) {
            target_widget = XmCompletionTargetGetWidget(item->target);
            if (target_widget == NULL)
                target_dead = True;
        }

        if (!cancelled && !target_dead && item->deliver_proc != NULL) {
            XmCompletionDeliverProc deliver = item->deliver_proc;
            void *result = item->result;
            XtPointer client_data = item->client_data;

            if (item->token != NULL)
                XmCompletionTokenUnref(item->token);
            if (item->target != NULL)
                XmCompletionTargetUnref(item->target);
            free(item);
            deliver(channel, target_widget, result, client_data);
        } else {
            dispose_item_ui(item);
        }

        if (processed < UINT_MAX)
            ++processed;
    }

    XmCompletionChannelUnref(channel);
    return processed;
}

static void
completion_input_ready(XtPointer client_data, int *source, XtInputId *id)
{
    XmCompletionChannel channel = (XmCompletionChannel)client_data;
    (void)source;
    (void)id;
    (void)dispatch_items_ui(channel);
}

/* ---------- Cancellation token ---------- */

XmCompletionToken
XmCompletionTokenCreate(void)
{
    XmCompletionToken token =
        (XmCompletionToken)calloc(1U, sizeof(struct _XmCompletionTokenRec));
    if (token == NULL)
        return NULL;
    atomic_init(&token->refcount, 1U);
    atomic_init(&token->cancelled, 0);
    return token;
}

XmCompletionToken
XmCompletionTokenRef(XmCompletionToken token)
{
    if (token == NULL || !retain_refcount(&token->refcount))
        return NULL;
    return token;
}

void
XmCompletionTokenUnref(XmCompletionToken token)
{
    if (token == NULL)
        return;
    if (atomic_fetch_sub_explicit(&token->refcount, 1U, memory_order_acq_rel) == 1U)
        free(token);
}

void
XmCompletionTokenCancel(XmCompletionToken token)
{
    if (token == NULL)
        return;
    atomic_store_explicit(&token->cancelled, 1, memory_order_release);
}

Boolean
XmCompletionTokenIsCancelled(XmCompletionToken token)
{
    if (token == NULL)
        return False;
    return atomic_load_explicit(&token->cancelled, memory_order_acquire) != 0
               ? True
               : False;
}

/* ---------- Widget target lifetime guard ---------- */

static void
target_widget_destroyed(Widget widget, XtPointer client_data, XtPointer call_data)
{
    XmCompletionTarget target = (XmCompletionTarget)client_data;
    Boolean drop_callback_ref = False;
    (void)widget;
    (void)call_data;

    if (target == NULL)
        return;
    pthread_mutex_lock(&target->mutex);
    if (target->callback_registered) {
        target->callback_registered = False;
        target->widget = NULL;
        atomic_store_explicit(&target->alive, 0, memory_order_release);
        drop_callback_ref = True;
    }
    pthread_mutex_unlock(&target->mutex);
    if (drop_callback_ref)
        XmCompletionTargetUnref(target);
}

XmCompletionTarget
XmCompletionTargetCreate(Widget widget)
{
    XmCompletionTarget target;

    if (widget_being_destroyed(widget))
        return NULL;
    target = (XmCompletionTarget)calloc(1U, sizeof(struct _XmCompletionTargetRec));
    if (target == NULL)
        return NULL;
    if (pthread_mutex_init(&target->mutex, NULL) != 0) {
        free(target);
        return NULL;
    }
    /* One ref for the caller, one ref held by XmNdestroyCallback. */
    atomic_init(&target->refcount, 2U);
    atomic_init(&target->alive, 1);
    target->ui_thread = pthread_self();
    target->widget = widget;
    target->callback_registered = True;
    XtAddCallback(widget, XmNdestroyCallback, target_widget_destroyed,
                  (XtPointer)target);
    return target;
}

XmCompletionTarget
XmCompletionTargetRef(XmCompletionTarget target)
{
    if (target == NULL || !retain_refcount(&target->refcount))
        return NULL;
    return target;
}

void
XmCompletionTargetUnref(XmCompletionTarget target)
{
    if (target == NULL)
        return;
    if (atomic_fetch_sub_explicit(&target->refcount, 1U, memory_order_acq_rel) == 1U) {
        pthread_mutex_destroy(&target->mutex);
        free(target);
    }
}

Boolean
XmCompletionTargetInvalidate(XmCompletionTarget target)
{
    Widget widget = NULL;
    Boolean detach_now = False;

    if (target == NULL)
        return False;
    if (!pthread_equal(pthread_self(), target->ui_thread))
        return False;

    pthread_mutex_lock(&target->mutex);
    atomic_store_explicit(&target->alive, 0, memory_order_release);
    widget = target->widget;
    target->widget = NULL;
    if (target->callback_registered) {
        /*
         * If the widget is already in Xt Phase-1 destruction, keep
         * callback_registered set so Xt's Phase-2 destroy callback drops its
         * own reference safely without risking a use-after-free.
         */
        if (widget != NULL && !widget_being_destroyed(widget)) {
            target->callback_registered = False;
            detach_now = True;
        }
    }
    pthread_mutex_unlock(&target->mutex);

    if (detach_now) {
        XtRemoveCallback(widget, XmNdestroyCallback, target_widget_destroyed,
                         (XtPointer)target);
        XmCompletionTargetUnref(target);
    }
    return True;
}

Boolean
XmCompletionTargetIsAlive(XmCompletionTarget target)
{
    if (target == NULL)
        return False;
    if (atomic_load_explicit(&target->alive, memory_order_acquire) == 0)
        return False;
    if (pthread_equal(pthread_self(), target->ui_thread)) {
        Boolean live;
        pthread_mutex_lock(&target->mutex);
        live = (atomic_load_explicit(&target->alive, memory_order_acquire) != 0 &&
                !widget_being_destroyed(target->widget))
                   ? True
                   : False;
        pthread_mutex_unlock(&target->mutex);
        return live;
    }
    return True;
}

Widget
XmCompletionTargetGetWidget(XmCompletionTarget target)
{
    Widget widget;

    if (target == NULL || !pthread_equal(pthread_self(), target->ui_thread))
        return NULL;
    pthread_mutex_lock(&target->mutex);
    if (atomic_load_explicit(&target->alive, memory_order_acquire) != 0 &&
        !widget_being_destroyed(target->widget))
        widget = target->widget;
    else
        widget = NULL;
    pthread_mutex_unlock(&target->mutex);
    return widget;
}

/* ---------- Completion channel ---------- */

XmCompletionChannel
XmCompletionChannelCreate(XtAppContext app_context)
{
    XmCompletionChannel channel;
    int fds[2];

    if (app_context == NULL)
        return NULL;
    if (pipe(fds) != 0)
        return NULL;
    if (!configure_pipe_fd(fds[0]) || !configure_pipe_fd(fds[1])) {
        close(fds[0]);
        close(fds[1]);
        return NULL;
    }

    channel = (XmCompletionChannel)calloc(1U, sizeof(struct _XmCompletionChannelRec));
    if (channel == NULL) {
        close(fds[0]);
        close(fds[1]);
        return NULL;
    }
    if (pthread_mutex_init(&channel->mutex, NULL) != 0) {
        close(fds[0]);
        close(fds[1]);
        free(channel);
        return NULL;
    }

    /* One ref for the caller, one ref owned by the XtAppAddInput registration
     * and released exclusively by XmCompletionChannelShutdown() on the UI thread. */
    atomic_init(&channel->refcount, 2U);
    atomic_init(&channel->closed, 0);
    channel->ui_thread = pthread_self();
    channel->app_context = app_context;
    channel->wake_read_fd = fds[0];
    channel->wake_write_fd = fds[1];
    channel->wakeup_pending = False;
    channel->next_seq = 1U;
    channel->pending_count = 0U;
    channel->head = NULL;
    channel->tail = NULL;

    channel->input_id = XtAppAddInput(
        app_context, fds[0], (XtPointer)(uintptr_t)XtInputReadMask,
        completion_input_ready, (XtPointer)channel);
    if (channel->input_id == (XtInputId)0) {
        pthread_mutex_destroy(&channel->mutex);
        close(fds[0]);
        close(fds[1]);
        free(channel);
        return NULL;
    }
    return channel;
}

XmCompletionChannel
XmCompletionChannelRef(XmCompletionChannel channel)
{
    if (channel == NULL || !retain_refcount(&channel->refcount))
        return NULL;
    return channel;
}

void
XmCompletionChannelUnref(XmCompletionChannel channel)
{
    Boolean is_ui;
    Boolean was_open;
    unsigned int prev;

    if (channel == NULL)
        return;

    is_ui = pthread_equal(pthread_self(), channel->ui_thread) ? True : False;
    was_open = (atomic_load_explicit(&channel->closed, memory_order_acquire) == 0)
                   ? True
                   : False;

    if (is_ui) {
        /*
         * Only the owning UI thread may call XmCompletionChannelShutdown() and
         * drop the XtAppAddInput reference.  Therefore, if `was_open` is True,
         * `channel` retains at least the XtAppAddInput reference (refcount >= 1)
         * after our decrement, so `prev == 2U` proves no external callers or
         * workers remain and it is safe to shut down synchronously right here.
         */
        prev = atomic_fetch_sub_explicit(&channel->refcount, 1U, memory_order_acq_rel);
        if (prev == 1U) {
            pthread_mutex_destroy(&channel->mutex);
            free(channel);
            return;
        }
        if (prev == 2U && was_open)
            (void)XmCompletionChannelShutdown(channel);
        return;
    }

    if (!was_open) {
        /* Fast path: Shutdown() already ran on the UI thread and dropped the
         * XtAppAddInput reference. */
        if (atomic_fetch_sub_explicit(&channel->refcount, 1U, memory_order_acq_rel) == 1U) {
            pthread_mutex_destroy(&channel->mutex);
            free(channel);
        }
        return;
    }

    /*
     * Worker thread releasing a reference while the channel was still open:
     * serialize with XmCompletionChannelShutdown() under channel->mutex so we
     * never touch Xt, never invoke destroy_result on a worker thread, and never
     * free `channel` while XtAppAddInput still references it.  If we drop the
     * last external reference (prev == 2U, leaving only the XtAppAddInput ref),
     * ring the wakeup pipe so the owning UI thread drains remaining items and
     * completes XmCompletionChannelShutdown() safely.
     */
    pthread_mutex_lock(&channel->mutex);
    was_open = (atomic_load_explicit(&channel->closed, memory_order_acquire) == 0)
                   ? True
                   : False;
    if (!was_open) {
        /*
         * Shutdown() already marked the channel closed and released the
         * XtAppAddInput reference.  Unlock before dropping our reference so
         * another thread taking the lockless closed path cannot destroy and
         * free channel->mutex while we still hold it.
         */
        pthread_mutex_unlock(&channel->mutex);
        if (atomic_fetch_sub_explicit(&channel->refcount, 1U, memory_order_acq_rel) == 1U) {
            pthread_mutex_destroy(&channel->mutex);
            free(channel);
        }
        return;
    }
    prev = atomic_fetch_sub_explicit(&channel->refcount, 1U, memory_order_acq_rel);
    if (prev == 1U) {
        pthread_mutex_unlock(&channel->mutex);
        pthread_mutex_destroy(&channel->mutex);
        free(channel);
        return;
    }
    if (prev == 2U)
        (void)signal_wakeup_pipe_locked(channel);
    pthread_mutex_unlock(&channel->mutex);
}

XmCompletionStatus
XmCompletionChannelShutdown(XmCompletionChannel channel)
{
    XtInputId input_id = (XtInputId)0;
    int read_fd = -1;
    int write_fd = -1;
    XmCompletionItem *stolen = NULL;

    if (channel == NULL)
        return XmCOMPLETION_INVALID_ARGUMENT;
    if (!pthread_equal(pthread_self(), channel->ui_thread))
        return XmCOMPLETION_WRONG_THREAD;
    if (XmCompletionChannelRef(channel) == NULL)
        return XmCOMPLETION_INVALID_ARGUMENT;

    pthread_mutex_lock(&channel->mutex);
    atomic_store_explicit(&channel->closed, 1, memory_order_release);
    input_id = channel->input_id;
    channel->input_id = (XtInputId)0;
    read_fd = channel->wake_read_fd;
    channel->wake_read_fd = -1;
    write_fd = channel->wake_write_fd;
    channel->wake_write_fd = -1;
    channel->wakeup_pending = False;
    channel->app_context = NULL;
    stolen = channel->head;
    channel->head = NULL;
    channel->tail = NULL;
    channel->pending_count = 0U;
    pthread_mutex_unlock(&channel->mutex);

    /* Remove Xt input source before closing its monitored descriptor. */
    if (input_id != (XtInputId)0)
        XtRemoveInput(input_id);
    if (write_fd >= 0)
        close(write_fd);
    if (read_fd >= 0)
        close(read_fd);

    while (stolen != NULL) {
        XmCompletionItem *next = stolen->next;
        stolen->next = NULL;
        dispose_item_ui(stolen);
        stolen = next;
    }

    /* Release the XtAppAddInput registration's internal reference once detached. */
    if (input_id != (XtInputId)0)
        XmCompletionChannelUnref(channel);

    XmCompletionChannelUnref(channel);
    return XmCOMPLETION_OK;
}

Boolean
XmCompletionChannelIsClosed(XmCompletionChannel channel)
{
    if (channel == NULL)
        return True;
    return atomic_load_explicit(&channel->closed, memory_order_acquire) != 0
               ? True
               : False;
}

Cardinal
XmCompletionChannelGetPendingCount(XmCompletionChannel channel)
{
    Cardinal count;

    if (channel == NULL)
        return 0U;
    pthread_mutex_lock(&channel->mutex);
    count = channel->pending_count;
    pthread_mutex_unlock(&channel->mutex);
    return count;
}

Cardinal
XmCompletionChannelDrain(XmCompletionChannel channel)
{
    return dispatch_items_ui(channel);
}

XmCompletionStatus
XmCompletionChannelPost(XmCompletionChannel channel,
                        XmCompletionToken token,
                        XmCompletionTarget target,
                        void *result,
                        XmCompletionDestroyProc destroy_result,
                        XmCompletionDeliverProc deliver_proc,
                        XtPointer client_data)
{
    XmCompletionItem *item;
    XmCompletionToken held_token = NULL;
    XmCompletionTarget held_target = NULL;
    XmCompletionStatus status = XmCOMPLETION_OK;

    if (channel == NULL || (deliver_proc == NULL && destroy_result == NULL))
        return XmCOMPLETION_INVALID_ARGUMENT;
    if (atomic_load_explicit(&channel->closed, memory_order_acquire) != 0)
        return XmCOMPLETION_CLOSED;
    if (token != NULL && XmCompletionTokenIsCancelled(token))
        return XmCOMPLETION_CANCELLED;
    if (target != NULL && !XmCompletionTargetIsAlive(target))
        return XmCOMPLETION_TARGET_DESTROYED;

    if (token != NULL) {
        held_token = XmCompletionTokenRef(token);
        if (held_token == NULL)
            return XmCOMPLETION_INVALID_ARGUMENT;
    }
    if (target != NULL) {
        held_target = XmCompletionTargetRef(target);
        if (held_target == NULL) {
            if (held_token != NULL)
                XmCompletionTokenUnref(held_token);
            return XmCOMPLETION_INVALID_ARGUMENT;
        }
    }

    item = (XmCompletionItem *)calloc(1U, sizeof(*item));
    if (item == NULL) {
        if (held_token != NULL)
            XmCompletionTokenUnref(held_token);
        if (held_target != NULL)
            XmCompletionTargetUnref(held_target);
        return XmCOMPLETION_NO_MEMORY;
    }

    item->token = held_token;
    item->target = held_target;
    item->result = result;
    item->destroy_result = destroy_result;
    item->deliver_proc = deliver_proc;
    item->client_data = client_data;

    pthread_mutex_lock(&channel->mutex);
    if (atomic_load_explicit(&channel->closed, memory_order_acquire) != 0) {
        status = XmCOMPLETION_CLOSED;
    } else if (held_token != NULL && XmCompletionTokenIsCancelled(held_token)) {
        status = XmCOMPLETION_CANCELLED;
    } else if (held_target != NULL &&
               atomic_load_explicit(&held_target->alive, memory_order_acquire) == 0) {
        status = XmCOMPLETION_TARGET_DESTROYED;
    } else if (!signal_wakeup_pipe_locked(channel)) {
        status = XmCOMPLETION_IO_ERROR;
    } else {
        item->seq = channel->next_seq++;
        if (channel->tail != NULL)
            channel->tail->next = item;
        else
            channel->head = item;
        channel->tail = item;
        if (channel->pending_count < UINT_MAX)
            ++channel->pending_count;
    }
    pthread_mutex_unlock(&channel->mutex);

    if (status != XmCOMPLETION_OK) {
        if (held_token != NULL)
            XmCompletionTokenUnref(held_token);
        if (held_target != NULL)
            XmCompletionTargetUnref(held_target);
        free(item);
    }
    return status;
}
