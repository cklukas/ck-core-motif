/*
 * Automated qualification client for the XWayland-free libXm Wayland backend.
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <X11/Intrinsic.h>
#include <X11/Shell.h>
#include <X11/Xatom.h>
#include <X11/cursorfont.h>
#include <X11/Xlib.h>
#include <X11/Xresource.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xrender.h>
#ifdef HAVE_XRANDR_TEST
#include <X11/extensions/Xrandr.h>
#endif

#include <Xm/Appearance.h>
#include <Xm/CascadeB.h>
#include <Xm/Display.h>
#include <Xm/DrawingA.h>
#include <Xm/DropSMgr.h>
#include <Xm/DropTrans.h>
#include <Xm/FileSB.h>
#include <Xm/Form.h>
#include <Xm/Label.h>
#include <Xm/MainW.h>
#include <Xm/MenuShell.h>
#include <Xm/MessageB.h>
#include <Xm/PushB.h>
#include <Xm/RowColumn.h>
#include <Xm/Scale.h>
#include <Xm/ScrollBar.h>
#include <Xm/ScrolledW.h>
#include <Xm/Text.h>
#include <Xm/TextF.h>
#include <Xm/ToggleB.h>
#include <Xm/ToggleBG.h>
#include <Xm/Wayland.h>
#include <Xm/Xm.h>
#include <Xm/XmP.h>

#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifdef HAVE_WAYLAND_CLIENT_TEST
#include <wayland-client.h>
#endif

static void
fail_msg(const char *msg)
{
    fprintf(stderr, "FAIL: %s\n", msg);
    exit(1);
}

static uint64_t
mono_ms(void)
{
    struct timespec ts = {0, 0};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
}

static void
pump_tick_cb(XtPointer closure, XtIntervalId *id)
{
    (void)id;
    Boolean *done = (Boolean *)closure;
    if (done) *done = True;
}

static void
pump_xt_ms(XtAppContext app, Display *dpy, uint64_t duration_ms)
{
    uint64_t deadline = mono_ms() + duration_ms;
    for (;;) {
        while (XtAppPending(app) & (XtIMXEvent | XtIMTimer | XtIMAlternateInput)) {
            XtAppProcessEvent(app, XtIMAll);
        }
        XFlush(dpy);
        if (mono_ms() >= deadline)
            break;
        Boolean tick_done = False;
        XtAppAddTimeOut(app, 10, pump_tick_cb, &tick_done);
        while (!tick_done) {
            XtAppProcessEvent(app, XtIMAll);
        }
    }
}

static bool
verify_maps_has_libxm(void)
{
    FILE *fp = fopen("/proc/self/maps", "r");
    if (!fp) return false;
    char line[1024];
    bool found = false;
    while (fgets(line, sizeof(line), fp)) {
        if (strstr(line, "libXm.so")) {
            found = true;
            break;
        }
    }
    fclose(fp);
    return found;
}

static size_t
count_distinct_colors_in_window(Display *dpy, Window win, int w, int h, uint32_t *out_avg_luma)
{
    if (w < 4 || h < 4) return 0;
    XImage *img = XGetImage(dpy, win, 0, 0, (unsigned)w, (unsigned)h, AllPlanes, ZPixmap);
    if (!img) return 0;

    uint32_t seen[128];
    size_t nseen = 0;
    uint64_t luma_sum = 0;
    uint64_t px_cnt = 0;

    for (int y = 0; y < h; y += 2) {
        for (int x = 0; x < w; x += 2) {
            unsigned long px = XGetPixel(img, x, y) & 0x00ffffffUL;
            uint32_t r = (uint32_t)((px >> 16) & 0xffu);
            uint32_t g = (uint32_t)((px >> 8) & 0xffu);
            uint32_t b = (uint32_t)(px & 0xffu);
            luma_sum += (r * 299u + g * 587u + b * 114u) / 1000u;
            px_cnt++;

            bool dup = false;
            for (size_t i = 0; i < nseen; ++i) {
                if (seen[i] == (uint32_t)px) {
                    dup = true;
                    break;
                }
            }
            if (!dup && nseen < 128)
                seen[nseen++] = (uint32_t)px;
        }
    }
    XDestroyImage(img);
    if (out_avg_luma)
        *out_avg_luma = px_cnt ? (uint32_t)(luma_sum / px_cnt) : 0;
    return nseen;
}

/* ---------- Selection Owner / Requestor Helper State ---------- */

static const char *g_export_utf8 = "Motif Wayland Clipboard 日本語 42";
static const char *g_export_uris = "file:///tmp/wayland-test-alpha.txt\r\n";
static const uint8_t g_export_png[16] = {
    0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a,
    0x00, 0x00, 0x00, 0x0d, 'I', 'H', 'D', 'R'
};

static const char *g_peer_utf8 = "External Wayland Offer العربية 99";
static const char *g_peer_uris = "file:///tmp/from-peer-beta.txt\r\n";
static const uint8_t g_peer_png[16] = {
    0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a,
    0xde, 0xad, 0xbe, 0xef, 'I', 'E', 'N', 'D'
};

static void
answer_selection_request(Display *dpy, const XSelectionRequestEvent *sr, bool use_peer_payload)
{
    Atom a_targets = XInternAtom(dpy, "TARGETS", False);
    Atom a_utf8 = XInternAtom(dpy, "UTF8_STRING", False);
    Atom a_text = XInternAtom(dpy, "TEXT", False);
    Atom a_uri = XInternAtom(dpy, "text/uri-list", False);
    Atom a_png = XInternAtom(dpy, "image/png", False);

    Atom out_prop = sr->property ? sr->property : sr->target;
    bool ok = true;

    const char *txt = use_peer_payload ? g_peer_utf8 : g_export_utf8;
    const char *uri = use_peer_payload ? g_peer_uris : g_export_uris;
    const uint8_t *png = use_peer_payload ? g_peer_png : g_export_png;

    if (sr->target == a_targets) {
        Atom list[5] = { a_targets, a_utf8, XA_STRING, a_uri, a_png };
        XChangeProperty(dpy, sr->requestor, out_prop, XA_ATOM, 32, PropModeReplace,
                        (const unsigned char *)list, 5);
    } else if (sr->target == a_utf8 || sr->target == XA_STRING || sr->target == a_text) {
        XChangeProperty(dpy, sr->requestor, out_prop, sr->target, 8, PropModeReplace,
                        (const unsigned char *)txt, (int)strlen(txt));
    } else if (sr->target == a_uri) {
        XChangeProperty(dpy, sr->requestor, out_prop, a_uri, 8, PropModeReplace,
                        (const unsigned char *)uri, (int)strlen(uri));
    } else if (sr->target == a_png) {
        XChangeProperty(dpy, sr->requestor, out_prop, a_png, 8, PropModeReplace,
                        png, (int)sizeof(g_export_png));
    } else {
        ok = false;
    }

    XEvent notify;
    memset(&notify, 0, sizeof(notify));
    notify.xselection.type = SelectionNotify;
    notify.xselection.requestor = sr->requestor;
    notify.xselection.selection = sr->selection;
    notify.xselection.target = sr->target;
    notify.xselection.property = ok ? out_prop : None;
    notify.xselection.time = sr->time;
    XSendEvent(dpy, sr->requestor, False, 0, &notify);
    XFlush(dpy);
}

static void
sel_owner_event_handler(Widget w, XtPointer closure, XEvent *event, Boolean *cont)
{
    (void)w;
    (void)cont;
    bool peer_mode = (closure != NULL);
    if (event->type == SelectionRequest) {
        answer_selection_request(event->xany.display, &event->xselectionrequest, peer_mode);
    }
}

static uint8_t *
request_selection_bytes(XtAppContext app, Display *dpy, Window req_win,
                        Atom selection, Atom target, size_t *out_len)
{
    (void)app;
    *out_len = 0;
    Atom prop = XInternAtom(dpy, "_TEST_SEL_DEST", False);
    XDeleteProperty(dpy, req_win, prop);
    XConvertSelection(dpy, selection, target, prop, req_win, CurrentTime);
    XFlush(dpy);

    bool got_notify = false;
    Atom got_prop = None;
    uint64_t deadline = mono_ms() + 3000;
    while (mono_ms() < deadline) {
        while (XPending(dpy) > 0) {
            XEvent ev;
            XNextEvent(dpy, &ev);
            if (ev.type == SelectionNotify && ev.xselection.selection == selection) {
                got_notify = true;
                got_prop = ev.xselection.property;
                XtDispatchEvent(&ev);
                break;
            }
            XtDispatchEvent(&ev);
        }
        if (got_notify)
            break;
        struct timespec req = {0, 10 * 1000 * 1000L};
        nanosleep(&req, NULL);
    }
    if (!got_notify || got_prop == None)
        return NULL;

    Atom actual_type = None;
    int actual_fmt = 0;
    unsigned long nitems = 0, bytes_after = 0;
    unsigned char *prop_data = NULL;
    if (XGetWindowProperty(dpy, req_win, got_prop, 0, 65536, True, AnyPropertyType,
                           &actual_type, &actual_fmt, &nitems, &bytes_after, &prop_data) != Success ||
        !prop_data) {
        return NULL;
    }
    size_t blen = (size_t)nitems * (actual_fmt == 32 ? sizeof(long) : (size_t)(actual_fmt / 8));
    if (actual_fmt == 8)
        blen = (size_t)nitems;
    uint8_t *copy = (uint8_t *)malloc(blen + 1);
    if (copy) {
        memcpy(copy, prop_data, blen);
        copy[blen] = '\0';
        *out_len = blen;
    }
    XFree(prop_data);
    return copy;
}

static void
write_stage_file(const char *dir, const char *name)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    FILE *fp = fopen(path, "w");
    if (fp) {
        fprintf(fp, "1\n");
        fclose(fp);
    }
}

static void
wait_for_stage_file(XtAppContext app, Display *dpy, const char *dir, const char *name, uint64_t timeout_ms)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    uint64_t deadline = mono_ms() + timeout_ms;
    while (mono_ms() < deadline) {
        if (access(path, F_OK) == 0)
            return;
        pump_xt_ms(app, dpy, 40);
    }
    fprintf(stderr, "FAIL: timed out waiting for %s\n", path);
    exit(1);
}

/* ---------- Mode 1: Child Socket Isolation Check ---------- */

static int
run_child_check(const char *parent_dpy)
{
    const char *active = getenv("CK_MOTIF_WAYLAND_ACTIVE");
    const char *cur_dpy = getenv("DISPLAY");
    if (!active || strcmp(active, "1") != 0)
        fail_msg("child CK_MOTIF_WAYLAND_ACTIVE != 1");
    if (!cur_dpy || !strstr(cur_dpy, "/ck-wlx11-"))
        fail_msg("child DISPLAY is not a ck-wlx11 socket");
    if (strcmp(cur_dpy, parent_dpy) == 0)
        fail_msg("child reused parent's ck-wlx11 socket instead of isolating");

    XtToolkitInitialize();
    XtAppContext app = XtCreateApplicationContext();
    int argc = 1;
    char *argv[] = { (char *)"child-check", NULL };
    Display *dpy = XtOpenDisplay(app, NULL, "child", "Child", NULL, 0, &argc, argv);
    if (!dpy)
        fail_msg("child XtOpenDisplay failed");
    if (DisplayWidth(dpy, 0) < 320 || DisplayHeight(dpy, 0) < 200)
        fail_msg("child screen dimensions invalid");
    XtCloseDisplay(dpy);
    XtDestroyApplicationContext(app);
    return 0;
}

/* ---------- Mode 2: External Wayland Clipboard Peer Process ---------- */

static int
run_clipboard_peer(const char *sync_dir)
{
    XtToolkitInitialize();
    XtAppContext app = XtCreateApplicationContext();
    int argc = 1;
    char *argv[] = { (char *)"wl-peer", NULL };
    Display *dpy = XtOpenDisplay(app, NULL, "wlPeer", "WlPeer", NULL, 0, &argc, argv);
    if (!dpy)
        fail_msg("peer XtOpenDisplay failed");

    Widget shell = XtVaAppCreateShell("wlPeer", "WlPeer", applicationShellWidgetClass, dpy,
                                      XmNwidth, 180, XmNheight, 100,
                                      XmNtitle, "Peer", NULL);
    Widget lbl = XmCreateLabel(shell, (char *)"peerLabel", NULL, 0);
    XtManageChild(lbl);
    XtAddEventHandler(shell, 0, True, sel_owner_event_handler, (XtPointer)1);
    XtRealizeWidget(shell);
    if (getenv("XDG_ACTIVATION_TOKEN") != NULL)
        fail_msg("XDG_ACTIVATION_TOKEN was not consumed and unset upon XmDisplay/shell realization");
    pump_xt_ms(app, dpy, 300);

    Atom a_clip = XInternAtom(dpy, "CLIPBOARD", False);
    Atom a_utf8 = XInternAtom(dpy, "UTF8_STRING", False);
    Atom a_uri = XInternAtom(dpy, "text/uri-list", False);
    Atom a_png = XInternAtom(dpy, "image/png", False);

    /* 1. Read CLIPBOARD & PRIMARY exported by the primary Motif process */
    size_t len = 0;
    uint8_t *got_utf8 = request_selection_bytes(app, dpy, XtWindow(shell), a_clip, a_utf8, &len);
    if (!got_utf8 || strcmp((const char *)got_utf8, g_export_utf8) != 0)
        fail_msg("peer failed to read UTF8_STRING from primary Motif process via wl_data_device");
    free(got_utf8);

    uint8_t *got_uri = request_selection_bytes(app, dpy, XtWindow(shell), a_clip, a_uri, &len);
    if (!got_uri || strcmp((const char *)got_uri, g_export_uris) != 0)
        fail_msg("peer failed to read text/uri-list from primary Motif process");
    free(got_uri);

    uint8_t *got_png = request_selection_bytes(app, dpy, XtWindow(shell), a_clip, a_png, &len);
    if (!got_png || len != sizeof(g_export_png) || memcmp(got_png, g_export_png, len) != 0)
        fail_msg("peer failed to read image/png from primary Motif process");
    free(got_png);

    uint8_t *got_prim = request_selection_bytes(app, dpy, XtWindow(shell), XA_PRIMARY, a_utf8, &len);
    if (!got_prim || strcmp((const char *)got_prim, g_export_utf8) != 0)
        fail_msg("peer failed to read PRIMARY UTF8_STRING via zwp_primary_selection_v1");
    free(got_prim);

    /* 2. Now claim CLIPBOARD and PRIMARY from the peer so main Motif app reads them back */
    XSetSelectionOwner(dpy, a_clip, XtWindow(shell), CurrentTime);
    XSetSelectionOwner(dpy, XA_PRIMARY, XtWindow(shell), CurrentTime);
    pump_xt_ms(app, dpy, 200);

    write_stage_file(sync_dir, "peer.ready");
    wait_for_stage_file(app, dpy, sync_dir, "peer.done", 8000);

    XtDestroyWidget(shell);
    XtCloseDisplay(dpy);
    XtDestroyApplicationContext(app);
    return 0;
}

/* ---------- Mode 3: Full Headless Compositor Qualification ---------- */

static void
switch_motif_theme_resources(Display *dpy, Widget root_shell, XmAppearanceProfile profile)
{
    XmApplyAppearanceProfile(dpy, profile);
    XClearArea(dpy, XtWindow(root_shell), 0, 0, 0, 0, True);
}

