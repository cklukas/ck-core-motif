/* SPDX-License-Identifier: LGPL-2.0-or-later */
/*
 * WP-14 installed-prefix stress and race qualification suite for
 * <Xm/Completion.h>.
 *
 * Exercises:
 *   - Public argument validation, UI-thread enforcement, pure notifications,
 *     and deferred UI-thread destruction.
 *   - Phase 1: High-contention concurrent worker posts (8 threads x 300 posts)
 *     with per-worker FIFO ordering and live Motif widget updates on UI thread.
 *   - Phase 2: In-flight and queued cancellation races via XmCompletionToken.
 *   - Phase 3: Widget retirement races, Xt Phase-1 destroy + immediate
 *     XmCompletionTargetInvalidate/Unref reentrancy, and explicit target
 *     invalidation on a live widget.
 *   - Phase 4: Callback reentrancy (self-reposting fairness, reentrant Drain,
 *     reentrant cancel + sibling destroy, reentrant Shutdown + Unref).
 *   - Phase 5: Application-context shutdown and XtDestroyApplicationContext()
 *     while worker threads still hold XmCompletionChannelRef() and post
 *     concurrently, followed by worker-thread final Unref().
 *   - Phase 6: UI-thread Unref-without-Shutdown cleanup safety.
 */
#if !defined(_POSIX_C_SOURCE) && !defined(__APPLE__)
#define _POSIX_C_SOURCE 200809L
#endif

#include <Xm/Completion.h>
#include <Xm/Label.h>
#include <Xm/PushBG.h>
#include <Xm/RowColumn.h>
#include <Xm/XmAll.h>

#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define RESULT_MAGIC UINT32_C(0x434b3134)
#define PHASE1_WORKERS 8U
#define PHASE1_POSTS 300U
#define PHASE2_WORKERS 6U
#define PHASE2_ATTEMPTS 1200U
#define PHASE3_WORKERS 6U
#define PHASE3_ATTEMPTS 1200U
#define PHASE5_WORKERS 6U
#define PHASE5B_WORKERS 4U
#define PHASE5B_ITERS 250U

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        return 1; \
    } \
    ++g_checks; \
} while (0)

typedef struct {
    uint32_t magic;
    uint32_t worker;
    uint32_t sequence;
    uint32_t tag;
} Payload;

static unsigned long g_checks = 0UL;
static pthread_t g_ui_thread;
static atomic_long g_live_payloads = 0;
static atomic_ulong g_destroyed_ui = 0;
static atomic_ulong g_destroyed_wrong_thread = 0;
static atomic_ulong g_invalid_payloads = 0;

static Payload *
alloc_payload(uint32_t worker, uint32_t seq, uint32_t tag)
{
    Payload *p = (Payload *)malloc(sizeof(*p));
    if (p != NULL) {
        p->magic = RESULT_MAGIC;
        p->worker = worker;
        p->sequence = seq;
        p->tag = tag;
        atomic_fetch_add_explicit(&g_live_payloads, 1L, memory_order_relaxed);
    }
    return p;
}

static void
free_payload_direct(Payload *p)
{
    if (p == NULL)
        return;
    if (p->magic != RESULT_MAGIC)
        atomic_fetch_add_explicit(&g_invalid_payloads, 1UL, memory_order_relaxed);
    p->magic = 0U;
    free(p);
    atomic_fetch_sub_explicit(&g_live_payloads, 1L, memory_order_relaxed);
}

static void
destroy_payload_ui(void *opaque)
{
    Payload *p = (Payload *)opaque;
    if (!pthread_equal(pthread_self(), g_ui_thread))
        atomic_fetch_add_explicit(&g_destroyed_wrong_thread, 1UL, memory_order_relaxed);
    atomic_fetch_add_explicit(&g_destroyed_ui, 1UL, memory_order_relaxed);
    free_payload_direct(p);
}

static void
sleep_brief_us(long us)
{
    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = us * 1000L;
    (void)nanosleep(&ts, NULL);
}

static void
pump_until(XtAppContext app, const Boolean *done_flag, unsigned max_iters)
{
    unsigned iter = 0U;
    while (!*done_flag && iter < max_iters) {
        XtInputMask mask = XtAppPending(app);
        if (mask != 0U) {
            XtAppProcessEvent(app, XtIMAll);
        } else {
            sleep_brief_us(1000L);
        }
        ++iter;
    }
}

/* ---------- Wrong-thread guard worker ---------- */

typedef struct {
    XmCompletionChannel channel;
    XmCompletionTarget target;
    XmCompletionStatus shutdown_status;
    Cardinal drain_count;
    Boolean invalidate_result;
    Widget get_widget_result;
    Boolean target_alive_result;
    Boolean channel_closed_result;
} WrongThreadArgs;

static void *
wrong_thread_worker(void *opaque)
{
    WrongThreadArgs *a = (WrongThreadArgs *)opaque;
    a->shutdown_status = XmCompletionChannelShutdown(a->channel);
    a->drain_count = XmCompletionChannelDrain(a->channel);
    a->invalidate_result = XmCompletionTargetInvalidate(a->target);
    a->get_widget_result = XmCompletionTargetGetWidget(a->target);
    a->target_alive_result = XmCompletionTargetIsAlive(a->target);
    a->channel_closed_result = XmCompletionChannelIsClosed(a->channel);
    return NULL;
}

/* ---------- Simple notification callback ---------- */

typedef struct {
    unsigned calls;
    Boolean wrong_thread;
    void *last_result;
    Widget last_widget;
} SimpleState;

static void
simple_deliver(XmCompletionChannel channel, Widget target, void *result,
               XtPointer client_data)
{
    SimpleState *st = (SimpleState *)client_data;
    (void)channel;
    if (!pthread_equal(pthread_self(), g_ui_thread))
        st->wrong_thread = True;
    ++st->calls;
    st->last_result = result;
    st->last_widget = target;
}

/* ---------- Phase 1: High-contention concurrent workers ---------- */

typedef struct {
    XmCompletionChannel channel;
    XmCompletionTarget target;
    uint32_t worker_id;
    unsigned count;
    void *deliver_state;
    atomic_ulong *post_errors;
} Phase1WorkerArgs;

typedef struct {
    unsigned expected;
    unsigned delivered;
    Boolean done;
    Boolean failed;
    uint32_t last_seq[PHASE1_WORKERS];
    Boolean has_seq[PHASE1_WORKERS];
} Phase1State;

static void
phase1_deliver(XmCompletionChannel channel, Widget target_widget,
               void *result, XtPointer client_data)
{
    Phase1State *st = (Phase1State *)client_data;
    Payload *p = (Payload *)result;
    (void)channel;

    if (!pthread_equal(pthread_self(), g_ui_thread) || p == NULL ||
        p->magic != RESULT_MAGIC || p->worker >= PHASE1_WORKERS ||
        target_widget == NULL) {
        st->failed = True;
        free_payload_direct(p);
        return;
    }
    if (st->has_seq[p->worker] && p->sequence <= st->last_seq[p->worker])
        st->failed = True;
    st->has_seq[p->worker] = True;
    st->last_seq[p->worker] = p->sequence;
    ++st->delivered;

    if ((st->delivered % 100U) == 0U || st->delivered == st->expected) {
        char buf[64];
        XmString s;
        snprintf(buf, sizeof(buf), "Delivered: %u", st->delivered);
        s = XmStringCreateLocalized(buf);
        XtVaSetValues(target_widget, XmNlabelString, s, NULL);
        XmStringFree(s);
    }

    free_payload_direct(p);
    if (st->delivered == st->expected)
        st->done = True;
}

