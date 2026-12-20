#include <Xm/XmAll.h>
#include <Xm/SplitLayout.h>
#include <Xm/Accessible.h>
#include <Xm/Appearance.h>
#include <Xm/BulletinB.h>
#include <Xm/PanedW.h>
#include <Xm/PushB.h>
#include <Xm/PushBG.h>
#include <X11/keysym.h>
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
    unsigned changed_count;
    unsigned drag_count;
    Dimension last_pos;
    int last_ratio;
    Boolean destroy_on_cb;
} SplitLog;

static void on_split_cb(Widget w, XtPointer client, XtPointer call)
{
    SplitLog *log = (SplitLog *)client;
    XmSplitLayoutCallbackStruct *cb = (XmSplitLayoutCallbackStruct *)call;
    if (!log || !cb)
        return;
    if (cb->reason == XmSPLIT_REASON_DRAG)
        ++log->drag_count;
    else
        ++log->changed_count;
    log->last_pos = cb->split_position;
    log->last_ratio = cb->split_ratio_mille;
    if (log->destroy_on_cb)
        XtDestroyWidget(w);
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

static void send_key(Display *dpy, Widget w, KeySym ks, unsigned int state)
{
    XEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.xkey.type = KeyPress;
    ev.xkey.display = dpy;
    ev.xkey.window = XtWindow(w);
    ev.xkey.root = RootWindowOfScreen(XtScreen(w));
    ev.xkey.time = CurrentTime;
    ev.xkey.state = state;
    ev.xkey.keycode = XKeysymToKeycode(dpy, ks);
    ev.xkey.same_screen = True;
    XtDispatchEvent(&ev);
}

static void send_drag(Display *dpy, Widget div, int start_root, int end_root,
                      Boolean horiz)
{
    XEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.xbutton.type = ButtonPress;
    ev.xbutton.display = dpy;
    ev.xbutton.window = XtWindow(div);
    ev.xbutton.root = RootWindowOfScreen(XtScreen(div));
    ev.xbutton.button = Button1;
    ev.xbutton.x = 2;
    ev.xbutton.y = 2;
    ev.xbutton.x_root = horiz ? start_root : 100;
    ev.xbutton.y_root = horiz ? 100 : start_root;
    ev.xbutton.same_screen = True;
    XtDispatchEvent(&ev);

    memset(&ev, 0, sizeof(ev));
    ev.xmotion.type = MotionNotify;
    ev.xmotion.display = dpy;
    ev.xmotion.window = XtWindow(div);
    ev.xmotion.root = RootWindowOfScreen(XtScreen(div));
    ev.xmotion.state = Button1Mask;
    ev.xmotion.x = 2;
    ev.xmotion.y = 2;
    ev.xmotion.x_root = horiz ? end_root : 100;
    ev.xmotion.y_root = horiz ? 100 : end_root;
    ev.xmotion.same_screen = True;
    XtDispatchEvent(&ev);

    memset(&ev, 0, sizeof(ev));
    ev.xbutton.type = ButtonRelease;
    ev.xbutton.display = dpy;
    ev.xbutton.window = XtWindow(div);
    ev.xbutton.root = RootWindowOfScreen(XtScreen(div));
    ev.xbutton.button = Button1;
    ev.xbutton.state = Button1Mask;
    ev.xbutton.x = 2;
    ev.xbutton.y = 2;
    ev.xbutton.x_root = horiz ? end_root : 100;
    ev.xbutton.y_root = horiz ? 100 : end_root;
    ev.xbutton.same_screen = True;
    XtDispatchEvent(&ev);
}

int main(int argc, char **argv)
{
    XtAppContext app;
    Widget shell, board;
    Display *dpy;

    shell = XtVaAppInitialize(&app, "SplitLayoutTest", NULL, 0, &argc, argv,
                              NULL, XmNwidth, 700, XmNheight, 520, NULL);
    dpy = XtDisplay(shell);
    board = XmCreateBulletinBoard(shell, (char *)"board", NULL, 0);
    XtManageChild(board);

    /* 1. Null/wrong-class guards & constructors. */
    CHECK(XmSplitLayoutGetFirstPane(board) == NULL);
    CHECK(XmSplitLayoutGetSecondPane(board) == NULL);
    CHECK(XmSplitLayoutGetDivider(board) == NULL);
    CHECK(!XmSplitLayoutSetPosition(board, 100, False));
    CHECK(XmSplitLayoutGetPosition(board) == 0);
    CHECK(!XmSplitLayoutSetRatio(board, 0.5, False));
    CHECK(XmSplitLayoutGetRatio(board) == 0.0);
    CHECK(!XmSplitLayoutMoveBy(board, 10, False));
    XmSplitLayoutRelayout(NULL);
    XmSplitLayoutRelayout(board);

    {
        Widget s1 = XmCreateSplitLayout(board, (char *)"s1", NULL, 0);
        Widget s2 = XmVaCreateSplitLayout(board, (char *)"s2",
                                          XmNorientation, XmVERTICAL, NULL);
        Widget s3 = XmVaCreateManagedSplitLayout(board, (char *)"s3", NULL);
        CHECK(s1 && XmIsSplitLayout(s1));
        CHECK(s2 && XmIsSplitLayout(s2));
        CHECK(s3 && XmIsSplitLayout(s3));
        CHECK(XmSplitLayoutGetDivider(s3) != NULL);
        XtDestroyWidget(s1);
        XtDestroyWidget(s2);
        XtDestroyWidget(s3);
    }

    /* 2. Horizontal split: ratio, min/max constraints, pointer drag, keyboard, resize policies. */
    {
        SplitLog log = {0};
        Widget sp = XmVaCreateManagedSplitLayout(
            board, (char *)"hSplit",
            XmNx, 0, XmNy, 0, XmNwidth, 408, XmNheight, 200,
            XmNorientation, XmHORIZONTAL,
            XmNsplitDividerThickness, 8,
            XmNsplitRatio, 500,
            XmNsplitKeyboardStep, 20,
            NULL);
        /* Usable span = 408 - 8 = 400. */
        Widget p1 = XtVaCreateManagedWidget(
            "pane1", xmPushButtonWidgetClass, sp,
            XmNsplitPaneMinSize, 80, XmNsplitPaneMaxSize, 300, NULL);
        Widget p2 = XtVaCreateManagedWidget(
            "pane2", xmPushButtonWidgetClass, sp,
            XmNsplitPaneMinSize, 80, NULL);
        Widget div = XmSplitLayoutGetDivider(sp);
        Position x1, y1, xd, yd, x2, y2;
        Dimension w1, h1, wd, hd, w2, h2;

        XtAddCallback(sp, XmNsplitPositionChangedCallback, on_split_cb, &log);
        XtAddCallback(sp, XmNsplitDragCallback, on_split_cb, &log);

        XtRealizeWidget(shell);
        pump(app, dpy);

        CHECK(XmSplitLayoutGetFirstPane(sp) == p1);
        CHECK(XmSplitLayoutGetSecondPane(sp) == p2);
        CHECK(div != NULL && XtIsManaged(div));
        CHECK(XmSplitLayoutGetPosition(sp) == 200);
        get_rect(p1, &x1, &y1, &w1, &h1);
        get_rect(div, &xd, &yd, &wd, &hd);
        get_rect(p2, &x2, &y2, &w2, &h2);
        CHECK(x1 == 0 && w1 == 200 && h1 == 200);
        CHECK(xd == 200 && wd == 8 && hd == 200);
        CHECK(x2 == 208 && w2 == 200 && h2 == 200);

        /* Min/max clamping via SetPosition */
        CHECK(XmSplitLayoutSetPosition(sp, 20, True));
        CHECK(XmSplitLayoutGetPosition(sp) == 80); /* clamped to min 80 */
        CHECK(log.changed_count == 1);
        CHECK(XmSplitLayoutSetPosition(sp, 390, True));
        CHECK(XmSplitLayoutGetPosition(sp) == 300); /* clamped to max 300 */
        CHECK(log.changed_count == 2);
        CHECK(XmSplitLayoutSetPosition(sp, 200, False));
        CHECK(XmSplitLayoutGetPosition(sp) == 200);

        /* Interactive pointer drag on divider (+40px -> 240) */
        send_drag(dpy, div, 200, 240, True);
        pump(app, dpy);
        CHECK(XmSplitLayoutGetPosition(sp) == 240);
        CHECK(log.drag_count >= 1);
        CHECK(log.changed_count == 3);

        /* Keyboard focus + Right/Left/Shift+Right/Home/End/Return on divider */
        CHECK(XmProcessTraversal(div, XmTRAVERSE_CURRENT));
        CHECK(XmGetFocusWidget(sp) == div);
        send_key(dpy, div, XK_Right, 0);
        CHECK(XmSplitLayoutGetPosition(sp) == 260);
        send_key(dpy, div, XK_Left, 0);
        CHECK(XmSplitLayoutGetPosition(sp) == 240);
        send_key(dpy, div, XK_Right, ShiftMask); /* fine step = 20 / 4 = 5 */
        CHECK(XmSplitLayoutGetPosition(sp) == 245);
        send_key(dpy, div, XK_Home, 0); /* min clamp = 80 */
        CHECK(XmSplitLayoutGetPosition(sp) == 80);
        send_key(dpy, div, XK_End, 0); /* max clamp = 300 */
        CHECK(XmSplitLayoutGetPosition(sp) == 300);
        send_key(dpy, div, XK_Return, 0); /* reset to 50% = 200 */
        CHECK(XmSplitLayoutGetPosition(sp) == 200);

        /* Resize policies: KEEP_FIRST, KEEP_SECOND, PROPORTIONAL */
        XtVaSetValues(sp, XmNsplitResizePolicy, XmSPLIT_RESIZE_KEEP_FIRST, NULL);
        CHECK(XmSplitLayoutSetPosition(sp, 150, False));
        XtVaSetValues(sp, XmNwidth, 508, NULL); /* usable = 500 */
        pump(app, dpy);
        CHECK(XmSplitLayoutGetPosition(sp) == 150);

        XtVaSetValues(sp, XmNsplitResizePolicy, XmSPLIT_RESIZE_KEEP_SECOND, NULL);
        /* second was 500 - 150 = 350; grow width to 608 (usable=600) -> first becomes 250 */
        XtVaSetValues(sp, XmNwidth, 608, NULL);
        pump(app, dpy);
        CHECK(XmSplitLayoutGetPosition(sp) == 250);

        XtVaSetValues(sp, XmNsplitResizePolicy, XmSPLIT_RESIZE_PROPORTIONAL, NULL);
        CHECK(XmSplitLayoutSetRatio(sp, 0.4, False));
        XtVaSetValues(sp, XmNwidth, 508, NULL); /* usable = 500 -> 40% = 200 */
        pump(app, dpy);
        CHECK(XmSplitLayoutGetPosition(sp) == 200);

        /* Collapsible / collapsed pane */
        XtVaSetValues(p1, XmNsplitPaneCollapsible, True, XmNsplitPaneCollapsed, True, NULL);
        pump(app, dpy);
        CHECK(XmSplitLayoutGetPosition(sp) == 0);
        {
            Boolean mapped1 = True;
            XtVaGetValues(p1, XmNmappedWhenManaged, &mapped1, NULL);
            CHECK(!mapped1);
        }
        XtVaSetValues(p1, XmNsplitPaneCollapsed, False, NULL);
        CHECK(XmSplitLayoutSetRatio(sp, 0.5, False));
        pump(app, dpy);
        CHECK(XmSplitLayoutGetPosition(sp) == 250);

        /* Vertical orientation + Up/Down keys */
        XtVaSetValues(sp, XmNorientation, XmVERTICAL, XmNwidth, 300, XmNheight, 308, NULL);
        pump(app, dpy);
        CHECK(XmSplitLayoutGetPosition(sp) == 150);
        send_key(dpy, div, XK_Down, 0);
        CHECK(XmSplitLayoutGetPosition(sp) == 170);
        send_key(dpy, div, XK_Up, 0);
        CHECK(XmSplitLayoutGetPosition(sp) == 150);

        /* Accessibility value interface + divider slider actions */
        {
            XmAccessibility *acc = XmAccessibilityCreate(shell, "SplitTest");
            XmAccessibleId sp_id = XmAccessibilityWidget(acc, sp);
            XmAccessibleId div_id = XmAccessibilityWidget(acc, div);
            XmAccessibleInfo info;
            CHECK(sp_id != XmACCESSIBLE_NONE && div_id != XmACCESSIBLE_NONE);

            memset(&info, 0, sizeof(info));
            CHECK(XmAccessibilityQuery(acc, sp_id, &info));
            CHECK(info.role == XmACCESSIBLE_PANEL && info.has_value);
            CHECK(info.name && strcmp(info.name, "Split layout") == 0);
            XmAccessibleInfoClear(&info);

            memset(&info, 0, sizeof(info));
            CHECK(XmAccessibilityQuery(acc, div_id, &info));
            CHECK(info.role == XmACCESSIBLE_SLIDER && info.has_value);
            CHECK(info.action_count == 2);
            CHECK(info.name && strcmp(info.name, "Split divider") == 0);
            XmAccessibleInfoClear(&info);

            /* Action 0 = increment, Action 1 = decrement, SetValue = permille */
            CHECK(XmAccessibilityAction(acc, div_id, 0));
            CHECK(XmSplitLayoutGetPosition(sp) == 170);
            CHECK(XmAccessibilityAction(acc, div_id, 1));
            CHECK(XmSplitLayoutGetPosition(sp) == 150);
            CHECK(XmAccessibilitySetValue(acc, div_id, 400.0));
            CHECK(XmSplitLayoutGetPosition(sp) == 120);
            XmAccessibilityDestroy(acc);
        }

        /* Appearance profiles, density, and live DPI scaling */
        {
            const XmAppearanceProfile profiles[] = {
                XmAPPEARANCE_MODERN_LIGHT, XmAPPEARANCE_HIGH_CONTRAST,
                XmAPPEARANCE_MODERN_DARK, XmAPPEARANCE_CLASSIC
            };
            for (size_t p = 0; p < sizeof(profiles) / sizeof(profiles[0]); ++p) {
                CHECK(XmApplyAppearanceProfile(dpy, profiles[p]));
                pump(app, dpy);
            }
            CHECK(XmApplyAppearanceDensity(dpy, XmAPPEARANCE_DENSITY_COMPACT));
            pump(app, dpy);
            CHECK(XmApplyAppearanceDensity(dpy, XmAPPEARANCE_DENSITY_COMFORTABLE));
            pump(app, dpy);
            CHECK(XmSetDisplayScaleOverride(dpy, 1.5));
            pump(app, dpy);
            XmClearDisplayScaleOverride(dpy);
            pump(app, dpy);
        }

        XtDestroyWidget(sp);
    }

    /* 3. RTL horizontal split: first pane on right, second on left, Left key widens first! */
    {
        Widget rtl = XmVaCreateManagedSplitLayout(
            board, (char *)"rtlSplit",
            XmNx, 0, XmNy, 0, XmNwidth, 408, XmNheight, 160,
            XmNlayoutDirection, XmRIGHT_TO_LEFT,
            XmNorientation, XmHORIZONTAL,
            XmNsplitDividerThickness, 8,
            XmNsplitRatio, 500,
            XmNsplitKeyboardStep, 20,
            NULL);
        Widget p1 = XtVaCreateManagedWidget("r1", xmPushButtonWidgetClass, rtl, NULL);
        Widget p2 = XtVaCreateManagedWidget("r2", xmPushButtonWidgetClass, rtl, NULL);
        Widget div = XmSplitLayoutGetDivider(rtl);
        Position x1, y1, x2, y2;
        Dimension w1, h1, w2, h2;

        pump(app, dpy);
        get_rect(p1, &x1, &y1, &w1, &h1);
        get_rect(p2, &x2, &y2, &w2, &h2);
        CHECK(x1 > x2); /* Leading pane on physical right! */
        CHECK(XmSplitLayoutGetPosition(rtl) == 200);
        send_key(dpy, div, XK_Left, 0);
        CHECK(XmSplitLayoutGetPosition(rtl) == 220); /* Moving visually left widens right-side leading pane */
        send_drag(dpy, div, 200, 170, True); /* Dragging 30px left widens first to 250 */
        pump(app, dpy);
        CHECK(XmSplitLayoutGetPosition(rtl) == 250);
        XtDestroyWidget(rtl);
    }

    /* 3b. Edge regressions: live_resize=False commit callback, KEEP_FIRST/KEEP_SECOND
     * initialized from splitRatio, collapsible vs non-collapsible bounds,
     * pane destroy mid-drag clearing drag state, XmNwidth=0 auto-sizing,
     * GeometryManager query_only CWHeight, and gadget panes + focus eviction. */
    {
        SplitLog nlog = {0};
        Widget sp = XmVaCreateManagedSplitLayout(
            board, (char *)"noLiveSplit",
            XmNx, 0, XmNy, 0, XmNwidth, 408, XmNheight, 150,
            XmNorientation, XmHORIZONTAL, XmNsplitDividerThickness, 8,
            XmNsplitRatio, 500, XmNsplitLiveResize, False, NULL);
        Widget p1 = XtVaCreateManagedWidget("nl1", xmPushButtonWidgetClass, sp, NULL);
        Widget p2 = XtVaCreateManagedWidget("nl2", xmPushButtonWidgetClass, sp, NULL);
        Widget div = XmSplitLayoutGetDivider(sp);
        XEvent ev;
        Dimension w_mid = 0, w_end = 0;
        (void)p2;
        XtAddCallback(sp, XmNsplitPositionChangedCallback, on_split_cb, &nlog);
        XtAddCallback(sp, XmNsplitDragCallback, on_split_cb, &nlog);
        pump(app, dpy);

        memset(&ev, 0, sizeof(ev));
        ev.xbutton.type = ButtonPress; ev.xbutton.display = dpy;
        ev.xbutton.window = XtWindow(div); ev.xbutton.root = RootWindowOfScreen(XtScreen(div));
        ev.xbutton.button = Button1; ev.xbutton.x = 2; ev.xbutton.y = 2;
        ev.xbutton.x_root = 200; ev.xbutton.y_root = 60; ev.xbutton.same_screen = True;
        XtDispatchEvent(&ev);

        memset(&ev, 0, sizeof(ev));
        ev.xmotion.type = MotionNotify; ev.xmotion.display = dpy;
        ev.xmotion.window = XtWindow(div); ev.xmotion.root = RootWindowOfScreen(XtScreen(div));
        ev.xmotion.state = Button1Mask; ev.xmotion.x = 2; ev.xmotion.y = 2;
        ev.xmotion.x_root = 260; ev.xmotion.y_root = 60; ev.xmotion.same_screen = True;
        XtDispatchEvent(&ev);
        pump(app, dpy);
        XtVaGetValues(p1, XmNwidth, &w_mid, NULL);
        CHECK(w_mid == 200 && nlog.drag_count >= 1 && nlog.changed_count == 0);

        memset(&ev, 0, sizeof(ev));
        ev.xbutton.type = ButtonRelease; ev.xbutton.display = dpy;
        ev.xbutton.window = XtWindow(div); ev.xbutton.root = RootWindowOfScreen(XtScreen(div));
        ev.xbutton.button = Button1; ev.xbutton.state = Button1Mask;
        ev.xbutton.x = 2; ev.xbutton.y = 2;
        ev.xbutton.x_root = 260; ev.xbutton.y_root = 60; ev.xbutton.same_screen = True;
        XtDispatchEvent(&ev);
        pump(app, dpy);
        XtVaGetValues(p1, XmNwidth, &w_end, NULL);
        CHECK(w_end == 260 && nlog.changed_count == 1);

        /* Destroying pane2 mid-drag clears drag state cleanly */
        memset(&ev, 0, sizeof(ev));
        ev.xbutton.type = ButtonPress; ev.xbutton.display = dpy;
        ev.xbutton.window = XtWindow(div); ev.xbutton.root = RootWindowOfScreen(XtScreen(div));
        ev.xbutton.button = Button1; ev.xbutton.x = 2; ev.xbutton.y = 2;
        ev.xbutton.x_root = 260; ev.xbutton.y_root = 60; ev.xbutton.same_screen = True;
        XtDispatchEvent(&ev);
        XtDestroyWidget(p2);
        pump(app, dpy);
        XtVaCreateManagedWidget("nl2b", xmPushButtonWidgetClass, sp, NULL);
        pump(app, dpy);
        {
            Dimension pos_before = XmSplitLayoutGetPosition(sp);
            memset(&ev, 0, sizeof(ev));
            ev.xmotion.type = MotionNotify; ev.xmotion.display = dpy;
            ev.xmotion.window = XtWindow(div); ev.xmotion.root = RootWindowOfScreen(XtScreen(div));
            ev.xmotion.state = Button1Mask; ev.xmotion.x = 2; ev.xmotion.y = 2;
            ev.xmotion.x_root = 320; ev.xmotion.y_root = 60; ev.xmotion.same_screen = True;
            XtDispatchEvent(&ev);
            pump(app, dpy);
            CHECK(XmSplitLayoutGetPosition(sp) == pos_before);
        }

        /* SetValues(XmNwidth, 0) auto-sizing */
        {
            Dimension sw = 0;
            XtVaSetValues(sp, XmNwidth, 0, NULL);
            pump(app, dpy);
            XtVaGetValues(sp, XmNwidth, &sw, NULL);
            CHECK(sw >= 96 && sw < 408);
        }
        XtDestroyWidget(sp);

        /* KEEP_FIRST & KEEP_SECOND initialized from splitRatio (no prior SetPosition) */
        sp = XmVaCreateManagedSplitLayout(
            board, (char *)"keepRatio1",
            XmNwidth, 408, XmNheight, 140, XmNsplitDividerThickness, 8,
            XmNsplitRatio, 300, XmNsplitResizePolicy, XmSPLIT_RESIZE_KEEP_FIRST, NULL);
        XtVaCreateManagedWidget("kr1", xmPushButtonWidgetClass, sp, NULL);
        XtVaCreateManagedWidget("kr2", xmPushButtonWidgetClass, sp, NULL);
        pump(app, dpy);
        CHECK(XmSplitLayoutGetPosition(sp) == 120);
        XtVaSetValues(sp, XmNwidth, 608, NULL);
        pump(app, dpy);
        CHECK(XmSplitLayoutGetPosition(sp) == 120);
        XtDestroyWidget(sp);

        sp = XmVaCreateManagedSplitLayout(
            board, (char *)"keepRatio2",
            XmNwidth, 408, XmNheight, 140, XmNsplitDividerThickness, 8,
            XmNsplitRatio, 300, XmNsplitResizePolicy, XmSPLIT_RESIZE_KEEP_SECOND, NULL);
        XtVaCreateManagedWidget("kr3", xmPushButtonWidgetClass, sp, NULL);
        XtVaCreateManagedWidget("kr4", xmPushButtonWidgetClass, sp, NULL);
        pump(app, dpy);
        XtVaSetValues(sp, XmNwidth, 608, NULL);
        pump(app, dpy);
        CHECK(XmSplitLayoutGetPosition(sp) == 320);
        XtDestroyWidget(sp);

        /* Collapsible pane1 vs non-collapsible pane2 minimum preservation */
        sp = XmVaCreateManagedSplitLayout(
            board, (char *)"collMinSplit",
            XmNwidth, 108, XmNheight, 120, XmNsplitDividerThickness, 8, NULL);
        XtVaCreateManagedWidget("cm1", xmPushButtonWidgetClass, sp,
                                XmNsplitPaneMinSize, 80, XmNsplitPaneCollapsible, True, NULL);
        XtVaCreateManagedWidget("cm2", xmPushButtonWidgetClass, sp,
                                XmNsplitPaneMinSize, 80, XmNsplitPaneCollapsible, False, NULL);
        pump(app, dpy);
        CHECK(XmSplitLayoutSetPosition(sp, 90, False));
        CHECK(XmSplitLayoutGetPosition(sp) <= 20);
        XtDestroyWidget(sp);

        /* Gadget panes + collapsing focused gadget pane evicts focus */
        sp = XmVaCreateManagedSplitLayout(
            board, (char *)"gadSplit",
            XmNwidth, 308, XmNheight, 120, XmNsplitRatio, 500, NULL);
        {
            Widget g1 = XtVaCreateManagedWidget("g1", xmPushButtonGadgetClass, sp, NULL);
            Widget g2 = XtVaCreateManagedWidget("g2", xmPushButtonGadgetClass, sp, NULL);
            Dimension gw1 = 0, gw2 = 0;
            pump(app, dpy);
            XtVaGetValues(g1, XmNwidth, &gw1, NULL);
            XtVaGetValues(g2, XmNwidth, &gw2, NULL);
            CHECK(gw1 == 150 && gw2 == 150);
            CHECK(XmProcessTraversal(g1, XmTRAVERSE_CURRENT));
            CHECK(XmGetFocusWidget(sp) == g1);
            XtVaSetValues(g1, XmNsplitPaneCollapsed, True, NULL);
            pump(app, dpy);
            CHECK(XmGetFocusWidget(sp) != g1);
        }
        XtDestroyWidget(sp);
    }

    /* 4. Callback-triggered destruction safety (self-destroy inside split callback). */
    {
        SplitLog dlog = {0};
        Widget doomed = XmVaCreateManagedSplitLayout(
            board, (char *)"doomedSplit",
            XmNwidth, 308, XmNheight, 120, XmNsplitRatio, 500, NULL);
        XtVaCreateManagedWidget("d1", xmPushButtonWidgetClass, doomed, NULL);
        XtVaCreateManagedWidget("d2", xmPushButtonWidgetClass, doomed, NULL);
        dlog.destroy_on_cb = True;
        XtAddCallback(doomed, XmNsplitPositionChangedCallback, on_split_cb, &dlog);
        pump(app, dpy);
        CHECK(XmSplitLayoutMoveBy(doomed, 20, True));
        pump(app, dpy);
        CHECK(dlog.changed_count == 1);
    }

    /* 5. Control fixture: XmPanedWindow remains completely unaffected. */
    {
        Widget pw = XtVaCreateManagedWidget(
            "controlPaned", xmPanedWindowWidgetClass, board,
            XmNwidth, 300, XmNheight, 200, NULL);
        Widget a = XtVaCreateManagedWidget("pa", xmPushButtonWidgetClass, pw,
                                           XmNpaneMinimum, 40, NULL);
        Widget b = XtVaCreateManagedWidget("pb", xmPushButtonWidgetClass, pw,
                                           XmNpaneMinimum, 40, NULL);
        Position xa, ya, xb, yb;
        Dimension wa, ha, wb, hb;
        pump(app, dpy);
        get_rect(a, &xa, &ya, &wa, &ha);
        get_rect(b, &xb, &yb, &wb, &hb);
        CHECK(ha >= 40 && hb >= 40 && yb > ya + (int)ha);
        XtDestroyWidget(pw);
    }

    XtDestroyWidget(shell);
    printf("PASS split-layout: %u checks\n", checks);
    return EXIT_SUCCESS;
}