static int
run_compositor_check(const char *self_exe, const char *sync_dir)
{
    const char *active = getenv("CK_MOTIF_WAYLAND_ACTIVE");
    const char *dpy_env = getenv("DISPLAY");
    if (!active || strcmp(active, "1") != 0)
        fail_msg("CK_MOTIF_WAYLAND_ACTIVE was not activated automatically with DISPLAY unset");
    if (!dpy_env || !strstr(dpy_env, "/ck-wlx11-"))
        fail_msg("DISPLAY does not point to private ck-wlx11 runtime socket");
    if (!verify_maps_has_libxm())
        fail_msg("/proc/self/maps does not map libXm.so");

    struct stat st_sock, st_dir;
    if (stat(dpy_env, &st_sock) != 0 || (st_sock.st_mode & 0777) != 0600)
        fail_msg("ck-wlx11 socket does not exist or is not 0600");
    char dir_buf[512];
    snprintf(dir_buf, sizeof(dir_buf), "%s", dpy_env);
    char *slash = strrchr(dir_buf, '/');
    if (!slash) fail_msg("unexpected socket path");
    *slash = '\0';
    if (stat(dir_buf, &st_dir) != 0 || (st_dir.st_mode & 0777) != 0700)
        fail_msg("ck-wlx11 runtime directory is not 0700");

    pid_t cpid = fork();
    if (cpid == 0) {
        execl(self_exe, self_exe, "--child-check", dpy_env, (char *)NULL);
        _exit(127);
    }
    int cstatus = 0;
    if (waitpid(cpid, &cstatus, 0) < 0 || !WIFEXITED(cstatus) || WEXITSTATUS(cstatus) != 0)
        fail_msg("child-check failed");
    if (stat(dpy_env, &st_sock) != 0)
        fail_msg("child exit unlinked parent's ck-wlx11 socket");

    XtSetLanguageProc(NULL, NULL, NULL);
    XtToolkitInitialize();
    XtAppContext app = XtCreateApplicationContext();

    String fallback_res[] = {
        (String)"*appearanceProfile: classic",
        (String)"*renderTable: rt",
        (String)"*renderTable.rt.fontType: FONT_IS_XFT",
        (String)"*renderTable.rt.fontName: Noto Sans CJK JP",
        (String)"*renderTable.rt.fontSize: 11",
        NULL
    };
    XtAppSetFallbackResources(app, fallback_res);

    setenv("TT_SESSION", "01 4242 1342177281 1 1 501 127.0.0.1 4", 1);

    int argc = 1;
    char *argv[] = { (char *)"wayland-check", NULL };
    Display *dpy = XtOpenDisplay(app, NULL, "waylandCheck", "WaylandCheck", NULL, 0, &argc, argv);
    if (!dpy)
        fail_msg("XtOpenDisplay failed");

    /* Verify _SUN_TT_SESSION / TT_SESSION root properties use XA_STRING for libtt tt_X_session */
    {
        Atom a_sun_tt = XInternAtom(dpy, "_SUN_TT_SESSION", False);
        Atom actual_type = None;
        int actual_fmt = 0;
        unsigned long nitems = 0, bytes_after = 0;
        unsigned char *prop_data = NULL;
        if (XGetWindowProperty(dpy, DefaultRootWindow(dpy), a_sun_tt, 0, 128, False,
                               XA_STRING, &actual_type, &actual_fmt, &nitems,
                               &bytes_after, &prop_data) != Success ||
            actual_type != XA_STRING || actual_fmt != 8 || nitems == 0 || !prop_data) {
            fail_msg("_SUN_TT_SESSION not seeded as XA_STRING on virtual Wayland root window");
        }
        XFree(prop_data);
    }

    const char *exts[] = {
        "BIG-REQUESTS", "XC-MISC", "RENDER", "SHAPE", "XFIXES", "RANDR", "XINERAMA"
    };
    for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); ++i) {
        int maj = 0, evb = 0, errb = 0;
        if (!XQueryExtension(dpy, exts[i], &maj, &evb, &errb))
            fail_msg("missing required extension on virtualizer");
    }
    XVisualInfo vinfo;
    if (!XMatchVisualInfo(dpy, 0, 32, TrueColor, &vinfo))
        fail_msg("missing 32-bit ARGB TrueColor visual");
    if (XGetSelectionOwner(dpy, XInternAtom(dpy, "_NET_WM_CM_S0", False)) == None)
        fail_msg("_NET_WM_CM_S0 compositing selection owner not advertised");

    Widget shell = XtVaAppCreateShell(
        "waylandCheck", "WaylandCheck", applicationShellWidgetClass, dpy,
        XmNtitle, "Motif Native Wayland Runtime",
        XmNwidth, 620,
        XmNheight, 420,
        NULL);

    Pixmap icon_pix = XCreatePixmap(dpy, DefaultRootWindow(dpy), 24, 24, 24);
    Pixmap icon_mask = XCreatePixmap(dpy, DefaultRootWindow(dpy), 24, 24, 1);
    GC igc = XCreateGC(dpy, icon_pix, 0, NULL);
    XSetForeground(dpy, igc, 0x2a76c6);
    XFillRectangle(dpy, icon_pix, igc, 0, 0, 24, 24);
    XSetForeground(dpy, igc, 0xffffff);
    XFillRectangle(dpy, icon_pix, igc, 5, 5, 14, 14);
    XFreeGC(dpy, igc);
    GC mgc = XCreateGC(dpy, icon_mask, 0, NULL);
    XSetForeground(dpy, mgc, 1);
    XFillRectangle(dpy, icon_mask, mgc, 2, 2, 20, 20);
    XFreeGC(dpy, mgc);
    XtVaSetValues(shell, XmNiconPixmap, icon_pix, XmNiconMask, icon_mask, NULL);

    Widget main_w = XmCreateMainWindow(shell, (char *)"mainW", NULL, 0);
    XtManageChild(main_w);

    Widget menu_bar = XmCreateMenuBar(main_w, (char *)"menuBar", NULL, 0);
    XtManageChild(menu_bar);

    Widget file_pd = XmCreatePulldownMenu(menu_bar, (char *)"filePulldown", NULL, 0);
    XmString s_open = XmStringCreateLocalized((char *)"Open Document");
    XmString s_save = XmStringCreateLocalized((char *)"Save Snapshot");
    XmString s_quit = XmStringCreateLocalized((char *)"Quit");
    Widget mi_open = XtVaCreateManagedWidget("miOpen", xmPushButtonWidgetClass, file_pd, XmNlabelString, s_open, NULL);
    Widget mi_save = XtVaCreateManagedWidget("miSave", xmPushButtonWidgetClass, file_pd, XmNlabelString, s_save, NULL);
    Widget mi_quit = XtVaCreateManagedWidget("miQuit", xmPushButtonWidgetClass, file_pd, XmNlabelString, s_quit, NULL);
    (void)mi_open; (void)mi_save; (void)mi_quit;
    XmStringFree(s_open); XmStringFree(s_save); XmStringFree(s_quit);

    XmString s_file = XmStringCreateLocalized((char *)"File");
    Widget file_cb = XtVaCreateManagedWidget(
        "fileCascade", xmCascadeButtonWidgetClass, menu_bar,
        XmNlabelString, s_file, XmNsubMenuId, file_pd, NULL);
    (void)file_cb;
    XmStringFree(s_file);

    Widget form = XtVaCreateManagedWidget(
        "contentForm", xmFormWidgetClass, main_w,
        XmNmarginWidth, 14, XmNmarginHeight, 14, NULL);
    XmMainWindowSetAreas(main_w, menu_bar, NULL, NULL, NULL, form);

    Widget ctx_menu = XmCreatePopupMenu(form, (char *)"ctxPopup", NULL, 0);
    XmString sc1 = XmStringCreateLocalized((char *)"Open Document");
    XmString sc2 = XmStringCreateLocalized((char *)"Save Snapshot");
    XmString sc3 = XmStringCreateLocalized((char *)"Inspect Surface");
    XtVaCreateManagedWidget("ctxOpen", xmPushButtonWidgetClass, ctx_menu, XmNlabelString, sc1, NULL);
    XtVaCreateManagedWidget("ctxSave", xmPushButtonWidgetClass, ctx_menu, XmNlabelString, sc2, NULL);
    XtVaCreateManagedWidget("ctxInsp", xmPushButtonWidgetClass, ctx_menu, XmNlabelString, sc3, NULL);
    XmStringFree(sc1); XmStringFree(sc2); XmStringFree(sc3);

    XmString s_hdr = XmStringCreateLocalized((char *)"Native Wayland Rasterizer — 日本語 — Français");
    Widget hdr_lbl = XtVaCreateManagedWidget(
        "hdrLabel", xmLabelWidgetClass, form,
        XmNlabelString, s_hdr,
        XmNtopAttachment, XmATTACH_FORM,
        XmNleftAttachment, XmATTACH_FORM,
        NULL);
    XmStringFree(s_hdr);

    XmString s_btn = XmStringCreateLocalized((char *)"Execute Action (UTF-8 日本語)");
    Widget push_btn = XtVaCreateManagedWidget(
        "pushBtn", xmPushButtonWidgetClass, form,
        XmNlabelString, s_btn,
        XmNtopAttachment, XmATTACH_WIDGET, XmNtopWidget, hdr_lbl, XmNtopOffset, 12,
        XmNleftAttachment, XmATTACH_FORM,
        NULL);
    XmStringFree(s_btn);

    XmString s_tog = XmStringCreateLocalized((char *)"Enable Wayland Subsurface Sync");
    Widget tog_btn = XtVaCreateManagedWidget(
        "togBtn", xmToggleButtonWidgetClass, form,
        XmNlabelString, s_tog, XmNset, True,
        XmNtopAttachment, XmATTACH_WIDGET, XmNtopWidget, push_btn, XmNtopOffset, 10,
        XmNleftAttachment, XmATTACH_FORM,
        NULL);
    XmStringFree(s_tog);

    Widget scale_w = XtVaCreateManagedWidget(
        "demoScale", xmScaleWidgetClass, form,
        XmNorientation, XmHORIZONTAL,
        XmNminimum, 0, XmNmaximum, 100, XmNvalue, 65, XmNshowValue, True,
        XmNtopAttachment, XmATTACH_WIDGET, XmNtopWidget, tog_btn, XmNtopOffset, 12,
        XmNleftAttachment, XmATTACH_FORM, XmNrightAttachment, XmATTACH_FORM,
        NULL);

    Widget text_f = XtVaCreateManagedWidget(
        "demoTextF", xmTextFieldWidgetClass, form,
        XmNvalue, "Editable XmTextField — かな漢字変換",
        XmNtopAttachment, XmATTACH_WIDGET, XmNtopWidget, scale_w, XmNtopOffset, 12,
        XmNleftAttachment, XmATTACH_FORM, XmNrightAttachment, XmATTACH_FORM,
        NULL);

    Widget text_m = XtVaCreateManagedWidget(
        "demoText", xmTextWidgetClass, form,
        XmNeditMode, XmMULTI_LINE_EDIT,
        XmNrows, 4,
        XmNvalue, "Multi-line XmText rendered directly into wl_shm via pixman-1 & HarfBuzz.",
        XmNtopAttachment, XmATTACH_WIDGET, XmNtopWidget, text_f, XmNtopOffset, 12,
        XmNleftAttachment, XmATTACH_FORM, XmNrightAttachment, XmATTACH_FORM,
        XmNbottomAttachment, XmATTACH_FORM,
        NULL);
    (void)text_m;

    XtAddEventHandler(shell, 0, True, sel_owner_event_handler, NULL);
    XtRealizeWidget(shell);
    pump_xt_ms(app, dpy, 500);

    XWindowAttributes xwa;
    if (!XGetWindowAttributes(dpy, XtWindow(shell), &xwa) || xwa.map_state != IsViewable)
        fail_msg("top-level ApplicationShell is not viewable");

    /* Verify public <Xm/Wayland.h> embedding API */
    if (!XmWaylandIsActive(dpy))
        fail_msg("XmWaylandIsActive(dpy) returned False");
    struct wl_display *pub_wl_dpy = NULL;
    struct wl_compositor *pub_wl_comp = NULL;
    struct wl_subcompositor *pub_wl_sub = NULL;
    struct wl_shm *pub_wl_shm = NULL;
    if (!XmWaylandGetDisplayHandles(dpy, &pub_wl_dpy, &pub_wl_comp, &pub_wl_sub, &pub_wl_shm, NULL) ||
        !pub_wl_dpy || !pub_wl_comp || !pub_wl_shm) {
        fail_msg("XmWaylandGetDisplayHandles failed");
    }
    struct wl_surface *top_surf = NULL;
    int sub_x = -1, sub_y = -1, sub_w = 0, sub_h = 0;
    double sub_scale = 0.0;
    XmWaylandLock(dpy);
    Boolean got_surf = XmWaylandGetWidgetSurface(
        text_m, &top_surf, &sub_x, &sub_y, &sub_w, &sub_h, &sub_scale);
    XmWaylandUnlock(dpy);
    if (!got_surf || !top_surf || sub_x < 0 || sub_y <= 0 || sub_w <= 0 || sub_h <= 0 || sub_scale < 0.5)
        fail_msg("XmWaylandGetWidgetSurface returned invalid widget geometry");

    {
        char *comp_tok = NULL;
        if (!XmWaylandRequestActivationToken(dpy, XtWindow(shell), "org.cde.test", &comp_tok) ||
            !comp_tok || !comp_tok[0]) {
            fail_msg("XmWaylandRequestActivationToken failed against headless wlroots compositor");
        }
        XtFree(comp_tok);
    }

    uint32_t classic_luma = 0;
    size_t classic_colors = count_distinct_colors_in_window(dpy, XtWindow(shell), xwa.width, xwa.height, &classic_luma);
    if (classic_colors < 4)
        fail_msg("classic theme rendered fewer than 4 distinct colors");

    write_stage_file(sync_dir, "stage_classic.ready");
    wait_for_stage_file(app, dpy, sync_dir, "stage_classic.done", 8000);

    /* Post xdg_popup context menu shell via XmMenuPosition + XtManageChild */
    XButtonPressedEvent bev;
    memset(&bev, 0, sizeof(bev));
    bev.type = ButtonPress;
    bev.display = dpy;
    bev.window = XtWindow(form);
    bev.root = DefaultRootWindow(dpy);
    bev.x = 60;
    bev.y = 70;
    bev.x_root = xwa.x + 60;
    bev.y_root = xwa.y + 96;
    bev.button = Button3;
    XmMenuPosition(ctx_menu, &bev);
    XtManageChild(ctx_menu);
    pump_xt_ms(app, dpy, 400);

    Widget popup_shell = XtParent(ctx_menu);
    XWindowAttributes pwa;
    if (!XGetWindowAttributes(dpy, XtWindow(popup_shell), &pwa) || pwa.map_state != IsViewable || pwa.width < 60)
        fail_msg("xdg_popup menu shell did not become viewable at natural size");
    size_t popup_colors = count_distinct_colors_in_window(dpy, XtWindow(popup_shell), pwa.width, pwa.height, NULL);
    if (popup_colors < 2)
        fail_msg("xdg_popup menu shell pixels are blank");

    write_stage_file(sync_dir, "stage_popup.ready");
    wait_for_stage_file(app, dpy, sync_dir, "stage_popup.done", 8000);
    XtUnmanageChild(ctx_menu);
    pump_xt_ms(app, dpy, 200);

    /* Switch to Modern Light and verify XRender rasterization */
    switch_motif_theme_resources(dpy, shell, XmAPPEARANCE_MODERN_LIGHT);
    pump_xt_ms(app, dpy, 450);
    uint32_t light_luma = 0;
    size_t light_colors = count_distinct_colors_in_window(dpy, XtWindow(shell), xwa.width, xwa.height, &light_luma);
    if (light_colors < 4 || light_luma < 140)
        fail_msg("modern_light theme failed luma/color verification");

    write_stage_file(sync_dir, "stage_modern_light.ready");
    wait_for_stage_file(app, dpy, sync_dir, "stage_modern_light.done", 8000);

    /* Switch to Modern Dark and verify dark luma contrast */
    switch_motif_theme_resources(dpy, shell, XmAPPEARANCE_MODERN_DARK);
    pump_xt_ms(app, dpy, 450);
    uint32_t dark_luma = 0;
    size_t dark_colors = count_distinct_colors_in_window(dpy, XtWindow(shell), xwa.width, xwa.height, &dark_luma);
    if (dark_colors < 4 || dark_luma >= light_luma)
        fail_msg("modern_dark theme failed luma shift verification");

    write_stage_file(sync_dir, "stage_modern_dark.ready");
    wait_for_stage_file(app, dpy, sync_dir, "stage_modern_dark.done", 8000);

    /* Live Fractional / HiDPI Scale Verification (compositor 2x buffer scale + explicit logical zoom) */
    write_stage_file(sync_dir, "stage_scale2x.request");
    wait_for_stage_file(app, dpy, sync_dir, "stage_scale2x.applied", 8000);
    pump_xt_ms(app, dpy, 500);

    double surf_scale = 1.0;
    if (!XmWaylandGetWidgetSurface(shell, NULL, NULL, NULL, NULL, NULL, &surf_scale))
        fail_msg("XmWaylandGetWidgetSurface failed on top-level shell");
    if (fabs(surf_scale - 2.0) > 0.05)
        fail_msg("compositor 2.0x output scale did not update XmWaylandGetWidgetSurface physical scale");

    double cur_scale = 1.0;
    XmGetWidgetScale(shell, &cur_scale);
    if (fabs(cur_scale - 1.0) > 0.05)
        fail_msg("compositor 2.0x output scale double-scaled logical XmGetWidgetScale / Xft.dpi");

    XFontStruct *fixed_fnt = XLoadQueryFont(dpy, "fixed");
    if (!fixed_fnt)
        fail_msg("XLoadQueryFont('fixed') failed under 2.0x Wayland output scale");
    int fixed_h = fixed_fnt->ascent + fixed_fnt->descent;
    XFreeFont(dpy, fixed_fnt);
    if (fixed_h > 20)
        fail_msg("compositor 2.0x output scale double-scaled core 'fixed' font metrics");

    /* Verify opened XLFD fonts are retained in font_buckets (distinct metrics + fast PolyText8) */
    {
        XFontStruct *xxl_fnt = XLoadQueryFont(
            dpy, "-dt-interface system-bold-r-normal-xxl-22-220-96-96-p-120-iso8859-1");
        if (!xxl_fnt)
            fail_msg("XLoadQueryFont failed for xxl XLFD font");
        int xxl_h = xxl_fnt->ascent + xxl_fnt->descent;
        if (xxl_h <= fixed_h)
            fail_msg("opened XLFD font fell back to 'fixed' instead of caching in font_buckets");

        Pixmap txt_pix = XCreatePixmap(dpy, DefaultRootWindow(dpy), 320, 48, 24);
        GC tgc = XCreateGC(dpy, txt_pix, 0, NULL);
        XSetFont(dpy, tgc, xxl_fnt->fid);
        XSetForeground(dpy, tgc, 0x000000);
        uint64_t t0 = mono_ms();
        for (int iter = 0; iter < 400; ++iter) {
            XDrawString(dpy, txt_pix, tgc, 4, 28, "Cached PolyText8 resize span", 28);
        }
        XSync(dpy, False);
        uint64_t dt_ms = mono_ms() - t0;
        XFreeGC(dpy, tgc);
        XFreePixmap(dpy, txt_pix);
        XFreeFont(dpy, xxl_fnt);
        if (dt_ms > 500)
            fail_msg("PolyText8 font cache regression: 400 spans exceeded 500 ms");
    }

    /* Verify XRender Trapezoids/Triangles/TriStrip/TriFan subwindow & source-origin coordinates */
    {
        int scr = DefaultScreen(dpy);
        Window sub = XCreateSimpleWindow(dpy, XtWindow(shell), 12, 41, 80, 64, 0, 0, 0x000000);
        XMapWindow(dpy, sub);
        pump_xt_ms(app, dpy, 100);

        Pixmap spm = XCreatePixmap(dpy, XtWindow(shell), 96, 96, 24);
        XImage *simg = XGetImage(dpy, spm, 0, 0, 96, 96, AllPlanes, ZPixmap);
        if (!simg)
            fail_msg("XGetImage failed on XRender test source pixmap");
        for (int sy = 0; sy < 96; ++sy)
            for (int sx = 0; sx < 96; ++sx)
                XPutPixel(simg, sx, sy, ((unsigned long)sx << 16) | ((unsigned long)sy << 8) | 0xaaUL);
        GC sgc = XCreateGC(dpy, spm, 0, NULL);
        XPutImage(dpy, spm, sgc, simg, 0, 0, 0, 0, 96, 96);
        XDestroyImage(simg);

        XRenderPictFormat *fmt24 = XRenderFindVisualFormat(dpy, DefaultVisual(dpy, scr));
        XRenderPictFormat *fmtA8 = XRenderFindStandardFormat(dpy, PictStandardA8);
        if (!fmt24 || !fmtA8)
            fail_msg("XRenderFindVisualFormat / PictStandardA8 failed");
        Picture psrc = XRenderCreatePicture(dpy, spm, fmt24, 0, NULL);
        Picture pdst = XRenderCreatePicture(dpy, sub, fmt24, 0, NULL);

        XSetForeground(dpy, sgc, 0x000000);
        XFillRectangle(dpy, sub, sgc, 0, 0, 80, 64);
        XTrapezoid traps[2] = {
            {
                .top = XDoubleToFixed(10.0),
                .bottom = XDoubleToFixed(20.0),
                .left = { { XDoubleToFixed(8.0), XDoubleToFixed(10.0) },
                          { XDoubleToFixed(8.0), XDoubleToFixed(20.0) } },
                .right = { { XDoubleToFixed(18.0), XDoubleToFixed(10.0) },
                           { XDoubleToFixed(18.0), XDoubleToFixed(20.0) } },
            },
            {
                .top = XDoubleToFixed(10.0),
                .bottom = XDoubleToFixed(20.0),
                .left = { { XDoubleToFixed(32.0), XDoubleToFixed(10.0) },
                          { XDoubleToFixed(32.0), XDoubleToFixed(20.0) } },
                .right = { { XDoubleToFixed(42.0), XDoubleToFixed(10.0) },
                           { XDoubleToFixed(42.0), XDoubleToFixed(20.0) } },
            },
        };
        XRenderCompositeTrapezoids(dpy, PictOpSrc, psrc, pdst, fmtA8, 40, 50, traps, 2);
        XSync(dpy, False);

        XImage *out = XGetImage(dpy, sub, 0, 0, 80, 64, AllPlanes, ZPixmap);
        if (!out)
            fail_msg("XGetImage failed on subwindow after XRenderCompositeTrapezoids");
        int min_x = 999, min_y = 999, max_x = -1, max_y = -1;
        for (int ry = 0; ry < 64; ++ry) {
            for (int rx = 0; rx < 80; ++rx) {
                if ((XGetPixel(out, rx, ry) & 0xffUL) == 0xaaUL) {
                    if (rx < min_x) min_x = rx;
                    if (ry < min_y) min_y = ry;
                    if (rx > max_x) max_x = rx;
                    if (ry > max_y) max_y = ry;
                }
            }
        }
        unsigned long p0 = XGetPixel(out, 8, 10);
        unsigned long p1 = XGetPixel(out, 32, 10);
        XDestroyImage(out);
        if (min_x != 8 || max_x != 41 || min_y != 10 || max_y != 19)
            fail_msg("XRenderCompositeTrapezoids subwindow destination coordinates mispositioned");
        if (((p0 >> 16) & 0xffUL) != 40 || ((p0 >> 8) & 0xffUL) != 50 ||
            ((p1 >> 16) & 0xffUL) != 64 || ((p1 >> 8) & 0xffUL) != 50)
            fail_msg("XRenderCompositeTrapezoids source origin offset mismatch");

        XFillRectangle(dpy, sub, sgc, 0, 0, 80, 64);
        XPointFixed strip[4] = {
            { XDoubleToFixed(6.0),  XDoubleToFixed(12.0) },
            { XDoubleToFixed(16.0), XDoubleToFixed(12.0) },
            { XDoubleToFixed(6.0),  XDoubleToFixed(22.0) },
            { XDoubleToFixed(16.0), XDoubleToFixed(22.0) },
        };
        XRenderCompositeTriStrip(dpy, PictOpSrc, psrc, pdst, fmtA8, 30, 35, strip, 4);
        XSync(dpy, False);

        out = XGetImage(dpy, sub, 0, 0, 80, 64, AllPlanes, ZPixmap);
        if (!out)
            fail_msg("XGetImage failed on subwindow after XRenderCompositeTriStrip");
        unsigned long ps = XGetPixel(out, 8, 14);
        unsigned long p_outside = XGetPixel(out, 20, 53);
        XDestroyImage(out);
        if ((ps & 0xffUL) != 0xaaUL || ((ps >> 16) & 0xffUL) != 32 || ((ps >> 8) & 0xffUL) != 37 ||
            (p_outside & 0xffUL) == 0xaaUL)
            fail_msg("XRenderCompositeTriStrip subwindow/source coordinates mispositioned");

        XRenderFreePicture(dpy, pdst);
        XRenderFreePicture(dpy, psrc);
        XFreeGC(dpy, sgc);
        XFreePixmap(dpy, spm);
        XDestroyWindow(dpy, sub);
    }

    /* Verify unlabeled XmToggleButtonGadget / XmToggleButton font-height indicator sizing
     * under enableToggleVisual / XmINDICATOR_CHECK_BOX and preservation of explicit
     * XmNindicatorSize across SetValues (CR 8415). */
    {
        Widget xm_dpy = XmGetXmDisplay(dpy);
        Boolean prev_tv = False;
        XtVaGetValues(xm_dpy, XmNenableToggleVisual, &prev_tv, NULL);
        XtVaSetValues(xm_dpy, XmNenableToggleVisual, True, NULL);

        XmString s_empty = XmStringCreateLocalized("");
        XmString s_lbl = XmStringCreateLocalized("Read");
        Widget tbg_unlbl = XtVaCreateManagedWidget(
            "permUnlblG", xmToggleButtonGadgetClass, form,
            XmNlabelString, s_empty,
            XmNset, True,
            NULL);
        Widget tbg_lbl = XtVaCreateManagedWidget(
            "permLblG", xmToggleButtonGadgetClass, form,
            XmNlabelString, s_lbl,
            XmNset, True,
            NULL);
        Widget tb_explicit = XtVaCreateManagedWidget(
            "permExplicitW", xmToggleButtonWidgetClass, form,
            XmNlabelString, s_empty,
            XmNindicatorSize, 24,
            NULL);
        XmStringFree(s_empty);
        XmStringFree(s_lbl);

        Dimension ind_unlbl = 0, ind_lbl = 0, ind_exp = 0;
        XtVaGetValues(tbg_unlbl, XmNindicatorSize, &ind_unlbl, NULL);
        XtVaGetValues(tbg_lbl, XmNindicatorSize, &ind_lbl, NULL);
        if (ind_unlbl < 12 || ind_unlbl != ind_lbl) {
            fprintf(stderr, "FAIL: unlabeled toggle indicator collapsed (unlabeled=%u labeled=%u)\n",
                    (unsigned)ind_unlbl, (unsigned)ind_lbl);
            exit(1);
        }
        XtVaSetValues(tb_explicit, XmNset, True, NULL);
        XtVaGetValues(tb_explicit, XmNindicatorSize, &ind_exp, NULL);
        if (ind_exp != 24) {
            fprintf(stderr, "FAIL: SetValues overwrote explicit XmNindicatorSize=24 on unlabeled toggle (got %u)\n",
                    (unsigned)ind_exp);
            exit(1);
        }
        XtDestroyWidget(tb_explicit);
        XtDestroyWidget(tbg_lbl);
        XtDestroyWidget(tbg_unlbl);
        XtVaSetValues(xm_dpy, XmNenableToggleVisual, prev_tv, NULL);
    }

    /* Verify XmFileSelectionBox keeps balanced Files vs Folders column width when XmFS_NO_MATCH */
    {
        char empty_dir[512], sub_dir[544];
        snprintf(empty_dir, sizeof(empty_dir), "%s/empty_fsb_dir", sync_dir);
        snprintf(sub_dir, sizeof(sub_dir), "%s/SubFolderAlpha", empty_dir);
        (void)mkdir(empty_dir, 0700);
        (void)mkdir(sub_dir, 0700);

        XmString s_dir = XmStringCreateLocalized(empty_dir);
        Arg fargs[2];
        XtSetArg(fargs[0], XmNdirectory, s_dir);
        Widget fsb = XmCreateFileSelectionDialog(shell, "emptyFsb", fargs, 1);
        XmStringFree(s_dir);
        XtManageChild(fsb);
        pump_xt_ms(app, dpy, 200);

        Widget w_files = XmFileSelectionBoxGetChild(fsb, XmDIALOG_LIST);
        Widget w_dirs = XmFileSelectionBoxGetChild(fsb, XmDIALOG_DIR_LIST);
        Dimension files_w = 0, dirs_w = 0;
        if (w_files)
            XtVaGetValues(w_files, XmNwidth, &files_w, NULL);
        if (w_dirs)
            XtVaGetValues(w_dirs, XmNwidth, &dirs_w, NULL);
        if (files_w < 80 || (unsigned)files_w * 4u < (unsigned)dirs_w * 3u) {
            fprintf(stderr, "FAIL: XmFileSelectionBox Files list collapsed in empty dir (files_w=%u dirs_w=%u)\n",
                    (unsigned)files_w, (unsigned)dirs_w);
            exit(1);
        }
        XtUnmanageChild(fsb);
        XtDestroyWidget(XtParent(fsb));
    }

    char **missing_cs = NULL;
    int missing_cnt = 0;
    char *def_str = NULL;
    XFontSet fs = XCreateFontSet(
        dpy, "-b&h-lucida-medium-r-normal-sans-*-120-*-*-*-*-*-*",
        &missing_cs, &missing_cnt, &def_str);
    if (missing_cs)
        XFreeStringList(missing_cs);
    if (!fs)
        fail_msg("XCreateFontSet failed for wildcard XLFD pattern under UTF-8 locale");
    XFreeFontSet(dpy, fs);

    Atom a_test_sc = XInternAtom(dpy, "_MOTIF_WAYLAND_TEST_SCALE", False);
    XChangeProperty(dpy, DefaultRootWindow(dpy), a_test_sc, XA_STRING, 8,
                    PropModeReplace, (const unsigned char *)"2.0", 3);
    pump_xt_ms(app, dpy, 400);
    XmGetWidgetScale(shell, &cur_scale);
    if (fabs(cur_scale - 2.0) > 0.05)
        fail_msg("explicit 2.0x Wayland logical zoom did not update XmGetWidgetScale");

    write_stage_file(sync_dir, "stage_scale2x.ready");
    wait_for_stage_file(app, dpy, sync_dir, "stage_scale2x.done", 8000);

    XChangeProperty(dpy, DefaultRootWindow(dpy), a_test_sc, XA_STRING, 8,
                    PropModeReplace, (const unsigned char *)"1.0", 3);
    pump_xt_ms(app, dpy, 400);
    XmGetWidgetScale(shell, &cur_scale);
    if (fabs(cur_scale - 1.0) > 0.05)
        fail_msg("live 1.0x Wayland scale restore did not update XmGetWidgetScale");

    /* Verify XmeGetScaledMask scales 1-bit XPM transparency masks at 1.5x and 2.0x */
    {
        char xpm_path[512];
        snprintf(xpm_path, sizeof(xpm_path), "%s/mask_test_16.xpm", sync_dir);
        FILE *xf = fopen(xpm_path, "w");
        if (!xf)
            fail_msg("failed to create mask_test_16.xpm");
        fprintf(xf,
                "/* XPM */\n"
                "static char *mask_test_16[] = {\n"
                "\"8 8 2 1\",\n"
                "\". c None\",\n"
                "\"# c #ff4422\",\n"
                "\"........\",\n"
                "\"..####..\",\n"
                "\".######.\",\n"
                "\".######.\",\n"
                "\".######.\",\n"
                "\".######.\",\n"
                "\"..####..\",\n"
                "\"........\"\n"
                "};\n");
        fclose(xf);

        Screen *scr = XtScreen(shell);
        Pixmap sp15 = XmGetScaledPixmap(shell, xpm_path, 0xffffff, 0x000000, DefaultDepthOfScreen(scr), 1.5);
        Pixmap sm15 = XmeGetScaledMask(scr, shell, xpm_path, 1.5);
        Pixmap sp20 = XmGetScaledPixmap(shell, xpm_path, 0xffffff, 0x000000, DefaultDepthOfScreen(scr), 2.0);
        Pixmap sm20 = XmeGetScaledMask(scr, shell, xpm_path, 2.0);
        if (sp15 == XmUNSPECIFIED_PIXMAP || sm15 == XmUNSPECIFIED_PIXMAP ||
            sp20 == XmUNSPECIFIED_PIXMAP || sm20 == XmUNSPECIFIED_PIXMAP)
            fail_msg("XmGetScaledPixmap / XmeGetScaledMask returned XmUNSPECIFIED_PIXMAP");

        Window rret = None;
        int gx = 0, gy = 0;
        unsigned int gw15 = 0, gh15 = 0, gb = 0, gd15 = 0;
        unsigned int gw20 = 0, gh20 = 0, gd20 = 0;
        XGetGeometry(dpy, sm15, &rret, &gx, &gy, &gw15, &gh15, &gb, &gd15);
        XGetGeometry(dpy, sm20, &rret, &gx, &gy, &gw20, &gh20, &gb, &gd20);
        if (gw15 != 12 || gh15 != 12 || gd15 != 1 || gw20 != 16 || gh20 != 16 || gd20 != 1)
            fail_msg("XmeGetScaledMask did not produce expected 12x12 (1.5x) and 16x16 (2.0x) depth-1 masks");

        XImage *mimg = XGetImage(dpy, sm20, 0, 0, 16, 16, 1UL, XYPixmap);
        if (!mimg)
            fail_msg("XGetImage failed on 2.0x scaled mask");
        unsigned long corner_bit = XGetPixel(mimg, 0, 0);
        unsigned long center_bit = XGetPixel(mimg, 8, 8);
        XDestroyImage(mimg);
        if (corner_bit != 0UL || center_bit == 0UL)
            fail_msg("XmeGetScaledMask 2.0x mask lost transparency corner/center bits");

        XmDestroyPixmap(scr, sp15);
        XmDestroyPixmap(scr, sm15);
        XmDestroyPixmap(scr, sp20);
        XmDestroyPixmap(scr, sm20);
    }

    /* Verify compositor native-DPI multi-output RandR contract (192 DPI + 96 DPI + live 144 DPI) */
    {
        (void)XmClearDisplayScaleOverride(dpy);
        Atom a_test_out = XInternAtom(dpy, "_MOTIF_WAYLAND_TEST_OUTPUTS", False);
        const char *dual_cfg =
            "0|Virtual-1|1|0|0|3840|2400|0|192|3840x2400\n"
            "1|Virtual-2|1|3840|0|1920|1080|0|96|1920x1080\n";
        XChangeProperty(dpy, DefaultRootWindow(dpy), a_test_out, XA_STRING, 8,
                        PropModeReplace, (const unsigned char *)dual_cfg, (int)strlen(dual_cfg));
        pump_xt_ms(app, dpy, 250);

        double native_surf_scale = 0.0;
        if (!XmWaylandGetWidgetSurface(shell, NULL, NULL, NULL, NULL, NULL, &native_surf_scale) ||
            fabs(native_surf_scale - 1.0) > 0.01)
            fail_msg("compositor_native_dpi did not report 1:1 (1.0) physical surface scale");

        XFontStruct *dt_fnt_192 = XLoadQueryFont(
            dpy, "-dt-interface system-medium-r-normal-m-14-140-96-96-p-80-iso10646-1");
        if (!dt_fnt_192)
            fail_msg("XLoadQueryFont failed for 96-DPI catalog XLFD under 192 DPI");
        int dt_h_192 = dt_fnt_192->ascent + dt_fnt_192->descent;
        XFreeFont(dpy, dt_fnt_192);
        if (dt_h_192 < 24)
            fail_msg("96-DPI catalog XLFD font did not scale up under 192 DPI");

#ifdef HAVE_XRANDR_TEST
        XRRScreenResources *res = XRRGetScreenResourcesCurrent(dpy, DefaultRootWindow(dpy));
        if (!res || res->noutput != 2 || res->ncrtc != 2)
            fail_msg("XRRGetScreenResourcesCurrent did not expose 2 multi-DPI outputs");
        Atom a_dpi = XInternAtom(dpy, "DPI", False);
        long dpi_vals[2] = {0, 0};
        for (int oi = 0; oi < 2; ++oi) {
            Atom act_t = None;
            int act_f = 0;
            unsigned long nitems = 0, bafter = 0;
            unsigned char *pdata = NULL;
            if (XRRGetOutputProperty(dpy, res->outputs[oi], a_dpi, 0, 4, False, False,
                                     XA_INTEGER, &act_t, &act_f, &nitems, &bafter, &pdata) != Success ||
                !pdata || act_t != XA_INTEGER || act_f != 32 || nitems != 1)
                fail_msg("XRRGetOutputProperty('DPI') failed on virtual RandR output");
            dpi_vals[oi] = ((const long *)pdata)[0];
            XFree(pdata);
        }
        XRRCrtcInfo *c1 = XRRGetCrtcInfo(dpy, res, res->crtcs[1]);
        if (!c1 || c1->x != 3840 || c1->width != 1920 || c1->height != 1080)
            fail_msg("XRRGetCrtcInfo secondary monitor CRTC geometry mismatch");
        XRRFreeCrtcInfo(c1);
        XRRFreeScreenResources(res);
        if (dpi_vals[0] != 192L || dpi_vals[1] != 96L)
            fail_msg("XRRGetOutputProperty('DPI') did not report 192 and 96");

        Widget nshell = XtVaAppCreateShell(
            "nativeDpiPeer", "NativeDpiPeer", topLevelShellWidgetClass, dpy,
            XmNx, 120, XmNy, 120, XmNwidth, 240, XmNheight, 140, NULL);
        Widget nlbl = XtVaCreateManagedWidget("Native Label", xmLabelWidgetClass, nshell, NULL);
        (void)nlbl;
        XtRealizeWidget(nshell);
        pump_xt_ms(app, dpy, 200);

        double nsc = 0.0;
        XmGetWidgetScale(nshell, &nsc);
        if (fabs(nsc - 2.0) > 0.05) {
            fprintf(stderr, "FAIL: expected 2.0 scale on 192-DPI output, got %.3f\n", nsc);
            exit(1);
        }

        XMoveWindow(dpy, XtWindow(nshell), 4000, 120);
        pump_xt_ms(app, dpy, 250);
        XmGetWidgetScale(nshell, &nsc);
        if (fabs(nsc - 1.0) > 0.05) {
            fprintf(stderr, "FAIL: expected 1.0 scale after moving shell to 96-DPI output, got %.3f\n", nsc);
            exit(1);
        }

        const char *frac_cfg =
            "0|Virtual-1|1|0|0|3840|2400|0|144|3840x2400\n"
            "1|Virtual-2|1|3840|0|1920|1080|0|144|1920x1080\n";
        XChangeProperty(dpy, DefaultRootWindow(dpy), a_test_out, XA_STRING, 8,
                        PropModeReplace, (const unsigned char *)frac_cfg, (int)strlen(frac_cfg));
        pump_xt_ms(app, dpy, 250);
        XmGetWidgetScale(nshell, &nsc);
        if (fabs(nsc - 1.5) > 0.05) {
            Window ch_r = None;
            int wx_r = 0, wy_r = 0;
            XTranslateCoordinates(dpy, XtWindow(nshell), DefaultRootWindow(dpy), 0, 0, &wx_r, &wy_r, &ch_r);
            fprintf(stderr, "FAIL: expected 1.5 scale after live 144-DPI RandR update, got %.3f (wx=%d wy=%d qlen=%d)\n",
                    nsc, wx_r, wy_r, QLength(dpy));
            exit(1);
        }
        XtDestroyWidget(nshell);
#endif

        XChangeProperty(dpy, DefaultRootWindow(dpy), a_test_out, XA_STRING, 8,
                        PropModeReplace, (const unsigned char *)"off", 3);
        pump_xt_ms(app, dpy, 100);
    }

    XFreePixmap(dpy, icon_pix);
    XFreePixmap(dpy, icon_mask);
    XtDestroyWidget(shell);
    XtCloseDisplay(dpy);
    XtDestroyApplicationContext(app);
    printf("PASS compositor-check (classic_colors=%zu light_luma=%u dark_luma=%u)\n",
           classic_colors, light_luma, dark_luma);
    return 0;
}

