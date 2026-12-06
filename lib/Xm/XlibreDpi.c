/*
 * Optional XLibre RandR output-DPI contract support.
 *
 * The parser and selector are usable without a live server.  When the
 * opt-in XLibre build is enabled, realized shells can additionally register
 * a UI-thread RandR observer.  The observer coalesces notifications into one
 * Xt work procedure and leaves explicit widget resources unchanged; callers
 * use the documented change hook to update derived metrics.
 */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <ctype.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

#include <X11/Xatom.h>
#include <X11/IntrinsicP.h>
#include <X11/StringDefs.h>

#include "XmI.h"
#include "XlibreDpiI.h"

#define XLIBRE_DPI_PROPERTY "DPI"

typedef struct _XmXlibreDpiShellState _XmXlibreDpiShellState;
struct _XmXlibreDpiShellState {
    Widget shell;
    Display *display;
    Window root;
    int event_base;
    XtInputId input_id;
    XtWorkProcId work_id;
    Boolean work_pending;
    RROutput output;
    double scale;
    _XmXlibreDpiChangeProc change_proc;
    XtPointer closure;
    unsigned int references;
    Boolean retired;
    _XmXlibreDpiShellState *next;
};

static _XmXlibreDpiShellState *shell_states;

static void
_XmXlibreDpiUninstallState(_XmXlibreDpiShellState *state,
                           Boolean remove_destroy_callback);

static void
_XmXlibreDpiRelease(_XmXlibreDpiShellState *state)
{
    if (state == NULL || state->references == 0)
        return;
    --state->references;
    if (state->references == 0 && state->retired)
        free(state);
}

static void
_XmXlibreDpiRetain(_XmXlibreDpiShellState *state)
{
    if (state != NULL)
        ++state->references;
}

static Boolean
_XmXlibreDpiIsNotifyEvent(const _XmXlibreDpiShellState *state,
                           const XEvent *event)
{
    return state != NULL && event != NULL &&
           (event->type == state->event_base + RRScreenChangeNotify ||
            event->type == state->event_base + RRNotify);
}

static Bool
_XmXlibreDpiEventPredicate(Display *display,
                           XEvent *event,
                           XPointer closure)
{
    _XmXlibreDpiShellState *state =
        (_XmXlibreDpiShellState *)closure;
    (void)display;
    return _XmXlibreDpiIsNotifyEvent(state, event);
}

static void
_XmXlibreDpiSchedule(_XmXlibreDpiShellState *state);

static void
_XmXlibreDpiInput(XtPointer closure, int *source, XtInputId *input_id)
{
    _XmXlibreDpiShellState *state = (_XmXlibreDpiShellState *)closure;
    XEvent event;
    (void)source;
    (void)input_id;

    if (state == NULL || state->display == NULL)
        return;

    /* Consume only RandR notifications; Xt remains responsible for all
     * ordinary X events in the display queue. */
    while (XCheckIfEvent(state->display, &event, _XmXlibreDpiEventPredicate,
                         (XPointer)state)) {
        _XmXlibreDpiShellState *current;
        for (current = shell_states; current != NULL; current = current->next)
            if (current->display == state->display)
                _XmXlibreDpiSchedule(current);
    }
}

static Boolean
_XmXlibreDpiDispatchExtensionEvent(XEvent *event)
{
    _XmXlibreDpiShellState *current;
    Boolean handled = False;

    if (event == NULL)
        return False;
    for (current = shell_states; current != NULL; current = current->next) {
        if (current->display == event->xany.display &&
            _XmXlibreDpiIsNotifyEvent(current, event)) {
            _XmXlibreDpiSchedule(current);
            handled = True;
        }
    }
    return handled;
}

static Boolean
_XmXlibreDpiClientArea(_XmXlibreDpiShellState *state,
                       _XmXlibreDpiRect *area_return)
{
    XWindowAttributes attributes;
    Window child;
    int x;
    int y;

    if (state == NULL || area_return == NULL || !XtIsRealized(state->shell))
        return False;
    if (!XGetWindowAttributes(state->display, XtWindow(state->shell),
                              &attributes) ||
        !XTranslateCoordinates(state->display, XtWindow(state->shell),
                               state->root, 0, 0, &x, &y, &child))
        return False;
    area_return->x = x;
    area_return->y = y;
    area_return->width = attributes.width > 0 ? (unsigned int)attributes.width : 0;
    area_return->height = attributes.height > 0 ? (unsigned int)attributes.height : 0;
    return True;
}

