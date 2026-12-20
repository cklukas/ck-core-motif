/* SPDX-License-Identifier: LGPL-2.0-or-later */
/* Verify live Xft XmRenderTable rescaling on DPI/scale changes across
 * appearance profiles, including XmAPPEARANCE_CLASSIC with explicit Xft
 * XmRenderTable resources from RESOURCE_MANAGER / Xrm database, programmatic
 * XmFONT_IS_XFT renditions, provider render tables, and Modern profile with
 * explicit Xft overrides, while leaving non-Xft core bitmap renditions
 * untouched. */
#define _POSIX_C_SOURCE 200809L
#include <X11/Intrinsic.h>
#include <X11/Shell.h>
#include <X11/Xatom.h>
#include <X11/Xresource.h>
#include <X11/extensions/Xrandr.h>
#include <Xm/Appearance.h>
#include <Xm/BulletinB.h>
#include <Xm/CascadeB.h>
#include <Xm/Display.h>
#include <Xm/Label.h>
#include <Xm/LabelG.h>
#include <Xm/List.h>
#include <Xm/PushB.h>
#include <Xm/PushBG.h>
#include <Xm/RowColumn.h>
#include <Xm/Text.h>
#include <Xm/TextF.h>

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

static int
grew_roughly_2x(Dimension base, Dimension scaled)
{
    double ratio;
    if (base == 0)
        return 0;
    ratio = (double)scaled / (double)base;
    return ratio >= 1.38 && ratio <= 2.35;
}