/* ---------- Mode 4: Deterministic zwp_text_input_v3 IME, Cross-Process Clipboard & DnD ---------- */

static char g_dropped_uri[256];
static bool g_drop_received = false;
static bool g_menu_drag_activated = false;
static int g_touch_btn_clicks = 0;

static void
touch_btn_activate_cb(Widget w, XtPointer client_data, XtPointer call_data)
{
    (void)w;
    (void)client_data;
    (void)call_data;
    g_touch_btn_clicks++;
}

static void
menu_drag_activate_cb(Widget w, XtPointer client_data, XtPointer call_data)
{
    (void)w;
    (void)client_data;
    (void)call_data;
    g_menu_drag_activated = true;
}
static int g_resize_dispatches = 0;
static int g_resize_reversals = 0;
static int g_resize_child_exposes = 0;
static int g_last_cfg_w = 0;
static int g_last_cfg_h = 0;

static void
resize_child_expose_eh(Widget w, XtPointer client_data, XEvent *ev, Boolean *cont)
{
    (void)client_data;
    (void)cont;
    if (ev->type == Expose && ev->xexpose.window == XtWindow(w) && ev->xexpose.count == 0)
        g_resize_child_exposes++;
}

static void
resize_audit_eh(Widget w, XtPointer client_data, XEvent *ev, Boolean *cont)
{
    (void)client_data;
    (void)cont;
    if (ev->type == ConfigureNotify && ev->xconfigure.window == XtWindow(w)) {
        int nw = ev->xconfigure.width;
        int nh = ev->xconfigure.height;
        if (nw != g_last_cfg_w || nh != g_last_cfg_h) {
            if (g_last_cfg_w > 0 && (nw < g_last_cfg_w || nh < g_last_cfg_h))
                g_resize_reversals++;
            g_last_cfg_w = nw;
            g_last_cfg_h = nh;
            g_resize_dispatches++;
        }
    }
}