static Boolean
_XmXlibreDpiResolve(_XmXlibreDpiShellState *state,
                    RROutput *output_return,
                    double *scale_return)
{
    XRRScreenResources *resources;
    _XmXlibreDpiOutput *outputs;
    _XmXlibreDpiRect area;
    size_t output_count = 0;
    size_t i;
    RROutput selected;
    double global_scale = 1.0;
    Boolean have_global;
    Boolean have_output = False;

    if (state == NULL || output_return == NULL || scale_return == NULL)
        return False;
    /* A transient geometry/RandR query failure must not preserve a stale
     * per-output scale.  Initialize the result to the documented global
     * fallback and return it below whenever the optional output data cannot
     * be resolved. */
    have_global = _XmGetGlobalDpiScale(state->display, &global_scale);
    *output_return = None;
    *scale_return = have_global ? global_scale : 1.0;
    if (!_XmXlibreDpiClientArea(state, &area))
        return True;
    resources = XRRGetScreenResourcesCurrent(state->display, state->root);
    if (resources == NULL)
        return True;
    outputs = ( _XmXlibreDpiOutput *)calloc(resources->noutput,
                                             sizeof(*outputs));
    if (outputs == NULL) {
        XRRFreeScreenResources(resources);
        return True;
    }
    for (i = 0; i < (size_t)resources->noutput; ++i) {
        XRROutputInfo *output_info = XRRGetOutputInfo(
            state->display, resources, resources->outputs[i]);
        XRRCrtcInfo *crtc_info;
        double dpi;
        if (output_info == NULL)
            continue;
        if (output_info->connection != RR_Connected ||
            output_info->crtc == None) {
            XRRFreeOutputInfo(output_info);
            continue;
        }
        crtc_info = XRRGetCrtcInfo(state->display, resources,
                                   output_info->crtc);
        if (crtc_info != NULL && crtc_info->width != 0 &&
            crtc_info->height != 0) {
            outputs[output_count].output = resources->outputs[i];
            outputs[output_count].geometry.x = crtc_info->x;
            outputs[output_count].geometry.y = crtc_info->y;
            outputs[output_count].geometry.width = crtc_info->width;
            outputs[output_count].geometry.height = crtc_info->height;
            if (_XmXlibreDpiGetOutputDpi(state->display,
                                         resources->outputs[i], &dpi))
                have_output = True;
            ++output_count;
        }
        if (crtc_info != NULL)
            XRRFreeCrtcInfo(crtc_info);
        XRRFreeOutputInfo(output_info);
    }
    selected = _XmXlibreDpiSelectOutput(outputs, output_count, &area);
    *output_return = selected;
    *scale_return = have_global ? global_scale : 1.0;
    if (selected != None) {
        for (i = 0; i < output_count; ++i) {
            double dpi;
            if (outputs[i].output == selected &&
                _XmXlibreDpiGetOutputDpi(state->display, selected, &dpi)) {
                *scale_return = dpi / _XM_XLIBRE_DPI_BASE;
                break;
            }
        }
    } else if (have_output) {
        /* A transient RandR gap is not permission to guess a new scale. */
        *scale_return = have_global ? global_scale : 1.0;
    }
    free(outputs);
    XRRFreeScreenResources(resources);
    return True;
}

static Boolean
_XmXlibreDpiWork(XtPointer closure)
{
    _XmXlibreDpiShellState *state = (_XmXlibreDpiShellState *)closure;
    RROutput output;
    double scale;
    double old_scale;
    RROutput old_output;

    if (state == NULL)
        return True;
    /* The destroy callback may retire the registry reference while a resize
     * callback is still unwinding. Keep this work-procedure reference until
     * every reentrant callback has returned. */
    _XmXlibreDpiRetain(state);
    state->work_pending = False;
    state->work_id = (XtWorkProcId)0;
    if (state->retired || !_XmXlibreDpiResolve(state, &output, &scale)) {
        _XmXlibreDpiRelease(state);
        return True;
    }
    old_scale = state->scale;
    old_output = state->output;
    state->scale = scale;
    state->output = output;
    if (old_output == output && fabs(old_scale - scale) < 0.000001) {
        _XmXlibreDpiRelease(state);
        return True;
    }

    /* Use the same UI-thread transaction as deterministic developer
     * overrides.  Registered widgets update only toolkit-owned derived
     * defaults; explicit application resources remain untouched. */
    if (!_XmApplyScaleChangeForWidget(state->shell, old_scale, scale)) {
        state->scale = old_scale;
        state->output = old_output;
        _XmXlibreDpiRelease(state);
        return True;
    }
    if (!state->retired && state->change_proc != NULL)
        state->change_proc(state->shell, old_scale, scale, old_output, output,
                           state->closure);
    _XmXlibreDpiRelease(state);
    return True;
}

static void
_XmXlibreDpiSchedule(_XmXlibreDpiShellState *state)
{
    if (state != NULL && !state->work_pending) {
        state->work_pending = True;
        state->work_id = XtAppAddWorkProc(
            XtWidgetToApplicationContext(state->shell),
            _XmXlibreDpiWork, (XtPointer)state);
    }
}

