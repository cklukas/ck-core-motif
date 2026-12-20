#include <Xm/XmAll.h>
#include <Xm/OverlayLayout.h>
#include <Xm/Accessible.h>
#include <Xm/Appearance.h>
#include <Xm/BulletinB.h>
#include <Xm/Label.h>
#include <Xm/PushB.h>
#include <Xm/PushBG.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "%s:%d: FAILED: %s\n", __FILE__, __LINE__, #cond); \
        return EXIT_FAILURE; \
    } \
    ++checks; \
} while (0)

typedef struct {
    unsigned count;
    Widget to_destroy;
} DestroyCtx;

static void on_destroy_target(Widget w, XtPointer client, XtPointer call)
{
    DestroyCtx *ctx = (DestroyCtx *)client;
    (void)w;
    (void)call;
    if (!ctx)
        return;
    ++ctx->count;
    if (ctx->to_destroy) {
        Widget t = ctx->to_destroy;
        ctx->to_destroy = NULL;
        XtDestroyWidget(t);
    }
}

static void pump(XtAppContext app, Display *dpy)
{
    XSync(dpy, False);
    for (int i = 0; i < 64 && XtAppPending(app); ++i)
        XtAppProcessEvent(app, XtIMAll);
    XSync(dpy, False);
}

static void get_rect(Widget w, Position *x, Position *y, Dimension *wd, Dimension *ht)
{
    XtVaGetValues(w, XmNx, x, XmNy, y, XmNwidth, wd, XmNheight, ht, NULL);
}

static void on_click_count(Widget w, XtPointer client, XtPointer call)
{
    unsigned *counter = (unsigned *)client;
    (void)w;
    (void)call;
    if (counter)
        ++(*counter);
}

static void click_overlay_point(Display *dpy, Widget ol, int x, int y)
{
    Position rx = 0, ry = 0;
    XEvent ev;

    XtTranslateCoords(ol, (Position)x, (Position)y, &rx, &ry);

    memset(&ev, 0, sizeof(ev));
    ev.xcrossing.type = EnterNotify;
    ev.xcrossing.display = dpy;
    ev.xcrossing.window = XtWindow(ol);
    ev.xcrossing.root = RootWindowOfScreen(XtScreen(ol));
    ev.xcrossing.same_screen = True;
    ev.xcrossing.x = x;
    ev.xcrossing.y = y;
    ev.xcrossing.x_root = rx;
    ev.xcrossing.y_root = ry;
    XtDispatchEvent(&ev);

    memset(&ev, 0, sizeof(ev));
    ev.xbutton.type = ButtonPress;
    ev.xbutton.display = dpy;
    ev.xbutton.window = XtWindow(ol);
    ev.xbutton.root = RootWindowOfScreen(XtScreen(ol));
    ev.xbutton.same_screen = True;
    ev.xbutton.button = Button1;
    ev.xbutton.x = x;
    ev.xbutton.y = y;
    ev.xbutton.x_root = rx;
    ev.xbutton.y_root = ry;
    ev.xbutton.time = CurrentTime;
    XtDispatchEvent(&ev);

    ev.xbutton.type = ButtonRelease;
    ev.xbutton.state = Button1Mask;
    XtDispatchEvent(&ev);
}

static int window_stack_index(Display *dpy, Window parent, Window target)
{
    Window root = None, p = None, *children = NULL;
    unsigned int n = 0;
    int idx = -1;
    if (!XQueryTree(dpy, parent, &root, &p, &children, &n))
        return -1;
    for (unsigned int i = 0; i < n; ++i) {
        if (children[i] == target) {
            idx = (int)i;
            break;
        }
    }
    if (children)
        XFree(children);
    return idx;
}