static int
near_baseline(Dimension base, Dimension current)
{
    int diff = (int)current - (int)base;
    return diff >= -3 && diff <= 3;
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
    Widget shell, rc, xrm_label, xrm_button, prog_label, core_label, bb, bb_label;
    Widget menubar, pulldown, menu_item, cascade, gadget_label, gadget_button;
    Widget text_field, text_multi, list_w, deferred_label;
    XmRenderTable prog_rt = NULL, core_rt = NULL, bb_rt = NULL, def_rt = NULL;
    XmRendition rend = NULL;
    XmAppearanceProfile profile;
    ShellScaleLog log = {0};
    double sc = 0.0;

    static const char xrm_xft_resources[] =
        "*xrmLabel.renderTable: xftdef\n"
        "*xrmLabel.renderTable.xftdef.fontType: FONT_IS_XFT\n"
        "*xrmLabel.renderTable.xftdef.fontName: sans-serif\n"
        "*xrmLabel.renderTable.xftdef.fontSize: 10\n"
        "*xrmButton.renderTable: xftdef\n"
        "*xrmButton.renderTable.xftdef.fontType: FONT_IS_XFT\n"
        "*xrmButton.renderTable.xftdef.fontName: sans-serif\n"
        "*xrmButton.renderTable.xftdef.fontSize: 10\n"
        "*labelRenderTable: xftdef\n"
        "*labelRenderTable.xftdef.fontType: FONT_IS_XFT\n"
        "*labelRenderTable.xftdef.fontName: sans-serif\n"
        "*labelRenderTable.xftdef.fontSize: 10\n"
        "*buttonRenderTable: xftdef\n"
        "*buttonRenderTable.xftdef.fontType: FONT_IS_XFT\n"
        "*buttonRenderTable.xftdef.fontName: sans-serif\n"
        "*buttonRenderTable.xftdef.fontSize: 10\n"
        "*textRenderTable: xftdef\n"
        "*textRenderTable.xftdef.fontType: FONT_IS_XFT\n"
        "*textRenderTable.xftdef.fontName: sans-serif\n"
        "*textRenderTable.xftdef.fontSize: 10\n"
        "*xrmList.renderTable: xftdef\n"
        "*xrmList.renderTable.xftdef.fontType: FONT_IS_XFT\n"
        "*xrmList.renderTable.xftdef.fontName: sans-serif\n"
        "*xrmList.renderTable.xftdef.fontSize: 10\n";

    /* Publish Xft renderTable entries on the real X11 RESOURCE_MANAGER root
     * property before XtOpenDisplay so Motif loads them identically to CDE.
     * Keep seed open across XtOpenDisplay so Xvfb does not reset between clients. */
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
    dpy = XtOpenDisplay(app, NULL, "xftLiveDpi", "XftLiveDpi",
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
        puts("SKIP xft live DPI fixture requires XRandR >= 1.2");
        return 77;
    }
    if (_XmXlibreDpiServerSupported(dpy)) {
        XtCloseDisplay(dpy);
        XtDestroyApplicationContext(app);
        puts("SKIP xft live DPI fixture requires server without initial XLibre opt-in");
        return 77;
    }
    output = find_connected_output(dpy);
    if (output == None) {
        XtCloseDisplay(dpy);
        XtDestroyApplicationContext(app);
        puts("SKIP xft live DPI fixture requires >= 1 connected RandR output");
        return 77;
    }

    CHECK(XmGetAppearanceProfile(dpy, &profile) && profile == XmAPPEARANCE_CLASSIC);

    shell = XtVaAppCreateShell("xftShell", "XftLiveDpi",
                               topLevelShellWidgetClass, dpy,
                               XmNallowShellResize, True,
                               XmNx, 40, XmNy, 40, NULL);
    rc = XtVaCreateManagedWidget("rc", xmRowColumnWidgetClass, shell,
                                 XmNorientation, XmVERTICAL,
                                 XmNpacking, XmPACK_TIGHT, NULL);

    XmString sample_str = XmStringCreateLocalized("Live Xft DPI Rescaling Sample");
    xrm_label = XtVaCreateManagedWidget("xrmLabel", xmLabelWidgetClass, rc,
                                        XmNlabelString, sample_str, NULL);
    xrm_button = XtVaCreateManagedWidget("xrmButton", xmPushButtonWidgetClass, rc,
                                         XmNlabelString, sample_str, NULL);

    /* Explicit programmatic Xft rendition with custom foreground and size. */
    Pixel custom_fg = BlackPixel(dpy, DefaultScreen(dpy));
    {
        Arg rargs[6];
        Cardinal n = 0;
        XtSetArg(rargs[n], XmNfontType, XmFONT_IS_XFT); ++n;
        XtSetArg(rargs[n], XmNfontName, "sans-serif"); ++n;
        XtSetArg(rargs[n], XmNfontSize, 11); ++n;
        XtSetArg(rargs[n], XmNrenditionForeground, custom_fg); ++n;
        XtSetArg(rargs[n], XmNloadModel, XmLOAD_IMMEDIATE); ++n;
        rend = XmRenditionCreate(shell, XmFONTLIST_DEFAULT_TAG, rargs, n);
        CHECK(rend != NULL);
        prog_rt = XmRenderTableAddRenditions(NULL, &rend, 1, XmMERGE_REPLACE);
        XmRenditionFree(rend);
        CHECK(prog_rt != NULL);
    }
    prog_label = XtVaCreateManagedWidget("progLabel", xmLabelWidgetClass, rc,
                                         XmNlabelString, sample_str,
                                         XmNrenderTable, prog_rt, NULL);

    /* Core bitmap font rendition must remain untouched by Xft DPI rescaling.
     * Place it in its own BulletinBoard so RowColumn equal-width packing does
     * not stretch its width when Xft siblings grow. */
    {
        Arg rargs[4];
        Cardinal n = 0;
        XtSetArg(rargs[n], XmNfontType, XmFONT_IS_FONT); ++n;
        XtSetArg(rargs[n], XmNfontName, "fixed"); ++n;
        XtSetArg(rargs[n], XmNloadModel, XmLOAD_IMMEDIATE); ++n;
        rend = XmRenditionCreate(shell, XmFONTLIST_DEFAULT_TAG, rargs, n);
        CHECK(rend != NULL);
        core_rt = XmRenderTableAddRenditions(NULL, &rend, 1, XmMERGE_REPLACE);
        XmRenditionFree(rend);
        CHECK(core_rt != NULL);
    }
    Widget core_bb = XtVaCreateManagedWidget("coreBb", xmBulletinBoardWidgetClass, rc,
                                             XmNresizePolicy, XmRESIZE_ANY, NULL);
    core_label = XtVaCreateManagedWidget("coreLabel", xmLabelWidgetClass, core_bb,
                                         XmNlabelString, sample_str,
                                         XmNrenderTable, core_rt, NULL);

    /* BulletinBoard provider with Xft XmNlabelRenderTable. */
    bb_rt = XmRenderTableCopy(prog_rt, NULL, 0);
    CHECK(bb_rt != NULL);
    bb = XtVaCreateManagedWidget("bb", xmBulletinBoardWidgetClass, rc,
                                 XmNresizePolicy, XmRESIZE_ANY,
                                 XmNlabelRenderTable, bb_rt, NULL);
    bb_label = XtVaCreateManagedWidget("bbLabel", xmLabelWidgetClass, bb,
                                       XmNlabelString, sample_str, NULL);

    /* MenuBar + Pulldown menu (inside XmMenuShell) + CascadeButton + MenuItem. */
    menubar = XmCreateMenuBar(rc, "menubar", NULL, 0);
    XtManageChild(menubar);
    pulldown = XmCreatePulldownMenu(menubar, "fileMenu", NULL, 0);
    XmString menu_str = XmStringCreateLocalized("File Menu Action");
    menu_item = XtVaCreateManagedWidget("menuItem", xmPushButtonWidgetClass, pulldown,
                                        XmNlabelString, menu_str, NULL);
    cascade = XtVaCreateManagedWidget("fileCascade", xmCascadeButtonWidgetClass, menubar,
                                      XmNlabelString, menu_str,
                                      XmNsubMenuId, pulldown, NULL);

    /* Gadgets, TextField, Text, List, and XmLOAD_DEFERRED Xft rendition. */
    gadget_label = XtVaCreateManagedWidget("gadgetLabel", xmLabelGadgetClass, rc,
                                           XmNlabelString, sample_str, NULL);
    gadget_button = XtVaCreateManagedWidget("gadgetButton", xmPushButtonGadgetClass, rc,
                                            XmNlabelString, sample_str, NULL);
    text_field = XtVaCreateManagedWidget("xrmTextField", xmTextFieldWidgetClass, rc,
                                         XmNcolumns, 20, XmNvalue, "Hello TextField", NULL);
    text_multi = XtVaCreateManagedWidget("xrmText", xmTextWidgetClass, rc,
                                         XmNcolumns, 20, XmNrows, 2,
                                         XmNeditMode, XmMULTI_LINE_EDIT,
                                         XmNvalue, "Hello\nText", NULL);
    XmString list_items[3] = {
        XmStringCreateLocalized("List Item One"),
        XmStringCreateLocalized("List Item Two"),
        XmStringCreateLocalized("List Item Three")
    };
    list_w = XtVaCreateManagedWidget("xrmList", xmListWidgetClass, rc,
                                     XmNitems, list_items, XmNitemCount, 3,
                                     XmNvisibleItemCount, 3, NULL);
    {
        Arg dargs[5];
        Cardinal dn = 0;
        XtSetArg(dargs[dn], XmNfontType, XmFONT_IS_XFT); ++dn;
        XtSetArg(dargs[dn], XmNfontName, "sans-serif"); ++dn;
        XtSetArg(dargs[dn], XmNfontSize, 10); ++dn;
        XtSetArg(dargs[dn], XmNloadModel, XmLOAD_DEFERRED); ++dn;
        rend = XmRenditionCreate(shell, XmFONTLIST_DEFAULT_TAG, dargs, dn);
        CHECK(rend != NULL);
        def_rt = XmRenderTableAddRenditions(NULL, &rend, 1, XmMERGE_REPLACE);
        XmRenditionFree(rend);
        CHECK(def_rt != NULL);
    }
    deferred_label = XtVaCreateManagedWidget("deferredLabel", xmLabelWidgetClass, rc,
                                             XmNlabelString, sample_str,
                                             XmNrenderTable, def_rt, NULL);

    XtRealizeWidget(shell);
    XtPopup(shell, XtGrabNone);
    CHECK(!_XmXlibreDpiInstallShell(shell, on_shell_scale, &log));
    pump_until(app, dpy, NULL, 0, 80);

    Dimension xrm_lbl_w1 = dim_of(xrm_label, XmNwidth);
    Dimension xrm_lbl_h1 = dim_of(xrm_label, XmNheight);
    Dimension xrm_btn_w1 = dim_of(xrm_button, XmNwidth);
    Dimension xrm_btn_h1 = dim_of(xrm_button, XmNheight);
    Dimension prog_lbl_w1 = dim_of(prog_label, XmNwidth);
    Dimension prog_lbl_h1 = dim_of(prog_label, XmNheight);
    Dimension core_lbl_w1 = dim_of(core_label, XmNwidth);
    Dimension core_lbl_h1 = dim_of(core_label, XmNheight);
    Dimension bb_lbl_w1 = dim_of(bb_label, XmNwidth);
    Dimension bb_lbl_h1 = dim_of(bb_label, XmNheight);
    Dimension casc_w1 = dim_of(cascade, XmNwidth);
    Dimension casc_h1 = dim_of(cascade, XmNheight);
    Dimension mitem_w1 = dim_of(menu_item, XmNwidth);
    Dimension mitem_h1 = dim_of(menu_item, XmNheight);
    Dimension glbl_w1 = dim_of(gadget_label, XmNwidth);
    Dimension glbl_h1 = dim_of(gadget_label, XmNheight);
    Dimension gbtn_w1 = dim_of(gadget_button, XmNwidth);
    Dimension gbtn_h1 = dim_of(gadget_button, XmNheight);
    Dimension tf_w1 = dim_of(text_field, XmNwidth);
    Dimension tf_h1 = dim_of(text_field, XmNheight);
    Dimension txt_w1 = dim_of(text_multi, XmNwidth);
    Dimension txt_h1 = dim_of(text_multi, XmNheight);
    Dimension list_w1 = dim_of(list_w, XmNwidth);
    Dimension list_h1 = dim_of(list_w, XmNheight);
    Dimension def_w1 = dim_of(deferred_label, XmNwidth);
    Dimension def_h1 = dim_of(deferred_label, XmNheight);

    CHECK(xrm_lbl_w1 > 40 && xrm_lbl_h1 > 8);
    CHECK(xrm_btn_w1 > 40 && xrm_btn_h1 > 8);
    CHECK(prog_lbl_w1 > 40 && prog_lbl_h1 > 8);
    CHECK(core_lbl_w1 > 40 && core_lbl_h1 > 8);
    CHECK(bb_lbl_w1 > 40 && bb_lbl_h1 > 8);
    CHECK(casc_w1 > 40 && casc_h1 > 8);
    CHECK(mitem_w1 > 40 && mitem_h1 > 8);
    CHECK(glbl_w1 > 40 && glbl_h1 > 8);
    CHECK(gbtn_w1 > 40 && gbtn_h1 > 8);
    CHECK(tf_w1 > 40 && tf_h1 > 8);
    CHECK(txt_w1 > 40 && txt_h1 > 16);
    CHECK(list_w1 > 40 && list_h1 > 20);
    CHECK(def_w1 > 40 && def_h1 > 8);

    /* Switch RandR output DPI to 192 (2.0x) and enable _MOTIF_RANDR_OUTPUT_DPI. */
    dpi_atom = XInternAtom(dpy, "DPI", False);
    opt_in_atom = XInternAtom(dpy, "_MOTIF_RANDR_OUTPUT_DPI", False);
    XRRChangeOutputProperty(dpy, output, dpi_atom, XA_INTEGER, 32,
                            PropModeReplace, (const unsigned char *)&dpi_192, 1);
    XChangeProperty(dpy, DefaultRootWindow(dpy), opt_in_atom, XA_CARDINAL, 32,
                    PropModeReplace, (const unsigned char *)&opt_in_one, 1);
    XSync(dpy, False);

    pump_until(app, dpy, &log.count, 1, 2000);
    pump_until(app, dpy, NULL, 0, 80);

    CHECK(log.count == 1);
    CHECK(XmGetWidgetScale(xrm_label, &sc) && fabs(sc - 2.0) < 0.001);
    CHECK(XmGetWidgetScale(menu_item, &sc) && fabs(sc - 2.0) < 0.001);

    Dimension xrm_lbl_w2 = dim_of(xrm_label, XmNwidth);
    Dimension xrm_lbl_h2 = dim_of(xrm_label, XmNheight);
    Dimension xrm_btn_w2 = dim_of(xrm_button, XmNwidth);
    Dimension xrm_btn_h2 = dim_of(xrm_button, XmNheight);
    Dimension prog_lbl_w2 = dim_of(prog_label, XmNwidth);
    Dimension prog_lbl_h2 = dim_of(prog_label, XmNheight);
    Dimension core_lbl_w2 = dim_of(core_label, XmNwidth);
    Dimension core_lbl_h2 = dim_of(core_label, XmNheight);
    Dimension bb_lbl_w2 = dim_of(bb_label, XmNwidth);
    Dimension bb_lbl_h2 = dim_of(bb_label, XmNheight);

    CHECK(grew_roughly_2x(xrm_lbl_w1, xrm_lbl_w2));
    CHECK(grew_roughly_2x(xrm_lbl_h1, xrm_lbl_h2));
    CHECK(grew_roughly_2x(xrm_btn_w1, xrm_btn_w2));
    CHECK(grew_roughly_2x(xrm_btn_h1, xrm_btn_h2));
    CHECK(grew_roughly_2x(prog_lbl_w1, prog_lbl_w2));
    CHECK(grew_roughly_2x(prog_lbl_h1, prog_lbl_h2));
    CHECK(grew_roughly_2x(bb_lbl_w1, bb_lbl_w2));
    CHECK(grew_roughly_2x(bb_lbl_h1, bb_lbl_h2));
    CHECK(grew_roughly_2x(casc_w1, dim_of(cascade, XmNwidth)));
    CHECK(grew_roughly_2x(casc_h1, dim_of(cascade, XmNheight)));
    CHECK(grew_roughly_2x(mitem_w1, dim_of(menu_item, XmNwidth)));
    CHECK(grew_roughly_2x(mitem_h1, dim_of(menu_item, XmNheight)));
    CHECK(grew_roughly_2x(glbl_w1, dim_of(gadget_label, XmNwidth)));
    CHECK(grew_roughly_2x(glbl_h1, dim_of(gadget_label, XmNheight)));
    CHECK(grew_roughly_2x(gbtn_w1, dim_of(gadget_button, XmNwidth)));
    CHECK(grew_roughly_2x(gbtn_h1, dim_of(gadget_button, XmNheight)));
    CHECK(grew_roughly_2x(tf_w1, dim_of(text_field, XmNwidth)));
    CHECK(grew_roughly_2x(tf_h1, dim_of(text_field, XmNheight)));
    CHECK(grew_roughly_2x(txt_w1, dim_of(text_multi, XmNwidth)));
    CHECK(grew_roughly_2x(txt_h1, dim_of(text_multi, XmNheight)));
    CHECK(grew_roughly_2x(list_w1, dim_of(list_w, XmNwidth)));
    CHECK(grew_roughly_2x(list_h1, dim_of(list_w, XmNheight)));
    CHECK(grew_roughly_2x(def_w1, dim_of(deferred_label, XmNwidth)));
    CHECK(grew_roughly_2x(def_h1, dim_of(deferred_label, XmNheight)));
    /* Core bitmap font must remain untouched. */
    CHECK(core_lbl_w2 == core_lbl_w1 && core_lbl_h2 == core_lbl_h1);

    /* Verify rescaled Xft rendition preserves fontName, fontSize, tag, and
     * renditionForeground. */
    {
        XmRenderTable cur_rt = NULL;
        XmRendition cur_rend = NULL;
        XmFontType ft = 0;
        String fn = NULL;
        int fs = 0;
        Pixel fg = 0;
        Arg qa[4];
        XtVaGetValues(prog_label, XmNrenderTable, &cur_rt, NULL);
        CHECK(cur_rt != NULL);
        cur_rend = XmRenderTableGetRendition(cur_rt, XmFONTLIST_DEFAULT_TAG);
        CHECK(cur_rend != NULL);
        XtSetArg(qa[0], XmNfontType, &ft);
        XtSetArg(qa[1], XmNfontName, &fn);
        XtSetArg(qa[2], XmNfontSize, &fs);
        XtSetArg(qa[3], XmNrenditionForeground, &fg);
        XmRenditionRetrieve(cur_rend, qa, 4);
        CHECK(ft == XmFONT_IS_XFT);
        CHECK(fn != NULL && strcmp(fn, "sans-serif") == 0);
        CHECK(fs == 11);
        CHECK(fg == custom_fg);
        XmRenditionFree(cur_rend);
    }

    /* Verify newly created child under 2.0x BulletinBoard inherits 2.0x Xft font immediately. */
    Widget late_bb_label = XtVaCreateManagedWidget("lateBbLabel", xmLabelWidgetClass, bb,
                                                   XmNlabelString, sample_str, NULL);
    pump_until(app, dpy, NULL, 0, 60);
    CHECK(grew_roughly_2x(bb_lbl_w1, dim_of(late_bb_label, XmNwidth)));
    CHECK(grew_roughly_2x(bb_lbl_h1, dim_of(late_bb_label, XmNheight)));
    XtDestroyWidget(late_bb_label);

    /* Revert RandR output DPI back to 96 (1.0x) and verify widgets shrink back. */
    XRRChangeOutputProperty(dpy, output, dpi_atom, XA_INTEGER, 32,
                            PropModeReplace, (const unsigned char *)&dpi_96, 1);
    XSync(dpy, False);
    pump_until(app, dpy, &log.count, 2, 2000);
    pump_until(app, dpy, NULL, 0, 80);

    CHECK(log.count == 2);
    CHECK(XmGetWidgetScale(xrm_label, &sc) && fabs(sc - 1.0) < 0.001);
    CHECK(XmGetWidgetScale(menu_item, &sc) && fabs(sc - 1.0) < 0.001);
    CHECK(near_baseline(xrm_lbl_w1, dim_of(xrm_label, XmNwidth)));
    CHECK(near_baseline(xrm_lbl_h1, dim_of(xrm_label, XmNheight)));
    CHECK(near_baseline(xrm_btn_w1, dim_of(xrm_button, XmNwidth)));
    CHECK(near_baseline(xrm_btn_h1, dim_of(xrm_button, XmNheight)));
    CHECK(near_baseline(prog_lbl_w1, dim_of(prog_label, XmNwidth)));
    CHECK(near_baseline(prog_lbl_h1, dim_of(prog_label, XmNheight)));
    CHECK(near_baseline(bb_lbl_w1, dim_of(bb_label, XmNwidth)));
    CHECK(near_baseline(bb_lbl_h1, dim_of(bb_label, XmNheight)));
    CHECK(near_baseline(casc_w1, dim_of(cascade, XmNwidth)));
    CHECK(near_baseline(casc_h1, dim_of(cascade, XmNheight)));
    CHECK(near_baseline(mitem_w1, dim_of(menu_item, XmNwidth)));
    CHECK(near_baseline(mitem_h1, dim_of(menu_item, XmNheight)));
    CHECK(near_baseline(glbl_w1, dim_of(gadget_label, XmNwidth)));
    CHECK(near_baseline(glbl_h1, dim_of(gadget_label, XmNheight)));
    CHECK(near_baseline(gbtn_w1, dim_of(gadget_button, XmNwidth)));
    CHECK(near_baseline(gbtn_h1, dim_of(gadget_button, XmNheight)));
    CHECK(near_baseline(tf_w1, dim_of(text_field, XmNwidth)));
    CHECK(near_baseline(tf_h1, dim_of(text_field, XmNheight)));
    CHECK(near_baseline(txt_w1, dim_of(text_multi, XmNwidth)));
    CHECK(near_baseline(txt_h1, dim_of(text_multi, XmNheight)));
    CHECK(near_baseline(list_w1, dim_of(list_w, XmNwidth)));
    CHECK(near_baseline(list_h1, dim_of(list_w, XmNheight)));
    CHECK(near_baseline(def_w1, dim_of(deferred_label, XmNwidth)));
    CHECK(near_baseline(def_h1, dim_of(deferred_label, XmNheight)));
    CHECK(dim_of(core_label, XmNwidth) == core_lbl_w1 &&
          dim_of(core_label, XmNheight) == core_lbl_h1);

    /* Switch to Modern-light profile and verify explicit Xft renderTable still
     * rescales live on 1.0x -> 2.0x -> 1.0x DPI changes. */
    CHECK(XmApplyAppearanceProfile(dpy, XmAPPEARANCE_MODERN_LIGHT));
    pump_until(app, dpy, NULL, 0, 80);
    Dimension mod_prog_w1 = dim_of(prog_label, XmNwidth);
    Dimension mod_prog_h1 = dim_of(prog_label, XmNheight);

    XRRChangeOutputProperty(dpy, output, dpi_atom, XA_INTEGER, 32,
                            PropModeReplace, (const unsigned char *)&dpi_192, 1);
    XSync(dpy, False);
    pump_until(app, dpy, &log.count, 3, 2000);
    pump_until(app, dpy, NULL, 0, 80);
    CHECK(log.count == 3);
    CHECK(grew_roughly_2x(mod_prog_w1, dim_of(prog_label, XmNwidth)));
    CHECK(grew_roughly_2x(mod_prog_h1, dim_of(prog_label, XmNheight)));

    XRRChangeOutputProperty(dpy, output, dpi_atom, XA_INTEGER, 32,
                            PropModeReplace, (const unsigned char *)&dpi_96, 1);
    XSync(dpy, False);
    pump_until(app, dpy, &log.count, 4, 2000);
    pump_until(app, dpy, NULL, 0, 80);
    CHECK(log.count == 4);
    CHECK(near_baseline(mod_prog_w1, dim_of(prog_label, XmNwidth)));
    CHECK(near_baseline(mod_prog_h1, dim_of(prog_label, XmNheight)));

    XmStringFree(sample_str);
    XmStringFree(menu_str);
    for (int i = 0; i < 3; ++i)
        XmStringFree(list_items[i]);
    XmRenderTableFree(prog_rt);
    XmRenderTableFree(core_rt);
    XmRenderTableFree(bb_rt);
    XmRenderTableFree(def_rt);
    XtDestroyWidget(shell);
    XtCloseDisplay(dpy);
    XtDestroyApplicationContext(app);
    puts("PASS live Xft XmRenderTable DPI rescaling across Classic and Modern profiles");
    return 0;
}