static void
_XmXlibreDpiConfigure(Widget shell,
                      XtPointer closure,
                      XEvent *event,
                      Boolean *continue_to_dispatch)
{
    _XmXlibreDpiShellState *state = (_XmXlibreDpiShellState *)closure;
    (void)shell;
    (void)continue_to_dispatch;
    if (state != NULL && !state->retired && event != NULL &&
        event->type == ConfigureNotify)
        _XmXlibreDpiSchedule(state);
}

static void
_XmXlibreDpiDestroy(Widget shell, XtPointer closure, XtPointer call_data)
{
    _XmXlibreDpiShellState *state = (_XmXlibreDpiShellState *)closure;
    (void)shell;
    (void)call_data;
    if (state != NULL)
        _XmXlibreDpiUninstallState(state, False);
}

static _XmXlibreDpiShellState *
_XmXlibreDpiFindShell(Widget widget)
{
    Widget current = widget;
    _XmXlibreDpiShellState *state;

    while (current != NULL && !XtIsShell(current))
        current = XtParent(current);
    for (state = shell_states; state != NULL; state = state->next)
        if (state->shell == current)
            return state;
    return NULL;
}

/* Walk ancestor shells so widgets inside untracked popup/override shells
 * (such as XmMenuShell pulldown/popup menus or unrealized child DialogShells)
 * inherit the nearest tracked owning shell's RandR DPI scale, while tracked
 * child shells still resolve to their own monitor's scale first. */
static _XmXlibreDpiShellState *
_XmXlibreDpiFindTrackedShell(Widget widget)
{
    Widget current = widget;
    _XmXlibreDpiShellState *state;

    while (current != NULL) {
        if (XtIsShell(current)) {
            for (state = shell_states; state != NULL; state = state->next)
                if (state->shell == current)
                    return state;
        }
        current = XtParent(current);
    }
    return NULL;
}

typedef struct _XmXlibreDpiOptInDisplay _XmXlibreDpiOptInDisplay;
struct _XmXlibreDpiOptInDisplay {
    Display *display;
    Window root;
    Atom opt_in_atom;
    XtEventDispatchProc prev_dispatcher;
    Boolean dispatcher_installed;
    Boolean watching;
    XtWorkProcId work_id;
    Boolean work_pending;
    unsigned int references;
    Boolean retired;
    _XmXlibreDpiOptInDisplay *next;
};

typedef struct _XmXlibreDpiPendingShell _XmXlibreDpiPendingShell;
struct _XmXlibreDpiPendingShell {
    Widget shell;
    Display *display;
    _XmXlibreDpiChangeProc change_proc;
    XtPointer closure;
    unsigned int references;
    Boolean retired;
    _XmXlibreDpiPendingShell *next;
};

static _XmXlibreDpiOptInDisplay *opt_in_displays;
static _XmXlibreDpiPendingShell *pending_shells;

static Boolean
_XmXlibreDpiHasRandR(Display *display, int *event_base_return)
{
    int event_base;
    int error_base;
    int major;
    int minor;

    if (display == NULL ||
        !XRRQueryExtension(display, &event_base, &error_base) ||
        !XRRQueryVersion(display, &major, &minor))
        return False;
    if (major < 1 || (major == 1 && minor < 2))
        return False;
    if (event_base_return != NULL)
        *event_base_return = event_base;
    return True;
}

static void
_XmXlibreDpiOptInDisplayRetain(_XmXlibreDpiOptInDisplay *dpy_watch)
{
    if (dpy_watch != NULL)
        ++dpy_watch->references;
}

static void
_XmXlibreDpiOptInDisplayRelease(_XmXlibreDpiOptInDisplay *dpy_watch)
{
    if (dpy_watch == NULL || dpy_watch->references == 0)
        return;
    --dpy_watch->references;
    if (dpy_watch->references == 0 && dpy_watch->retired)
        free(dpy_watch);
}

static void
_XmXlibreDpiPendingRelease(_XmXlibreDpiPendingShell *pending)
{
    if (pending == NULL || pending->references == 0)
        return;
    --pending->references;
    if (pending->references == 0 && pending->retired)
        free(pending);
}

static _XmXlibreDpiOptInDisplay *
_XmXlibreDpiFindOptInDisplay(Display *display)
{
    _XmXlibreDpiOptInDisplay *current;

    for (current = opt_in_displays; current != NULL; current = current->next)
        if (current->display == display)
            return current;
    return NULL;
}

