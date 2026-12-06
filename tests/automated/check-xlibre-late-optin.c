/* SPDX-License-Identifier: LGPL-2.0-or-later */
/* Verify late _MOTIF_RANDR_OUTPUT_DPI = 1 opt-in on a non-XLibre XRandR >= 1.2
 * server (e.g. Xvfb): a shell realized before the root property is published
 * stays at 1.0x, ignores non-1 values, cleans up destroyed pending shells,
 * automatically attaches its RandR observer and rescales live to 2.0x when
 * _MOTIF_RANDR_OUTPUT_DPI = 1 + output DPI = 192 appear, and continues to
 * track subsequent live RROutputPropertyNotify updates (1.5x -> 1.0x). */
#define _POSIX_C_SOURCE 200809L
#include <X11/Intrinsic.h>
#include <X11/Shell.h>
#include <X11/Xatom.h>
#include <X11/extensions/Xrandr.h>
#include <Xm/Display.h>
#include <Xm/Form.h>
#include <Xm/Label.h>
#include <Xm/ScrollBar.h>
#include <Xm/SelectioB.h>
#include <Xm/ToggleB.h>

#include "XlibreDpiI.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef struct {
    int count;
    double old_scale;
    double new_scale;
    RROutput old_output;
    RROutput new_output;
} ShellCbLog;

static int custom_prop_calls = 0;
static XtEventDispatchProc custom_prop_prev = NULL;

static Boolean
custom_prop_dispatcher(XEvent *event)
{
    Display *dpy = event->xany.display;
    Boolean r;

    custom_prop_calls++;
    (void)XtSetEventDispatcher(dpy, PropertyNotify, custom_prop_prev);
    r = XtDispatchEvent(event);
    (void)XtSetEventDispatcher(dpy, PropertyNotify, custom_prop_dispatcher);
    return r;
}

static void
on_shell_scale(Widget shell, double old_scale, double new_scale,
               RROutput old_output, RROutput new_output, XtPointer closure)
{
    ShellCbLog *log = (ShellCbLog *)closure;
    (void)shell;
    if (!log)
        return;
    log->count++;
    log->old_scale = old_scale;
    log->new_scale = new_scale;
    log->old_output = old_output;
    log->new_output = new_output;
}

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        return 1; \
    } \
} while (0)

static RROutput
find_connected_output(Display *dpy)
{
    XRRScreenResources *res = XRRGetScreenResourcesCurrent(dpy, DefaultRootWindow(dpy));
    RROutput found = None;
    if (!res)
        return None;
    for (int i = 0; i < res->noutput && found == None; ++i) {
        XRROutputInfo *oi = XRRGetOutputInfo(dpy, res, res->outputs[i]);
        if (!oi)
            continue;
        if (oi->connection == RR_Connected && oi->crtc != None) {
            XRRCrtcInfo *ci = XRRGetCrtcInfo(dpy, res, oi->crtc);
            if (ci && ci->width > 0 && ci->height > 0)
                found = res->outputs[i];
            if (ci)
                XRRFreeCrtcInfo(ci);
        }
        XRRFreeOutputInfo(oi);
    }
    XRRFreeScreenResources(res);
    return found;
}

static void
noop_timer(XtPointer closure, XtIntervalId *id)
{
    Boolean *fired = (Boolean *)closure;
    (void)id;
    if (fired)
        *fired = True;
}

static void
pump_until(XtAppContext app, Display *dpy, const int *counter, int target, int timeout_ms)
{
    struct timespec start, now, step = {0, 10000000L};
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (;;) {
        Boolean fired = False;
        XtIntervalId tid;

        XFlush(dpy);
        while (XtAppPending(app))
            XtAppProcessEvent(app, XtIMAll);

        /* Run at least one WorkProc (or wait briefly for server events) without
         * accumulating expired noop timers that could starve WorkProcs on
         * slower CI runners. */
        tid = XtAppAddTimeOut(app, 25, noop_timer, (XtPointer)&fired);
        XtAppProcessEvent(app, XtIMAll);
        if (!fired)
            XtRemoveTimeOut(tid);

        while (XtAppPending(app))
            XtAppProcessEvent(app, XtIMAll);
        if (counter && *counter >= target)
            break;
        clock_gettime(CLOCK_MONOTONIC, &now);
        long elapsed = (now.tv_sec - start.tv_sec) * 1000L +
                       (now.tv_nsec - start.tv_nsec) / 1000000L;
        if (elapsed >= timeout_ms)
            break;
        nanosleep(&step, NULL);
    }
}

