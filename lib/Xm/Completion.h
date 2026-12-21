/* SPDX-License-Identifier: LGPL-2.0-or-later */
/*
 * Public UI-thread completion marshalling API for libXm (WP-14).
 *
 * This API marshals independently owned worker results onto the owning Xt UI
 * thread via XtAppAddInput.  It does NOT make Xt, Xlib, or Motif widgets
 * thread-safe: all widget, display, and Xt operations remain restricted to the
 * owning UI thread.
 */
#ifndef _XmCompletion_h
#define _XmCompletion_h

#include <X11/Intrinsic.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _XmCompletionChannelRec *XmCompletionChannel;
typedef struct _XmCompletionTokenRec *XmCompletionToken;
typedef struct _XmCompletionTargetRec *XmCompletionTarget;

typedef enum {
    XmCOMPLETION_OK = 0,
    XmCOMPLETION_INVALID_ARGUMENT = 1,
    XmCOMPLETION_CLOSED = 2,
    XmCOMPLETION_CANCELLED = 3,
    XmCOMPLETION_TARGET_DESTROYED = 4,
    XmCOMPLETION_NO_MEMORY = 5,
    XmCOMPLETION_WRONG_THREAD = 6,
    XmCOMPLETION_IO_ERROR = 7
} XmCompletionStatus;

/*
 * Invoked exclusively on the owning Xt UI thread when a posted completion is
 * delivered (channel open, token not cancelled, and optional target widget
 * still live).  Ownership of `result` transfers to this callback.
 */
typedef void (*XmCompletionDeliverProc)(XmCompletionChannel channel,
                                        Widget target_widget,
                                        void *result,
                                        XtPointer client_data);

/*
 * Invoked exclusively on the owning Xt UI thread to release an undelivered
 * `result` when a queued completion is discarded because of cancellation,
 * target widget retirement, channel shutdown, or a NULL `deliver_proc`.
 *
 * libXm never invokes `destroy_result` from worker threads.  When
 * XmCompletionChannelPost() returns any status other than XmCOMPLETION_OK,
 * ownership of `result` remains with the caller.
 */
typedef void (*XmCompletionDestroyProc)(void *result);

/*
 * Channel lifecycle.
 *
 * XmCompletionChannelCreate(), XmCompletionChannelDrain(), and
 * XmCompletionChannelShutdown() must be called on the owning Xt UI thread.
 * XmCompletionChannelRef(), XmCompletionChannelUnref(),
 * XmCompletionChannelIsClosed(), XmCompletionChannelGetPendingCount(), and
 * XmCompletionChannelPost() are thread-safe and never invoke Xt or Xlib on
 * worker threads.
 *
 * Always call XmCompletionChannelShutdown() on the owning UI thread before
 * calling XtDestroyApplicationContext().  Worker threads holding references
 * via XmCompletionChannelRef() may then safely observe XmCOMPLETION_CLOSED and
 * call XmCompletionChannelUnref() even after the application context has been
 * destroyed.
 */
extern XmCompletionChannel XmCompletionChannelCreate(XtAppContext app_context);
extern XmCompletionChannel XmCompletionChannelRef(XmCompletionChannel channel);
extern void XmCompletionChannelUnref(XmCompletionChannel channel);
extern XmCompletionStatus XmCompletionChannelShutdown(XmCompletionChannel channel);
extern Boolean XmCompletionChannelIsClosed(XmCompletionChannel channel);
extern Cardinal XmCompletionChannelGetPendingCount(XmCompletionChannel channel);
extern Cardinal XmCompletionChannelDrain(XmCompletionChannel channel);

extern XmCompletionStatus XmCompletionChannelPost(
    XmCompletionChannel channel,
    XmCompletionToken token,
    XmCompletionTarget target,
    void *result,
    XmCompletionDestroyProc destroy_result,
    XmCompletionDeliverProc deliver_proc,
    XtPointer client_data);

/*
 * Cancellation token.
 *
 * All token operations are thread-safe and independent of Xt/Xlib.
 */
extern XmCompletionToken XmCompletionTokenCreate(void);
extern XmCompletionToken XmCompletionTokenRef(XmCompletionToken token);
extern void XmCompletionTokenUnref(XmCompletionToken token);
extern void XmCompletionTokenCancel(XmCompletionToken token);
extern Boolean XmCompletionTokenIsCancelled(XmCompletionToken token);

/*
 * Widget target lifetime guard.
 *
 * XmCompletionTargetCreate(), XmCompletionTargetInvalidate(), and
 * XmCompletionTargetGetWidget() must be called on the owning Xt UI thread.
 * XmCompletionTargetRef(), XmCompletionTargetUnref(), and
 * XmCompletionTargetIsAlive() are thread-safe and never touch Xt or Widget
 * state on worker threads.
 */
extern XmCompletionTarget XmCompletionTargetCreate(Widget widget);
extern XmCompletionTarget XmCompletionTargetRef(XmCompletionTarget target);
extern void XmCompletionTargetUnref(XmCompletionTarget target);
extern Boolean XmCompletionTargetInvalidate(XmCompletionTarget target);
extern Boolean XmCompletionTargetIsAlive(XmCompletionTarget target);
extern Widget XmCompletionTargetGetWidget(XmCompletionTarget target);

#ifdef __cplusplus
}
#endif

#endif /* _XmCompletion_h */