static _XmXlibreDpiPendingShell *
_XmXlibreDpiFindPendingShell(Widget widget)
{
    Widget current = widget;
    _XmXlibreDpiPendingShell *pending;

    while (current != NULL && !XtIsShell(current))
        current = XtParent(current);
    for (pending = pending_shells; pending != NULL; pending = pending->next)
        if (pending->shell == current)
            return pending;
    return NULL;
}

static Boolean
_XmXlibreDpiDispatchPropertyNotify(XEvent *event);

static Boolean
_XmXlibreDpiInstallActiveShell(Widget shell,
                               _XmXlibreDpiChangeProc change_proc,
                               XtPointer closure,
                               Boolean notify_change_proc);

static void
_XmXlibreDpiRetireOptInDisplay(_XmXlibreDpiOptInDisplay *dpy_watch,
                               Boolean force_detach)
{
    _XmXlibreDpiOptInDisplay **link = &opt_in_displays;

    if (dpy_watch == NULL)
        return;
    dpy_watch->watching = False;
    if (dpy_watch->work_pending && dpy_watch->work_id != (XtWorkProcId)0) {
        XtRemoveWorkProc(dpy_watch->work_id);
        dpy_watch->work_pending = False;
        dpy_watch->work_id = (XtWorkProcId)0;
    }
    if (dpy_watch->dispatcher_installed && dpy_watch->display != NULL) {
        XtEventDispatchProc current = XtSetEventDispatcher(
            dpy_watch->display, PropertyNotify, dpy_watch->prev_dispatcher);
        if (current == _XmXlibreDpiDispatchPropertyNotify) {
            dpy_watch->dispatcher_installed = False;
        } else {
            /* Another dispatcher (such as live appearance sync) is chained
             * above us and still delegates to _XmXlibreDpiDispatchPropertyNotify.
             * Restore it and keep dpy_watch dormant in opt_in_displays until
             * display teardown so (1) any dispatcher below us continues to
             * receive PropertyNotify events and (2) re-arming late opt-in on
             * the same display never re-installs us above the upper dispatcher
             * (which would form a recursion cycle). */
            (void)XtSetEventDispatcher(dpy_watch->display, PropertyNotify,
                                       current);
            if (!force_detach)
                return;
            dpy_watch->dispatcher_installed = False;
        }
    }
    while (*link != NULL && *link != dpy_watch)
        link = &(*link)->next;
    if (*link == NULL)
        return;
    *link = dpy_watch->next;
    dpy_watch->retired = True;
    _XmXlibreDpiOptInDisplayRelease(dpy_watch);
}

static void
_XmXlibreDpiPendingDestroy(Widget shell, XtPointer closure, XtPointer call_data);

static void
_XmXlibreDpiRemovePendingShell(_XmXlibreDpiPendingShell *pending,
                               Boolean remove_destroy_callback)
{
    _XmXlibreDpiPendingShell **link = &pending_shells;
    _XmXlibreDpiPendingShell *peer;
    Display *display;
    Boolean has_display_peer = False;

    if (pending == NULL)
        return;
    while (*link != NULL && *link != pending)
        link = &(*link)->next;
    if (*link == NULL)
        return;
    *link = pending->next;
    pending->retired = True;
    display = pending->display;
    if (remove_destroy_callback)
        XtRemoveCallback(pending->shell, XtNdestroyCallback,
                         _XmXlibreDpiPendingDestroy, (XtPointer)pending);
    for (peer = pending_shells; peer != NULL; peer = peer->next) {
        if (peer->display == display) {
            has_display_peer = True;
            break;
        }
    }
    if (!has_display_peer)
        _XmXlibreDpiRetireOptInDisplay(_XmXlibreDpiFindOptInDisplay(display),
                                       False);
    _XmXlibreDpiPendingRelease(pending);
}

static void
_XmXlibreDpiPendingDestroy(Widget shell, XtPointer closure, XtPointer call_data)
{
    _XmXlibreDpiPendingShell *pending = (_XmXlibreDpiPendingShell *)closure;
    (void)shell;
    (void)call_data;
    if (pending != NULL)
        _XmXlibreDpiRemovePendingShell(pending, False);
}