static void
drop_transfer_cb(Widget w, XtPointer closure, Atom *seltype, Atom *type,
                 XtPointer value, unsigned long *length, int *format)
{
    (void)w; (void)closure; (void)seltype; (void)type; (void)format;
    if (value && length && *length > 0) {
        size_t n = *length < sizeof(g_dropped_uri) - 1 ? *length : sizeof(g_dropped_uri) - 1;
        memcpy(g_dropped_uri, value, n);
        g_dropped_uri[n] = '\0';
        g_drop_received = true;
    }
    XtFree((char *)value);
}

static void
drop_site_proc(Widget w, XtPointer client_data, XtPointer call_data)
{
    (void)client_data;
    XmDropProcCallback dd = (XmDropProcCallback)call_data;
    Atom a_uri = XInternAtom(XtDisplay(w), "text/uri-list", False);
    XmDropTransferEntryRec entries[1];
    entries[0].target = a_uri;
    entries[0].client_data = NULL;

    Arg args[4];
    Cardinal n = 0;
    if (dd->dropAction != XmDROP || dd->operation == XmDROP_NOOP) {
        XtSetArg(args[n], XmNtransferStatus, XmTRANSFER_FAILURE); n++;
        XtSetArg(args[n], XmNnumDropTransfers, 0); n++;
    } else {
        dd->operation = XmDROP_COPY;
        dd->dropSiteStatus = XmVALID_DROP_SITE;
        XtSetArg(args[n], XmNdropTransfers, entries); n++;
        XtSetArg(args[n], XmNnumDropTransfers, 1); n++;
        XtSetArg(args[n], XmNtransferProc, drop_transfer_cb); n++;
    }
    XmDropTransferStart(dd->dragContext, args, n);
}