static void *
phase1_worker_main(void *opaque)
{
    Phase1WorkerArgs *a = (Phase1WorkerArgs *)opaque;
    for (unsigned i = 0U; i < a->count; ++i) {
        Payload *p = alloc_payload(a->worker_id, i, 1U);
        XmCompletionStatus rc;
        if (p == NULL) {
            atomic_fetch_add_explicit(a->post_errors, 1UL, memory_order_relaxed);
            break;
        }
        rc = XmCompletionChannelPost(a->channel, NULL, a->target, p,
                                     destroy_payload_ui, phase1_deliver,
                                     a->deliver_state);
        if (rc != XmCOMPLETION_OK) {
            free_payload_direct(p);
            atomic_fetch_add_explicit(a->post_errors, 1UL, memory_order_relaxed);
            break;
        }
        if ((i & 31U) == 0U)
            sched_yield();
    }
    XmCompletionTargetUnref(a->target);
    XmCompletionChannelUnref(a->channel);
    return NULL;
}

/* ---------- Phase 2: Cancellation races ---------- */

typedef struct {
    XmCompletionChannel channel;
    XmCompletionToken token;
    uint32_t worker_id;
    unsigned attempts;
    void *deliver_state;
    atomic_uint *workers_done;
    atomic_ulong *observed_cancelled;
    atomic_ulong *rejected_cancelled;
    atomic_ulong *unexpected_errors;
} Phase2WorkerArgs;

typedef struct {
    XmCompletionToken token;
    unsigned delivered_before_cancel;
    unsigned delivered_after_cancel;
    Boolean cancelled_by_ui;
    Boolean failed;
} Phase2State;

static void
phase2_deliver(XmCompletionChannel channel, Widget target_widget,
               void *result, XtPointer client_data)
{
    Phase2State *st = (Phase2State *)client_data;
    Payload *p = (Payload *)result;
    (void)channel;
    (void)target_widget;

    if (!pthread_equal(pthread_self(), g_ui_thread) || p == NULL ||
        p->magic != RESULT_MAGIC) {
        st->failed = True;
        free_payload_direct(p);
        return;
    }
    if (st->cancelled_by_ui)
        ++st->delivered_after_cancel;
    else
        ++st->delivered_before_cancel;
    free_payload_direct(p);

    if (!st->cancelled_by_ui && st->delivered_before_cancel >= 4U) {
        st->cancelled_by_ui = True;
        XmCompletionTokenCancel(st->token);
    }
}

static void *
phase2_worker_main(void *opaque)
{
    Phase2WorkerArgs *a = (Phase2WorkerArgs *)opaque;
    for (unsigned i = 0U; i < a->attempts; ++i) {
        Payload *p;
        XmCompletionStatus rc;
        if (XmCompletionTokenIsCancelled(a->token)) {
            atomic_fetch_add_explicit(a->observed_cancelled, 1UL, memory_order_relaxed);
            break;
        }
        p = alloc_payload(a->worker_id, i, 2U);
        if (p == NULL) {
            atomic_fetch_add_explicit(a->unexpected_errors, 1UL, memory_order_relaxed);
            break;
        }
        rc = XmCompletionChannelPost(a->channel, a->token, NULL, p,
                                     destroy_payload_ui, phase2_deliver,
                                     a->deliver_state);
        if (rc == XmCOMPLETION_CANCELLED) {
            free_payload_direct(p);
            atomic_fetch_add_explicit(a->rejected_cancelled, 1UL, memory_order_relaxed);
            break;
        }
        if (rc != XmCOMPLETION_OK) {
            free_payload_direct(p);
            atomic_fetch_add_explicit(a->unexpected_errors, 1UL, memory_order_relaxed);
            break;
        }
        if ((i & 7U) == 0U)
            sched_yield();
    }
    atomic_fetch_add_explicit(a->workers_done, 1U, memory_order_release);
    XmCompletionTokenUnref(a->token);
    XmCompletionChannelUnref(a->channel);
    return NULL;
}

/* ---------- Phase 3: Widget retirement & Phase-1 destroy ---------- */

typedef struct {
    XmCompletionChannel channel;
    XmCompletionTarget target;
    uint32_t worker_id;
    unsigned attempts;
    void *deliver_state;
    atomic_uint *workers_done;
    atomic_ulong *rejected_dead;
    atomic_ulong *unexpected_errors;
} Phase3WorkerArgs;

typedef struct {
    Widget victim;
    unsigned delivered_live;
    unsigned delivered_after_destroy;
    Boolean destroyed_by_ui;
    Boolean failed;
} Phase3State;

static void
phase3_deliver(XmCompletionChannel channel, Widget target_widget,
               void *result, XtPointer client_data)
{
    Phase3State *st = (Phase3State *)client_data;
    Payload *p = (Payload *)result;
    (void)channel;

    if (!pthread_equal(pthread_self(), g_ui_thread) || p == NULL ||
        p->magic != RESULT_MAGIC || target_widget == NULL) {
        st->failed = True;
        free_payload_direct(p);
        return;
    }
    if (st->destroyed_by_ui || target_widget != st->victim)
        ++st->delivered_after_destroy;
    else
        ++st->delivered_live;
    free_payload_direct(p);

    if (!st->destroyed_by_ui && st->delivered_live >= 4U) {
        st->destroyed_by_ui = True;
        XtDestroyWidget(st->victim);
    }
}

static void *
phase3_worker_main(void *opaque)
{
    Phase3WorkerArgs *a = (Phase3WorkerArgs *)opaque;
    for (unsigned i = 0U; i < a->attempts; ++i) {
        Payload *p;
        XmCompletionStatus rc;
        if (!XmCompletionTargetIsAlive(a->target))
            break;
        p = alloc_payload(a->worker_id, i, 3U);
        if (p == NULL) {
            atomic_fetch_add_explicit(a->unexpected_errors, 1UL, memory_order_relaxed);
            break;
        }
        rc = XmCompletionChannelPost(a->channel, NULL, a->target, p,
                                     destroy_payload_ui, phase3_deliver,
                                     a->deliver_state);
        if (rc == XmCOMPLETION_TARGET_DESTROYED) {
            free_payload_direct(p);
            atomic_fetch_add_explicit(a->rejected_dead, 1UL, memory_order_relaxed);
            break;
        }
        if (rc != XmCOMPLETION_OK) {
            free_payload_direct(p);
            atomic_fetch_add_explicit(a->unexpected_errors, 1UL, memory_order_relaxed);
            break;
        }
        if ((i & 7U) == 0U)
            sched_yield();
    }
    atomic_fetch_add_explicit(a->workers_done, 1U, memory_order_release);
    XmCompletionTargetUnref(a->target);
    XmCompletionChannelUnref(a->channel);
    return NULL;
}

typedef struct {
    XmCompletionChannel channel;
    Widget victim;
    XmCompletionTarget target;
    Boolean phase1_alive_was_false;
    Boolean phase1_widget_was_null;
    Boolean phase1_invalidate_ok;
    Boolean second_delivered;
    Boolean ran;
} Phase1DestroyTestState;