static Boolean
_XmXlibreDpiOptInWork(XtPointer closure)
{
    _XmXlibreDpiOptInDisplay *dpy_watch = (_XmXlibreDpiOptInDisplay *)closure;
    Display *display;

    if (dpy_watch == NULL)
        return True;
    _XmXlibreDpiOptInDisplayRetain(dpy_watch);
    dpy_watch->work_pending = False;
    dpy_watch->work_id = (XtWorkProcId)0;
    display = dpy_watch->display;
    if (dpy_watch->retired || display == NULL ||
        !_XmXlibreDpiServerSupported(display)) {
        _XmXlibreDpiOptInDisplayRelease(dpy_watch);
        return True;
    }

    for (;;) {
        _XmXlibreDpiPendingShell *pending = NULL;
        _XmXlibreDpiPendingShell *cursor;
        Widget shell;
        _XmXlibreDpiChangeProc change_proc;
        XtPointer cb_closure;

        for (cursor = pending_shells; cursor != NULL; cursor = cursor->next) {
            if (cursor->display == display) {
                pending = cursor;
                break;
            }
        }
        if (pending == NULL)
            break;
        shell = pending->shell;
        change_proc = pending->change_proc;
        cb_closure = pending->closure;
        _XmXlibreDpiRemovePendingShell(pending, True);
        if (shell != NULL && !shell->core.being_destroyed &&
            XtIsRealized(shell))
            (void)_XmXlibreDpiInstallActiveShell(shell, change_proc,
                                                 cb_closure, True);
    }

    _XmXlibreDpiOptInDisplayRelease(dpy_watch);
    return True;
}

static Boolean
_XmXlibreDpiDispatchPropertyNotify(XEvent *event)
{
    Display *dpy;
    _XmXlibreDpiOptInDisplay *dpy_watch;
    XtEventDispatchProc prev;
    Boolean dispatched;

    if (event == NULL)
        return False;
    dpy = event->xany.display;
    dpy_watch = _XmXlibreDpiFindOptInDisplay(dpy);
    if (dpy_watch == NULL) {
        (void)XtSetEventDispatcher(dpy, PropertyNotify, NULL);
        return XtDispatchEvent(event);
    }

    _XmXlibreDpiOptInDisplayRetain(dpy_watch);
    if (dpy_watch->watching &&
        event->type == PropertyNotify &&
        event->xproperty.window == dpy_watch->root &&
        event->xproperty.state == PropertyNewValue &&
        dpy_watch->opt_in_atom != None &&
        event->xproperty.atom == dpy_watch->opt_in_atom &&
        !dpy_watch->work_pending) {
        _XmXlibreDpiPendingShell *pending;
        for (pending = pending_shells; pending != NULL; pending = pending->next) {
            if (pending->display == dpy && pending->shell != NULL) {
                dpy_watch->work_pending = True;
                dpy_watch->work_id = XtAppAddWorkProc(
                    XtWidgetToApplicationContext(pending->shell),
                    _XmXlibreDpiOptInWork, (XtPointer)dpy_watch);
                break;
            }
        }
    }

    prev = dpy_watch->prev_dispatcher;
    (void)XtSetEventDispatcher(dpy, PropertyNotify, prev);
    dispatched = XtDispatchEvent(event);
    if (!dpy_watch->retired && dpy_watch->dispatcher_installed &&
        _XmXlibreDpiFindOptInDisplay(dpy) == dpy_watch)
        (void)XtSetEventDispatcher(dpy, PropertyNotify,
                                   _XmXlibreDpiDispatchPropertyNotify);
    _XmXlibreDpiOptInDisplayRelease(dpy_watch);
    return dispatched;
}

static _XmXlibreDpiOptInDisplay *
_XmXlibreDpiEnsureOptInDisplay(Display *display)
{
    _XmXlibreDpiOptInDisplay *dpy_watch;
    XWindowAttributes wa;
    Window root;

    dpy_watch = _XmXlibreDpiFindOptInDisplay(display);
    if (dpy_watch != NULL) {
        dpy_watch->watching = True;
        memset(&wa, 0, sizeof(wa));
        if (XGetWindowAttributes(display, dpy_watch->root, &wa) &&
            !(wa.your_event_mask & PropertyChangeMask))
            XSelectInput(display, dpy_watch->root,
                         wa.your_event_mask | PropertyChangeMask);
        return dpy_watch;
    }
    dpy_watch = (_XmXlibreDpiOptInDisplay *)calloc(1, sizeof(*dpy_watch));
    if (dpy_watch == NULL)
        return NULL;
    root = DefaultRootWindow(display);
    dpy_watch->display = display;
    dpy_watch->root = root;
    dpy_watch->opt_in_atom = XInternAtom(display, "_MOTIF_RANDR_OUTPUT_DPI",
                                         False);
    dpy_watch->references = 1;
    dpy_watch->watching = True;
    memset(&wa, 0, sizeof(wa));
    if (XGetWindowAttributes(display, root, &wa) &&
        !(wa.your_event_mask & PropertyChangeMask))
        XSelectInput(display, root, wa.your_event_mask | PropertyChangeMask);
    dpy_watch->prev_dispatcher = XtSetEventDispatcher(
        display, PropertyNotify, _XmXlibreDpiDispatchPropertyNotify);
    dpy_watch->dispatcher_installed = True;
    dpy_watch->next = opt_in_displays;
    opt_in_displays = dpy_watch;
    return dpy_watch;
}