static int
run_ime_dnd_check(const char *self_exe, const char *sync_dir)
{
    /* Before XtOpenDisplay/XmDisplay creation, non-GUI wrappers (such as dtexec)
     * must preserve XDG_ACTIVATION_TOKEN in environ for their exec'd GUI child. */
    if (getenv("XDG_ACTIVATION_TOKEN") == NULL)
        fail_msg("XDG_ACTIVATION_TOKEN was prematurely stripped before XtOpenDisplay");

    XtSetLanguageProc(NULL, NULL, NULL);
    XtToolkitInitialize();
    XtAppContext app = XtCreateApplicationContext();
    int argc = 1;
    char *argv[] = { (char *)"ime-dnd-check", NULL };
    Display *dpy = XtOpenDisplay(app, NULL, "imeDnd", "ImeDnd", NULL, 0, &argc, argv);
    if (!dpy)
        fail_msg("ime-dnd XtOpenDisplay failed");

    Widget shell = XtVaAppCreateShell(
        "imeDnd", "ImeDnd", applicationShellWidgetClass, dpy,
        XmNwidth, 360, XmNheight, 220, XmNtitle, "IME & DnD Test", NULL);

    Widget form = XtVaCreateManagedWidget("form", xmFormWidgetClass, shell, NULL);
    Widget tf = XtVaCreateManagedWidget(
        "imeField", xmTextFieldWidgetClass, form,
        XmNvalue, "",
        XmNtopAttachment, XmATTACH_FORM, XmNtopOffset, 12,
        XmNleftAttachment, XmATTACH_FORM, XmNleftOffset, 12,
        XmNrightAttachment, XmATTACH_FORM, XmNrightOffset, 12,
        NULL);

    XmString s_drop = XmStringCreateLocalized((char *)"Wayland Drop Target");
    Widget drop_lbl = XtVaCreateManagedWidget(
        "dropTarget", xmLabelWidgetClass, form,
        XmNlabelString, s_drop,
        XmNtopAttachment, XmATTACH_WIDGET, XmNtopWidget, tf, XmNtopOffset, 16,
        XmNleftAttachment, XmATTACH_FORM, XmNleftOffset, 12,
        XmNrightAttachment, XmATTACH_FORM, XmNrightOffset, 12,
        XmNbottomAttachment, XmATTACH_FORM, XmNbottomOffset, 12,
        NULL);
    XmStringFree(s_drop);

    Atom import_targets[1] = { XInternAtom(dpy, "text/uri-list", False) };
    Arg dargs[6];
    Cardinal dn = 0;
    XtSetArg(dargs[dn], XmNimportTargets, import_targets); dn++;
    XtSetArg(dargs[dn], XmNnumImportTargets, 1); dn++;
    XtSetArg(dargs[dn], XmNdropSiteOperations, XmDROP_COPY | XmDROP_MOVE); dn++;
    XtSetArg(dargs[dn], XmNdropProc, drop_site_proc); dn++;
    XmDropSiteRegister(drop_lbl, dargs, dn);

    XtAddEventHandler(shell, 0, True, sel_owner_event_handler, NULL);
    XtRealizeWidget(shell);
    if (getenv("XDG_ACTIVATION_TOKEN") != NULL)
        fail_msg("XDG_ACTIVATION_TOKEN was not consumed and unset upon XmDisplay/shell realization");
    pump_xt_ms(app, dpy, 300);
    XmProcessTraversal(tf, XmTRAVERSE_CURRENT);
    pump_xt_ms(app, dpy, 200);

    write_stage_file(sync_dir, "ime_client.ready");
    wait_for_stage_file(app, dpy, sync_dir, "ime_preedit1.sent", 8000);
    pump_xt_ms(app, dpy, 250);

    char *val1 = XmTextFieldGetString(tf);
    if (!val1 || strcmp(val1, "にほん") != 0) {
        fprintf(stderr, "FAIL: expected preedit1 'にほん', got '%s'\n", val1 ? val1 : "(null)");
        exit(1);
    }
    XtFree(val1);
    write_stage_file(sync_dir, "ime_preedit1.verified");

    wait_for_stage_file(app, dpy, sync_dir, "ime_commit.sent", 8000);
    pump_xt_ms(app, dpy, 250);

    char *val2 = XmTextFieldGetString(tf);
    if (!val2 || strcmp(val2, "日本語!") != 0) {
        fprintf(stderr, "FAIL: expected committed '日本語!', got '%s'\n", val2 ? val2 : "(null)");
        exit(1);
    }
    XtFree(val2);

    /* Verify live zwp_text_input_v3 set_surrounding_text over the Wayland wire
     * when Arabic/Hebrew mixed text and selection change while focused */
    const char *bidi_sample = "A \xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7 B";
    XmTextFieldSetString(tf, (char *)bidi_sample);
    XmTextFieldSetSelection(tf, 2, 7, CurrentTime);
    pump_xt_ms(app, dpy, 150);

    write_stage_file(sync_dir, "ime_commit.verified");

    /* Wait for incoming Wayland wl_data_device drag-and-drop onto drop_lbl */
    uint64_t deadline = mono_ms() + 8000;
    while (!g_drop_received && mono_ms() < deadline) {
        pump_xt_ms(app, dpy, 50);
    }
    if (!g_drop_received || !strstr(g_dropped_uri, "file:///wayland/dropped-item.txt")) {
        fprintf(stderr, "FAIL: Wayland DnD drop not received (got '%s')\n", g_dropped_uri);
        exit(1);
    }
    write_stage_file(sync_dir, "dnd_drop.verified");

    /* Cross-process Wayland CLIPBOARD & PRIMARY exchange with --clipboard-peer */
    Atom a_clip = XInternAtom(dpy, "CLIPBOARD", False);
    Atom a_utf8 = XInternAtom(dpy, "UTF8_STRING", False);
    Atom a_uri = XInternAtom(dpy, "text/uri-list", False);
    Atom a_png = XInternAtom(dpy, "image/png", False);

    XSetSelectionOwner(dpy, a_clip, XtWindow(shell), CurrentTime);
    XSetSelectionOwner(dpy, XA_PRIMARY, XtWindow(shell), CurrentTime);
    pump_xt_ms(app, dpy, 200);

    pid_t peer_pid = fork();
    if (peer_pid == 0) {
        unsetenv("DISPLAY");
        unsetenv("CK_MOTIF_WAYLAND_ACTIVE");
        execl(self_exe, self_exe, "--clipboard-peer", sync_dir, (char *)NULL);
        _exit(127);
    }

    wait_for_stage_file(app, dpy, sync_dir, "peer.ready", 8000);
    pump_xt_ms(app, dpy, 200);

    size_t rlen = 0;
    uint8_t *from_peer_utf8 = request_selection_bytes(app, dpy, XtWindow(shell), a_clip, a_utf8, &rlen);
    if (!from_peer_utf8 || strcmp((const char *)from_peer_utf8, g_peer_utf8) != 0)
        fail_msg("failed to read external Wayland peer UTF8_STRING clipboard offer");
    free(from_peer_utf8);

    uint8_t *from_peer_uri = request_selection_bytes(app, dpy, XtWindow(shell), a_clip, a_uri, &rlen);
    if (!from_peer_uri || strcmp((const char *)from_peer_uri, g_peer_uris) != 0)
        fail_msg("failed to read external Wayland peer text/uri-list offer");
    free(from_peer_uri);

    uint8_t *from_peer_png = request_selection_bytes(app, dpy, XtWindow(shell), a_clip, a_png, &rlen);
    if (!from_peer_png || rlen != sizeof(g_peer_png) || memcmp(from_peer_png, g_peer_png, rlen) != 0)
        fail_msg("failed to read external Wayland peer image/png offer");
    free(from_peer_png);

    uint8_t *from_peer_prim = request_selection_bytes(app, dpy, XtWindow(shell), XA_PRIMARY, a_utf8, &rlen);
    if (!from_peer_prim || strcmp((const char *)from_peer_prim, g_peer_utf8) != 0)
        fail_msg("failed to read external Wayland peer PRIMARY selection offer");
    free(from_peer_prim);

    write_stage_file(sync_dir, "peer.done");
    int peer_status = 0;
    if (waitpid(peer_pid, &peer_status, 0) < 0 || !WIFEXITED(peer_status) || WEXITSTATUS(peer_status) != 0)
        fail_msg("external Wayland clipboard peer exited with failure");

    write_stage_file(sync_dir, "clipboard_exchange.verified");

    /* Verify 40-step rapid xdg_toplevel.configure resize burst coalesces cleanly
     * without accumulating 40 intermediate ConfigureNotify layouts or reversing. */
    Dimension cur_w = 0, cur_h = 0;
    XtVaGetValues(shell, XmNwidth, &cur_w, XmNheight, &cur_h, NULL);
    g_resize_dispatches = 0;
    g_resize_reversals = 0;
    g_resize_child_exposes = 0;
    g_last_cfg_w = (int)cur_w;
    g_last_cfg_h = (int)cur_h;
    XtAddEventHandler(shell, StructureNotifyMask, False, resize_audit_eh, NULL);
    XtAddEventHandler(drop_lbl, ExposureMask, False, resize_child_expose_eh, NULL);

    struct timespec busy_sim = {0, 60 * 1000 * 1000L};
    nanosleep(&busy_sim, NULL);
    wait_for_stage_file(app, dpy, sync_dir, "resize_burst.sent", 5000);
    pump_xt_ms(app, dpy, 250);

    XtVaGetValues(shell, XmNwidth, &cur_w, XmNheight, &cur_h, NULL);
    if (cur_w != 600 || cur_h != 380) {
        fprintf(stderr, "FAIL: expected settled resize 600x380, got %ux%u\n",
                (unsigned)cur_w, (unsigned)cur_h);
        exit(1);
    }
    if (g_resize_reversals != 0) {
        fprintf(stderr, "FAIL: detected %d rubber-band size reversals during resize burst\n",
                g_resize_reversals);
        exit(1);
    }
    if (g_resize_dispatches < 1 || g_resize_dispatches > 6) {
        fprintf(stderr, "FAIL: resize burst accumulated %d ConfigureNotify dispatches (expected <= 6 out of 40)\n",
                g_resize_dispatches);
        exit(1);
    }
    if (g_resize_child_exposes < 1 || g_resize_child_exposes > g_resize_dispatches) {
        fprintf(stderr, "FAIL: resize burst amplified child Expose count (%d exposes for %d dispatches)\n",
                g_resize_child_exposes, g_resize_dispatches);
        exit(1);
    }
    XtRemoveEventHandler(drop_lbl, ExposureMask, False, resize_child_expose_eh, NULL);

    /* Verify that when a lower-Z sibling moves underneath a higher-Z sibling
     * first (e.g. XmMainWindow status_form moving up before work_frame shrinks)
     * and the higher-Z sibling subsequently shrinks away, the uncovered
     * lower-Z sibling's background is cleanly painted without stale pixels. */
    {
        Window low_sib = XCreateSimpleWindow(
            dpy, XtWindow(form), 20, 340, 120, 24, 0, 0, 0x002266aau);
        Window high_sib = XCreateSimpleWindow(
            dpy, XtWindow(form), 20, 280, 120, 60, 0, 0, 0x00cc4422u);
        XSelectInput(dpy, low_sib, ExposureMask);
        XMapWindow(dpy, low_sib);
        XMapWindow(dpy, high_sib);
        XSync(dpy, False);
        /* Move low_sib up to y=316..340 while high_sib (280..340) still occludes it */
        XMoveWindow(dpy, low_sib, 20, 316);
        XSync(dpy, False);
        /* Now shrink high_sib to y=280..314, uncovering low_sib at y=316..340 */
        XResizeWindow(dpy, high_sib, 120, 34);
        XSync(dpy, False);
        XImage *simg = XGetImage(dpy, XtWindow(form), 30, 324, 4, 4, AllPlanes, ZPixmap);
        if (!simg)
            fail_msg("XGetImage failed on uncovered lower-Z sibling check");
        unsigned long spx = XGetPixel(simg, 2, 2) & 0x00fffffful;
        XDestroyImage(simg);
        XDestroyWindow(dpy, high_sib);
        XDestroyWindow(dpy, low_sib);
        pump_xt_ms(app, dpy, 20);
        if (spx != 0x002266aaul) {
            fprintf(stderr, "FAIL: uncovered lower-Z sibling retained stale pixel 0x%06lx (expected 0x2266aa)\n", spx);
            exit(1);
        }
    }

    write_stage_file(sync_dir, "resize_burst.verified");

    /* Verify unfocused hover-wheel scrolling on both:
     * 1) XmAUTOMATIC ScrolledWindow whose DrawingArea child wipes/overrides
     *    translations (<BtnDown>/<BtnUp>: DrawingAreaInput()), and
     * 2) XmAPPLICATION_DEFINED ScrolledWindow with a custom ScrollBar,
     * while keyboard focus stays on tf (XmEXPLICIT). */
    XtVaSetValues(drop_lbl, XmNbottomAttachment, XmATTACH_NONE, XmNheight, 44, NULL);

    Widget sw_auto = XtVaCreateManagedWidget(
        "swAuto", xmScrolledWindowWidgetClass, form,
        XmNscrollingPolicy, XmAUTOMATIC,
        XmNtopAttachment, XmATTACH_FORM, XmNtopOffset, 170,
        XmNleftAttachment, XmATTACH_FORM, XmNleftOffset, 12,
        XmNwidth, 260, XmNheight, 180,
        NULL);
    Widget da_auto = XtVaCreateManagedWidget(
        "daAuto", xmDrawingAreaWidgetClass, sw_auto,
        XmNwidth, 220, XmNheight, 640,
        NULL);
    XtUninstallTranslations(da_auto);
    XtOverrideTranslations(
        da_auto,
        XtParseTranslationTable("<BtnDown>: DrawingAreaInput()\n<BtnUp>: DrawingAreaInput()"));

    Widget sw_app = XtVaCreateManagedWidget(
        "swApp", xmScrolledWindowWidgetClass, form,
        XmNscrollingPolicy, XmAPPLICATION_DEFINED,
        XmNvisualPolicy, XmVARIABLE,
        XmNtopAttachment, XmATTACH_FORM, XmNtopOffset, 170,
        XmNleftAttachment, XmATTACH_FORM, XmNleftOffset, 310,
        XmNwidth, 260, XmNheight, 180,
        NULL);
    Widget sb_app = XtVaCreateManagedWidget(
        "sbApp", xmScrollBarWidgetClass, sw_app,
        XmNorientation, XmVERTICAL,
        XmNminimum, 0, XmNmaximum, 200,
        XmNsliderSize, 40, XmNincrement, 10, XmNpageIncrement, 40,
        XmNvalue, 0,
        NULL);
    Widget da_app = XtVaCreateManagedWidget(
        "daApp", xmDrawingAreaWidgetClass, sw_app,
        XmNwidth, 220, XmNheight, 170,
        NULL);
    XmScrolledWindowSetAreas(sw_app, NULL, sb_app, da_app);

    XmProcessTraversal(tf, XmTRAVERSE_CURRENT);
    pump_xt_ms(app, dpy, 200);
    write_stage_file(sync_dir, "wheel_test.ready");
    wait_for_stage_file(app, dpy, sync_dir, "wheel_subnotch.sent", 5000);
    pump_xt_ms(app, dpy, 220);

    Widget sb_auto = NULL;
    XtVaGetValues(sw_auto, XmNverticalScrollBar, &sb_auto, NULL);
    int subnotch_val = 0;
    if (sb_auto)
        XtVaGetValues(sb_auto, XmNvalue, &subnotch_val, NULL);
    if (subnotch_val <= 0 || subnotch_val >= 30) {
        fprintf(stderr, "FAIL: sub-notch smooth scroll expected 1..29 px, got %d\n", subnotch_val);
        exit(1);
    }
    write_stage_file(sync_dir, "wheel_subnotch.verified");

    wait_for_stage_file(app, dpy, sync_dir, "wheel_auto.sent", 5000);
    /* Sample intermediate glide frames on sw_auto to verify smooth multi-frame interpolation */
    int distinct_auto_frames = 0, last_sampled_auto = subnotch_val;
    for (int f = 0; f < 22; ++f) {
        pump_xt_ms(app, dpy, 12);
        int cur_auto = 0;
        if (sb_auto)
            XtVaGetValues(sb_auto, XmNvalue, &cur_auto, NULL);
        if (cur_auto != last_sampled_auto) {
            distinct_auto_frames++;
            last_sampled_auto = cur_auto;
        }
    }
    int auto_val = 0, app_val = 0;
    if (sb_auto)
        XtVaGetValues(sb_auto, XmNvalue, &auto_val, NULL);
    if (auto_val <= subnotch_val + 60 || distinct_auto_frames < 2) {
        fprintf(stderr, "FAIL: unfocused XmAUTOMATIC smooth wheel failed (val=%d frames=%d)\n",
                auto_val, distinct_auto_frames);
        exit(1);
    }
    write_stage_file(sync_dir, "wheel_auto.verified");

    wait_for_stage_file(app, dpy, sync_dir, "wheel_test.sent", 5000);
    pump_xt_ms(app, dpy, 260);
    XtVaGetValues(sb_app, XmNvalue, &app_val, NULL);
    if (app_val != 60) {
        fprintf(stderr, "FAIL: unfocused XmAPPLICATION_DEFINED wheel expected 60, got %d\n", app_val);
        exit(1);
    }
    write_stage_file(sync_dir, "wheel_mid.verified");

    /* Verify rapid continuous scrolling all the way to the end (160) and back to start (0) */
    wait_for_stage_file(app, dpy, sync_dir, "wheel_to_end.sent", 5000);
    pump_xt_ms(app, dpy, 300);
    int app_end = 0;
    XtVaGetValues(sb_app, XmNvalue, &app_end, NULL);
    if (app_end != 160) {
        fprintf(stderr, "FAIL: continuous scroll to end expected 160, got %d\n", app_end);
        exit(1);
    }
    write_stage_file(sync_dir, "wheel_to_end.verified");

    wait_for_stage_file(app, dpy, sync_dir, "wheel_to_start.sent", 5000);
    pump_xt_ms(app, dpy, 300);
    int app_start = -1;
    XtVaGetValues(sb_app, XmNvalue, &app_start, NULL);
    if (app_start != 0) {
        fprintf(stderr, "FAIL: continuous scroll back to start expected 0, got %d\n", app_start);
        exit(1);
    }
    if (XmGetFocusWidget(shell) != tf) {
        fail_msg("hover mouse-wheel unexpectedly stole keyboard focus from XmTextField");
    }
    write_stage_file(sync_dir, "wheel_test.verified");

    /* Verify MenuBar Button1 press-drag into an xdg_popup pulldown activates the item
     * even when Wayland's implicit button grab keeps wl_pointer on the parent toplevel. */
    {
        Widget mb = XmCreateMenuBar(form, "dragMenuBar", NULL, 0);
        XtVaSetValues(mb,
                      XmNtopAttachment, XmATTACH_FORM, XmNtopOffset, 0,
                      XmNleftAttachment, XmATTACH_FORM, XmNleftOffset, 0,
                      NULL);
        Widget pdm = XmCreatePulldownMenu(mb, "dragPulldown", NULL, 0);
        Widget pb1 = XtVaCreateManagedWidget("First Action", xmPushButtonWidgetClass, pdm, NULL);
        Widget pb2 = XtVaCreateManagedWidget("Second Action", xmPushButtonWidgetClass, pdm, NULL);
        (void)pb1;
        XtAddCallback(pb2, XmNactivateCallback, menu_drag_activate_cb, NULL);
        Widget cb = XtVaCreateManagedWidget(
            "Menu", xmCascadeButtonWidgetClass, mb,
            XmNsubMenuId, pdm,
            NULL);
        XtManageChild(mb);
        XRaiseWindow(dpy, XtWindow(mb));
        pump_xt_ms(app, dpy, 160);

        Position cb_x = 0, cb_y = 0;
        Dimension cb_w = 0, cb_h = 0, mb_h = 0;
        XtVaGetValues(cb, XmNx, &cb_x, XmNy, &cb_y, XmNwidth, &cb_w, XmNheight, &cb_h, NULL);
        XtVaGetValues(mb, XmNheight, &mb_h, NULL);
        Window child_ret = None;
        int mx = 0, my = 0;
        XTranslateCoordinates(dpy, XtWindow(mb), XtWindow(shell),
                              (int)cb_x + (int)cb_w / 2,
                              (int)cb_y + (int)cb_h / 2,
                              &mx, &my, &child_ret);
        int drag_y = my + (int)mb_h / 2 + 34;
        char cpath[512];
        snprintf(cpath, sizeof(cpath), "%s/menu_drag.coords", sync_dir);
        FILE *cf = fopen(cpath, "w");
        if (cf) {
            fprintf(cf, "%d %d %d\n", mx, my, drag_y);
            fclose(cf);
        }
        write_stage_file(sync_dir, "menu_drag.ready");
        wait_for_stage_file(app, dpy, sync_dir, "menu_drag.sent", 5000);
        pump_xt_ms(app, dpy, 260);
        if (!g_menu_drag_activated) {
            fail_msg("MenuBar press-drag into xdg_popup pulldown did not activate target item");
        }
    }

    /* Verify xdg_activation_v1:
     *  1) initial XDG_ACTIVATION_TOKEN="startup-tok-initial-01" activated on first commit,
     *  2) XmWaylandRequestActivationToken mints token with user input serial + surface + app_id,
     *  3) X11 _NET_ACTIVE_WINDOW ClientMessage triggers self-activation via xdg_activation_v1. */
    {
        char *minted = NULL;
        if (!XmWaylandRequestActivationToken(dpy, XtWindow(shell), "org.cde.dtpad", &minted) ||
            !minted || strncmp(minted, "mini-act-tok-", 13) != 0) {
            fail_msg("XmWaylandRequestActivationToken did not mint expected mini-act-tok-*");
        }
        XtFree(minted);

        char apath[512];
        snprintf(apath, sizeof(apath), "%s/act_state.txt", sync_dir);
        {
            FILE *af1 = fopen(apath, "r");
            if (!af1)
                fail_msg("mini-compositor did not write act_state.txt after XmWaylandRequestActivationToken");
            char abuf1[1024] = {0};
            size_t an1 = fread(abuf1, 1, sizeof(abuf1) - 1, af1);
            fclose(af1);
            abuf1[an1] = '\0';
            if (!strstr(abuf1, "calls=1\n") ||
                !strstr(abuf1, "first=startup-tok-initial-01\n") ||
                !strstr(abuf1, "serial=802\n") ||
                !strstr(abuf1, "has_surf=1\n") ||
                !strstr(abuf1, "app_id=org.cde.dtpad\n")) {
                fprintf(stderr, "FAIL: unexpected act_state.txt after token mint:\n%s\n", abuf1);
                exit(1);
            }
        }

        Atom a_net_active = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", False);
        XEvent aev;
        memset(&aev, 0, sizeof(aev));
        aev.xclient.type = ClientMessage;
        aev.xclient.window = XtWindow(shell);
        aev.xclient.message_type = a_net_active;
        aev.xclient.format = 32;
        aev.xclient.data.l[0] = 1; /* application request */
        aev.xclient.data.l[1] = CurrentTime;
        XSendEvent(dpy, DefaultRootWindow(dpy), False,
                   SubstructureRedirectMask | SubstructureNotifyMask, &aev);
        char abuf[1024] = {0};
        uint64_t act_deadline = mono_ms() + 2500;
        while (mono_ms() < act_deadline) {
            pump_xt_ms(app, dpy, 40);
            FILE *af = fopen(apath, "r");
            if (af) {
                size_t an = fread(abuf, 1, sizeof(abuf) - 1, af);
                fclose(af);
                abuf[an] = '\0';
                if (strstr(abuf, "calls=2\n"))
                    break;
            }
        }
        if (!strstr(abuf, "calls=2\n") ||
            !strstr(abuf, "first=startup-tok-initial-01\n") ||
            !strstr(abuf, "last=mini-act-tok-2\n")) {
            fprintf(stderr, "FAIL: unexpected act_state.txt after _NET_ACTIVE_WINDOW:\n%s\n", abuf);
            exit(1);
        }
    }

    /* Verify tight pixman_region32_t partial damage + multi-slot buffer-age replay:
     *  1) Two distant 8x8 updates in one frame emit rects=2, area=128 (not 55,936 bounding box),
     *  2) Rotating through 3 held wl_shm ring slots across 4 frames replays missed earlier
     *     disjoint rectangles onto the recycled slot while emitting area=64 on frame 4. */
    {
        int saved_blink = 500;
        XtVaGetValues(tf, XmNblinkRate, &saved_blink, NULL);
        XtVaSetValues(tf, XmNblinkRate, 0, NULL);
        pump_xt_ms(app, dpy, 80);
        write_stage_file(sync_dir, "dmg_ring.active");
        pump_xt_ms(app, dpy, 40);

        XGCValues gcv;
        memset(&gcv, 0, sizeof(gcv));
        gcv.subwindow_mode = IncludeInferiors;
        GC dgc = XCreateGC(dpy, XtWindow(shell), GCSubwindowMode, &gcv);

        XSetForeground(dpy, dgc, 0x00e01020ul);
        XFillRectangle(dpy, XtWindow(shell), dgc, 4, 4, 8, 8);
        XSetForeground(dpy, dgc, 0x00f0c010ul);
        XFillRectangle(dpy, XtWindow(shell), dgc, 300, 180, 8, 8);
        XSync(dpy, False);
        char dpath[512];
        snprintf(dpath, sizeof(dpath), "%s/dmg_state.txt", sync_dir);
        {
            char dbuf[1024] = {0};
            uint64_t dl = mono_ms() + 2500;
            while (mono_ms() < dl) {
                struct timespec ts = {0, 10 * 1000 * 1000L};
                nanosleep(&ts, NULL);
                FILE *df = fopen(dpath, "r");
                if (df) {
                    size_t dn = fread(dbuf, 1, sizeof(dbuf) - 1, df);
                    fclose(df);
                    dbuf[dn] = '\0';
                    if (strstr(dbuf, "rects=2\n") && strstr(dbuf, "p11=0xf0c010\n"))
                        break;
                }
            }
            if (!strstr(dbuf, "rects=2\n") ||
                !strstr(dbuf, "area=128\n") ||
                !strstr(dbuf, "p00=0xe01020\n") ||
                !strstr(dbuf, "p11=0xf0c010\n")) {
                fprintf(stderr, "FAIL: unexpected disjoint partial-damage state:\n%s\n", dbuf);
                exit(1);
            }
        }

        const struct { int x, y; unsigned long px; const char *expect; } ring_steps[4] = {
            {   4,   4, 0x00aa1122ul, "p00=0xaa1122\n" },
            { 300,   4, 0x0011bb33ul, "p10=0x11bb33\n" },
            {   4, 180, 0x002244ccul, "p01=0x2244cc\n" },
            { 300, 180, 0x00ddcc11ul, "p11=0xddcc11\n" },
        };
        for (int s = 0; s < 4; ++s) {
            XSetForeground(dpy, dgc, ring_steps[s].px);
            XFillRectangle(dpy, XtWindow(shell), dgc, ring_steps[s].x, ring_steps[s].y, 8, 8);
            XSync(dpy, False);
            uint64_t dl = mono_ms() + 2500;
            while (mono_ms() < dl) {
                struct timespec ts = {0, 10 * 1000 * 1000L};
                nanosleep(&ts, NULL);
                FILE *df = fopen(dpath, "r");
                if (df) {
                    char sbuf[1024] = {0};
                    size_t sn = fread(sbuf, 1, sizeof(sbuf) - 1, df);
                    fclose(df);
                    sbuf[sn] = '\0';
                    if (strstr(sbuf, ring_steps[s].expect))
                        break;
                }
            }
        }

        {
            FILE *df = fopen(dpath, "r");
            if (!df)
                fail_msg("mini-compositor did not update dmg_state.txt after 4-slot ring replay");
            char dbuf[1024] = {0};
            size_t dn = fread(dbuf, 1, sizeof(dbuf) - 1, df);
            fclose(df);
            dbuf[dn] = '\0';
            if (!strstr(dbuf, "rects=1\n") ||
                !strstr(dbuf, "area=64\n") ||
                !strstr(dbuf, "p00=0xaa1122\n") ||
                !strstr(dbuf, "p10=0x11bb33\n") ||
                !strstr(dbuf, "p01=0x2244cc\n") ||
                !strstr(dbuf, "p11=0xddcc11\n")) {
                fprintf(stderr, "FAIL: unexpected multi-slot buffer-age replay state:\n%s\n", dbuf);
                exit(1);
            }
        }

        XFreeGC(dpy, dgc);
        char dr_flag[512];
        snprintf(dr_flag, sizeof(dr_flag), "%s/dmg_ring.active", sync_dir);
        unlink(dr_flag);
        XtVaSetValues(tf, XmNblinkRate, saved_blink, NULL);
    }

    /* Verify wp_cursor_shape_v1 + custom bitmap cursor + wl_touch (1-finger tap & 2-finger pan):
     *  1) XC_xterm -> WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_TEXT, XC_hand2 -> POINTER,
     *  2) XCreatePixmapCursor -> custom wl_pointer.set_cursor upload,
     *  3) 1-finger wl_touch tap activates PushButton and updates xdg_activation_v1 serial,
     *  4) 2-finger wl_touch upward pan scrolls sw_auto smoothly without false button activation. */
    int touch_pan_val = 0;
    {
        Widget touch_btn = XtVaCreateManagedWidget(
            "touchBtn", xmPushButtonWidgetClass, form,
            XmNtopAttachment, XmATTACH_FORM, XmNtopOffset, 118,
            XmNleftAttachment, XmATTACH_FORM, XmNleftOffset, 320,
            XmNwidth, 160, XmNheight, 36,
            NULL);
        XtAddCallback(touch_btn, XmNactivateCallback, touch_btn_activate_cb, NULL);
        XRaiseWindow(dpy, XtWindow(touch_btn));

        Cursor cur_text = XCreateFontCursor(dpy, XC_xterm);
        Cursor cur_hand = XCreateFontCursor(dpy, XC_hand2);
        Pixmap csrc = XCreatePixmap(dpy, DefaultRootWindow(dpy), 8, 8, 1);
        Pixmap cmsk = XCreatePixmap(dpy, DefaultRootWindow(dpy), 8, 8, 1);
        GC cgc = XCreateGC(dpy, csrc, 0, NULL);
        XSetForeground(dpy, cgc, 1);
        XFillRectangle(dpy, csrc, cgc, 0, 0, 8, 8);
        XFillRectangle(dpy, cmsk, cgc, 0, 0, 8, 8);
        XFreeGC(dpy, cgc);
        XColor fg_c = { .red = 65535, .green = 0, .blue = 0 };
        XColor bg_c = { .red = 0, .green = 0, .blue = 0 };
        Cursor cur_bmp = XCreatePixmapCursor(dpy, csrc, cmsk, &fg_c, &bg_c, 2, 2);
        XFreePixmap(dpy, csrc);
        XFreePixmap(dpy, cmsk);

        XDefineCursor(dpy, XtWindow(tf), cur_text);
        XDefineCursor(dpy, XtWindow(touch_btn), cur_hand);
        XDefineCursor(dpy, XtWindow(da_auto), cur_bmp);

        if (sb_auto)
            XmScrollBarSetValues(sb_auto, 0, 0, 0, 0, True);
        pump_xt_ms(app, dpy, 120);

        Window child_ret = None;
        Dimension tf_w = 0, tf_h = 0, tb_w = 0, tb_h = 0, sw_w = 0, sw_h = 0;
        XtVaGetValues(tf, XmNwidth, &tf_w, XmNheight, &tf_h, NULL);
        XtVaGetValues(touch_btn, XmNwidth, &tb_w, XmNheight, &tb_h, NULL);
        XtVaGetValues(sw_auto, XmNwidth, &sw_w, XmNheight, &sw_h, NULL);
        int tf_x = 0, tf_y = 0, btn_x = 0, btn_y = 0, pan_x = 0, pan_y = 0;
        XTranslateCoordinates(dpy, XtWindow(tf), XtWindow(shell),
                              (int)tf_w / 2, (int)tf_h / 2, &tf_x, &tf_y, &child_ret);
        XTranslateCoordinates(dpy, XtWindow(touch_btn), XtWindow(shell),
                              (int)tb_w / 2, (int)tb_h / 2, &btn_x, &btn_y, &child_ret);
        XTranslateCoordinates(dpy, XtWindow(sw_auto), XtWindow(shell),
                              (int)sw_w / 3, (int)sw_h / 2, &pan_x, &pan_y, &child_ret);

        char ctpath[512];
        snprintf(ctpath, sizeof(ctpath), "%s/cursor_touch.coords", sync_dir);
        FILE *ctf = fopen(ctpath, "w");
        if (ctf) {
            fprintf(ctf, "%d %d %d %d %d %d\n", tf_x, tf_y, btn_x, btn_y, pan_x, pan_y);
            fclose(ctf);
        }
        write_stage_file(sync_dir, "cursor_touch.ready");
        wait_for_stage_file(app, dpy, sync_dir, "cursor_touch.sent", 5000);
        pump_xt_ms(app, dpy, 260);

        char cspath[512];
        snprintf(cspath, sizeof(cspath), "%s/cursor_state.txt", sync_dir);
        FILE *csf = fopen(cspath, "r");
        if (!csf)
            fail_msg("mini-compositor did not write cursor_state.txt");
        char csbuf[512] = {0};
        size_t csn = fread(csbuf, 1, sizeof(csbuf) - 1, csf);
        fclose(csf);
        csbuf[csn] = '\0';
        if (!strstr(csbuf, "seen_text=1\n") ||
            !strstr(csbuf, "seen_pointer=1\n") ||
            strstr(csbuf, "custom_calls=0\n") != NULL) {
            fprintf(stderr, "FAIL: unexpected cursor_state.txt:\n%s\n", csbuf);
            exit(1);
        }
        if (g_touch_btn_clicks != 1) {
            fprintf(stderr, "FAIL: expected 1-finger wl_touch tap clicks=1, got %d\n", g_touch_btn_clicks);
            exit(1);
        }
        if (sb_auto)
            XtVaGetValues(sb_auto, XmNvalue, &touch_pan_val, NULL);
        if (touch_pan_val < 30) {
            fprintf(stderr, "FAIL: 2-finger wl_touch pan expected >= 30px scroll, got %d\n", touch_pan_val);
            exit(1);
        }
        char *touch_tok = NULL;
        if (!XmWaylandRequestActivationToken(dpy, XtWindow(shell), "org.cde.touch", &touch_tok) || !touch_tok)
            fail_msg("XmWaylandRequestActivationToken after wl_touch failed");
        XtFree(touch_tok);
        char apath2[512];
        snprintf(apath2, sizeof(apath2), "%s/act_state.txt", sync_dir);
        FILE *af2 = fopen(apath2, "r");
        if (!af2)
            fail_msg("act_state.txt missing after wl_touch token mint");
        char abuf2[512] = {0};
        size_t an2 = fread(abuf2, 1, sizeof(abuf2) - 1, af2);
        fclose(af2);
        abuf2[an2] = '\0';
        if (!strstr(abuf2, "serial=906\n")) {
            fprintf(stderr, "FAIL: wl_touch did not update xdg_activation_v1 serial to 906:\n%s\n", abuf2);
            exit(1);
        }

        XFreeCursor(dpy, cur_bmp);
        XFreeCursor(dpy, cur_hand);
        XFreeCursor(dpy, cur_text);
    }

    /* Multi-output wl_surface.enter / wl_surface.leave straddle & transition verification */
    {
        double s_out = 0.0;
        write_stage_file(sync_dir, "multi_out.step1_req");
        wait_for_stage_file(app, dpy, sync_dir, "multi_out.step1_sent", 5000);
        pump_xt_ms(app, dpy, 80);
        if (!XmWaylandGetWidgetSurface(shell, NULL, NULL, NULL, NULL, NULL, &s_out) ||
            fabs(s_out - 1.0) > 0.05) {
            fprintf(stderr, "FAIL: straddling OUT-1(1x)+OUT-2(2x) prematurely jumped scale to %.2f\n", s_out);
            exit(1);
        }

        write_stage_file(sync_dir, "multi_out.step2_req");
        wait_for_stage_file(app, dpy, sync_dir, "multi_out.step2_sent", 5000);
        pump_xt_ms(app, dpy, 80);
        if (!XmWaylandGetWidgetSurface(shell, NULL, NULL, NULL, NULL, NULL, &s_out) ||
            fabs(s_out - 2.0) > 0.05) {
            fprintf(stderr, "FAIL: leaving OUT-1 onto OUT-2(2x) did not transition scale to 2.0 (got %.2f)\n", s_out);
            exit(1);
        }

        write_stage_file(sync_dir, "multi_out.step3_req");
        wait_for_stage_file(app, dpy, sync_dir, "multi_out.step3_sent", 5000);
        pump_xt_ms(app, dpy, 80);
        if (!XmWaylandGetWidgetSurface(shell, NULL, NULL, NULL, NULL, NULL, &s_out) ||
            fabs(s_out - 2.0) > 0.05) {
            fprintf(stderr, "FAIL: transient touch+leave of OUT-1 lost OUT-2(2x) scale (got %.2f)\n", s_out);
            exit(1);
        }

        write_stage_file(sync_dir, "multi_out.step4_req");
        wait_for_stage_file(app, dpy, sync_dir, "multi_out.step4_sent", 5000);
        pump_xt_ms(app, dpy, 80);
        if (!XmWaylandGetWidgetSurface(shell, NULL, NULL, NULL, NULL, NULL, &s_out) ||
            fabs(s_out - 1.0) > 0.05) {
            fprintf(stderr, "FAIL: returning onto OUT-1(1x) did not restore scale 1.0 (got %.2f)\n", s_out);
            exit(1);
        }
    }

    /* Verify zwp_linux_dmabuf_v1 v4 feedback + zero-copy subsurface import,
     * xdg_wm_dialog_v1 modal XmDialogShell lifecycle, wp_tearing_control_v1, and wp_fifo_v1 */
    {
        struct zwp_linux_dmabuf_v1 *dmabuf_h = NULL;
        unsigned int dmabuf_ver = 0;
        if (!XmWaylandGetDmabuf(dpy, &dmabuf_h, &dmabuf_ver) || !dmabuf_h || dmabuf_ver != 4u) {
            fprintf(stderr, "FAIL: XmWaylandGetDmabuf expected v4 handle, got ptr=%p ver=%u\n",
                    (void *)dmabuf_h, dmabuf_ver);
            exit(1);
        }
        if (!XmWaylandHasDmabufFormat(dpy, 0x34325241u /* ARGB8888 */, 0ULL))
            fail_msg("XmWaylandHasDmabufFormat failed for advertised ARGB8888+LINEAR");
        if (!XmWaylandHasDmabufFormat(dpy, 0x34325258u /* XRGB8888 */, UINT64_C(0x00ffffffffffffff)))
            fail_msg("XmWaylandHasDmabufFormat failed for advertised XRGB8888+MOD_INVALID");
        if (XmWaylandHasDmabufFormat(dpy, 0xdeadbeefu, 0ULL))
            fail_msg("XmWaylandHasDmabufFormat falsely accepted unadvertised format");

        /* Boundary & invalid-argument checks for XmWaylandImportDmabuf */
        struct wl_buffer *bad_buf = NULL;
        XmWaylandDmabufPlane bad_plane = { .fd = -1, .offset = 0, .stride = 256, .modifier = 0 };
        if (XmWaylandImportDmabuf(dpy, NULL, 1, 64, 48, 0x34325241u, 0, &bad_buf) ||
            XmWaylandImportDmabuf(dpy, &bad_plane, 0, 64, 48, 0x34325241u, 0, &bad_buf) ||
            XmWaylandImportDmabuf(dpy, &bad_plane, 5, 64, 48, 0x34325241u, 0, &bad_buf) ||
            XmWaylandImportDmabuf(dpy, &bad_plane, 1, 64, 48, 0x34325241u, 0, &bad_buf) ||
            XmWaylandImportDmabuf(dpy, &bad_plane, 1, 0, 48, 0x34325241u, 0, &bad_buf)) {
            fail_msg("XmWaylandImportDmabuf accepted invalid plane/dimension parameters");
        }

#ifdef HAVE_WAYLAND_CLIENT_TEST
        struct wl_display *wl_dpy = NULL;
        struct wl_compositor *wl_comp = NULL;
        struct wl_subcompositor *wl_subcomp = NULL;
        struct wl_surface *top_surf = NULL;
        int wx = 0, wy = 0, ww = 0, wh = 0;
        if (!XmWaylandGetDisplayHandles(dpy, &wl_dpy, &wl_comp, &wl_subcomp, NULL, NULL) ||
            !wl_dpy || !wl_comp || !wl_subcomp) {
            fail_msg("XmWaylandGetDisplayHandles missing subcompositor");
        }
        if (!XmWaylandGetWidgetSurface(da_auto, &top_surf, &wx, &wy, &ww, &wh, NULL) || !top_surf) {
            fail_msg("XmWaylandGetWidgetSurface failed for da_auto");
        }

        const int dm_w = 64, dm_h = 48, dm_stride = 64 * 4;
        const size_t dm_sz = (size_t)dm_stride * (size_t)dm_h;
        int dm_fd = memfd_create("test-subsurf-dmabuf", MFD_CLOEXEC);
        if (dm_fd < 0 || ftruncate(dm_fd, (off_t)dm_sz) != 0)
            fail_msg("memfd_create for DMA-BUF plane failed");
        uint32_t *dm_px = (uint32_t *)mmap(NULL, dm_sz, PROT_READ | PROT_WRITE, MAP_SHARED, dm_fd, 0);
        if (dm_px == MAP_FAILED)
            fail_msg("mmap for DMA-BUF plane failed");
        dm_px[0] = 0x11223344u;
        munmap(dm_px, dm_sz);

        XmWaylandLock(dpy);
        struct wl_surface *sub_wl_surf = wl_compositor_create_surface(wl_comp);
        struct wl_subsurface *sub_wl = wl_subcompositor_get_subsurface(wl_subcomp, sub_wl_surf, top_surf);
        wl_subsurface_set_desync(sub_wl);
        wl_subsurface_set_position(sub_wl, wx, wy);

        XmWaylandDmabufPlane plane = {
            .fd = dm_fd,
            .offset = 0,
            .stride = (uint32_t)dm_stride,
            .modifier = 0ULL,
        };
        struct wl_buffer *dm_buf = NULL;
        if (!XmWaylandImportDmabuf(dpy, &plane, 1, dm_w, dm_h, 0x34325241u, 0, &dm_buf) || !dm_buf)
            fail_msg("XmWaylandImportDmabuf failed for valid 64x48 ARGB8888 plane");

        if (!XmWaylandSetSurfaceTearingHint(dpy, sub_wl_surf, True) ||
            !XmWaylandSetSurfaceTearingHint(dpy, sub_wl_surf, False))
            fail_msg("XmWaylandSetSurfaceTearingHint failed on subsurface");
        if (!XmWaylandSetSurfaceFifo(dpy, sub_wl_surf, True, True))
            fail_msg("XmWaylandSetSurfaceFifo failed on subsurface");

        XmWaylandHdrMetadata hdr_meta = {
            .transfer_function = XM_WAYLAND_COLOR_TF_ST2084_PQ,
            .primaries = XM_WAYLAND_COLOR_PRIMARIES_BT2020,
            .has_mastering_display_primaries = True,
            .display_primaries_rx = 708000, .display_primaries_ry = 292000,
            .display_primaries_gx = 170000, .display_primaries_gy = 797000,
            .display_primaries_bx = 131000, .display_primaries_by = 46000,
            .white_point_x = 312700, .white_point_y = 329000,
            .has_mastering_luminance = True,
            .min_luminance_10000 = 50u,
            .max_luminance = 1000u,
            .max_cll = 1000u,
            .max_fall = 400u,
        };
        if (!XmWaylandSetSurfaceHdrMetadata(dpy, sub_wl_surf, &hdr_meta))
            fail_msg("XmWaylandSetSurfaceHdrMetadata failed on subsurface");
        /* Second identical call must deduplicate without creating a second creator */
        if (!XmWaylandSetSurfaceHdrMetadata(dpy, sub_wl_surf, &hdr_meta))
            fail_msg("XmWaylandSetSurfaceHdrMetadata duplicate call failed");

        wl_surface_attach(sub_wl_surf, dm_buf, 0, 0);
        wl_surface_damage_buffer(sub_wl_surf, 0, 0, dm_w, dm_h);
        wl_surface_commit(sub_wl_surf);
        wl_display_roundtrip(wl_dpy);
        wl_display_roundtrip(wl_dpy);

        if (!XmWaylandSetSurfaceHdrMetadata(dpy, sub_wl_surf, NULL))
            fail_msg("XmWaylandSetSurfaceHdrMetadata(NULL) unset failed");
        wl_surface_commit(sub_wl_surf);
        wl_display_roundtrip(wl_dpy);

        wl_buffer_destroy(dm_buf);
        XmWaylandReleaseSurfaceExtensions(dpy, sub_wl_surf);
        wl_subsurface_destroy(sub_wl);
        wl_surface_destroy(sub_wl_surf);
        wl_display_roundtrip(wl_dpy);
        XmWaylandUnlock(dpy);
        close(dm_fd);
#endif

        /* Modal XmDialogShell -> xdg_wm_dialog_v1 set_modal -> unset_modal -> destroy before xdg_toplevel */
        char pepath[512];
        snprintf(pepath, sizeof(pepath), "%s/proto_ext_state.txt", sync_dir);
        Arg dargs[4];
        int dn = 0;
        XtSetArg(dargs[dn], XmNdialogStyle, XmDIALOG_FULL_APPLICATION_MODAL); dn++;
        Widget modal_dlg = XmCreateInformationDialog(shell, (char *)"modalWaylandDlg", dargs, dn);
        XtManageChild(modal_dlg);
        for (uint64_t dl = mono_ms() + 2500; mono_ms() < dl; ) {
            pump_xt_ms(app, dpy, 40);
            FILE *pef = fopen(pepath, "r");
            if (pef) {
                char b[1024] = {0};
                size_t n = fread(b, 1, sizeof(b) - 1, pef);
                fclose(pef);
                b[n] = '\0';
                if (strstr(b, "modal_set=1\n"))
                    break;
            }
        }

        XtVaSetValues(modal_dlg, XmNdialogStyle, XmDIALOG_MODELESS, NULL);
        XSync(dpy, False);
        for (uint64_t dl = mono_ms() + 2500; mono_ms() < dl; ) {
            pump_xt_ms(app, dpy, 40);
            FILE *pef = fopen(pepath, "r");
            if (pef) {
                char b[1024] = {0};
                size_t n = fread(b, 1, sizeof(b) - 1, pef);
                fclose(pef);
                b[n] = '\0';
                if (strstr(b, "modal_unset=1\n"))
                    break;
            }
        }

        XtUnmanageChild(modal_dlg);
        XtDestroyWidget(XtParent(modal_dlg));
        XSync(dpy, False);
        for (uint64_t dl = mono_ms() + 2500; mono_ms() < dl; ) {
            pump_xt_ms(app, dpy, 40);
            FILE *pef = fopen(pepath, "r");
            if (pef) {
                char b[1024] = {0};
                size_t n = fread(b, 1, sizeof(b) - 1, pef);
                fclose(pef);
                b[n] = '\0';
                if (strstr(b, "dialog_destroyed_before_top=1\n"))
                    break;
            }
        }

        /* Client xdg_toplevel_icon_v1: non-square XmNiconPixmap -> square 1x+2x,
         * multi-size _NET_WM_ICON (48+96) + _MOTIF_XDG_ICON_NAME, then clear. */
        {
            Pixmap ipm = XCreatePixmap(dpy, XtWindow(shell), 36, 24, 24);
            XSetForeground(dpy, DefaultGC(dpy, DefaultScreen(dpy)), 0x2266ccUL);
            XFillRectangle(dpy, ipm, DefaultGC(dpy, DefaultScreen(dpy)), 0, 0, 36, 24);
            XtVaSetValues(shell, XmNiconPixmap, ipm, NULL);
            XSync(dpy, False);
            for (uint64_t dl = mono_ms() + 1500; mono_ms() < dl; ) {
                pump_xt_ms(app, dpy, 25);
                FILE *pef = fopen(pepath, "r");
                if (pef) {
                    char b[1536] = {0};
                    size_t n = fread(b, 1, sizeof(b) - 1, pef);
                    fclose(pef);
                    b[n] = '\0';
                    if (strstr(b, "icon_1x=36\n") && strstr(b, "icon_2x=72\n"))
                        break;
                }
            }

            Atom a_net_ico = XInternAtom(dpy, "_NET_WM_ICON", False);
            Atom a_xdg_inm = XInternAtom(dpy, "_MOTIF_XDG_ICON_NAME", False);
            size_t cnt48 = 48u * 48u, cnt96 = 96u * 96u;
            size_t nwords = 2u + cnt48 + 2u + cnt96;
            unsigned long *ico_words = (unsigned long *)calloc(nwords, sizeof(unsigned long));
            if (!ico_words) fail_msg("calloc _NET_WM_ICON failed");
            ico_words[0] = 48UL; ico_words[1] = 48UL;
            for (size_t i = 0; i < cnt48; ++i) ico_words[2u + i] = 0xff3388ddUL;
            ico_words[2u + cnt48] = 96UL; ico_words[3u + cnt48] = 96UL;
            for (size_t i = 0; i < cnt96; ++i) ico_words[4u + cnt48 + i] = 0xff3388ddUL;
            XChangeProperty(dpy, XtWindow(shell), a_xdg_inm, XA_STRING, 8, PropModeReplace,
                            (const unsigned char *)"ck-calc", 7);
            XChangeProperty(dpy, XtWindow(shell), a_net_ico, XA_CARDINAL, 32, PropModeReplace,
                            (const unsigned char *)ico_words, (int)nwords);
            free(ico_words);
            XSync(dpy, False);
            for (uint64_t dl = mono_ms() + 1500; mono_ms() < dl; ) {
                pump_xt_ms(app, dpy, 25);
                FILE *pef = fopen(pepath, "r");
                if (pef) {
                    char b[1536] = {0};
                    size_t n = fread(b, 1, sizeof(b) - 1, pef);
                    fclose(pef);
                    b[n] = '\0';
                    if (strstr(b, "icon_1x=48\n") && strstr(b, "icon_2x=96\n") &&
                        strstr(b, "icon_name=ck-calc\n"))
                        break;
                }
            }

            XtVaSetValues(shell, XmNiconPixmap, None, NULL);
            XDeleteProperty(dpy, XtWindow(shell), XA_WM_HINTS);
            XDeleteProperty(dpy, XtWindow(shell), a_net_ico);
            XDeleteProperty(dpy, XtWindow(shell), a_xdg_inm);
            XFreePixmap(dpy, ipm);
            XSync(dpy, False);
        }

        /* Also test X11 _MOTIF_WAYLAND_TEARING + _MOTIF_WAYLAND_FIFO properties on top-level shell */
        Atom a_tear = XInternAtom(dpy, "_MOTIF_WAYLAND_TEARING", False);
        Atom a_fifo = XInternAtom(dpy, "_MOTIF_WAYLAND_FIFO", False);
        unsigned long one_ul = 1UL, three_ul = 3UL;
        XChangeProperty(dpy, XtWindow(shell), a_tear, XA_CARDINAL, 32, PropModeReplace,
                        (const unsigned char *)&one_ul, 1);
        XChangeProperty(dpy, XtWindow(shell), a_fifo, XA_CARDINAL, 32, PropModeReplace,
                        (const unsigned char *)&three_ul, 1);
        XSync(dpy, False);
        char pebuf[2048] = {0};
        uint64_t pe_dl = mono_ms() + 2500;
        while (mono_ms() < pe_dl) {
            pump_xt_ms(app, dpy, 40);
            FILE *pef = fopen(pepath, "r");
            if (pef) {
                size_t pen = fread(pebuf, 1, sizeof(pebuf) - 1, pef);
                fclose(pef);
                pebuf[pen] = '\0';
                if (strstr(pebuf, "fifo_objs=2\n") && strstr(pebuf, "tearing_objs=2\n"))
                    break;
            }
        }
        if (!strstr(pebuf, "dmabuf_imports=1\n") ||
            !strstr(pebuf, "dmabuf_w=64\n") ||
            !strstr(pebuf, "dmabuf_h=48\n") ||
            !strstr(pebuf, "dmabuf_stride=256\n") ||
            !strstr(pebuf, "dmabuf_fmt=0x34325241\n") ||
            !strstr(pebuf, "dmabuf_px0=0x11223344\n") ||
            !strstr(pebuf, "subsurf_created=1\n") ||
            !strstr(pebuf, "top_parent_calls=1\n") ||
            !strstr(pebuf, "dialog_created=1\n") ||
            !strstr(pebuf, "modal_set=1\n") ||
            !strstr(pebuf, "modal_unset=1\n") ||
            !strstr(pebuf, "dialog_destroyed_before_top=1\n") ||
            !strstr(pebuf, "tearing_objs=2\n") ||
            !strstr(pebuf, "tearing_async=2\n") ||
            !strstr(pebuf, "tearing_vsync=1\n") ||
            !strstr(pebuf, "tearing_destroyed=1\n") ||
            !strstr(pebuf, "fifo_objs=2\n") ||
            !strstr(pebuf, "fifo_destroyed=1\n") ||
            !strstr(pebuf, "icon_1x=48\n") ||
            !strstr(pebuf, "icon_2x=96\n") ||
            !strstr(pebuf, "icon_name=ck-calc\n") ||
            !strstr(pebuf, "icon_clear=1\n") ||
            !strstr(pebuf, "cm_surfs=1\n") ||
            !strstr(pebuf, "cm_creators=1\n") ||
            !strstr(pebuf, "cm_sets=1\n") ||
            !strstr(pebuf, "cm_unsets=1\n") ||
            !strstr(pebuf, "cm_destroyed=1\n") ||
            !strstr(pebuf, "cm_tf=11\n") ||
            !strstr(pebuf, "cm_prim=6\n") ||
            !strstr(pebuf, "cm_max_lum=1000\n") ||
            !strstr(pebuf, "cm_max_cll=1000\n") ||
            !strstr(pebuf, "cm_max_fall=400\n")) {
            fprintf(stderr, "FAIL: unexpected proto_ext_state.txt:\n%s\n", pebuf);
            exit(1);
        }

        /* Verify queued transient RPC atoms in _XmWlIpcHandleReadable */
        {
            Atom a_disp_ipc = XInternAtom(dpy, "_DT_STYLE_DISPLAY_IPC", False);
            Atom a_wm_req = XInternAtom(dpy, "_DT_WM_REQUEST", False);
            XDeleteProperty(dpy, DefaultRootWindow(dpy), a_disp_ipc);
            XDeleteProperty(dpy, DefaultRootWindow(dpy), a_wm_req);
            XSync(dpy, False);
            write_stage_file(sync_dir, "ipc_queue.req");
            char sent_p[512];
            snprintf(sent_p, sizeof(sent_p), "%s/ipc_queue.sent", sync_dir);
            for (uint64_t dl = mono_ms() + 2000; mono_ms() < dl; ) {
                if (access(sent_p, F_OK) == 0)
                    break;
                pump_xt_ms(app, dpy, 20);
            }
            pump_xt_ms(app, dpy, 60);

            Atom act = None;
            int fmt = 0;
            unsigned long nitems = 0, rem = 0;
            unsigned char *pdata = NULL;
            const char *expect_disp = "set-vrr Virtual-1 1\nset-dpi Virtual-1 144\napply";
            if (XGetWindowProperty(dpy, DefaultRootWindow(dpy), a_disp_ipc, 0, 4096, True,
                                   AnyPropertyType, &act, &fmt, &nitems, &rem, &pdata) != Success ||
                !pdata || fmt != 8 || nitems != strlen(expect_disp) ||
                memcmp(pdata, expect_disp, nitems) != 0) {
                fprintf(stderr, "FAIL: queued _DT_STYLE_DISPLAY_IPC mismatch (n=%lu): '%s'\n",
                        nitems, pdata ? (const char *)pdata : "(null)");
                exit(1);
            }
            XFree(pdata);
            pdata = NULL;

            const char expect_req[] = "f.next_workspace\0f.prev_workspace";
            size_t expect_req_len = sizeof(expect_req) - 1u;
            if (XGetWindowProperty(dpy, DefaultRootWindow(dpy), a_wm_req, 0, 4096, True,
                                   AnyPropertyType, &act, &fmt, &nitems, &rem, &pdata) != Success ||
                !pdata || fmt != 8 || nitems != expect_req_len ||
                memcmp(pdata, expect_req, expect_req_len) != 0) {
                fprintf(stderr, "FAIL: queued _DT_WM_REQUEST mismatch (n=%lu, expected=%zu)\n",
                        nitems, expect_req_len);
                exit(1);
            }
            XFree(pdata);
        }

        /* Verify WL_POINTER_AXIS_SOURCE_FINGER + axis_stop kinetic fling coasting */
        if (sb_auto) {
            XmScrollBarSetValues(sb_auto, 0, 0, 0, 0, True);
            pump_xt_ms(app, dpy, 40);
            write_stage_file(sync_dir, "kinetic_flick.req");
            wait_for_stage_file(app, dpy, sync_dir, "kinetic_flick.sent", 3000);
            int val_at_stop = 0, val_after_coast = 0;
            pump_xt_ms(app, dpy, 15);
            XtVaGetValues(sb_auto, XmNvalue, &val_at_stop, NULL);
            pump_xt_ms(app, dpy, 260);
            XtVaGetValues(sb_auto, XmNvalue, &val_after_coast, NULL);
            /* Direct finger input is 37.5px = 2.5 notches (~140 px); kinetic coasting
             * after axis_stop must advance noticeably beyond both val_at_stop and 155 px. */
            if (val_after_coast <= val_at_stop || val_after_coast < 160) {
                fprintf(stderr, "FAIL: kinetic fling after axis_stop did not coast (at_stop=%d after=%d)\n",
                        val_at_stop, val_after_coast);
                exit(1);
            }
        }
    }

    /* Verify disconnected helper Display connections reap their XID namespace
     * cleanly so subsequent XOpenDisplay() connections reusing the client slot
     * never trigger BadIDChoice on DefaultGC / CreateWindow / CreatePixmap. */
    {
        Display *probe1 = XOpenDisplay(NULL);
        if (!probe1)
            fail_msg("probe1 XOpenDisplay failed");
        Window pw1 = XCreateSimpleWindow(probe1, DefaultRootWindow(probe1), 0, 0, 16, 16, 0, 0, 0);
        Pixmap pm1 = XCreatePixmap(probe1, DefaultRootWindow(probe1), 16, 16, 24);
        XGCValues gcv = {0};
        GC gc1 = XCreateGC(probe1, DefaultRootWindow(probe1), 0, &gcv);
        XFillRectangle(probe1, pm1, DefaultGC(probe1, DefaultScreen(probe1)), 0, 0, 16, 16);
        (void)pw1;
        (void)gc1;
        XSync(probe1, False);
        XCloseDisplay(probe1);
        pump_xt_ms(app, dpy, 20);

        Display *probe2 = XOpenDisplay(NULL);
        if (!probe2)
            fail_msg("probe2 XOpenDisplay failed");
        Window pw2 = XCreateSimpleWindow(probe2, DefaultRootWindow(probe2), 0, 0, 16, 16, 0, 0, 0);
        Pixmap pm2 = XCreatePixmap(probe2, DefaultRootWindow(probe2), 16, 16, 24);
        GC gc2 = XCreateGC(probe2, DefaultRootWindow(probe2), 0, &gcv);
        XFillRectangle(probe2, pm2, DefaultGC(probe2, DefaultScreen(probe2)), 0, 0, 16, 16);
        XFillRectangle(probe2, pm2, gc2, 2, 2, 8, 8);
        XSync(probe2, False);
        XFreeGC(probe2, gc2);
        XFreePixmap(probe2, pm2);
        XDestroyWindow(probe2, pw2);
        XCloseDisplay(probe2);

        /* Verify SetCloseDownMode(RetainPermanent) preserves Motif drag-helper
         * windows across XCloseDisplay() and allocates a fresh non-colliding
         * resource_base to subsequent client connections. */
        Display *probe_ret = XOpenDisplay(NULL);
        if (!probe_ret)
            fail_msg("probe_ret XOpenDisplay failed");
        XSetCloseDownMode(probe_ret, RetainPermanent);
        Window retained_win = XCreateSimpleWindow(
            probe_ret, DefaultRootWindow(probe_ret), -50, -50, 8, 8, 0, 0, 0);
        XSync(probe_ret, False);
        XCloseDisplay(probe_ret);
        pump_xt_ms(app, dpy, 20);

        XWindowAttributes rw_attr = {0};
        if (!XGetWindowAttributes(dpy, retained_win, &rw_attr) || rw_attr.width != 8)
            fail_msg("RetainPermanent window was prematurely destroyed on XCloseDisplay");

        Display *probe3 = XOpenDisplay(NULL);
        if (!probe3)
            fail_msg("probe3 XOpenDisplay failed");
        Window pw3 = XCreateSimpleWindow(probe3, DefaultRootWindow(probe3), 0, 0, 12, 12, 0, 0, 0);
        if (((pw3 ^ retained_win) & ~0x001fffffUL) == 0)
            fail_msg("probe3 collided with RetainPermanent resource_base");
        XSync(probe3, False);
        XDestroyWindow(probe3, pw3);
        XCloseDisplay(probe3);

        XKillClient(dpy, retained_win);
        XSync(dpy, False);

        /* Verify XmWaylandSetSurfaceHdrMetadata rejects malformed luminance
         * (min_lum >= max_lum * 10000) without posting a Wayland protocol error. */
        struct wl_surface *top_surf_chk = NULL;
        if (XmWaylandGetWidgetSurface(shell, &top_surf_chk, NULL, NULL, NULL, NULL, NULL) &&
            top_surf_chk) {
            XmWaylandHdrMetadata bad_hdr;
            memset(&bad_hdr, 0, sizeof(bad_hdr));
            bad_hdr.transfer_function = XM_WAYLAND_COLOR_TF_ST2084_PQ;
            bad_hdr.primaries = XM_WAYLAND_COLOR_PRIMARIES_BT2020;
            bad_hdr.has_mastering_luminance = True;
            bad_hdr.min_luminance_10000 = 5000000u; /* 500 cd/m^2 */
            bad_hdr.max_luminance = 100u;           /* 100 cd/m^2 <= min -> invalid */
            XmWaylandLock(dpy);
            Boolean bad_ok = XmWaylandSetSurfaceHdrMetadata(dpy, top_surf_chk, &bad_hdr);
            XmWaylandUnlock(dpy);
            if (bad_ok)
                fail_msg("XmWaylandSetSurfaceHdrMetadata accepted invalid min>=max mastering luminance");
        }
    }

    XtDestroyWidget(shell);
    XtCloseDisplay(dpy);
    XtDestroyApplicationContext(app);
    write_stage_file(sync_dir, "menu_drag.verified");
    printf("PASS ime-dnd-clipboard-resize-wheel-menudrag-check (ime='日本語!' dnd='file:///wayland/dropped-item.txt' clipboard=OK resize_dispatches=%d/40 wheel_subnotch=%d wheel_auto=%d[frames=%d] wheel_app=0->%d->%d->%d menu_drag=OK cursor_shape=OK touch_pan=%d multi_out=1x->2x->1x)\n",
           g_resize_dispatches, subnotch_val, auto_val, distinct_auto_frames, app_val, app_end, app_start, touch_pan_val);
    return 0;
}

int
main(int argc, char **argv)
{
    if (argc >= 3 && strcmp(argv[1], "--child-check") == 0)
        return run_child_check(argv[2]);
    if (argc >= 3 && strcmp(argv[1], "--clipboard-peer") == 0)
        return run_clipboard_peer(argv[2]);
    if (argc >= 3 && strcmp(argv[1], "--compositor-check") == 0)
        return run_compositor_check(argv[0], argv[2]);
    if (argc >= 3 && strcmp(argv[1], "--ime-dnd-check") == 0)
        return run_ime_dnd_check(argv[0], argv[2]);

    fprintf(stderr, "Usage: %s [--compositor-check|--ime-dnd-check|--clipboard-peer|--child-check] <arg>\n", argv[0]);
    return 2;
}