static void
phase1_second_deliver(XmCompletionChannel channel, Widget target_widget,
                      void *result, XtPointer client_data)
{
    Phase1DestroyTestState *st = (Phase1DestroyTestState *)client_data;
    (void)channel;
    (void)target_widget;
    st->second_delivered = True;
    free_payload_direct((Payload *)result);
}

static void
phase1_trigger_destroy_cb(Widget w, XtPointer client_data, XtPointer call_data)
{
    Phase1DestroyTestState *st = (Phase1DestroyTestState *)client_data;
    (void)w;
    (void)call_data;
    st->ran = True;

    /* XtDestroyWidget inside a callback runs Phase 1 immediately (setting
     * core.being_destroyed = True) while deferring Phase 2 callbacks. */
    XtDestroyWidget(st->victim);
    st->phase1_alive_was_false = !XmCompletionTargetIsAlive(st->target);
    st->phase1_widget_was_null = (XmCompletionTargetGetWidget(st->target) == NULL);
    /* Invalidate + drop caller's reference during Phase 1 before Phase 2 runs:
     * must NOT use-after-free when Xt Phase 2 later invokes the destroy hook! */
    st->phase1_invalidate_ok = XmCompletionTargetInvalidate(st->target);
    XmCompletionTargetUnref(st->target);
    st->target = NULL;
    /* Drain queued item targeting victim before Phase 2 finishes: must discard! */
    (void)XmCompletionChannelDrain(st->channel);
}

/* ---------- Phase 4: Reentrancy ---------- */

typedef struct {
    unsigned hops;
    unsigned max_hops;
    Boolean done;
    Boolean failed;
} RepostState;

static void
repost_deliver(XmCompletionChannel channel, Widget target_widget,
               void *result, XtPointer client_data)
{
    RepostState *st = (RepostState *)client_data;
    Payload *p = (Payload *)result;
    (void)target_widget;

    if (!pthread_equal(pthread_self(), g_ui_thread) || p == NULL ||
        p->magic != RESULT_MAGIC) {
        st->failed = True;
        free_payload_direct(p);
        return;
    }
    ++st->hops;
    free_payload_direct(p);

    if (st->hops < st->max_hops) {
        Payload *next = alloc_payload(0U, st->hops, 41U);
        if (next == NULL ||
            XmCompletionChannelPost(channel, NULL, NULL, next,
                                    destroy_payload_ui, repost_deliver,
                                    st) != XmCOMPLETION_OK) {
            free_payload_direct(next);
            st->failed = True;
        }
    } else {
        st->done = True;
    }
}

typedef struct {
    unsigned count;
    uint32_t order[8];
    Boolean nested_ran;
    Boolean failed;
} NestedDrainState;

static void
nested_drain_deliver(XmCompletionChannel channel, Widget target_widget,
                     void *result, XtPointer client_data)
{
    NestedDrainState *st = (NestedDrainState *)client_data;
    Payload *p = (Payload *)result;
    (void)target_widget;

    if (p == NULL || p->magic != RESULT_MAGIC || st->count >= 8U) {
        st->failed = True;
        free_payload_direct(p);
        return;
    }
    st->order[st->count++] = p->sequence;
    free_payload_direct(p);

    if (st->count == 1U && !st->nested_ran) {
        st->nested_ran = True;
        (void)XmCompletionChannelDrain(channel);
    }
}

typedef struct {
    XmCompletionToken cancel_tok;
    Widget destroy_sib;
    unsigned item1_delivered;
    unsigned unexpected_delivered;
} MidPassState;

static void
midpass_first_deliver(XmCompletionChannel channel, Widget target_widget,
                      void *result, XtPointer client_data)
{
    MidPassState *st = (MidPassState *)client_data;
    (void)channel;
    (void)target_widget;
    ++st->item1_delivered;
    free_payload_direct((Payload *)result);
    XmCompletionTokenCancel(st->cancel_tok);
    XtDestroyWidget(st->destroy_sib);
}

static void
midpass_suppressed_deliver(XmCompletionChannel channel, Widget target_widget,
                           void *result, XtPointer client_data)
{
    MidPassState *st = (MidPassState *)client_data;
    (void)channel;
    (void)target_widget;
    ++st->unexpected_delivered;
    free_payload_direct((Payload *)result);
}

typedef struct {
    XmCompletionChannel *channel_slot;
    unsigned delivered;
    Boolean shutdown_ok;
} ReentrantShutdownState;

static void
reentrant_shutdown_deliver(XmCompletionChannel channel, Widget target_widget,
                           void *result, XtPointer client_data)
{
    ReentrantShutdownState *st = (ReentrantShutdownState *)client_data;
    (void)target_widget;
    ++st->delivered;
    free_payload_direct((Payload *)result);
    if (st->delivered == 1U) {
        XmCompletionStatus rc = XmCompletionChannelShutdown(channel);
        st->shutdown_ok = (rc == XmCOMPLETION_OK);
        XmCompletionChannelUnref(channel);
        *st->channel_slot = NULL;
    }
}

/* ---------- Phase 5: Context shutdown while workers still post ---------- */

typedef struct {
    XmCompletionChannel channel;
    uint32_t worker_id;
    atomic_bool *stop_workers;
    atomic_ulong *posted_ok;
    atomic_ulong *posted_closed;
    atomic_ulong *unexpected_errors;
    void *deliver_state;
} Phase5WorkerArgs;

typedef struct {
    unsigned delivered;
    Boolean triggered;
} Phase5State;

static void
phase5_deliver(XmCompletionChannel channel, Widget target_widget,
               void *result, XtPointer client_data)
{
    Phase5State *st = (Phase5State *)client_data;
    (void)channel;
    (void)target_widget;
    ++st->delivered;
    free_payload_direct((Payload *)result);
    if (st->delivered >= 8U)
        st->triggered = True;
}

static void *
phase5_worker_main(void *opaque)
{
    Phase5WorkerArgs *a = (Phase5WorkerArgs *)opaque;
    uint32_t seq = 0U;

    while (!atomic_load_explicit(a->stop_workers, memory_order_acquire)) {
        Payload *p = alloc_payload(a->worker_id, seq++, 5U);
        XmCompletionStatus rc;
        if (p == NULL) {
            atomic_fetch_add_explicit(a->unexpected_errors, 1UL, memory_order_relaxed);
            break;
        }
        rc = XmCompletionChannelPost(a->channel, NULL, NULL, p,
                                     destroy_payload_ui, phase5_deliver,
                                     a->deliver_state);
        if (rc == XmCOMPLETION_OK) {
            atomic_fetch_add_explicit(a->posted_ok, 1UL, memory_order_relaxed);
        } else if (rc == XmCOMPLETION_CLOSED) {
            free_payload_direct(p);
            atomic_fetch_add_explicit(a->posted_closed, 1UL, memory_order_relaxed);
            sleep_brief_us(500L);
        } else {
            free_payload_direct(p);
            atomic_fetch_add_explicit(a->unexpected_errors, 1UL, memory_order_relaxed);
            break;
        }
        if ((seq & 15U) == 0U)
            sched_yield();
    }

    /* Post once more after context teardown is guaranteed complete. */
    {
        Payload *late = alloc_payload(a->worker_id, seq, 5U);
        if (late != NULL) {
            XmCompletionStatus rc = XmCompletionChannelPost(
                a->channel, NULL, NULL, late, destroy_payload_ui,
                phase5_deliver, a->deliver_state);
            if (rc == XmCOMPLETION_CLOSED) {
                free_payload_direct(late);
                atomic_fetch_add_explicit(a->posted_closed, 1UL, memory_order_relaxed);
            } else {
                if (rc != XmCOMPLETION_OK)
                    free_payload_direct(late);
                atomic_fetch_add_explicit(a->unexpected_errors, 1UL, memory_order_relaxed);
            }
        }
    }

    /* Final channel unref happens on worker thread after XtDestroyApplicationContext! */
    XmCompletionChannelUnref(a->channel);
    return NULL;
}