static Dimension
dim_of(Widget w, const char *res)
{
    Dimension v = 0;
    XtVaGetValues(w, res, &v, NULL);
    return v;
}

int
main(int argc, char **argv)
{
    XtAppContext app;
    Widget shell, auto_shell, ephemeral, rearm_shell;
    Widget form, tog, sb, sel;
    Widget auto_form, auto_sel, rearm_form, rearm_sel;
    Display *dpy;
    RROutput output;
    Atom opt_in_atom, dpi_atom, probe_atom;
    long opt_in_zero = 0L, opt_in_one = 1L;
    long dpi_192 = 192L, dpi_144 = 144L, dpi_96 = 96L;
    ShellCbLog log = {0};
    ShellCbLog rearm_log = {0};
    double sc = 0.0;
    int rr_event_base = 0, rr_error_base = 0, rr_major = 0, rr_minor = 0;

    XtToolkitInitialize();
    app = XtCreateApplicationContext();
    dpy = XtOpenDisplay(app, NULL, "xlibreLateOptIn", "XlibreLateOptIn",
                        NULL, 0, &argc, argv);
    if (!dpy) {
        XtDestroyApplicationContext(app);
        fprintf(stderr, "FAIL: cannot open display\n");
        return 1;
    }

    if (!XRRQueryExtension(dpy, &rr_event_base, &rr_error_base) ||
        !XRRQueryVersion(dpy, &rr_major, &rr_minor) ||
        rr_major < 1 || (rr_major == 1 && rr_minor < 2)) {
        XtCloseDisplay(dpy);
        XtDestroyApplicationContext(app);
        puts("SKIP late opt-in fixture requires XRandR >= 1.2");
        return 77;
    }
    if (_XmXlibreDpiServerSupported(dpy)) {
        XtCloseDisplay(dpy);
        XtDestroyApplicationContext(app);
        puts("SKIP late opt-in fixture requires server without initial XLibre opt-in");
        return 77;
    }
    output = find_connected_output(dpy);
    if (output == None) {
        XtCloseDisplay(dpy);
        XtDestroyApplicationContext(app);
        puts("SKIP late opt-in fixture requires >= 1 connected RandR output");
        return 77;
    }

    /* Install a third-party PropertyNotify dispatcher below XlibreDpi and
     * Appearance before any shell realizes, to verify it is preserved after
     * XlibreDpi retires underneath Appearance. */
    custom_prop_prev = XtSetEventDispatcher(dpy, PropertyNotify,
                                            custom_prop_dispatcher);

    /* Realize shells BEFORE _MOTIF_RANDR_OUTPUT_DPI exists on the root window.
     * auto_shell never calls _XmXlibreDpiInstallShell directly, verifying the
     * automatic BaseClass.c realize path used by ordinary Motif applications. */
    XmString empty_label = XmStringCreateLocalized("");
    shell = XtVaAppCreateShell("lateShell", "XlibreLateOptIn",
                               overrideShellWidgetClass, dpy,
                               XmNx, 40, XmNy, 40,
                               XmNwidth, 320, XmNheight, 260, NULL);
    form = XtVaCreateManagedWidget("form", xmFormWidgetClass, shell, NULL);
    tog = XtVaCreateManagedWidget("tog", xmToggleButtonWidgetClass, form,
                                  XmNlabelString, empty_label, NULL);
    XmStringFree(empty_label);
    sb = XtVaCreateManagedWidget("sb", xmScrollBarWidgetClass, form, NULL);
    sel = XtVaCreateManagedWidget("sel", xmSelectionBoxWidgetClass, form, NULL);

    auto_shell = XtVaAppCreateShell("autoShell", "XlibreLateOptIn",
                                    topLevelShellWidgetClass, dpy,
                                    XmNx, 400, XmNy, 40,
                                    XmNwidth, 320, XmNheight, 260, NULL);
    auto_form = XtVaCreateManagedWidget("autoForm", xmFormWidgetClass,
                                        auto_shell, NULL);
    auto_sel = XtVaCreateManagedWidget("autoSel", xmSelectionBoxWidgetClass,
                                       auto_form, NULL);

    XtRealizeWidget(shell);
    XtRealizeWidget(auto_shell);
    XtPopup(shell, XtGrabNone);
    XtPopup(auto_shell, XtGrabNone);

    /* Create and destroy a third pending shell before opt-in to verify clean
     * retirement without leaks or dangling pointers. */
    ephemeral = XtVaAppCreateShell("ephemeral", "XlibreLateOptIn",
                                   overrideShellWidgetClass, dpy,
                                   XmNx, 80, XmNy, 80,
                                   XmNwidth, 160, XmNheight, 120, NULL);
    (void)XtVaCreateManagedWidget("ephemeralLabel", xmLabelWidgetClass,
                                  ephemeral, NULL);
    XtRealizeWidget(ephemeral);
    CHECK(!_XmXlibreDpiInstallShell(ephemeral, NULL, NULL));
    XtDestroyWidget(ephemeral);

    /* Attach callback to shell; must still return False before opt-in. */
    CHECK(!_XmXlibreDpiInstallShell(shell, on_shell_scale, &log));
    CHECK(!_XmXlibreDpiGetWidgetScale(shell, &sc));
    CHECK(!_XmXlibreDpiGetWidgetScale(auto_shell, &sc));
    CHECK(XmGetWidgetScale(tog, &sc) && fabs(sc - 1.0) < 0.001);
    CHECK(XmGetWidgetScale(auto_sel, &sc) && fabs(sc - 1.0) < 0.001);
    pump_until(app, dpy, NULL, 0, 60);

    Dimension tog_1x = dim_of(tog, XmNindicatorSize);
    Dimension sb_1x = dim_of(sb, XmNwidth);
    Dimension sel_1x = dim_of(sel, XmNmarginWidth);
    Dimension auto_sel_1x = dim_of(auto_sel, XmNmarginWidth);

    /* Non-1 _MOTIF_RANDR_OUTPUT_DPI value must NOT activate opt-in. */
    opt_in_atom = XInternAtom(dpy, "_MOTIF_RANDR_OUTPUT_DPI", False);
    XChangeProperty(dpy, DefaultRootWindow(dpy), opt_in_atom, XA_CARDINAL, 32,
                    PropModeReplace, (const unsigned char *)&opt_in_zero, 1);
    XSync(dpy, False);
    pump_until(app, dpy, NULL, 0, 100);
    CHECK(!_XmXlibreDpiServerSupported(dpy));
    CHECK(!_XmXlibreDpiGetWidgetScale(shell, &sc));
    CHECK(!_XmXlibreDpiGetWidgetScale(auto_shell, &sc));
    CHECK(log.count == 0);

    /* Now publish RandR output DPI = 192 (2.0x) and _MOTIF_RANDR_OUTPUT_DPI = 1
     * while both shells are already running. */
    dpi_atom = XInternAtom(dpy, "DPI", False);
    XRRChangeOutputProperty(dpy, output, dpi_atom, XA_INTEGER, 32,
                            PropModeReplace, (const unsigned char *)&dpi_192, 1);
    XChangeProperty(dpy, DefaultRootWindow(dpy), opt_in_atom, XA_CARDINAL, 32,
                    PropModeReplace, (const unsigned char *)&opt_in_one, 1);
    XSync(dpy, False);

    pump_until(app, dpy, &log.count, 1, 2000);
    CHECK(_XmXlibreDpiServerSupported(dpy));
    CHECK(log.count == 1);
    CHECK(log.new_output == output);
    CHECK(fabs(log.old_scale - 1.0) < 0.001 && fabs(log.new_scale - 2.0) < 0.001);
    CHECK(_XmXlibreDpiGetWidgetScale(shell, &sc) && fabs(sc - 2.0) < 0.001);
    CHECK(_XmXlibreDpiGetWidgetScale(auto_shell, &sc) && fabs(sc - 2.0) < 0.001);
    CHECK(XmGetWidgetScale(tog, &sc) && fabs(sc - 2.0) < 0.001);
    CHECK(XmGetWidgetScale(auto_sel, &sc) && fabs(sc - 2.0) < 0.001);
    CHECK(dim_of(tog, XmNindicatorSize) > tog_1x);
    CHECK(dim_of(sb, XmNwidth) > sb_1x);
    CHECK(dim_of(sel, XmNmarginWidth) == (Dimension)(2 * sel_1x));
    CHECK(dim_of(auto_sel, XmNmarginWidth) == (Dimension)(2 * auto_sel_1x));

    /* Verify live RROutputPropertyNotify updates work on Xvfb after late opt-in:
     * 192 -> 144 (1.5x). */
    XRRChangeOutputProperty(dpy, output, dpi_atom, XA_INTEGER, 32,
                            PropModeReplace, (const unsigned char *)&dpi_144, 1);
    XSync(dpy, False);
    pump_until(app, dpy, &log.count, 2, 2000);
    pump_until(app, dpy, NULL, 0, 50);
    CHECK(log.count == 2);
    CHECK(fabs(log.old_scale - 2.0) < 0.001 && fabs(log.new_scale - 1.5) < 0.001);
    CHECK(_XmXlibreDpiGetWidgetScale(shell, &sc) && fabs(sc - 1.5) < 0.001);
    CHECK(_XmXlibreDpiGetWidgetScale(auto_shell, &sc) && fabs(sc - 1.5) < 0.001);
    CHECK(dim_of(tog, XmNindicatorSize) > tog_1x);
    CHECK(dim_of(sb, XmNwidth) > sb_1x);
    CHECK(dim_of(sel, XmNmarginWidth) > sel_1x);
    CHECK(dim_of(auto_sel, XmNmarginWidth) > auto_sel_1x);

    /* And revert back to 96 DPI (1.0x). */
    XRRChangeOutputProperty(dpy, output, dpi_atom, XA_INTEGER, 32,
                            PropModeReplace, (const unsigned char *)&dpi_96, 1);
    XSync(dpy, False);
    pump_until(app, dpy, &log.count, 3, 2000);
    pump_until(app, dpy, NULL, 0, 50);
    CHECK(log.count == 3);
    CHECK(fabs(log.old_scale - 1.5) < 0.001 && fabs(log.new_scale - 1.0) < 0.001);
    CHECK(_XmXlibreDpiGetWidgetScale(shell, &sc) && fabs(sc - 1.0) < 0.001);
    CHECK(_XmXlibreDpiGetWidgetScale(auto_shell, &sc) && fabs(sc - 1.0) < 0.001);
    CHECK(dim_of(tog, XmNindicatorSize) == tog_1x);
    CHECK(dim_of(sb, XmNwidth) == sb_1x);
    CHECK(dim_of(sel, XmNmarginWidth) == sel_1x);
    CHECK(dim_of(auto_sel, XmNmarginWidth) == auto_sel_1x);

    /* Verify third-party PropertyNotify dispatcher installed below XlibreDpi
     * still receives events after XlibreDpi retired underneath Appearance. */
    probe_atom = XInternAtom(dpy, "_MOTIF_TEST_PROP_CHAIN", False);
    int calls_before_probe = custom_prop_calls;
    XChangeProperty(dpy, DefaultRootWindow(dpy), probe_atom, XA_CARDINAL, 32,
                    PropModeReplace, (const unsigned char *)&opt_in_one, 1);
    XSync(dpy, False);
    pump_until(app, dpy, NULL, 0, 100);
    CHECK(custom_prop_calls > calls_before_probe);

    /* Verify re-arming late opt-in after retirement does not create a
     * PropertyNotify dispatcher recursion cycle, and verify reverse ordering:
     * _MOTIF_RANDR_OUTPUT_DPI = 1 published while output DPI is 96 (1.0x),
     * followed by output DPI = 192 (2.0x) in a separate second step. */
    XChangeProperty(dpy, DefaultRootWindow(dpy), opt_in_atom, XA_CARDINAL, 32,
                    PropModeReplace, (const unsigned char *)&opt_in_zero, 1);
    XSync(dpy, False);
    pump_until(app, dpy, NULL, 0, 60);
    CHECK(!_XmXlibreDpiServerSupported(dpy));

    rearm_shell = XtVaAppCreateShell("rearmShell", "XlibreLateOptIn",
                                     topLevelShellWidgetClass, dpy,
                                     XmNx, 120, XmNy, 120,
                                     XmNwidth, 320, XmNheight, 260, NULL);
    rearm_form = XtVaCreateManagedWidget("rearmForm", xmFormWidgetClass,
                                         rearm_shell, NULL);
    rearm_sel = XtVaCreateManagedWidget("rearmSel", xmSelectionBoxWidgetClass,
                                        rearm_form, NULL);
    XtRealizeWidget(rearm_shell);
    XtPopup(rearm_shell, XtGrabNone);
    CHECK(!_XmXlibreDpiInstallShell(rearm_shell, on_shell_scale, &rearm_log));
    CHECK(!_XmXlibreDpiGetWidgetScale(rearm_shell, &sc));
    Dimension rearm_sel_1x = dim_of(rearm_sel, XmNmarginWidth);

    /* Step 1: set _MOTIF_RANDR_OUTPUT_DPI = 1 while output DPI is still 96. */
    XChangeProperty(dpy, DefaultRootWindow(dpy), opt_in_atom, XA_CARDINAL, 32,
                    PropModeReplace, (const unsigned char *)&opt_in_one, 1);
    XSync(dpy, False);
    for (int tries = 0; tries < 40 && !_XmXlibreDpiGetWidgetScale(rearm_shell, &sc); ++tries)
        pump_until(app, dpy, NULL, 0, 50);
    CHECK(_XmXlibreDpiServerSupported(dpy));
    CHECK(_XmXlibreDpiGetWidgetScale(rearm_shell, &sc) && fabs(sc - 1.0) < 0.001);
    CHECK(rearm_log.count == 0);

    /* Step 2: now change output DPI to 192 -> rearm_shell rescales live to 2.0x. */
    XRRChangeOutputProperty(dpy, output, dpi_atom, XA_INTEGER, 32,
                            PropModeReplace, (const unsigned char *)&dpi_192, 1);
    XSync(dpy, False);
    pump_until(app, dpy, &rearm_log.count, 1, 2000);
    pump_until(app, dpy, NULL, 0, 50);
    CHECK(rearm_log.count == 1);
    CHECK(fabs(rearm_log.old_scale - 1.0) < 0.001 &&
          fabs(rearm_log.new_scale - 2.0) < 0.001);
    CHECK(_XmXlibreDpiGetWidgetScale(rearm_shell, &sc) && fabs(sc - 2.0) < 0.001);
    CHECK(dim_of(rearm_sel, XmNmarginWidth) == (Dimension)(2 * rearm_sel_1x));

    _XmXlibreDpiUninstallShell(rearm_shell);
    _XmXlibreDpiUninstallShell(shell);
    XtDestroyWidget(shell);
    XtDestroyWidget(rearm_shell);
    XtDestroyWidget(auto_shell);
    XtDestroyApplicationContext(app);
    puts("PASS XLibre late _MOTIF_RANDR_OUTPUT_DPI opt-in and live Xvfb RandR DPI rescale");
    return 0;
}
