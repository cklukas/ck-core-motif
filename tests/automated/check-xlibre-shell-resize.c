/* SPDX-License-Identifier: LGPL-2.0-or-later */
/* Verify live X11 RandR DPI Shell window resizing for already-open
 * TopLevelShell (with default XmNallowShellResize = False and WM size hints)
 * and DialogShell (XmFormDialog) windows across 96 -> 192 -> 96 DPI. */
#define _POSIX_C_SOURCE 200809L
#include <X11/Intrinsic.h>
#include <X11/Shell.h>
#include <X11/Xatom.h>
#include <X11/extensions/Xrandr.h>
#include <Xm/DialogS.h>
#include <Xm/Display.h>
#include <Xm/Form.h>
#include <Xm/Label.h>
#include <Xm/PushB.h>

#include "XlibreDpiI.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    int count;
    double old_scale;
    double new_scale;
} ShellScaleLog;

static void
on_shell_scale(Widget shell, double old_scale, double new_scale,
               RROutput old_output, RROutput new_output, XtPointer closure)
{
    ShellScaleLog *log = (ShellScaleLog *)closure;
    (void)shell;
    (void)old_output;
    (void)new_output;
    if (!log)
        return;
    log->count++;
    log->old_scale = old_scale;
    log->new_scale = new_scale;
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

        /* Cancel unfired wake-up timers so expired timers never accumulate
         * and starve XtAppAddWorkProc on busy runners. */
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

static Position
pos_of(Widget w, const char *res)
{
    Position v = 0;
    XtVaGetValues(w, res, &v, NULL);
    return v;
}

static int
int_of(Widget w, const char *res)
{
    int v = 0;
    XtVaGetValues(w, res, &v, NULL);
    return v;
}

static int
child_fits_parent(Widget child, Widget parent)
{
    Position x = pos_of(child, XmNx);
    Position y = pos_of(child, XmNy);
    Dimension cw = dim_of(child, XmNwidth);
    Dimension ch = dim_of(child, XmNheight);
    Dimension pw = dim_of(parent, XmNwidth);
    Dimension ph = dim_of(parent, XmNheight);
    return x >= 0 && y >= 0 &&
           (int)x + (int)cw <= (int)pw + 2 &&
           (int)y + (int)ch <= (int)ph + 2;
}

int
main(int argc, char **argv)
{
    XtAppContext app;
    Display *dpy;
    RROutput output;
    Atom opt_in_atom, dpi_atom;
    long opt_in_one = 1L, dpi_192 = 192L, dpi_96 = 96L;
    int rr_event_base = 0, rr_error_base = 0, rr_major = 0, rr_minor = 0;
    Widget top_shell, top_form, top_label, top_btn;
    Widget dlg_form, dlg_shell, dlg_label, dlg_btn;
    Widget hidden_dlg_form, hidden_dlg_shell;
    ShellScaleLog top_log = {0}, dlg_log = {0};
    Boolean allow_resize = True;
    double sc = 0.0;

    static const char xrm_xft_resources[] =
        "*renderTable: xftdef\n"
        "*renderTable.xftdef.fontType: FONT_IS_XFT\n"
        "*renderTable.xftdef.fontName: sans-serif\n"
        "*renderTable.xftdef.fontSize: 10\n"
        "*labelRenderTable: xftdef\n"
        "*labelRenderTable.xftdef.fontType: FONT_IS_XFT\n"
        "*labelRenderTable.xftdef.fontName: sans-serif\n"
        "*labelRenderTable.xftdef.fontSize: 10\n"
        "*buttonRenderTable: xftdef\n"
        "*buttonRenderTable.xftdef.fontType: FONT_IS_XFT\n"
        "*buttonRenderTable.xftdef.fontName: sans-serif\n"
        "*buttonRenderTable.xftdef.fontSize: 10\n";

    Display *seed = XOpenDisplay(NULL);
    if (!seed) {
        fprintf(stderr, "FAIL: cannot open seed display\n");
        return 1;
    }
    XChangeProperty(seed, DefaultRootWindow(seed), XA_RESOURCE_MANAGER,
                    XA_STRING, 8, PropModeReplace,
                    (const unsigned char *)xrm_xft_resources,
                    (int)strlen(xrm_xft_resources));
    XSync(seed, False);

    XtToolkitInitialize();
    app = XtCreateApplicationContext();
    dpy = XtOpenDisplay(app, NULL, "xlibreShellResize", "XlibreShellResize",
                        NULL, 0, &argc, argv);
    XCloseDisplay(seed);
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
        puts("SKIP shell resize fixture requires XRandR >= 1.2");
        return 77;
    }
    if (_XmXlibreDpiServerSupported(dpy)) {
        XtCloseDisplay(dpy);
        XtDestroyApplicationContext(app);
        puts("SKIP shell resize fixture requires server without initial XLibre opt-in");
        return 77;
    }
    output = find_connected_output(dpy);
    if (output == None) {
        XtCloseDisplay(dpy);
        XtDestroyApplicationContext(app);
        puts("SKIP shell resize fixture requires >= 1 connected RandR output");
        return 77;
    }

    /* 1. TopLevelShell with default XmNallowShellResize = False and explicit
     * WM min/max size hints. */
    top_shell = XtVaAppCreateShell("topShell", "XlibreShellResize",
                                   topLevelShellWidgetClass, dpy,
                                   XmNx, 40, XmNy, 40,
                                   XmNminWidth, 160,
                                   XmNminHeight, 60,
                                   XmNmaxWidth, 600,
                                   XmNmaxHeight, 400,
                                   NULL);
    XtVaGetValues(top_shell, XmNallowShellResize, &allow_resize, NULL);
    CHECK(allow_resize == False);

    top_form = XtVaCreateManagedWidget("topForm", xmFormWidgetClass, top_shell,
                                       XmNmarginWidth, 8,
                                       XmNmarginHeight, 8,
                                       NULL);
    XmString top_lbl_str = XmStringCreateLocalized("Display & Monitors - Night Light & Eye Comfort");
    top_label = XtVaCreateManagedWidget("topLabel", xmLabelWidgetClass, top_form,
                                        XmNlabelString, top_lbl_str,
                                        XmNtopAttachment, XmATTACH_FORM,
                                        XmNleftAttachment, XmATTACH_FORM,
                                        XmNrightAttachment, XmATTACH_FORM,
                                        NULL);
    XmStringFree(top_lbl_str);

    XmString top_btn_str = XmStringCreateLocalized("Apply Scale");
    top_btn = XtVaCreateManagedWidget("topButton", xmPushButtonWidgetClass, top_form,
                                      XmNlabelString, top_btn_str,
                                      XmNtopAttachment, XmATTACH_WIDGET,
                                      XmNtopWidget, top_label,
                                      XmNtopOffset, 8,
                                      XmNleftAttachment, XmATTACH_FORM,
                                      XmNbottomAttachment, XmATTACH_FORM,
                                      NULL);
    XmStringFree(top_btn_str);

    XtRealizeWidget(top_shell);

    /* 2. DialogShell (XmFormDialog) open at the same time. */
    dlg_form = XmCreateFormDialog(top_shell, "dlgForm", NULL, 0);
    XtVaSetValues(dlg_form,
                  XmNmarginWidth, 8,
                  XmNmarginHeight, 8,
                  NULL);
    XmString dlg_lbl_str = XmStringCreateLocalized("Night Light & Eye Comfort Settings Dialog");
    dlg_label = XtVaCreateManagedWidget("dlgLabel", xmLabelWidgetClass, dlg_form,
                                        XmNlabelString, dlg_lbl_str,
                                        XmNtopAttachment, XmATTACH_FORM,
                                        XmNleftAttachment, XmATTACH_FORM,
                                        XmNrightAttachment, XmATTACH_FORM,
                                        NULL);
    XmStringFree(dlg_lbl_str);

    XmString dlg_btn_str = XmStringCreateLocalized("Close Dialog");
    dlg_btn = XtVaCreateManagedWidget("dlgButton", xmPushButtonWidgetClass, dlg_form,
                                      XmNlabelString, dlg_btn_str,
                                      XmNtopAttachment, XmATTACH_WIDGET,
                                      XmNtopWidget, dlg_label,
                                      XmNtopOffset, 8,
                                      XmNleftAttachment, XmATTACH_FORM,
                                      XmNbottomAttachment, XmATTACH_FORM,
                                      NULL);
    XmStringFree(dlg_btn_str);
    XtManageChild(dlg_form);
    dlg_shell = XtParent(dlg_form);
    CHECK(XmIsDialogShell(dlg_shell));

    /* 3. Unmapped DialogShell (popped down) should remain unaffected / safe. */
    hidden_dlg_form = XmCreateFormDialog(top_shell, "hiddenDlgForm", NULL, 0);
    XtManageChild(hidden_dlg_form);
    hidden_dlg_shell = XtParent(hidden_dlg_form);
    XtUnmanageChild(hidden_dlg_form);

    pump_until(app, dpy, NULL, 0, 150);

    /* Publish XLibre opt-in and initial 96 DPI on the RandR output. */
    opt_in_atom = XInternAtom(dpy, "_MOTIF_RANDR_OUTPUT_DPI", False);
    dpi_atom = XInternAtom(dpy, "DPI", False);
    XRRChangeOutputProperty(dpy, output, dpi_atom, XA_INTEGER, 32,
                            PropModeReplace, (unsigned char *)&dpi_96, 1);
    XChangeProperty(dpy, DefaultRootWindow(dpy), opt_in_atom, XA_CARDINAL, 32,
                    PropModeReplace, (unsigned char *)&opt_in_one, 1);
    XSync(dpy, False);
    pump_until(app, dpy, NULL, 0, 150);

    CHECK(_XmXlibreDpiServerSupported(dpy));
    CHECK(_XmXlibreDpiInstallShell(top_shell, on_shell_scale, &top_log));
    CHECK(_XmXlibreDpiInstallShell(dlg_shell, on_shell_scale, &dlg_log));
    CHECK(_XmXlibreDpiGetWidgetScale(top_shell, &sc) && fabs(sc - 1.0) < 0.01);
    CHECK(_XmXlibreDpiGetWidgetScale(dlg_shell, &sc) && fabs(sc - 1.0) < 0.01);

    Dimension top_w_1x = dim_of(top_shell, XmNwidth);
    Dimension top_h_1x = dim_of(top_shell, XmNheight);
    Dimension dlg_w_1x = dim_of(dlg_shell, XmNwidth);
    Dimension dlg_h_1x = dim_of(dlg_shell, XmNheight);
    Dimension hid_w_1x = dim_of(hidden_dlg_shell, XmNwidth);
    Dimension hid_h_1x = dim_of(hidden_dlg_shell, XmNheight);

    CHECK(top_w_1x >= 160 && top_h_1x >= 40);
    CHECK(dlg_w_1x >= 100 && dlg_h_1x >= 40);
    CHECK(child_fits_parent(top_label, top_form));
    CHECK(child_fits_parent(top_btn, top_form));
    CHECK(child_fits_parent(dlg_label, dlg_form));
    CHECK(child_fits_parent(dlg_btn, dlg_form));

    /* Switch live 96 -> 192 DPI (2.0x). */
    XRRChangeOutputProperty(dpy, output, dpi_atom, XA_INTEGER, 32,
                            PropModeReplace, (unsigned char *)&dpi_192, 1);
    XSync(dpy, False);
    pump_until(app, dpy, &top_log.count, 1, 1500);
    pump_until(app, dpy, &dlg_log.count, 1, 1500);
    pump_until(app, dpy, NULL, 0, 150);

    CHECK(top_log.count == 1);
    CHECK(dlg_log.count == 1);
    CHECK(fabs(top_log.new_scale - 2.0) < 0.01);
    CHECK(fabs(dlg_log.new_scale - 2.0) < 0.01);

    Dimension top_w_2x = dim_of(top_shell, XmNwidth);
    Dimension top_h_2x = dim_of(top_shell, XmNheight);
    Dimension top_fw_2x = dim_of(top_form, XmNwidth);
    Dimension top_fh_2x = dim_of(top_form, XmNheight);
    Dimension dlg_w_2x = dim_of(dlg_shell, XmNwidth);
    Dimension dlg_h_2x = dim_of(dlg_shell, XmNheight);
    Dimension dlg_fw_2x = dim_of(dlg_form, XmNwidth);
    Dimension dlg_fh_2x = dim_of(dlg_form, XmNheight);
    int top_min_w_2x = int_of(top_shell, XmNminWidth);
    int top_min_h_2x = int_of(top_shell, XmNminHeight);
    int top_max_w_2x = int_of(top_shell, XmNmaxWidth);
    int top_max_h_2x = int_of(top_shell, XmNmaxHeight);

    fprintf(stderr,
            "1x->2x: top %ux%u -> %ux%u (form %ux%u, min %dx%d, max %dx%d), "
            "dlg %ux%u -> %ux%u (form %ux%u)\n",
            top_w_1x, top_h_1x, top_w_2x, top_h_2x, top_fw_2x, top_fh_2x,
            top_min_w_2x, top_min_h_2x, top_max_w_2x, top_max_h_2x,
            dlg_w_1x, dlg_h_1x, dlg_w_2x, dlg_h_2x, dlg_fw_2x, dlg_fh_2x);

    /* TopLevelShell (allowShellResize=False) must grow cleanly to ~2x. */
    CHECK((double)top_w_2x >= (double)top_w_1x * 1.5 &&
          (double)top_w_2x <= (double)top_w_1x * 2.5);
    CHECK((double)top_h_2x >= (double)top_h_1x * 1.5 &&
          (double)top_h_2x <= (double)top_h_1x * 2.5);
    CHECK(top_fw_2x == top_w_2x && top_fh_2x == top_h_2x);
    CHECK(child_fits_parent(top_label, top_form));
    CHECK(child_fits_parent(top_btn, top_form));
    CHECK(top_min_w_2x == 320 && top_min_h_2x == 120);
    CHECK(top_max_w_2x >= 1200 && top_max_h_2x >= 800);

    /* DialogShell must grow cleanly without double-scaling or clipping. */
    CHECK((double)dlg_w_2x >= (double)dlg_w_1x * 1.38 &&
          (double)dlg_w_2x <= (double)dlg_w_1x * 2.5);
    CHECK((double)dlg_h_2x >= (double)dlg_h_1x * 1.35 &&
          (double)dlg_h_2x <= (double)dlg_h_1x * 2.5);
    CHECK(dlg_fw_2x == dlg_w_2x && dlg_fh_2x == dlg_h_2x);
    CHECK(child_fits_parent(dlg_label, dlg_form));
    CHECK(child_fits_parent(dlg_btn, dlg_form));

    /* Unmapped DialogShell must not have been resized. */
    CHECK(dim_of(hidden_dlg_shell, XmNwidth) == hid_w_1x);
    CHECK(dim_of(hidden_dlg_shell, XmNheight) == hid_h_1x);

    /* Switch live 192 -> 96 DPI (1.0x). */
    XRRChangeOutputProperty(dpy, output, dpi_atom, XA_INTEGER, 32,
                            PropModeReplace, (unsigned char *)&dpi_96, 1);
    XSync(dpy, False);
    pump_until(app, dpy, &top_log.count, 2, 1500);
    pump_until(app, dpy, &dlg_log.count, 2, 1500);
    pump_until(app, dpy, NULL, 0, 150);

    CHECK(top_log.count == 2);
    CHECK(dlg_log.count == 2);
    CHECK(fabs(top_log.new_scale - 1.0) < 0.01);
    CHECK(fabs(dlg_log.new_scale - 1.0) < 0.01);

    Dimension top_w_back = dim_of(top_shell, XmNwidth);
    Dimension top_h_back = dim_of(top_shell, XmNheight);
    Dimension top_fw_back = dim_of(top_form, XmNwidth);
    Dimension top_fh_back = dim_of(top_form, XmNheight);
    Dimension dlg_w_back = dim_of(dlg_shell, XmNwidth);
    Dimension dlg_h_back = dim_of(dlg_shell, XmNheight);
    Dimension dlg_fw_back = dim_of(dlg_form, XmNwidth);
    Dimension dlg_fh_back = dim_of(dlg_form, XmNheight);
    int top_min_w_back = int_of(top_shell, XmNminWidth);
    int top_min_h_back = int_of(top_shell, XmNminHeight);
    int top_max_w_back = int_of(top_shell, XmNmaxWidth);
    int top_max_h_back = int_of(top_shell, XmNmaxHeight);

    fprintf(stderr,
            "2x->1x: top %ux%u -> %ux%u (form %ux%u, min %dx%d, max %dx%d), "
            "dlg %ux%u -> %ux%u (form %ux%u)\n",
            top_w_2x, top_h_2x, top_w_back, top_h_back, top_fw_back, top_fh_back,
            top_min_w_back, top_min_h_back, top_max_w_back, top_max_h_back,
            dlg_w_2x, dlg_h_2x, dlg_w_back, dlg_h_back, dlg_fw_back, dlg_fh_back);

    /* Both shells must shrink cleanly back to ~1x without clipping. */
    CHECK((double)top_w_back < (double)top_w_2x * 0.75 &&
          (double)top_w_back <= (double)top_w_1x * 1.25);
    CHECK((double)top_h_back < (double)top_h_2x * 0.75 &&
          (double)top_h_back <= (double)top_h_1x * 1.25);
    CHECK(top_fw_back == top_w_back && top_fh_back == top_h_back);
    CHECK(child_fits_parent(top_label, top_form));
    CHECK(child_fits_parent(top_btn, top_form));
    CHECK(top_min_w_back == 160 && top_min_h_back == 60);
    CHECK(top_max_w_back == 600 && top_max_h_back == 400);

    CHECK((double)dlg_w_back < (double)dlg_w_2x * 0.75 &&
          (double)dlg_w_back <= (double)dlg_w_1x * 1.25);
    CHECK((double)dlg_h_back < (double)dlg_h_2x * 0.80 &&
          (double)dlg_h_back <= (double)dlg_h_1x * 1.25);
    CHECK(dlg_fw_back == dlg_w_back && dlg_fh_back == dlg_h_back);
    CHECK(child_fits_parent(dlg_label, dlg_form));
    CHECK(child_fits_parent(dlg_btn, dlg_form));

    XtDestroyWidget(top_shell);
    XtCloseDisplay(dpy);
    XtDestroyApplicationContext(app);
    puts("PASS live X11 DPI TopLevelShell and DialogShell window resizing");
    return 0;
}