/* ---------- Phase 5b: Concurrent Shutdown + Unref race ---------- */

typedef struct {
    XmCompletionChannel channel;
    atomic_uint *ready;
    atomic_bool *go;
} Phase5bWorkerArgs;

static void *
phase5b_worker_main(void *opaque)
{
    Phase5bWorkerArgs *a = (Phase5bWorkerArgs *)opaque;
    atomic_fetch_add_explicit(a->ready, 1U, memory_order_acq_rel);
    while (!atomic_load_explicit(a->go, memory_order_acquire))
        sched_yield();
    XmCompletionChannelUnref(a->channel);
    return NULL;
}

/* ---------- Phase 6b/6c/6d: Worker/reentrant Unref without Shutdown ---------- */

typedef struct {
    XmCompletionChannel channel;
    atomic_bool *ui_unreffed;
    Boolean post_item;
    void *deliver_state;
    XmCompletionStatus post_status;
} Phase6WorkerArgs;

typedef struct {
    unsigned delivered;
    Boolean wrong_thread;
    Boolean done;
} Phase6DeliverState;

static void
phase6_deliver(XmCompletionChannel channel, Widget target_widget,
               void *result, XtPointer client_data)
{
    Phase6DeliverState *st = (Phase6DeliverState *)client_data;
    (void)channel;
    (void)target_widget;
    if (!pthread_equal(pthread_self(), g_ui_thread))
        st->wrong_thread = True;
    ++st->delivered;
    free_payload_direct((Payload *)result);
    st->done = True;
}

static void *
phase6_worker_main(void *opaque)
{
    Phase6WorkerArgs *a = (Phase6WorkerArgs *)opaque;
    while (!atomic_load_explicit(a->ui_unreffed, memory_order_acquire))
        sleep_brief_us(500L);
    if (a->post_item) {
        Payload *p = alloc_payload(0U, 1U, 61U);
        if (p != NULL) {
            a->post_status = XmCompletionChannelPost(
                a->channel, NULL, NULL, p, destroy_payload_ui,
                phase6_deliver, a->deliver_state);
            if (a->post_status != XmCOMPLETION_OK)
                free_payload_direct(p);
        } else {
            a->post_status = XmCOMPLETION_NO_MEMORY;
        }
    } else {
        a->post_status = XmCOMPLETION_OK;
    }
    XmCompletionChannelUnref(a->channel);
    return NULL;
}

typedef struct {
    XmCompletionChannel *channel_slot;
    unsigned delivered;
} Phase6ReentrantUnrefState;

static void
phase6_reentrant_unref_deliver(XmCompletionChannel channel, Widget target_widget,
                               void *result, XtPointer client_data)
{
    Phase6ReentrantUnrefState *st = (Phase6ReentrantUnrefState *)client_data;
    (void)target_widget;
    ++st->delivered;
    free_payload_direct((Payload *)result);
    if (st->delivered == 1U && *st->channel_slot != NULL) {
        XmCompletionChannelUnref(channel);
        *st->channel_slot = NULL;
    }
}