static void
_XmXlibreDpiWatchPendingShell(Widget shell,
                              _XmXlibreDpiChangeProc change_proc,
                              XtPointer closure)
{
    _XmXlibreDpiPendingShell *pending;
    Display *display;

    pending = _XmXlibreDpiFindPendingShell(shell);
    if (pending != NULL) {
        pending->change_proc = change_proc;
        pending->closure = closure;
        return;
    }
    display = XtDisplay(shell);
    pending = (_XmXlibreDpiPendingShell *)calloc(1, sizeof(*pending));
    if (pending == NULL)
        return;
    if (_XmXlibreDpiEnsureOptInDisplay(display) == NULL) {
        free(pending);
        return;
    }
    pending->shell = shell;
    pending->display = display;
    pending->change_proc = change_proc;
    pending->closure = closure;
    pending->references = 1;
    XtAddCallback(shell, XtNdestroyCallback, _XmXlibreDpiPendingDestroy,
                  (XtPointer)pending);
    pending->next = pending_shells;
    pending_shells = pending;
}

static Boolean
_XmXlibreDpiInstallActiveShell(Widget shell,
                               _XmXlibreDpiChangeProc change_proc,
                               XtPointer closure,
                               Boolean notify_change_proc)
{
    _XmXlibreDpiShellState *state;
    int event_base;
    RROutput output = None;
    double initial_scale = 1.0;
    double scale = 1.0;
    Window root;
    Display *display;
    XtAppContext app_context;

    display = XtDisplay(shell);
    state = _XmXlibreDpiFindShell(shell);
    if (state != NULL) {
        state->change_proc = change_proc;
        state->closure = closure;
        return True;
    }
    if (!_XmXlibreDpiHasRandR(display, &event_base))
        return False;
    state = (_XmXlibreDpiShellState *)calloc(1, sizeof(*state));
    if (state == NULL)
        return False;
    state->shell = shell;
    state->display = display;
    state->root = RootWindowOfScreen(XtScreen(shell));
    state->event_base = event_base;
    initial_scale = _XmGetGlobalDpiScale(display, &scale) ? scale : 1.0;
    state->output = None;
    state->scale = initial_scale;
    state->change_proc = change_proc;
    state->closure = closure;
    state->references = 1; /* registry ownership */
    root = state->root;
    XRRSelectInput(display, root, RRScreenChangeNotifyMask |
                   RROutputChangeNotifyMask | RROutputPropertyNotifyMask);
    if (_XmXlibreDpiResolve(state, &output, &scale)) {
        state->output = output;
        state->scale = scale;
    }
    (void)XtSetEventDispatcher(display,
                               state->event_base + RRScreenChangeNotify,
                               _XmXlibreDpiDispatchExtensionEvent);
    (void)XtSetEventDispatcher(display,
                               state->event_base + RRNotify,
                               _XmXlibreDpiDispatchExtensionEvent);
    app_context = XtWidgetToApplicationContext(shell);
    state->input_id = XtAppAddInput(app_context, ConnectionNumber(display),
                                    (XtPointer)XtInputReadMask,
                                    _XmXlibreDpiInput, (XtPointer)state);
    XtAddEventHandler(shell, StructureNotifyMask, False,
                      _XmXlibreDpiConfigure, (XtPointer)state);
    XtAddCallback(shell, XtNdestroyCallback, _XmXlibreDpiDestroy,
                  (XtPointer)state);
    state->next = shell_states;
    shell_states = state;
    if (fabs(state->scale - initial_scale) >= 0.000001) {
        _XmXlibreDpiRetain(state);
        if (!_XmApplyScaleChangeForWidget(shell, initial_scale, state->scale)) {
            state->scale = initial_scale;
        } else if (notify_change_proc && !state->retired &&
                   state->change_proc != NULL) {
            state->change_proc(state->shell, initial_scale, state->scale,
                               None, state->output, state->closure);
        }
        _XmXlibreDpiRelease(state);
    }
    return True;
}

Boolean
_XmXlibreDpiInstallShell(Widget shell,
                         _XmXlibreDpiChangeProc change_proc,
                         XtPointer closure)
{
    Display *display;
    _XmXlibreDpiPendingShell *pending;

    if (shell == NULL || !XtIsShell(shell) || !XtIsRealized(shell))
        return False;
    display = XtDisplay(shell);
    if (!_XmXlibreDpiHasRandR(display, NULL))
        return False;
    if (!_XmXlibreDpiServerSupported(display)) {
        _XmXlibreDpiWatchPendingShell(shell, change_proc, closure);
        /* Re-check after PropertyChangeMask is selected on root so an opt-in
         * published between the initial query and XSelectInput is not missed. */
        if (!_XmXlibreDpiServerSupported(display))
            return False;
    }
    pending = _XmXlibreDpiFindPendingShell(shell);
    if (pending != NULL)
        _XmXlibreDpiRemovePendingShell(pending, True);
    return _XmXlibreDpiInstallActiveShell(shell, change_proc, closure, False);
}