int main(int argc, char **argv)
{
    XtAppContext app;
    Widget shell, board;
    Display *dpy;

    shell = XtVaAppInitialize(&app, "OverlayLayoutTest", NULL, 0, &argc, argv,
                              NULL, XmNwidth, 640, XmNheight, 480, NULL);
    dpy = XtDisplay(shell);
    board = XmCreateBulletinBoard(shell, (char *)"board", NULL, 0);
    XtManageChild(board);

    /* 1. Null/wrong-class guards & creation APIs. */
    CHECK(!XmOverlayLayoutSetChildZOrder(NULL, board, 1));
    CHECK(!XmOverlayLayoutSetChildZOrder(board, board, 1));
    CHECK(XmOverlayLayoutGetChildZOrder(board, board) == 0);
    CHECK(!XmOverlayLayoutSetChildVisible(board, board, False));
    CHECK(XmOverlayLayoutHitTest(board, 10, 10) == NULL);
    XmOverlayLayoutRelayout(NULL);
    XmOverlayLayoutRelayout(board);

    {
        Widget o1 = XmCreateOverlayLayout(board, (char *)"o1", NULL, 0);
        Widget o2 = XmVaCreateOverlayLayout(board, (char *)"o2", NULL);
        Widget o3 = XmVaCreateManagedOverlayLayout(board, (char *)"o3", NULL);
        CHECK(o1 && XmIsOverlayLayout(o1));
        CHECK(o2 && XmIsOverlayLayout(o2));
        CHECK(o3 && XmIsOverlayLayout(o3));
        XtDestroyWidget(o1);
        XtDestroyWidget(o2);
        XtDestroyWidget(o3);
    }

    /* 2. Z-order stacking, alignment/fill, insets, X11 restack, hit-test & pass-through. */
    {
        Widget ol = XmVaCreateManagedOverlayLayout(
            board, (char *)"overlay",
            XmNx, 0, XmNy, 0, XmNwidth, 400, XmNheight, 260,
            NULL);
        /* Create overlay BEFORE base with higher z_order to prove z_order wins over creation order! */
        Widget top_btn = XtVaCreateManagedWidget(
            "topBtn", xmPushButtonWidgetClass, ol,
            XmNoverlayZOrder, 20,
            XmNoverlayHorizontalAlignment, XmOVERLAY_ALIGN_END,
            XmNoverlayVerticalAlignment, XmOVERLAY_ALIGN_START,
            XmNoverlayMarginRight, 12, XmNoverlayMarginTop, 10,
            XmNwidth, 90, XmNheight, 32,
            NULL);
        Widget base = XtVaCreateManagedWidget(
            "base", xmPushButtonWidgetClass, ol,
            XmNoverlayZOrder, 0,
            XmNoverlayHorizontalAlignment, XmOVERLAY_ALIGN_FILL,
            XmNoverlayVerticalAlignment, XmOVERLAY_ALIGN_FILL,
            NULL);
        Widget center_badge = XtVaCreateManagedWidget(
            "centerBadge", xmPushButtonGadgetClass, ol,
            XmNoverlayZOrder, 10,
            XmNoverlayHorizontalAlignment, XmOVERLAY_ALIGN_CENTER,
            XmNoverlayVerticalAlignment, XmOVERLAY_ALIGN_CENTER,
            XmNwidth, 100, XmNheight, 30,
            NULL);
        Position bx, by, tx, ty, cx, cy;
        Dimension bw, bh, tw, th, cw, ch;
        int idx_base, idx_top;

        XtRealizeWidget(shell);
        pump(app, dpy);

        get_rect(base, &bx, &by, &bw, &bh);
        get_rect(top_btn, &tx, &ty, &tw, &th);
        get_rect(center_badge, &cx, &cy, &cw, &ch);
        CHECK(bx == 0 && by == 0 && bw == 400 && bh == 260);
        CHECK(tx == 298 && ty == 10 && tw == 90 && th == 32);
        CHECK(cx == 150 && cy == 115 && cw == 100 && ch == 30);

        /* XQueryTree returns children bottom-to-top: higher z_order MUST have larger index. */
        idx_base = window_stack_index(dpy, XtWindow(ol), XtWindow(base));
        idx_top = window_stack_index(dpy, XtWindow(ol), XtWindow(top_btn));
        CHECK(idx_base >= 0 && idx_top > idx_base);

        /* Hit-testing matches top-most visible non-pass-through layer. */
        CHECK(XmOverlayLayoutHitTest(ol, 310, 20) == top_btn);
        CHECK(XmOverlayLayoutHitTest(ol, 200, 130) == center_badge);
        CHECK(XmOverlayLayoutHitTest(ol, 20, 20) == base);

        /* Enable pass-through on top_btn: hit-test falls through to base! */
        XtVaSetValues(top_btn, XmNoverlayPassThrough, True, NULL);
        pump(app, dpy);
        CHECK(XmOverlayLayoutHitTest(ol, 310, 20) == base);

        /* Disable pass-through, then hide top_btn via visibility: falls through to base! */
        XtVaSetValues(top_btn, XmNoverlayPassThrough, False, NULL);
        pump(app, dpy);
        CHECK(XmOverlayLayoutHitTest(ol, 310, 20) == top_btn);
        CHECK(XmOverlayLayoutSetChildVisible(ol, top_btn, False));
        pump(app, dpy);
        CHECK(XmOverlayLayoutHitTest(ol, 310, 20) == base);
        CHECK(XmOverlayLayoutSetChildVisible(ol, top_btn, True));
        pump(app, dpy);

        /* Dynamic z-order swap: push top_btn behind base (z=-5)! */
        CHECK(XmOverlayLayoutSetChildZOrder(ol, top_btn, -5));
        CHECK(XmOverlayLayoutGetChildZOrder(ol, top_btn) == -5);
        pump(app, dpy);
        idx_base = window_stack_index(dpy, XtWindow(ol), XtWindow(base));
        idx_top = window_stack_index(dpy, XtWindow(ol), XtWindow(top_btn));
        CHECK(idx_base > idx_top);
        CHECK(XmOverlayLayoutHitTest(ol, 310, 20) == base);

        /* Restore top_btn above base, resize container and verify layout updates. */
        CHECK(XmOverlayLayoutSetChildZOrder(ol, top_btn, 30));
        XtVaSetValues(ol, XmNwidth, 500, XmNheight, 300, NULL);
        pump(app, dpy);
        get_rect(base, &bx, &by, &bw, &bh);
        get_rect(top_btn, &tx, &ty, &tw, &th);
        CHECK(bw == 500 && bh == 300);
        CHECK(tx == 398 && ty == 10);

        /* Xt QueryOnly does not mutate top_btn. */
        {
            XtWidgetGeometry qreq = {0}, qrep = {0};
            qreq.request_mode = CWWidth | XtCWQueryOnly;
            qreq.width = 120;
            CHECK(XtMakeGeometryRequest(top_btn, &qreq, &qrep) == XtGeometryYes);
            get_rect(top_btn, &tx, &ty, &tw, &th);
            CHECK(tw == 90);
        }

        /* Accessibility projection */
        {
            XmAccessibility *acc = XmAccessibilityCreate(shell, "OverlayTest");
            XmAccessibleId id = XmAccessibilityWidget(acc, ol);
            XmAccessibleInfo info;
            CHECK(id != XmACCESSIBLE_NONE);
            memset(&info, 0, sizeof(info));
            CHECK(XmAccessibilityQuery(acc, id, &info));
            CHECK(info.role == XmACCESSIBLE_PANEL);
            CHECK(info.name && strcmp(info.name, "Overlay layout") == 0);
            XmAccessibleInfoClear(&info);
            XmAccessibilityDestroy(acc);
        }

        /* Appearance profiles & DPI */
        {
            const XmAppearanceProfile profiles[] = {
                XmAPPEARANCE_MODERN_LIGHT, XmAPPEARANCE_HIGH_CONTRAST,
                XmAPPEARANCE_MODERN_DARK, XmAPPEARANCE_CLASSIC
            };
            for (size_t p = 0; p < sizeof(profiles) / sizeof(profiles[0]); ++p) {
                CHECK(XmApplyAppearanceProfile(dpy, profiles[p]));
                pump(app, dpy);
            }
            CHECK(XmSetDisplayScaleOverride(dpy, 1.5));
            pump(app, dpy);
            XmClearDisplayScaleOverride(dpy);
            pump(app, dpy);
        }

        XtDestroyWidget(ol);
    }

    /* 3. RTL mirroring: START aligns right with mirrored marginLeft, END aligns left. */
    {
        Widget rtl = XmVaCreateManagedOverlayLayout(
            board, (char *)"rtlOverlay",
            XmNx, 0, XmNy, 0, XmNwidth, 300, XmNheight, 120,
            XmNlayoutDirection, XmRIGHT_TO_LEFT, NULL);
        Widget start_w = XtVaCreateManagedWidget(
            "startW", xmPushButtonWidgetClass, rtl,
            XmNoverlayHorizontalAlignment, XmOVERLAY_ALIGN_START,
            XmNoverlayVerticalAlignment, XmOVERLAY_ALIGN_START,
            XmNoverlayMarginLeft, 10,
            XmNwidth, 60, XmNheight, 30, NULL);
        Widget end_w = XtVaCreateManagedWidget(
            "endW", xmPushButtonWidgetClass, rtl,
            XmNoverlayHorizontalAlignment, XmOVERLAY_ALIGN_END,
            XmNoverlayVerticalAlignment, XmOVERLAY_ALIGN_START,
            XmNoverlayMarginRight, 15,
            XmNwidth, 60, XmNheight, 30, NULL);
        Position sx, sy, ex, ey;
        Dimension sw, sh, ew, eh;
        pump(app, dpy);
        get_rect(start_w, &sx, &sy, &sw, &sh);
        get_rect(end_w, &ex, &ey, &ew, &eh);
        CHECK(sx == 230 && ex == 15);
        XtDestroyWidget(rtl);
    }

    /* 3b. Base created FIRST (z=0) and overlay created SECOND (z=10) inside a
     * newly realized OverlayLayout: verify X11 stacking puts overlay ON TOP! */
    {
        Widget ol2 = XmVaCreateOverlayLayout(
            board, (char *)"orderTest",
            XmNx, 0, XmNy, 0, XmNwidth, 300, XmNheight, 160, NULL);
        Widget base2 = XtVaCreateManagedWidget(
            "base2", xmPushButtonWidgetClass, ol2,
            XmNoverlayZOrder, 0,
            XmNoverlayHorizontalAlignment, XmOVERLAY_ALIGN_FILL,
            XmNoverlayVerticalAlignment, XmOVERLAY_ALIGN_FILL, NULL);
        Widget ov2 = XtVaCreateManagedWidget(
            "ov2", xmPushButtonWidgetClass, ol2,
            XmNoverlayZOrder, 10,
            XmNoverlayHorizontalAlignment, XmOVERLAY_ALIGN_END,
            XmNoverlayVerticalAlignment, XmOVERLAY_ALIGN_START,
            XmNwidth, 80, XmNheight, 30, NULL);
        int i_base, i_ov;
        XtManageChild(ol2);
        pump(app, dpy);
        i_base = window_stack_index(dpy, XtWindow(ol2), XtWindow(base2));
        i_ov = window_stack_index(dpy, XtWindow(ol2), XtWindow(ov2));
        CHECK(i_base >= 0 && i_ov > i_base);

        /* 3c. Dynamically add a lower-z child AFTER ol2 is realized: ov2 must remain on top! */
        {
            Widget late_base = XtVaCreateManagedWidget(
                "lateBase", xmPushButtonWidgetClass, ol2,
                XmNoverlayZOrder, -10,
                XmNoverlayHorizontalAlignment, XmOVERLAY_ALIGN_FILL,
                XmNoverlayVerticalAlignment, XmOVERLAY_ALIGN_FILL, NULL);
            int i_late;
            pump(app, dpy);
            i_late = window_stack_index(dpy, XtWindow(ol2), XtWindow(late_base));
            i_ov = window_stack_index(dpy, XtWindow(ol2), XtWindow(ov2));
            CHECK(i_late >= 0 && i_ov > i_late);
        }

        /* 3d. SetValues(XmNwidth, 0) auto-sizing, GeometryManager Almost side-effect freedom,
         * gadget z-order swap & focused hidden gadget eviction. */
        {
            Widget gad = XtVaCreateManagedWidget(
                "ovGad", xmPushButtonGadgetClass, ol2,
                XmNoverlayZOrder, 15, XmNwidth, 70, XmNheight, 26,
                XmNoverlayHorizontalAlignment, XmOVERLAY_ALIGN_START,
                XmNoverlayVerticalAlignment, XmOVERLAY_ALIGN_START, NULL);
            Dimension ow0 = 0, ow1 = 0;
            XtWidgetGeometry req = {0}, rep = {0};
            pump(app, dpy);

            XtVaSetValues(ol2, XmNwidth, 0, NULL);
            pump(app, dpy);
            XtVaGetValues(ol2, XmNwidth, &ow0, NULL);
            CHECK(ow0 >= 80 && ow0 < 300);

            req.request_mode = CWWidth | CWX;
            req.width = 180;
            req.x = 40;
            CHECK(XtMakeGeometryRequest(ov2, &req, &rep) == XtGeometryAlmost);
            XtVaGetValues(ol2, XmNwidth, &ow1, NULL);
            CHECK(ow1 == ow0);

            CHECK(XmOverlayLayoutSetChildZOrder(ol2, gad, 25));
            pump(app, dpy);
            CHECK(XmOverlayLayoutGetChildZOrder(ol2, gad) == 25);
            CHECK(XmProcessTraversal(gad, XmTRAVERSE_CURRENT));
            CHECK(XmGetFocusWidget(ol2) == gad);
            CHECK(XmOverlayLayoutSetChildVisible(ol2, gad, False));
            pump(app, dpy);
            CHECK(XmGetFocusWidget(ol2) != gad);
        }
        XtDestroyWidget(ol2);
    }

    /* 3e. Overlapping interactive XmGadget pointer dispatch respects
     * XmNoverlayZOrder, XmNoverlayPassThrough, XmNoverlayVisible, and
     * occluding vs pass-through windowed children (not composite insertion order). */
    {
        Widget gol = XmVaCreateManagedOverlayLayout(
            board, (char *)"gadgetDispatchOverlay",
            XmNx, 0, XmNy, 0, XmNwidth, 260, XmNheight, 140, NULL);
        /* Create higher-z gadget FIRST so insertion order disagrees with z-order. */
        Widget g_high = XtVaCreateManagedWidget(
            "gHigh", xmPushButtonGadgetClass, gol,
            XmNoverlayZOrder, 20,
            XmNoverlayHorizontalAlignment, XmOVERLAY_ALIGN_CENTER,
            XmNoverlayVerticalAlignment, XmOVERLAY_ALIGN_CENTER,
            XmNwidth, 120, XmNheight, 44, NULL);
        Widget g_low = XtVaCreateManagedWidget(
            "gLow", xmPushButtonGadgetClass, gol,
            XmNoverlayZOrder, 0,
            XmNoverlayHorizontalAlignment, XmOVERLAY_ALIGN_FILL,
            XmNoverlayVerticalAlignment, XmOVERLAY_ALIGN_FILL, NULL);
        unsigned high_clicks = 0, low_clicks = 0;

        XtAddCallback(g_high, XmNactivateCallback, on_click_count, &high_clicks);
        XtAddCallback(g_low, XmNactivateCallback, on_click_count, &low_clicks);
        pump(app, dpy);

        /* Center (130, 70) hits g_high (z=20), NOT g_low (created later, z=0). */
        CHECK(XmObjectAtPoint(gol, 130, 70) == g_high);
        CHECK(XmObjectAtPoint(gol, 12, 12) == g_low);
        click_overlay_point(dpy, gol, 130, 70);
        pump(app, dpy);
        CHECK(high_clicks == 1 && low_clicks == 0);

        /* Pass-through on g_high routes pointer dispatch through to g_low. */
        XtVaSetValues(g_high, XmNoverlayPassThrough, True, NULL);
        pump(app, dpy);
        CHECK(XmObjectAtPoint(gol, 130, 70) == g_low);
        click_overlay_point(dpy, gol, 130, 70);
        pump(app, dpy);
        CHECK(high_clicks == 1 && low_clicks == 1);

        /* Disable pass-through, lower g_high z-order below g_low: g_low wins. */
        XtVaSetValues(g_high, XmNoverlayPassThrough, False, NULL);
        CHECK(XmOverlayLayoutSetChildZOrder(gol, g_high, -5));
        pump(app, dpy);
        CHECK(XmObjectAtPoint(gol, 130, 70) == g_low);
        click_overlay_point(dpy, gol, 130, 70);
        pump(app, dpy);
        CHECK(high_clicks == 1 && low_clicks == 2);

        /* Raise g_high back on top, then hide it: g_low wins. */
        CHECK(XmOverlayLayoutSetChildZOrder(gol, g_high, 25));
        pump(app, dpy);
        CHECK(XmObjectAtPoint(gol, 130, 70) == g_high);
        CHECK(XmOverlayLayoutSetChildVisible(gol, g_high, False));
        pump(app, dpy);
        CHECK(XmObjectAtPoint(gol, 130, 70) == g_low);
        click_overlay_point(dpy, gol, 130, 70);
        pump(app, dpy);
        CHECK(high_clicks == 1 && low_clicks == 3);

        /* Insensitive opaque top gadget blocks pointer hits to g_low; marking
         * it pass-through lets g_low receive hits underneath. */
        CHECK(XmOverlayLayoutSetChildVisible(gol, g_high, True));
        XtSetSensitive(g_high, False);
        pump(app, dpy);
        CHECK(XmObjectAtPoint(gol, 130, 70) == g_high);
        click_overlay_point(dpy, gol, 130, 70);
        pump(app, dpy);
        CHECK(high_clicks == 1 && low_clicks == 3);
        XtVaSetValues(g_high, XmNoverlayPassThrough, True, NULL);
        pump(app, dpy);
        CHECK(XmObjectAtPoint(gol, 130, 70) == g_low);
        click_overlay_point(dpy, gol, 130, 70);
        pump(app, dpy);
        CHECK(high_clicks == 1 && low_clicks == 4);
        XtVaSetValues(g_high, XmNoverlayPassThrough, False, NULL);
        XtSetSensitive(g_high, True);
        CHECK(XmOverlayLayoutSetChildVisible(gol, g_high, False));
        pump(app, dpy);

        /* Opaque windowed child above g_low occludes gadget hit-testing;
         * marking that windowed child pass-through lets g_low receive hits again. */
        {
            Widget top_win = XtVaCreateManagedWidget(
                "topWin", xmPushButtonWidgetClass, gol,
                XmNoverlayZOrder, 30,
                XmNoverlayHorizontalAlignment, XmOVERLAY_ALIGN_CENTER,
                XmNoverlayVerticalAlignment, XmOVERLAY_ALIGN_CENTER,
                XmNwidth, 100, XmNheight, 40, NULL);
            pump(app, dpy);
            CHECK(XmObjectAtPoint(gol, 130, 70) == NULL);
            XtVaSetValues(top_win, XmNoverlayPassThrough, True, NULL);
            pump(app, dpy);
            CHECK(XmObjectAtPoint(gol, 130, 70) == g_low);
        }

        XtDestroyWidget(gol);
    }

    /* 4. Callback-triggered destruction safety. */
    {
        Widget doomed = XmVaCreateManagedOverlayLayout(
            board, (char *)"doomedOverlay", XmNwidth, 240, XmNheight, 140, NULL);
        Widget b1 = XtVaCreateManagedWidget("b1", xmPushButtonWidgetClass, doomed, NULL);
        DestroyCtx self = {0, doomed};
        XmPushButtonCallbackStruct pb = {0};
        XtAddCallback(b1, XmNactivateCallback, on_destroy_target, &self);
        pump(app, dpy);
        pb.reason = XmCR_ACTIVATE;
        XtCallCallbacks(b1, XmNactivateCallback, &pb);
        pump(app, dpy);
        CHECK(self.count == 1);
    }

    XtDestroyWidget(shell);
    printf("PASS overlay-layout: %u checks\n", checks);
    return EXIT_SUCCESS;
}