int
main(int argc, char **argv)
{
    XtAppContext app;
    Widget shell, container, status_label;
    XmCompletionChannel channel;

    g_ui_thread = pthread_self();
    shell = XtVaAppInitialize(&app, "CkMotifCompletionTest", NULL, 0,
                              &argc, argv, NULL, NULL);
    container = XtVaCreateManagedWidget("container", xmRowColumnWidgetClass,
                                        shell, NULL);
    status_label = XtVaCreateManagedWidget("status", xmLabelWidgetClass,
                                           container, NULL);
    XtRealizeWidget(shell);

    /* ---- API validation & NULL guards ---- */
    CHECK(XmCompletionChannelCreate(NULL) == NULL);
    CHECK(XmCompletionChannelRef(NULL) == NULL);
    XmCompletionChannelUnref(NULL);
    CHECK(XmCompletionChannelShutdown(NULL) == XmCOMPLETION_INVALID_ARGUMENT);
    CHECK(XmCompletionChannelIsClosed(NULL) == True);
    CHECK(XmCompletionChannelGetPendingCount(NULL) == 0U);
    CHECK(XmCompletionChannelDrain(NULL) == 0U);
    CHECK(XmCompletionChannelPost(NULL, NULL, NULL, NULL, NULL, simple_deliver, NULL) ==
          XmCOMPLETION_INVALID_ARGUMENT);
    CHECK(XmCompletionTokenRef(NULL) == NULL);
    XmCompletionTokenUnref(NULL);
    XmCompletionTokenCancel(NULL);
    CHECK(XmCompletionTokenIsCancelled(NULL) == False);
    CHECK(XmCompletionTargetCreate(NULL) == NULL);
    CHECK(XmCompletionTargetRef(NULL) == NULL);
    XmCompletionTargetUnref(NULL);
    CHECK(XmCompletionTargetInvalidate(NULL) == False);
    CHECK(XmCompletionTargetIsAlive(NULL) == False);
    CHECK(XmCompletionTargetGetWidget(NULL) == NULL);

    channel = XmCompletionChannelCreate(app);
    CHECK(channel != NULL);
    CHECK(!XmCompletionChannelIsClosed(channel));
    CHECK(XmCompletionChannelGetPendingCount(channel) == 0U);
    CHECK(XmCompletionChannelPost(channel, NULL, NULL, NULL, NULL, NULL, NULL) ==
          XmCOMPLETION_INVALID_ARGUMENT);

    /* Pure notification post (result == NULL, destroy == NULL) */
    {
        SimpleState ss = {0};
        CHECK(XmCompletionChannelPost(channel, NULL, NULL, NULL, NULL,
                                      simple_deliver, &ss) == XmCOMPLETION_OK);
        CHECK(XmCompletionChannelGetPendingCount(channel) == 1U);
        CHECK(XmCompletionChannelDrain(channel) == 1U);
        CHECK(ss.calls == 1U);
        CHECK(!ss.wrong_thread);
        CHECK(ss.last_result == NULL);
        CHECK(ss.last_widget == NULL);
        CHECK(XmCompletionChannelGetPendingCount(channel) == 0U);
    }

    /* Deferred UI-thread destruction (deliver == NULL, destroy != NULL) */
    {
        unsigned long before = atomic_load_explicit(&g_destroyed_ui, memory_order_relaxed);
        Payload *p = alloc_payload(0U, 0U, 99U);
        CHECK(p != NULL);
        CHECK(XmCompletionChannelPost(channel, NULL, NULL, p,
                                      destroy_payload_ui, NULL, NULL) == XmCOMPLETION_OK);
        CHECK(XmCompletionChannelDrain(channel) == 1U);
        CHECK(atomic_load_explicit(&g_destroyed_ui, memory_order_relaxed) == before + 1UL);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
    }

    /* Wrong-thread enforcement */
    {
        XmCompletionTarget target = XmCompletionTargetCreate(status_label);
        WrongThreadArgs wargs;
        pthread_t th;
        CHECK(target != NULL);
        CHECK(XmCompletionTargetIsAlive(target) == True);
        CHECK(XmCompletionTargetGetWidget(target) == status_label);
        memset(&wargs, 0, sizeof(wargs));
        wargs.channel = channel;
        wargs.target = target;
        CHECK(pthread_create(&th, NULL, wrong_thread_worker, &wargs) == 0);
        CHECK(pthread_join(th, NULL) == 0);
        CHECK(wargs.shutdown_status == XmCOMPLETION_WRONG_THREAD);
        CHECK(wargs.drain_count == 0U);
        CHECK(wargs.invalidate_result == False);
        CHECK(wargs.get_widget_result == NULL);
        CHECK(wargs.target_alive_result == True);
        CHECK(wargs.channel_closed_result == False);
        CHECK(!XmCompletionChannelIsClosed(channel));
        CHECK(XmCompletionTargetInvalidate(target) == True);
        XmCompletionTargetUnref(target);
    }

    /* ---- Phase 1: 8 concurrent workers x 300 posts = 2,400 owned results ---- */
    {
        XmCompletionTarget target = XmCompletionTargetCreate(status_label);
        Phase1State st;
        Phase1WorkerArgs wargs[PHASE1_WORKERS];
        pthread_t threads[PHASE1_WORKERS];
        atomic_ulong post_errors = 0;

        CHECK(target != NULL);
        memset(&st, 0, sizeof(st));
        st.expected = PHASE1_WORKERS * PHASE1_POSTS;

        for (unsigned w = 0U; w < PHASE1_WORKERS; ++w) {
            wargs[w].channel = XmCompletionChannelRef(channel);
            wargs[w].target = XmCompletionTargetRef(target);
            wargs[w].worker_id = w;
            wargs[w].count = PHASE1_POSTS;
            wargs[w].deliver_state = &st;
            wargs[w].post_errors = &post_errors;
            CHECK(wargs[w].channel != NULL);
            CHECK(wargs[w].target != NULL);
            CHECK(pthread_create(&threads[w], NULL, phase1_worker_main, &wargs[w]) == 0);
        }
        pump_until(app, &st.done, 20000U);
        for (unsigned w = 0U; w < PHASE1_WORKERS; ++w)
            CHECK(pthread_join(threads[w], NULL) == 0);

        CHECK(!st.failed);
        CHECK(st.done);
        CHECK(st.delivered == PHASE1_WORKERS * PHASE1_POSTS);
        CHECK(atomic_load_explicit(&post_errors, memory_order_relaxed) == 0UL);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
        CHECK(XmCompletionTargetInvalidate(target) == True);
        XmCompletionTargetUnref(target);
    }

    /* ---- Phase 2: Cancellation races ---- */
    {
        /* Pre-cancelled token check */
        XmCompletionToken pre = XmCompletionTokenCreate();
        Payload *p_pre = alloc_payload(0U, 0U, 20U);
        CHECK(pre != NULL && p_pre != NULL);
        XmCompletionTokenCancel(pre);
        CHECK(XmCompletionTokenIsCancelled(pre) == True);
        CHECK(XmCompletionChannelPost(channel, pre, NULL, p_pre,
                                      destroy_payload_ui, simple_deliver,
                                      NULL) == XmCOMPLETION_CANCELLED);
        free_payload_direct(p_pre);
        XmCompletionTokenUnref(pre);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);

        /* Concurrent worker cancellation race */
        XmCompletionToken token = XmCompletionTokenCreate();
        Phase2State st;
        Phase2WorkerArgs wargs[PHASE2_WORKERS];
        pthread_t threads[PHASE2_WORKERS];
        atomic_uint workers_done = 0;
        atomic_ulong observed_cancelled = 0;
        atomic_ulong rejected_cancelled = 0;
        atomic_ulong unexpected_errors = 0;
        unsigned long destroyed_before =
            atomic_load_explicit(&g_destroyed_ui, memory_order_relaxed);
        Boolean all_done = False;

        CHECK(token != NULL);
        memset(&st, 0, sizeof(st));
        st.token = token;

        for (unsigned w = 0U; w < PHASE2_WORKERS; ++w) {
            wargs[w].channel = XmCompletionChannelRef(channel);
            wargs[w].token = XmCompletionTokenRef(token);
            wargs[w].worker_id = w;
            wargs[w].attempts = PHASE2_ATTEMPTS;
            wargs[w].deliver_state = &st;
            wargs[w].workers_done = &workers_done;
            wargs[w].observed_cancelled = &observed_cancelled;
            wargs[w].rejected_cancelled = &rejected_cancelled;
            wargs[w].unexpected_errors = &unexpected_errors;
            CHECK(pthread_create(&threads[w], NULL, phase2_worker_main, &wargs[w]) == 0);
        }

        for (unsigned iter = 0U; iter < 20000U; ++iter) {
            while (XtAppPending(app) != 0U)
                XtAppProcessEvent(app, XtIMAll);
            if (atomic_load_explicit(&workers_done, memory_order_acquire) == PHASE2_WORKERS) {
                all_done = True;
                break;
            }
            sleep_brief_us(1000L);
        }
        for (unsigned w = 0U; w < PHASE2_WORKERS; ++w)
            CHECK(pthread_join(threads[w], NULL) == 0);
        while (XmCompletionChannelDrain(channel) > 0U) {
        }

        CHECK(all_done);
        CHECK(!st.failed);
        CHECK(st.cancelled_by_ui);
        CHECK(st.delivered_before_cancel >= 4U);
        CHECK(st.delivered_after_cancel == 0U);
        CHECK(atomic_load_explicit(&unexpected_errors, memory_order_relaxed) == 0UL);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
        CHECK(atomic_load_explicit(&g_destroyed_ui, memory_order_relaxed) > destroyed_before ||
              atomic_load_explicit(&rejected_cancelled, memory_order_relaxed) > 0UL ||
              atomic_load_explicit(&observed_cancelled, memory_order_relaxed) > 0UL);
        XmCompletionTokenUnref(token);
    }

    /* ---- Phase 3a: Widget retirement under concurrent worker posts ---- */
    {
        Widget victim = XtVaCreateManagedWidget("victim3a", xmLabelWidgetClass,
                                                container, NULL);
        XmCompletionTarget target = XmCompletionTargetCreate(victim);
        Phase3State st;
        Phase3WorkerArgs wargs[PHASE3_WORKERS];
        pthread_t threads[PHASE3_WORKERS];
        atomic_uint workers_done = 0;
        atomic_ulong rejected_dead = 0;
        atomic_ulong unexpected_errors = 0;
        Boolean all_done = False;

        CHECK(target != NULL);
        memset(&st, 0, sizeof(st));
        st.victim = victim;

        for (unsigned w = 0U; w < PHASE3_WORKERS; ++w) {
            wargs[w].channel = XmCompletionChannelRef(channel);
            wargs[w].target = XmCompletionTargetRef(target);
            wargs[w].worker_id = w;
            wargs[w].attempts = PHASE3_ATTEMPTS;
            wargs[w].deliver_state = &st;
            wargs[w].workers_done = &workers_done;
            wargs[w].rejected_dead = &rejected_dead;
            wargs[w].unexpected_errors = &unexpected_errors;
            CHECK(pthread_create(&threads[w], NULL, phase3_worker_main, &wargs[w]) == 0);
        }

        for (unsigned iter = 0U; iter < 20000U; ++iter) {
            while (XtAppPending(app) != 0U)
                XtAppProcessEvent(app, XtIMAll);
            if (atomic_load_explicit(&workers_done, memory_order_acquire) == PHASE3_WORKERS) {
                all_done = True;
                break;
            }
            sleep_brief_us(1000L);
        }
        for (unsigned w = 0U; w < PHASE3_WORKERS; ++w)
            CHECK(pthread_join(threads[w], NULL) == 0);
        while (XmCompletionChannelDrain(channel) > 0U) {
        }

        CHECK(all_done);
        CHECK(!st.failed);
        CHECK(st.destroyed_by_ui);
        CHECK(st.delivered_live >= 4U);
        CHECK(st.delivered_after_destroy == 0U);
        CHECK(XmCompletionTargetIsAlive(target) == False);
        CHECK(XmCompletionTargetGetWidget(target) == NULL);
        CHECK(atomic_load_explicit(&unexpected_errors, memory_order_relaxed) == 0UL);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
        XmCompletionTargetUnref(target);
    }

    /* ---- Phase 3b: Xt Phase-1 destroy + immediate Invalidate/Unref + Drain ---- */
    {
        Widget driver = XtVaCreateManagedWidget("driver3b", xmLabelWidgetClass,
                                                container, NULL);
        Widget victim = XtVaCreateManagedWidget("victim3b", xmLabelWidgetClass,
                                                container, NULL);
        XmCompletionTarget target = XmCompletionTargetCreate(victim);
        Phase1DestroyTestState st;
        Payload *queued = alloc_payload(0U, 1U, 32U);

        CHECK(target != NULL && queued != NULL);
        memset(&st, 0, sizeof(st));
        st.channel = channel;
        st.victim = victim;
        st.target = target;

        CHECK(XmCompletionChannelPost(channel, NULL, target, queued,
                                      destroy_payload_ui, phase1_second_deliver,
                                      &st) == XmCOMPLETION_OK);
        XtAddCallback(driver, XmNdestroyCallback, phase1_trigger_destroy_cb, &st);
        /* Destroying driver invokes phase1_trigger_destroy_cb inside Xt's
         * dispatch, which destroys victim (Phase 1), invalidates + unrefs
         * target, and drains the queued item before victim's Phase 2 fires! */
        XtDestroyWidget(driver);
        while (XtAppPending(app) != 0U)
            XtAppProcessEvent(app, XtIMAll);

        CHECK(st.ran);
        CHECK(st.phase1_alive_was_false);
        CHECK(st.phase1_widget_was_null);
        CHECK(st.phase1_invalidate_ok);
        CHECK(!st.second_delivered);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
    }

    /* ---- Phase 3c: Explicit Invalidate on live widget ---- */
    {
        Widget live_w = XtVaCreateManagedWidget("live3c", xmLabelWidgetClass,
                                                container, NULL);
        XmCompletionTarget target = XmCompletionTargetCreate(live_w);
        SimpleState ss = {0};
        Payload *p = alloc_payload(0U, 0U, 33U);
        CHECK(target != NULL && p != NULL);
        CHECK(XmCompletionChannelPost(channel, NULL, target, p,
                                      destroy_payload_ui, simple_deliver,
                                      &ss) == XmCOMPLETION_OK);
        CHECK(XmCompletionTargetInvalidate(target) == True);
        CHECK(XmCompletionTargetIsAlive(target) == False);
        CHECK(XmCompletionTargetGetWidget(target) == NULL);
        CHECK(XmCompletionChannelDrain(channel) == 1U);
        CHECK(ss.calls == 0U);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
        XmCompletionTargetUnref(target);
        XtDestroyWidget(live_w);
    }

    /* ---- Phase 3d: XmCompletionTarget on non-Core XmGadget ---- */
    {
        Widget gadget = XtVaCreateManagedWidget("gadget3d",
                                                xmPushButtonGadgetClass,
                                                container, NULL);
        XmCompletionTarget target = XmCompletionTargetCreate(gadget);
        SimpleState ss = {0};
        unsigned long destroyed_before =
            atomic_load_explicit(&g_destroyed_ui, memory_order_relaxed);
        Payload *p1 = alloc_payload(0U, 1U, 34U);
        Payload *p2 = alloc_payload(0U, 2U, 34U);
        CHECK(target != NULL && p1 != NULL && p2 != NULL);
        CHECK(XmCompletionTargetIsAlive(target) == True);
        CHECK(XmCompletionTargetGetWidget(target) == gadget);
        CHECK(XmCompletionChannelPost(channel, NULL, target, p1,
                                      destroy_payload_ui, simple_deliver,
                                      &ss) == XmCOMPLETION_OK);
        CHECK(XmCompletionChannelDrain(channel) == 1U);
        CHECK(ss.calls == 1U && ss.last_widget == gadget && !ss.wrong_thread);
        free_payload_direct((Payload *)ss.last_result);
        CHECK(XmCompletionChannelPost(channel, NULL, target, p2,
                                      destroy_payload_ui, simple_deliver,
                                      &ss) == XmCOMPLETION_OK);
        XtDestroyWidget(gadget);
        while (XtAppPending(app) != 0U)
            XtAppProcessEvent(app, XtIMAll);
        (void)XmCompletionChannelDrain(channel);
        CHECK(XmCompletionTargetIsAlive(target) == False);
        CHECK(XmCompletionTargetGetWidget(target) == NULL);
        CHECK(ss.calls == 1U);
        CHECK(atomic_load_explicit(&g_destroyed_ui, memory_order_relaxed) ==
              destroyed_before + 1UL);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
        XmCompletionTargetUnref(target);
    }

    /* ---- Phase 4a: Self-reposting callback & bounded single-drain fairness ---- */
    {
        RepostState st = {0U, 5U, False, False};
        Payload *first = alloc_payload(0U, 0U, 41U);
        CHECK(first != NULL);
        CHECK(XmCompletionChannelPost(channel, NULL, NULL, first,
                                      destroy_payload_ui, repost_deliver,
                                      &st) == XmCOMPLETION_OK);
        /* Single Drain must process ONLY the 1 item queued at entry, not loop! */
        CHECK(XmCompletionChannelDrain(channel) == 1U);
        CHECK(st.hops == 1U);
        CHECK(XmCompletionChannelGetPendingCount(channel) == 1U);
        /* Remaining 4 hops must wake XtAppProcessEvent automatically! */
        pump_until(app, &st.done, 2000U);
        CHECK(!st.failed);
        CHECK(st.done);
        CHECK(st.hops == 5U);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
    }

    /* ---- Phase 4b: Reentrant Drain inside deliver_proc ---- */
    {
        NestedDrainState st;
        memset(&st, 0, sizeof(st));
        for (uint32_t i = 0U; i < 4U; ++i) {
            Payload *p = alloc_payload(0U, i + 1U, 42U);
            CHECK(p != NULL);
            CHECK(XmCompletionChannelPost(channel, NULL, NULL, p,
                                          destroy_payload_ui, nested_drain_deliver,
                                          &st) == XmCOMPLETION_OK);
        }
        CHECK(XmCompletionChannelDrain(channel) >= 1U);
        CHECK(!st.failed);
        CHECK(st.nested_ran);
        CHECK(st.count == 4U);
        CHECK(st.order[0] == 1U && st.order[1] == 2U &&
              st.order[2] == 3U && st.order[3] == 4U);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
    }

    /* ---- Phase 4c: Mid-pass cancel + sibling widget destroy ---- */
    {
        Widget sib = XtVaCreateManagedWidget("sib4c", xmLabelWidgetClass,
                                             container, NULL);
        XmCompletionToken tok = XmCompletionTokenCreate();
        XmCompletionTarget sib_target = XmCompletionTargetCreate(sib);
        MidPassState st;
        Payload *p1 = alloc_payload(0U, 1U, 43U);
        Payload *p2 = alloc_payload(0U, 2U, 43U);
        Payload *p3 = alloc_payload(0U, 3U, 43U);

        CHECK(tok != NULL && sib_target != NULL && p1 && p2 && p3);
        memset(&st, 0, sizeof(st));
        st.cancel_tok = tok;
        st.destroy_sib = sib;

        CHECK(XmCompletionChannelPost(channel, NULL, NULL, p1,
                                      destroy_payload_ui, midpass_first_deliver,
                                      &st) == XmCOMPLETION_OK);
        CHECK(XmCompletionChannelPost(channel, tok, NULL, p2,
                                      destroy_payload_ui, midpass_suppressed_deliver,
                                      &st) == XmCOMPLETION_OK);
        CHECK(XmCompletionChannelPost(channel, NULL, sib_target, p3,
                                      destroy_payload_ui, midpass_suppressed_deliver,
                                      &st) == XmCOMPLETION_OK);
        CHECK(XmCompletionChannelDrain(channel) == 3U);
        CHECK(st.item1_delivered == 1U);
        CHECK(st.unexpected_delivered == 0U);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
        XmCompletionTokenUnref(tok);
        XmCompletionTargetUnref(sib_target);
    }

    /* ---- Phase 4d: Reentrant Shutdown + Unref inside deliver_proc ---- */
    {
        XmCompletionChannel ch_reent = XmCompletionChannelCreate(app);
        ReentrantShutdownState st;
        unsigned long destroyed_before =
            atomic_load_explicit(&g_destroyed_ui, memory_order_relaxed);
        CHECK(ch_reent != NULL);
        memset(&st, 0, sizeof(st));
        st.channel_slot = &ch_reent;

        for (uint32_t i = 0U; i < 10U; ++i) {
            Payload *p = alloc_payload(0U, i, 44U);
            CHECK(p != NULL);
            CHECK(XmCompletionChannelPost(ch_reent, NULL, NULL, p,
                                          destroy_payload_ui,
                                          reentrant_shutdown_deliver,
                                          &st) == XmCOMPLETION_OK);
        }
        CHECK(XmCompletionChannelDrain(ch_reent) == 1U);
        CHECK(ch_reent == NULL);
        CHECK(st.delivered == 1U);
        CHECK(st.shutdown_ok);
        CHECK(atomic_load_explicit(&g_destroyed_ui, memory_order_relaxed) ==
              destroyed_before + 9UL);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
    }

    /* ---- Phase 5: XtDestroyApplicationContext while workers still hold refs ---- */
    {
        XtAppContext app2 = XtCreateApplicationContext();
        int zero_argc = 0;
        Display *dpy2 = XtOpenDisplay(app2, NULL, "completionCtx2",
                                      "CkMotifCompletionTest2", NULL, 0,
                                      &zero_argc, NULL);
        Widget shell2;
        XmCompletionChannel ch2;
        Phase5State st;
        Phase5WorkerArgs wargs[PHASE5_WORKERS];
        pthread_t threads[PHASE5_WORKERS];
        atomic_bool stop_workers = 0;
        atomic_ulong posted_ok = 0;
        atomic_ulong posted_closed = 0;
        atomic_ulong unexpected_errors = 0;

        CHECK(app2 != NULL && dpy2 != NULL);
        shell2 = XtAppCreateShell("completionCtx2", "CkMotifCompletionTest2",
                                  applicationShellWidgetClass, dpy2, NULL, 0);
        CHECK(shell2 != NULL);
        ch2 = XmCompletionChannelCreate(app2);
        CHECK(ch2 != NULL);
        memset(&st, 0, sizeof(st));

        for (unsigned w = 0U; w < PHASE5_WORKERS; ++w) {
            wargs[w].channel = XmCompletionChannelRef(ch2);
            wargs[w].worker_id = w;
            wargs[w].stop_workers = &stop_workers;
            wargs[w].posted_ok = &posted_ok;
            wargs[w].posted_closed = &posted_closed;
            wargs[w].unexpected_errors = &unexpected_errors;
            wargs[w].deliver_state = &st;
            CHECK(wargs[w].channel != NULL);
            CHECK(pthread_create(&threads[w], NULL, phase5_worker_main, &wargs[w]) == 0);
        }

        pump_until(app2, &st.triggered, 20000U);
        CHECK(st.triggered);

        /* Shut down channel and destroy the entire XtAppContext WHILE workers
         * are still actively running and calling XmCompletionChannelPost()! */
        CHECK(XmCompletionChannelShutdown(ch2) == XmCOMPLETION_OK);
        CHECK(XmCompletionChannelShutdown(ch2) == XmCOMPLETION_OK); /* idempotent */
        CHECK(XmCompletionChannelIsClosed(ch2) == True);
        XmCompletionChannelUnref(ch2);
        ch2 = NULL;

        XtDestroyWidget(shell2);
        XtDestroyApplicationContext(app2);

        /* Let workers keep hitting XmCOMPLETION_CLOSED after context teardown! */
        sleep_brief_us(15000L);
        atomic_store_explicit(&stop_workers, 1, memory_order_release);
        for (unsigned w = 0U; w < PHASE5_WORKERS; ++w)
            CHECK(pthread_join(threads[w], NULL) == 0);

        CHECK(atomic_load_explicit(&posted_ok, memory_order_relaxed) >= 8UL);
        CHECK(atomic_load_explicit(&posted_closed, memory_order_relaxed) >= PHASE5_WORKERS);
        CHECK(atomic_load_explicit(&unexpected_errors, memory_order_relaxed) == 0UL);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
    }

    /* ---- Phase 5b: Concurrent worker Unref racing UI Shutdown + Unref ---- */
    for (unsigned iter = 0U; iter < PHASE5B_ITERS; ++iter) {
        XmCompletionChannel ch5b = XmCompletionChannelCreate(app);
        Phase5bWorkerArgs wargs[PHASE5B_WORKERS];
        pthread_t threads[PHASE5B_WORKERS];
        atomic_uint ready = 0;
        atomic_bool go = 0;

        CHECK(ch5b != NULL);
        for (unsigned w = 0U; w < PHASE5B_WORKERS; ++w) {
            wargs[w].channel = XmCompletionChannelRef(ch5b);
            wargs[w].ready = &ready;
            wargs[w].go = &go;
            CHECK(wargs[w].channel != NULL);
            CHECK(pthread_create(&threads[w], NULL, phase5b_worker_main, &wargs[w]) == 0);
        }
        while (atomic_load_explicit(&ready, memory_order_acquire) < PHASE5B_WORKERS)
            sched_yield();
        atomic_store_explicit(&go, 1, memory_order_release);
        CHECK(XmCompletionChannelShutdown(ch5b) == XmCOMPLETION_OK);
        XmCompletionChannelUnref(ch5b);
        for (unsigned w = 0U; w < PHASE5B_WORKERS; ++w)
            CHECK(pthread_join(threads[w], NULL) == 0);
    }

    /* ---- Phase 6: UI-thread Unref without explicit Shutdown ---- */
    {
        XmCompletionChannel ch3 = XmCompletionChannelCreate(app);
        unsigned long destroyed_before =
            atomic_load_explicit(&g_destroyed_ui, memory_order_relaxed);
        CHECK(ch3 != NULL);
        for (uint32_t i = 0U; i < 5U; ++i) {
            Payload *p = alloc_payload(0U, i, 60U);
            CHECK(p != NULL);
            CHECK(XmCompletionChannelPost(ch3, NULL, NULL, p,
                                          destroy_payload_ui, simple_deliver,
                                          NULL) == XmCOMPLETION_OK);
        }
        XmCompletionChannelUnref(ch3);
        CHECK(atomic_load_explicit(&g_destroyed_ui, memory_order_relaxed) ==
              destroyed_before + 5UL);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
    }

    /* ---- Phase 6b: Worker posts & drops last external ref after UI Unref without Shutdown ---- */
    {
        XmCompletionChannel ch6b = XmCompletionChannelCreate(app);
        Phase6DeliverState dst = {0};
        atomic_bool ui_unreffed = 0;
        Phase6WorkerArgs wargs;
        pthread_t th;
        int reuse_fds[2] = {-1, -1};

        CHECK(ch6b != NULL);
        memset(&wargs, 0, sizeof(wargs));
        wargs.channel = XmCompletionChannelRef(ch6b);
        wargs.ui_unreffed = &ui_unreffed;
        wargs.post_item = True;
        wargs.deliver_state = &dst;
        CHECK(wargs.channel != NULL);
        CHECK(pthread_create(&th, NULL, phase6_worker_main, &wargs) == 0);

        /* UI drops its ref without calling Shutdown; worker will post and drop
         * the last external ref. Channel must stay alive via XtAppAddInput's
         * internal ref, deliver on UI thread, never run destroy_result on worker,
         * and self-shutdown on UI thread with zero UAF. */
        XmCompletionChannelUnref(ch6b);
        atomic_store_explicit(&ui_unreffed, 1, memory_order_release);

        pump_until(app, &dst.done, 5000U);
        CHECK(pthread_join(th, NULL) == 0);
        for (unsigned i = 0U; i < 30U; ++i) {
            while (XtAppPending(app) != 0U)
                XtAppProcessEvent(app, XtIMAll);
            sleep_brief_us(1000L);
        }
        CHECK(wargs.post_status == XmCOMPLETION_OK);
        CHECK(dst.done);
        CHECK(dst.delivered == 1U);
        CHECK(!dst.wrong_thread);
        CHECK(atomic_load_explicit(&g_destroyed_wrong_thread, memory_order_relaxed) == 0UL);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);

        /* Reusing a pipe fd after UI-thread teardown must NOT trigger a dangling XtInputId! */
        CHECK(pipe(reuse_fds) == 0);
        {
            unsigned char b = 1U;
            CHECK(write(reuse_fds[1], &b, 1U) == 1);
            for (unsigned i = 0U; i < 10U; ++i) {
                while (XtAppPending(app) != 0U)
                    XtAppProcessEvent(app, XtIMAll);
                sleep_brief_us(1000L);
            }
            close(reuse_fds[0]);
            close(reuse_fds[1]);
        }
    }

    /* ---- Phase 6c: Worker drops last external ref without posting + fd reuse guard ---- */
    {
        XmCompletionChannel ch6c = XmCompletionChannelCreate(app);
        atomic_bool ui_unreffed = 0;
        Phase6WorkerArgs wargs;
        pthread_t th;
        int reuse_fds[2] = {-1, -1};

        CHECK(ch6c != NULL);
        memset(&wargs, 0, sizeof(wargs));
        wargs.channel = XmCompletionChannelRef(ch6c);
        wargs.ui_unreffed = &ui_unreffed;
        wargs.post_item = False;
        CHECK(wargs.channel != NULL);
        CHECK(pthread_create(&th, NULL, phase6_worker_main, &wargs) == 0);

        XmCompletionChannelUnref(ch6c);
        atomic_store_explicit(&ui_unreffed, 1, memory_order_release);
        CHECK(pthread_join(th, NULL) == 0);

        /* Pump Xt so the wakeup byte triggers clean UI-thread self-shutdown. */
        for (unsigned i = 0U; i < 40U; ++i) {
            while (XtAppPending(app) != 0U)
                XtAppProcessEvent(app, XtIMAll);
            sleep_brief_us(1000L);
        }
        /* Open a readable pipe that reuses closed fd numbers and pump Xt again. */
        CHECK(pipe(reuse_fds) == 0);
        {
            unsigned char b = 1U;
            CHECK(write(reuse_fds[1], &b, 1U) == 1);
            for (unsigned i = 0U; i < 10U; ++i) {
                while (XtAppPending(app) != 0U)
                    XtAppProcessEvent(app, XtIMAll);
                sleep_brief_us(1000L);
            }
            close(reuse_fds[0]);
            close(reuse_fds[1]);
        }
    }

    /* ---- Phase 6d: Reentrant Unref without explicit Shutdown inside deliver_proc ---- */
    {
        XmCompletionChannel ch6d = XmCompletionChannelCreate(app);
        Phase6ReentrantUnrefState st = {&ch6d, 0U};
        CHECK(ch6d != NULL);
        for (uint32_t i = 0U; i < 3U; ++i) {
            Payload *p = alloc_payload(0U, i, 64U);
            CHECK(p != NULL);
            CHECK(XmCompletionChannelPost(ch6d, NULL, NULL, p,
                                          destroy_payload_ui,
                                          phase6_reentrant_unref_deliver,
                                          &st) == XmCOMPLETION_OK);
        }
        CHECK(XmCompletionChannelDrain(ch6d) == 3U);
        CHECK(ch6d == NULL);
        CHECK(st.delivered == 3U);
        CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
    }

    /* Final teardown of primary channel and Xt context */
    CHECK(XmCompletionChannelShutdown(channel) == XmCOMPLETION_OK);
    CHECK(XmCompletionChannelIsClosed(channel) == True);
    XmCompletionChannelUnref(channel);

    XtDestroyWidget(shell);
    XtDestroyApplicationContext(app);

    CHECK(atomic_load_explicit(&g_live_payloads, memory_order_relaxed) == 0L);
    CHECK(atomic_load_explicit(&g_destroyed_wrong_thread, memory_order_relaxed) == 0UL);
    CHECK(atomic_load_explicit(&g_invalid_payloads, memory_order_relaxed) == 0UL);

    printf("PASS WP-14 UI-thread completion API: %lu checks, destroyed_ui=%lu\n",
           g_checks,
           atomic_load_explicit(&g_destroyed_ui, memory_order_relaxed));
    return 0;
}