void
_XmXlibreDpiUninstallShell(Widget shell)
{
    _XmXlibreDpiShellState *state;
    _XmXlibreDpiPendingShell *pending;

    pending = _XmXlibreDpiFindPendingShell(shell);
    if (pending != NULL)
        _XmXlibreDpiRemovePendingShell(pending, True);
    state = _XmXlibreDpiFindShell(shell);
    if (state == NULL)
        return;
    _XmXlibreDpiUninstallState(state, True);
}

void
_XmXlibreDpiDetachDisplay(Display *display)
{
    _XmXlibreDpiOptInDisplay *dpy_watch;

    if (display == NULL)
        return;
    for (;;) {
        _XmXlibreDpiPendingShell *pending = NULL;
        _XmXlibreDpiPendingShell *cursor;

        for (cursor = pending_shells; cursor != NULL; cursor = cursor->next) {
            if (cursor->display == display) {
                pending = cursor;
                break;
            }
        }
        if (pending == NULL)
            break;
        _XmXlibreDpiRemovePendingShell(pending, True);
    }
    dpy_watch = _XmXlibreDpiFindOptInDisplay(display);
    if (dpy_watch != NULL)
        _XmXlibreDpiRetireOptInDisplay(dpy_watch, True);
}

static void
_XmXlibreDpiUninstallState(_XmXlibreDpiShellState *state,
                           Boolean remove_destroy_callback)
{
    _XmXlibreDpiShellState **link = &shell_states;

    while (*link != NULL && *link != state)
        link = &(*link)->next;
    if (*link == NULL)
        return;
    *link = state->next;
    state->retired = True;
    {
        _XmXlibreDpiShellState *peer;
        Boolean has_display_peer = False;
        for (peer = shell_states; peer != NULL; peer = peer->next) {
            if (peer->display == state->display) {
                has_display_peer = True;
                break;
            }
        }
        if (!has_display_peer && state->display != NULL) {
            (void)XtSetEventDispatcher(
                state->display, state->event_base + RRScreenChangeNotify, NULL);
            (void)XtSetEventDispatcher(
                state->display, state->event_base + RRNotify, NULL);
        }
    }
    XtRemoveEventHandler(state->shell, StructureNotifyMask, False,
                         _XmXlibreDpiConfigure, (XtPointer)state);
    if (remove_destroy_callback)
        XtRemoveCallback(state->shell, XtNdestroyCallback,
                         _XmXlibreDpiDestroy, (XtPointer)state);
    if (state->input_id != (XtInputId)0)
        XtRemoveInput(state->input_id);
    if (state->work_pending && state->work_id != (XtWorkProcId)0)
        XtRemoveWorkProc(state->work_id);
    _XmXlibreDpiRelease(state); /* drop registry ownership */
}

Boolean
_XmXlibreDpiGetWidgetScale(Widget widget, double *scale_return)
{
    _XmXlibreDpiShellState *state;
    if (scale_return == NULL)
        return False;
    state = _XmXlibreDpiFindTrackedShell(widget);
    if (state == NULL)
        return False;
    *scale_return = state->scale;
    return True;
}

Boolean
_XmXlibreDpiParseProperty(Atom actual_type,
                           int actual_format,
                           unsigned long item_count,
                           unsigned long bytes_after,
                           long property_value,
                           double *dpi_return)
{
    if (dpi_return == NULL || actual_type != XA_INTEGER || actual_format != 32 ||
        item_count != 1 || bytes_after != 0 ||
        property_value < _XM_XLIBRE_DPI_MIN ||
        property_value > _XM_XLIBRE_DPI_MAX)
        return False;

    *dpi_return = (double)property_value;
    return True;
}

Boolean
_XmXlibreDpiDecodeProperty(Atom actual_type,
                           int actual_format,
                           unsigned long item_count,
                           unsigned long bytes_after,
                           const long *property_data,
                           double *dpi_return)
{
    /* Validate the shape before touching property_data.  On LP64, Xlib's
     * format-32 representation is a long array, while malformed format-8 or
     * format-16 replies can be shorter than one long. */
    if (property_data == NULL || actual_type != XA_INTEGER ||
        actual_format != 32 || item_count != 1 || bytes_after != 0)
        return False;
    return _XmXlibreDpiParseProperty(actual_type, actual_format,
                                      item_count, bytes_after,
                                      property_data[0], dpi_return);
}

Boolean
_XmXlibreDpiVendorSupported(const char *vendor)
{
    static const char name[] = "XLibre";
    size_t name_length = sizeof(name) - 1;

    if (vendor == NULL || strncmp(vendor, name, name_length) != 0)
        return False;
    return vendor[name_length] == '\0' ||
           isspace((unsigned char)vendor[name_length]);
}

static Boolean
_XmXlibreDpiCompositorOptIn(Display *display)
{
    Atom prop;
    Atom actual_type = None;
    int actual_format = 0;
    unsigned long nitems = 0;
    unsigned long bytes_after = 0;
    unsigned char *data = NULL;
    Boolean enabled = False;

    if (display == NULL)
        return False;
    prop = XInternAtom(display, "_MOTIF_RANDR_OUTPUT_DPI", True);
    if (prop == None)
        return False;
    if (XGetWindowProperty(display, DefaultRootWindow(display), prop, 0, 1,
                           False, XA_CARDINAL, &actual_type, &actual_format,
                           &nitems, &bytes_after, &data) == Success &&
        data != NULL) {
        if (actual_type == XA_CARDINAL && actual_format == 32 &&
            nitems == 1 && bytes_after == 0 && ((const long *)data)[0] == 1L)
            enabled = True;
        XFree(data);
    }
    return enabled;
}

Boolean
_XmXlibreDpiServerSupported(Display *display)
{
    int event_base;
    int error_base;
    int major;
    int minor;
    const char *vendor;

    if (display == NULL || !XRRQueryExtension(display, &event_base, &error_base) ||
        !XRRQueryVersion(display, &major, &minor))
        return False;
    if (major < 1 || (major == 1 && minor < 2))
        return False;

    vendor = ServerVendor(display);
    if (_XmXlibreDpiVendorSupported(vendor))
        return True;
    return _XmXlibreDpiCompositorOptIn(display);
}

Boolean
_XmXlibreDpiGetOutputDpi(Display *display,
                         RROutput output,
                         double *dpi_return)
{
    Atom property;
    Atom actual_type = None;
    int actual_format = 0;
    unsigned long item_count = 0;
    unsigned long bytes_after = 0;
    unsigned char *data = NULL;
    int status;
    Boolean valid;

    if (dpi_return == NULL || !_XmXlibreDpiServerSupported(display))
        return False;

    property = XInternAtom(display, XLIBRE_DPI_PROPERTY, True);
    if (property == None)
        return False;

    status = XRRGetOutputProperty(display, output, property, 0, 1, False,
                                  False, AnyPropertyType, &actual_type,
                                  &actual_format, &item_count, &bytes_after,
                                  &data);
    if (status != Success || data == NULL)
        return False;

    /* Xlib presents format-32 property data as a long-sized value. */
    valid = _XmXlibreDpiDecodeProperty(actual_type, actual_format,
                                        item_count, bytes_after,
                                        (const long *)data, dpi_return);
    XFree(data);
    return valid;
}

static long long
_XmXlibreDpiDistance(long long center,
                     long long begin,
                     unsigned int size)
{
    long long end;
    long long distance;

    if (size == 0)
        return -1;
    end = begin + (long long)size - 1;
    if (center < begin)
        distance = begin - center;
    else if (center > end)
        distance = center - end;
    else
        distance = 0;
    return distance;
}

RROutput
_XmXlibreDpiSelectOutput(const _XmXlibreDpiOutput *outputs,
                         size_t output_count,
                         const _XmXlibreDpiRect *client_area)
{
    long long center_x;
    long long center_y;
    RROutput selected = None;
    long long selected_distance = 0;
    size_t i;

    if (outputs == NULL || output_count == 0 || client_area == NULL ||
        client_area->width == 0 || client_area->height == 0)
        return None;

    center_x = (long long)client_area->x + client_area->width / 2;
    center_y = (long long)client_area->y + client_area->height / 2;
    for (i = 0; i < output_count; ++i) {
        const _XmXlibreDpiRect *geometry = &outputs[i].geometry;
        long long left = geometry->x;
        long long top = geometry->y;
        long long right;
        long long bottom;
        long long dx;
        long long dy;
        long long distance;

        if (geometry->width == 0 || geometry->height == 0 ||
            outputs[i].output == None)
            continue;
        right = left + geometry->width;
        bottom = top + geometry->height;
        dx = _XmXlibreDpiDistance(center_x, left, geometry->width);
        dy = _XmXlibreDpiDistance(center_y, top, geometry->height);
        distance = dx + dy;
        if (center_x >= left && center_x < right && center_y >= top &&
            center_y < bottom)
            distance = 0;

        if (selected == None || distance < selected_distance ||
            (distance == selected_distance && outputs[i].output < selected)) {
            selected = outputs[i].output;
            selected_distance = distance;
        }
    }
    return selected;
}
