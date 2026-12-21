#include <Xm/XmAll.h>
#include <Xm/HeaderBar.h>
#include <Xm/Accessible.h>
#include <Xm/Appearance.h>
#include <Xm/BulletinB.h>
#include <Xm/Display.h>
#include <Xm/Label.h>
#include <Xm/MwmUtil.h>
#include <Xm/PushB.h>
#include <Xm/PushBG.h>
#include <Xm/ToggleB.h>
#include <Xm/ToggleBG.h>
#include <X11/ShellP.h>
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
    unsigned count;
    Widget last_widget;
    Boolean destroy_target_parent;
} ActionLog;

typedef struct {
    unsigned count;
    int last_reason;
    Widget last_child;
    Cardinal last_overflow_count;
    Boolean destroy_bar;
} OverflowLog;

static void on_button(Widget w, XtPointer client, XtPointer call)
{
    ActionLog *log = (ActionLog *)client;
    (void)call;
    if (!log)
        return;
    ++log->count;
    log->last_widget = w;
    if (log->destroy_target_parent)
        XtDestroyWidget(XtParent(w));
}

static void on_overflow(Widget w, XtPointer client, XtPointer call)
{
    OverflowLog *log = (OverflowLog *)client;
    XmHeaderBarCallbackStruct *cb = (XmHeaderBarCallbackStruct *)call;
    if (!log || !cb)
        return;
    ++log->count;
    log->last_reason = cb->reason;
    log->last_child = cb->child;
    log->last_overflow_count = cb->overflow_count;
    if (log->destroy_bar)
        XtDestroyWidget(w);
}

static void pump(XtAppContext app, Display *dpy)
{
    XSync(dpy, False);
    for (int i = 0; i < 64 && XtAppPending(app); ++i)
        XtAppProcessEvent(app, XtIMAll);
    XSync(dpy, False);
}

static void click_widget(Display *dpy, Widget w)
{
    Position rx = 0, ry = 0;
    XEvent ev;

    XtTranslateCoords(w, 4, 4, &rx, &ry);
    memset(&ev, 0, sizeof(ev));
    ev.xcrossing.type = EnterNotify;
    ev.xcrossing.display = dpy;
    ev.xcrossing.window = XtWindow(w);
    ev.xcrossing.root = RootWindowOfScreen(XtScreen(w));
    ev.xcrossing.same_screen = True;
    ev.xcrossing.x = 4;
    ev.xcrossing.y = 4;
    ev.xcrossing.x_root = rx;
    ev.xcrossing.y_root = ry;
    XtDispatchEvent(&ev);

    memset(&ev, 0, sizeof(ev));
    ev.xbutton.type = ButtonPress;
    ev.xbutton.display = dpy;
    ev.xbutton.window = XtWindow(w);
    ev.xbutton.root = RootWindowOfScreen(XtScreen(w));
    ev.xbutton.same_screen = True;
    ev.xbutton.button = Button1;
    ev.xbutton.x = 4;
    ev.xbutton.y = 4;
    ev.xbutton.x_root = rx;
    ev.xbutton.y_root = ry;
    ev.xbutton.time = CurrentTime;
    XtDispatchEvent(&ev);

    ev.xbutton.type = ButtonRelease;
    ev.xbutton.state = Button1Mask;
    XtDispatchEvent(&ev);
}

static Boolean rects_overlap(Widget a, Widget b)
{
    Position ax, ay, bx, by;
    Dimension aw, ah, bw, bh;
    Boolean am = True, bm = True;
    if (!a || !b || !XtIsManaged(a) || !XtIsManaged(b))
        return False;
    XtVaGetValues(a, XmNx, &ax, XmNy, &ay, XmNwidth, &aw, XmNheight, &ah, NULL);
    XtVaGetValues(b, XmNx, &bx, XmNy, &by, XmNwidth, &bw, XmNheight, &bh, NULL);
    if (XtIsWidget(a))
        XtVaGetValues(a, XmNmappedWhenManaged, &am, NULL);
    else if (ax + (int)aw <= 0 || ay + (int)ah <= 0)
        am = False;
    if (XtIsWidget(b))
        XtVaGetValues(b, XmNmappedWhenManaged, &bm, NULL);
    else if (bx + (int)bw <= 0 || by + (int)bh <= 0)
        bm = False;
    if (!am || !bm)
        return False;
    return !(ax + (int)aw <= bx || bx + (int)bw <= ax ||
             ay + (int)ah <= by || by + (int)bh <= ay);
}

int main(int argc, char **argv)
{
    XtAppContext app;
    Widget shell, board, hb, back, find_btn, pin_tgl, share, save;
    Widget title_l, sub_l, ov_btn, ov_menu;
    Display *dpy;
    XmString title, subtitle;
    ActionLog back_log = {0}, find_log = {0}, pin_log = {0}, share_log = {0}, save_log = {0};
    OverflowLog ov_log = {0};
    int decor_before = -999, funcs_before = -999;
    int decor_after = -999, funcs_after = -999;

    shell = XtVaAppInitialize(&app, "HeaderBarTest", NULL, 0, &argc, argv,
                              NULL, XmNwidth, 640, XmNheight, 360, NULL);
    dpy = XtDisplay(shell);
    XtVaGetValues(shell, XmNmwmDecorations, &decor_before,
                  XmNmwmFunctions, &funcs_before, NULL);

    board = XmCreateBulletinBoard(shell, (char *)"board", NULL, 0);
    XtManageChild(board);

    /* 1. Null and wrong-class guards. */
    CHECK(!XmHeaderBarPackStart(NULL, board));
    CHECK(!XmHeaderBarPackEnd(board, NULL));
    CHECK(!XmHeaderBarSetTitleWidget(NULL, board));
    CHECK(!XmHeaderBarSetTitleWidget(board, board));
    CHECK(XmHeaderBarGetTitleWidget(NULL) == NULL);
    CHECK(XmHeaderBarGetTitleWidget(board) == NULL);
    CHECK(XmHeaderBarGetTitleLabel(board) == NULL);
    CHECK(XmHeaderBarGetSubtitleLabel(board) == NULL);
    CHECK(XmHeaderBarGetOverflowButton(board) == NULL);
    CHECK(XmHeaderBarGetOverflowMenu(board) == NULL);
    CHECK(XmHeaderBarGetVisibleControlCount(board) == 0);
    CHECK(XmHeaderBarGetOverflowCount(board) == 0);
    CHECK(!XmHeaderBarIsChildOverflowed(board, NULL));
    CHECK(!XmHeaderBarInvokeOverflowChild(board, NULL, NULL));

    /* 2. Creation, convenience constructors, and synthetic resource copies. */
    title = XmStringCreateLocalized((char *)"Project Notes");
    subtitle = XmStringCreateLocalized((char *)"Synced");
    hb = XmVaCreateManagedHeaderBar(
        board, (char *)"header",
        XmNheaderBarTitle, title,
        XmNheaderBarSubtitle, subtitle,
        XmNwidth, 580,
        NULL);
    XmStringFree(title);
    XmStringFree(subtitle);
    CHECK(hb != NULL && XmIsHeaderBar(hb));

    {
        Widget h1 = XmCreateHeaderBar(board, (char *)"hCreate", NULL, 0);
        Widget h2 = XmVaCreateHeaderBar(board, (char *)"hVa",
                                        XmNheaderBarShowDivider, False, NULL);
        CHECK(h1 != NULL && XmIsHeaderBar(h1));
        CHECK(h2 != NULL && XmIsHeaderBar(h2));
        XtDestroyWidget(h1);
        XtDestroyWidget(h2);
    }

    title_l = XmHeaderBarGetTitleLabel(hb);
    sub_l = XmHeaderBarGetSubtitleLabel(hb);
    ov_btn = XmHeaderBarGetOverflowButton(hb);
    ov_menu = XmHeaderBarGetOverflowMenu(hb);
    CHECK(title_l != NULL && XmIsLabel(title_l));
    CHECK(sub_l != NULL && XmIsLabel(sub_l));
    CHECK(ov_btn != NULL && XmIsPushButton(ov_btn));
    CHECK(ov_menu != NULL && XmIsRowColumn(ov_menu));

    /* Synthetic GetValues returns owned copies that callers can free safely. */
    {
        XmString t = NULL, s = NULL;
        char *tt = NULL, *st = NULL;
        XtVaGetValues(hb, XmNheaderBarTitle, &t, XmNheaderBarSubtitle, &s, NULL);
        CHECK(t != NULL && s != NULL);
        tt = XmStringUnparse(t, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                             NULL, 0, XmOUTPUT_ALL);
        st = XmStringUnparse(s, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                             NULL, 0, XmOUTPUT_ALL);
        CHECK(tt && strcmp(tt, "Project Notes") == 0);
        CHECK(st && strcmp(st, "Synced") == 0);
        XtFree(tt);
        XtFree(st);
        XmStringFree(t);
        XmStringFree(s);
    }

    /* Foreign child rejected by PackStart/PackEnd/SetTitleWidget. */
    CHECK(!XmHeaderBarPackStart(hb, board));
    CHECK(!XmHeaderBarPackEnd(hb, board));
    CHECK(!XmHeaderBarSetTitleWidget(hb, board));
    CHECK(!XmHeaderBarPackStart(hb, title_l));

    /* 3. Add leading and trailing controls with priorities. */
    back = XtVaCreateManagedWidget("back", xmPushButtonWidgetClass, hb,
                                   XmNheaderBarOverflowable, False,
                                   XmNheaderBarPriority, 10, NULL);
    find_btn = XtVaCreateManagedWidget("find", xmPushButtonWidgetClass, hb,
                                       XmNheaderBarOverflowable, True,
                                       XmNheaderBarPriority, 3, NULL);
    pin_tgl = XtVaCreateManagedWidget("pin", xmToggleButtonWidgetClass, hb,
                                      XmNheaderBarOverflowable, True,
                                      XmNheaderBarPriority, 1, NULL);
    share = XtVaCreateManagedWidget("share", xmPushButtonWidgetClass, hb,
                                    XmNheaderBarOverflowable, True,
                                    XmNheaderBarPriority, 2, NULL);
    save = XtVaCreateManagedWidget("save", xmPushButtonWidgetClass, hb,
                                   XmNheaderBarOverflowable, True,
                                   XmNheaderBarPriority, 4, NULL);

    CHECK(XmHeaderBarPackStart(hb, back));
    CHECK(XmHeaderBarPackStart(hb, find_btn));
    CHECK(XmHeaderBarPackEnd(hb, pin_tgl));
    CHECK(XmHeaderBarPackEnd(hb, share));
    CHECK(XmHeaderBarPackEnd(hb, save));

    XtAddCallback(back, XmNactivateCallback, on_button, &back_log);
    XtAddCallback(find_btn, XmNactivateCallback, on_button, &find_log);
    XtAddCallback(pin_tgl, XmNvalueChangedCallback, on_button, &pin_log);
    XtAddCallback(share, XmNactivateCallback, on_button, &share_log);
    XtAddCallback(save, XmNactivateCallback, on_button, &save_log);
    XtAddCallback(hb, XmNheaderBarOverflowCallback, on_overflow, &ov_log);

    XtRealizeWidget(shell);
    pump(app, dpy);

    /* WM decorations must be completely untouched. */
    XtVaGetValues(shell, XmNmwmDecorations, &decor_after,
                  XmNmwmFunctions, &funcs_after, NULL);
    CHECK(decor_before == decor_after && funcs_before == funcs_after);

    /* 4. Wide layout: all 5 controls visible, 0 overflow, centered title+subtitle, no overlap. */
    CHECK(XmHeaderBarGetVisibleControlCount(hb) == 5);
    CHECK(XmHeaderBarGetOverflowCount(hb) == 0);
    CHECK(!XtIsManaged(ov_btn));
    {
        Position bx = 0, fx = 0, tx = 0, ty = 0, sy = 0, px = 0, shx = 0, svx = 0;
        XtVaGetValues(back, XmNx, &bx, NULL);
        XtVaGetValues(find_btn, XmNx, &fx, NULL);
        XtVaGetValues(title_l, XmNx, &tx, XmNy, &ty, NULL);
        XtVaGetValues(sub_l, XmNy, &sy, NULL);
        XtVaGetValues(pin_tgl, XmNx, &px, NULL);
        XtVaGetValues(share, XmNx, &shx, NULL);
        XtVaGetValues(save, XmNx, &svx, NULL);
        CHECK(bx < fx && fx < tx);
        CHECK(tx < px && px < shx && shx < svx);
        CHECK(ty < sy);
        CHECK(!rects_overlap(back, find_btn));
        CHECK(!rects_overlap(find_btn, title_l));
        CHECK(!rects_overlap(title_l, sub_l));
        CHECK(!rects_overlap(title_l, pin_tgl));
        CHECK(!rects_overlap(pin_tgl, share));
        CHECK(!rects_overlap(share, save));
    }

    /* 5. Title alignment modes and custom title widget. */
    {
        Position x_beg = 0, x_ctr = 0, x_end = 0;
        XtVaSetValues(hb, XmNheaderBarTitleAlignment, XmHEADER_BAR_TITLE_BEGINNING, NULL);
        pump(app, dpy);
        XtVaGetValues(title_l, XmNx, &x_beg, NULL);
        XtVaSetValues(hb, XmNheaderBarTitleAlignment, XmHEADER_BAR_TITLE_CENTER, NULL);
        pump(app, dpy);
        XtVaGetValues(title_l, XmNx, &x_ctr, NULL);
        XtVaSetValues(hb, XmNheaderBarTitleAlignment, XmHEADER_BAR_TITLE_END, NULL);
        pump(app, dpy);
        XtVaGetValues(title_l, XmNx, &x_end, NULL);
        CHECK(x_beg <= x_ctr && x_ctr <= x_end && x_beg < x_end);
        XtVaSetValues(hb, XmNheaderBarTitleAlignment, XmHEADER_BAR_TITLE_CENTER, NULL);
        pump(app, dpy);

        Widget custom = XtVaCreateManagedWidget("customTitle", xmLabelWidgetClass, hb, NULL);
        CHECK(XmHeaderBarSetTitleWidget(hb, custom));
        pump(app, dpy);
        CHECK(XmHeaderBarGetTitleWidget(hb) == custom);
        CHECK(!XtIsManaged(title_l) && !XtIsManaged(sub_l));
        CHECK(XmHeaderBarSetTitleWidget(hb, NULL));
        pump(app, dpy);
        CHECK(XmHeaderBarGetTitleWidget(hb) == NULL);
        CHECK(XtIsManaged(title_l) && XtIsManaged(sub_l));
        XtDestroyWidget(custom);
        pump(app, dpy);
    }

    /* 6. Narrow-width overflow: priority eviction, overflow menu dispatch, restoration. */
    XtVaSetValues(hb, XmNwidth, 220, NULL);
    pump(app, dpy);
    CHECK(XmHeaderBarGetOverflowCount(hb) >= 2);
    CHECK(XtIsManaged(ov_btn));
    CHECK(!XmHeaderBarIsChildOverflowed(hb, back)); /* non-overflowable pinned! */
    CHECK(XmHeaderBarIsChildOverflowed(hb, pin_tgl)); /* priority 1 evicted first */
    CHECK(XmHeaderBarIsChildOverflowed(hb, share));   /* priority 2 evicted next */
    CHECK(!rects_overlap(back, ov_btn));
    CHECK(!rects_overlap(title_l, ov_btn));

    /* Invoke overflowed PushButton (share) and ToggleButton (pin_tgl). */
    CHECK(XmHeaderBarInvokeOverflowChild(hb, share, NULL));
    CHECK(share_log.count == 1 && ov_log.count == 1 &&
          ov_log.last_reason == XmHEADER_BAR_REASON_OVERFLOW_ACTIVATED &&
          ov_log.last_child == share);
    CHECK(!XmToggleButtonGetState(pin_tgl));
    CHECK(XmHeaderBarInvokeOverflowChild(hb, pin_tgl, NULL));
    CHECK(XmToggleButtonGetState(pin_tgl));
    CHECK(pin_log.count == 1 && ov_log.count == 2 && ov_log.last_child == pin_tgl);

    /* Non-overflowed child rejected by InvokeOverflowChild. */
    CHECK(!XmHeaderBarInvokeOverflowChild(hb, back, NULL));

    /* Direct activation of synchronized overflow menu item works too. */
    {
        WidgetList items = NULL;
        Cardinal nitems = 0;
        Boolean triggered = False;
        XtVaGetValues(ov_menu, XmNchildren, &items, XmNnumChildren, &nitems, NULL);
        CHECK(nitems >= 2);
        for (Cardinal i = 0; i < nitems; ++i) {
            XtPointer ud = NULL;
            if (!XtIsManaged(items[i]))
                continue;
            XtVaGetValues(items[i], XmNuserData, &ud, NULL);
            if ((Widget)ud == share) {
                XtCallCallbacks(items[i], XmNactivateCallback, NULL);
                triggered = True;
                break;
            }
        }
        CHECK(triggered && share_log.count == 2 && ov_log.count == 3);
    }

    /* Keyboard focus reaches pinned visible control and overflow button. */
    CHECK(XmProcessTraversal(back, XmTRAVERSE_CURRENT));
    CHECK(XmProcessTraversal(ov_btn, XmTRAVERSE_CURRENT));

    /* Real pointer hover, click, and dynamic mutation while overflowed must
     * never crash and must actually pop up the synchronized overflow menu. */
    {
        XEvent ev;
        Widget menu_shell = XtParent(ov_menu);
        XmString new_lbl = XmStringCreateLocalized((char *)"Export PDF");
        XtVaSetValues(share, XmNlabelString, new_lbl, NULL);
        XmStringFree(new_lbl);
        XtSetSensitive(share, False);
        pump(app, dpy);

        WidgetList items = NULL;
        Cardinal nitems = 0;
        Boolean saw_updated = False;
        XtVaGetValues(ov_menu, XmNchildren, &items, XmNnumChildren, &nitems, NULL);
        for (Cardinal i = 0; i < nitems; ++i) {
            XtPointer ud = NULL;
            XtVaGetValues(items[i], XmNuserData, &ud, NULL);
            if ((Widget)ud == share) {
                XmString ilbl = NULL;
                char *txt = NULL;
                XtVaGetValues(items[i], XmNlabelString, &ilbl, NULL);
                if (ilbl) {
                    txt = XmStringUnparse(ilbl, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                                          NULL, 0, XmOUTPUT_ALL);
                    XmStringFree(ilbl);
                }
                CHECK(txt != NULL && strcmp(txt, "Export PDF") == 0);
                CHECK(!XtIsSensitive(items[i]));
                XtFree(txt);
                saw_updated = True;
            }
        }
        CHECK(saw_updated);
        XtSetSensitive(share, True);
        pump(app, dpy);

        {
            Position rx = 0, ry = 0;
            XtTranslateCoords(ov_btn, 4, 4, &rx, &ry);
            memset(&ev, 0, sizeof(ev));
            ev.xcrossing.type = EnterNotify;
            ev.xcrossing.display = dpy;
            ev.xcrossing.window = XtWindow(ov_btn);
            ev.xcrossing.root = RootWindowOfScreen(XtScreen(ov_btn));
            ev.xcrossing.same_screen = True;
            ev.xcrossing.x = 4;
            ev.xcrossing.y = 4;
            ev.xcrossing.x_root = rx;
            ev.xcrossing.y_root = ry;
            XtDispatchEvent(&ev);

            memset(&ev, 0, sizeof(ev));
            ev.xbutton.type = ButtonPress;
            ev.xbutton.display = dpy;
            ev.xbutton.window = XtWindow(ov_btn);
            ev.xbutton.root = RootWindowOfScreen(XtScreen(ov_btn));
            ev.xbutton.same_screen = True;
            ev.xbutton.button = Button1;
            ev.xbutton.x = 4;
            ev.xbutton.y = 4;
            ev.xbutton.x_root = rx;
            ev.xbutton.y_root = ry;
            ev.xbutton.time = CurrentTime;
            XtDispatchEvent(&ev);
            ev.xbutton.type = ButtonRelease;
            ev.xbutton.state = Button1Mask;
            ev.xbutton.time = CurrentTime;
            XtDispatchEvent(&ev);
            pump(app, dpy);
            CHECK(((ShellWidget)menu_shell)->shell.popped_up);
            XtUnmanageChild(ov_menu);
            pump(app, dpy);

            /* Keyboard space on overflow button pops up the menu; invoking
             * the overflow button activation again while open toggles it
             * closed cleanly. */
            memset(&ev, 0, sizeof(ev));
            ev.xkey.type = KeyPress;
            ev.xkey.display = dpy;
            ev.xkey.window = XtWindow(ov_btn);
            ev.xkey.root = RootWindowOfScreen(XtScreen(ov_btn));
            ev.xkey.same_screen = True;
            ev.xkey.keycode = XKeysymToKeycode(dpy, XK_space);
            ev.xkey.time = CurrentTime;
            XtDispatchEvent(&ev);
            pump(app, dpy);
            CHECK(((ShellWidget)menu_shell)->shell.popped_up);
            XtCallCallbacks(ov_btn, XmNactivateCallback, NULL);
            pump(app, dpy);
            CHECK(!((ShellWidget)menu_shell)->shell.popped_up);

            /* Widening the header bar so overflow clears auto-dismisses an
             * open overflow popup menu. */
            click_widget(dpy, ov_btn);
            pump(app, dpy);
            CHECK(((ShellWidget)menu_shell)->shell.popped_up);
            {
                /* Real pointer click on an overflow menu entry dispatches the
                 * control and pops the overflow menu down cleanly. */
                Widget share_item = NULL;
                unsigned before_share = share_log.count;
                unsigned before_ov = ov_log.count;
                XtVaGetValues(ov_menu, XmNchildren, &items, XmNnumChildren, &nitems, NULL);
                for (Cardinal i = 0; i < nitems; ++i) {
                    XtPointer ud = NULL;
                    if (!XtIsManaged(items[i]))
                        continue;
                    XtVaGetValues(items[i], XmNuserData, &ud, NULL);
                    if ((Widget)ud == share) {
                        share_item = items[i];
                        break;
                    }
                }
                CHECK(share_item != NULL);
                click_widget(dpy, share_item);
                pump(app, dpy);
                CHECK(share_log.count == before_share + 1);
                CHECK(ov_log.count == before_ov + 1);
                CHECK(!((ShellWidget)menu_shell)->shell.popped_up);
            }

            click_widget(dpy, ov_btn);
            pump(app, dpy);
            CHECK(((ShellWidget)menu_shell)->shell.popped_up);
            XtVaSetValues(hb, XmNwidth, 580, NULL);
            pump(app, dpy);
            CHECK(XmHeaderBarGetOverflowCount(hb) == 0);
            CHECK(!((ShellWidget)menu_shell)->shell.popped_up);

            /* Shrink back and verify making XmHeaderBar (or an ancestor)
             * insensitive while the overflow popup is posted auto-dismisses
             * the popup and blocks re-posting. */
            XtVaSetValues(hb, XmNwidth, 220, NULL);
            pump(app, dpy);
            CHECK(XmHeaderBarGetOverflowCount(hb) >= 2);
            click_widget(dpy, ov_btn);
            pump(app, dpy);
            CHECK(((ShellWidget)menu_shell)->shell.popped_up);
            XtSetSensitive(hb, False);
            pump(app, dpy);
            CHECK(!((ShellWidget)menu_shell)->shell.popped_up);
            XtCallCallbacks(ov_btn, XmNactivateCallback, NULL);
            pump(app, dpy);
            CHECK(!((ShellWidget)menu_shell)->shell.popped_up);
            XtSetSensitive(hb, True);
            pump(app, dpy);

            click_widget(dpy, ov_btn);
            pump(app, dpy);
            CHECK(((ShellWidget)menu_shell)->shell.popped_up);
            XtSetSensitive(board, False);
            pump(app, dpy);
            CHECK(!((ShellWidget)menu_shell)->shell.popped_up);
            XtSetSensitive(board, True);
            pump(app, dpy);
        }

        /* Overflow label reset to NULL restores default "More". */
        XtVaSetValues(hb, XmNheaderBarOverflowLabel, NULL, NULL);
        pump(app, dpy);
        {
            XmString ovl = NULL;
            char *ovt = NULL;
            XtVaGetValues(ov_btn, XmNlabelString, &ovl, NULL);
            CHECK(ovl != NULL);
            ovt = XmStringUnparse(ovl, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                                  NULL, 0, XmOUTPUT_ALL);
            CHECK(ovt != NULL && strcmp(ovt, "More") == 0);
            XtFree(ovt);
            XmStringFree(ovl);
        }
    }

    /* Gadget controls (PushButtonGadget + ToggleButtonGadget) overflow safely
     * without crashing, stay hidden offscreen, and restore cleanly on widen. */
    {
        ActionLog gad_log = {0};
        XmString gt = XmStringCreateLocalized((char *)"Long Header Bar Title");
        Widget ghb = XmVaCreateManagedHeaderBar(
            board, (char *)"gadgetBar", XmNheaderBarTitle, gt,
            XmNwidth, 130, XmNy, 150, NULL);
        Widget gpb = XtVaCreateManagedWidget("gPush", xmPushButtonGadgetClass, ghb,
                                             XmNheaderBarSlot, XmHEADER_BAR_SLOT_TRAILING,
                                             XmNheaderBarOverflowable, True, NULL);
        Widget gtb = XtVaCreateManagedWidget("gToggle", xmToggleButtonGadgetClass, ghb,
                                             XmNheaderBarSlot, XmHEADER_BAR_SLOT_TRAILING,
                                             XmNheaderBarOverflowable, True, NULL);
        XmStringFree(gt);
        XtAddCallback(gpb, XmNactivateCallback, on_button, &gad_log);
        pump(app, dpy);
        CHECK(XmHeaderBarIsChildOverflowed(ghb, gpb));
        CHECK(XmHeaderBarIsChildOverflowed(ghb, gtb));
        CHECK(XmHeaderBarInvokeOverflowChild(ghb, gpb, NULL));
        CHECK(gad_log.count == 1);
        CHECK(!XmToggleButtonGadgetGetState(gtb));
        CHECK(XmHeaderBarInvokeOverflowChild(ghb, gtb, NULL));
        CHECK(XmToggleButtonGadgetGetState(gtb));
        XtVaSetValues(ghb, XmNwidth, 520, NULL);
        pump(app, dpy);
        CHECK(!XmHeaderBarIsChildOverflowed(ghb, gpb));
        CHECK(!XmHeaderBarIsChildOverflowed(ghb, gtb));

        /* Second SLOT_TITLE child demotes previous title cleanly without overlap. */
        Widget t1 = XtVaCreateManagedWidget("titleOne", xmLabelWidgetClass, ghb,
                                            XmNheaderBarSlot, XmHEADER_BAR_SLOT_TITLE, NULL);
        pump(app, dpy);
        Widget t2 = XtVaCreateManagedWidget("titleTwo", xmLabelWidgetClass, ghb,
                                            XmNheaderBarSlot, XmHEADER_BAR_SLOT_TITLE, NULL);
        pump(app, dpy);
        CHECK(XmHeaderBarGetTitleWidget(ghb) == t2);
        CHECK(!rects_overlap(t1, t2));
        XtDestroyWidget(ghb);
        pump(app, dpy);
    }

    /* Extreme tiny widths never crash or produce X errors; wide restores all. */
    XtVaSetValues(hb, XmNwidth, 60, XmNheight, 20, NULL);
    pump(app, dpy);
    XtVaSetValues(hb, XmNwidth, 16, XmNheight, 10, NULL);
    pump(app, dpy);
    XtVaSetValues(hb, XmNwidth, 1, XmNheight, 1, NULL);
    pump(app, dpy);
    XtVaSetValues(hb, XmNwidth, 580, XmNheight, 0, NULL);
    pump(app, dpy);
    CHECK(XmHeaderBarGetOverflowCount(hb) == 0);
    CHECK(XmHeaderBarGetVisibleControlCount(hb) == 5);
    CHECK(!XtIsManaged(ov_btn));

    /* 7. RTL mirroring (create-only XmNlayoutDirection = XmRIGHT_TO_LEFT). */
    {
        XmString rt = XmStringCreateLocalized((char *)"RTL Header");
        Widget rhb = XmVaCreateManagedHeaderBar(
            board, (char *)"rtlHeader",
            XmNheaderBarTitle, rt,
            XmNlayoutDirection, XmRIGHT_TO_LEFT,
            XmNwidth, 520,
            XmNy, 100,
            NULL);
        Widget r_lead = XtVaCreateManagedWidget("rLead", xmPushButtonWidgetClass, rhb,
                                                XmNheaderBarSlot, XmHEADER_BAR_SLOT_LEADING,
                                                XmNheaderBarOverflowable, False, NULL);
        Widget r_trail = XtVaCreateManagedWidget("rTrail", xmPushButtonWidgetClass, rhb,
                                                 XmNheaderBarSlot, XmHEADER_BAR_SLOT_TRAILING,
                                                 XmNheaderBarOverflowable, True, NULL);
        Widget r_title = XmHeaderBarGetTitleLabel(rhb);
        Position lx = 0, tx = 0, rx = 0;
        XmStringFree(rt);
        pump(app, dpy);

        XtVaGetValues(r_lead, XmNx, &lx, NULL);
        XtVaGetValues(r_title, XmNx, &tx, NULL);
        XtVaGetValues(r_trail, XmNx, &rx, NULL);
        /* In RTL, leading is on physical right and trailing is on physical left. */
        CHECK(rx < tx && tx < lx);
        CHECK(!rects_overlap(r_trail, r_title));
        CHECK(!rects_overlap(r_title, r_lead));

        /* Narrow RTL places overflow button on physical left. */
        XtVaSetValues(rhb, XmNwidth, 140, NULL);
        pump(app, dpy);
        CHECK(XmHeaderBarGetOverflowCount(rhb) == 1);
        {
            Position ovx = 0, rlx = 0;
            XtVaGetValues(XmHeaderBarGetOverflowButton(rhb), XmNx, &ovx, NULL);
            XtVaGetValues(r_lead, XmNx, &rlx, NULL);
            CHECK(ovx < rlx);
        }
        XtDestroyWidget(rhb);
        pump(app, dpy);
    }

    /* 8. All 4 appearance profiles, density, and live DPI scale. */
    {
        static const XmAppearanceProfile profiles[] = {
            XmAPPEARANCE_CLASSIC,
            XmAPPEARANCE_MODERN_LIGHT,
            XmAPPEARANCE_HIGH_CONTRAST,
            XmAPPEARANCE_MODERN_DARK
        };
        for (size_t i = 0; i < XtNumber(profiles); ++i) {
            CHECK(XmApplyAppearanceProfile(dpy, profiles[i]));
            pump(app, dpy);
            CHECK(!rects_overlap(back, find_btn));
            CHECK(!rects_overlap(title_l, sub_l));
        }
        CHECK(XmApplyAppearanceDensity(dpy, XmAPPEARANCE_DENSITY_COMPACT));
        pump(app, dpy);
        {
            Dimension sp_c = 0, sp_n = 0, mw_c = 0, mw_n = 0;
            XtVaGetValues(hb, XmNspacing, &sp_c, XmNmarginWidth, &mw_c, NULL);
            CHECK(XmApplyAppearanceDensity(dpy, XmAPPEARANCE_DENSITY_COMFORTABLE));
            pump(app, dpy);
            XtVaGetValues(hb, XmNspacing, &sp_n, XmNmarginWidth, &mw_n, NULL);
            CHECK(sp_c < sp_n && mw_c < mw_n);
        }
        CHECK(XmSetDisplayScaleOverride(dpy, 2.0));
        pump(app, dpy);
        CHECK(!rects_overlap(title_l, sub_l));
        XmClearDisplayScaleOverride(dpy);
        pump(app, dpy);
    }

    /* 9. Accessibility projection: role, name, description, fallback name. */
    {
        XmAccessibility *a = XmAccessibilityCreate(shell, "HeaderBarTest");
        XmAccessibleId id;
        XmAccessibleInfo info;
        CHECK(a != NULL);
        id = XmAccessibilityWidget(a, hb);
        CHECK(id != XmACCESSIBLE_NONE);
        CHECK(XmAccessibilityQuery(a, id, &info));
        CHECK(info.role == XmACCESSIBLE_PANEL);
        CHECK(info.name != NULL && strcmp(info.name, "Project Notes") == 0);
        CHECK(info.description != NULL && strcmp(info.description, "Synced") == 0);
        XmAccessibleInfoClear(&info);

        /* Clearing title falls back to "Header bar". */
        XtVaSetValues(hb, XmNheaderBarTitle, NULL, XmNheaderBarSubtitle, NULL, NULL);
        pump(app, dpy);
        CHECK(XmAccessibilityQuery(a, id, &info));
        CHECK(info.name != NULL && strcmp(info.name, "Header bar") == 0);
        XmAccessibleInfoClear(&info);
        XmAccessibilityDestroy(a);
    }

    /* 10. Teardown & callback-triggered destruction reentrancy. */
    {
        ActionLog d_btn = {0};
        OverflowLog d_ov = {0};
        Widget bar1 = XmVaCreateManagedHeaderBar(board, (char *)"doomed1",
                                                 XmNwidth, 80, XmNy, 200, NULL);
        Widget b1 = XtVaCreateManagedWidget("act1", xmPushButtonWidgetClass, bar1,
                                            XmNheaderBarSlot, XmHEADER_BAR_SLOT_TRAILING,
                                            XmNheaderBarOverflowable, True, NULL);
        Widget bar2 = XmVaCreateManagedHeaderBar(board, (char *)"doomed2",
                                                 XmNwidth, 80, XmNy, 260, NULL);
        Widget b2 = XtVaCreateManagedWidget("act2", xmPushButtonWidgetClass, bar2,
                                            XmNheaderBarSlot, XmHEADER_BAR_SLOT_TRAILING,
                                            XmNheaderBarOverflowable, True, NULL);
        d_btn.destroy_target_parent = True;
        d_ov.destroy_bar = True;
        XtAddCallback(b1, XmNactivateCallback, on_button, &d_btn);
        XtAddCallback(bar2, XmNheaderBarOverflowCallback, on_overflow, &d_ov);
        pump(app, dpy);
        /* Ensure both buttons are overflowed by adding a long title. */
        {
            XmString long_t = XmStringCreateLocalized((char *)"Long Header Bar Title");
            XtVaSetValues(bar1, XmNheaderBarTitle, long_t, NULL);
            XtVaSetValues(bar2, XmNheaderBarTitle, long_t, NULL);
            XmStringFree(long_t);
        }
        pump(app, dpy);
        CHECK(XmHeaderBarIsChildOverflowed(bar1, b1));
        CHECK(XmHeaderBarIsChildOverflowed(bar2, b2));
        CHECK(XmHeaderBarInvokeOverflowChild(bar1, b1, NULL));
        CHECK(d_btn.count == 1);
        CHECK(XmHeaderBarInvokeOverflowChild(bar2, b2, NULL));
        CHECK(d_ov.count == 1);
        pump(app, dpy);
    }

    /* 11. Adversarial overflow popup & external-destruction lifecycle under ASan:
     * destroying an overflowed control, an overflow menu item, the overflow
     * button, the overflow menu, or the HeaderBar itself while the popup is
     * posted must auto-dismiss cleanly and never trigger heap-use-after-free. */
    {
        XmString lt = XmStringCreateLocalized((char *)"Long Lifecycle Title");
        Widget lhb = XmVaCreateManagedHeaderBar(
            board, (char *)"lifeBar", XmNheaderBarTitle, lt,
            XmNwidth, 130, XmNy, 200, NULL);
        Widget la1 = XtVaCreateManagedWidget("la1", xmPushButtonWidgetClass, lhb,
                                             XmNheaderBarSlot, XmHEADER_BAR_SLOT_TRAILING,
                                             XmNheaderBarOverflowable, True,
                                             XmNheaderBarPriority, 3, NULL);
        Widget la2 = XtVaCreateManagedWidget("la2", xmPushButtonWidgetClass, lhb,
                                             XmNheaderBarSlot, XmHEADER_BAR_SLOT_TRAILING,
                                             XmNheaderBarOverflowable, True,
                                             XmNheaderBarPriority, 2, NULL);
        Widget la3 = XtVaCreateManagedWidget("la3", xmPushButtonWidgetClass, lhb,
                                             XmNheaderBarSlot, XmHEADER_BAR_SLOT_TRAILING,
                                             XmNheaderBarOverflowable, True,
                                             XmNheaderBarPriority, 1, NULL);
        Widget l_btn, l_menu, l_shell;
        WidgetList items = NULL;
        Cardinal nitems = 0;
        Widget la2_item = NULL;

        pump(app, dpy);
        CHECK(XmHeaderBarGetOverflowCount(lhb) >= 2);
        CHECK(XmHeaderBarIsChildOverflowed(lhb, la3));
        CHECK(XmHeaderBarIsChildOverflowed(lhb, la2));
        l_btn = XmHeaderBarGetOverflowButton(lhb);
        l_menu = XmHeaderBarGetOverflowMenu(lhb);
        CHECK(l_btn != NULL && l_menu != NULL);
        l_shell = XtParent(l_menu);

        /* Post overflow popup and externally destroy overflowed child la3. */
        click_widget(dpy, l_btn);
        pump(app, dpy);
        CHECK(((ShellWidget)l_shell)->shell.popped_up);
        XtDestroyWidget(la3);
        pump(app, dpy);
        XtVaSetValues(lhb, XmNwidth, 128, NULL);
        pump(app, dpy);

        /* Externally destroy an overflow menu item directly, then resize & repost. */
        XtVaGetValues(l_menu, XmNchildren, &items, XmNnumChildren, &nitems, NULL);
        for (Cardinal i = 0; i < nitems; ++i) {
            XtPointer ud = NULL;
            XtVaGetValues(items[i], XmNuserData, &ud, NULL);
            if ((Widget)ud == la2) {
                la2_item = items[i];
                break;
            }
        }
        CHECK(la2_item != NULL);
        XtDestroyWidget(la2_item);
        pump(app, dpy);
        XtVaSetValues(lhb, XmNwidth, 126, NULL);
        pump(app, dpy);

        /* Repost overflow popup if closed, then externally destroy overflow_button. */
        if (!((ShellWidget)l_shell)->shell.popped_up &&
            XmHeaderBarGetOverflowCount(lhb) > 0) {
            click_widget(dpy, l_btn);
            pump(app, dpy);
        }
        CHECK(((ShellWidget)l_shell)->shell.popped_up);
        XtDestroyWidget(l_btn);
        pump(app, dpy);
        CHECK(XmHeaderBarGetOverflowButton(lhb) == NULL);
        CHECK(!((ShellWidget)l_shell)->shell.popped_up);
        XtVaSetValues(lhb, XmNheaderBarOverflowLabel, (char *)"Menu", NULL);
        XtVaSetValues(lhb, XmNwidth, 520, NULL);
        pump(app, dpy);
        XtVaSetValues(lhb, XmNwidth, 120, NULL);
        pump(app, dpy);
        (void)la1;
        XtDestroyWidget(lhb);
        pump(app, dpy);

        /* Externally destroy overflow_menu itself while posted, then resize & destroy bar. */
        Widget lhb2 = XmVaCreateManagedHeaderBar(
            board, (char *)"lifeBar2", XmNheaderBarTitle, lt,
            XmNwidth, 130, XmNy, 240, NULL);
        (void)XtVaCreateManagedWidget("lb1", xmPushButtonWidgetClass, lhb2,
                                      XmNheaderBarSlot, XmHEADER_BAR_SLOT_TRAILING,
                                      XmNheaderBarOverflowable, True, NULL);
        (void)XtVaCreateManagedWidget("lb2", xmPushButtonWidgetClass, lhb2,
                                      XmNheaderBarSlot, XmHEADER_BAR_SLOT_TRAILING,
                                      XmNheaderBarOverflowable, True, NULL);
        pump(app, dpy);
        CHECK(XmHeaderBarGetOverflowCount(lhb2) >= 1);
        l_btn = XmHeaderBarGetOverflowButton(lhb2);
        l_menu = XmHeaderBarGetOverflowMenu(lhb2);
        l_shell = XtParent(l_menu);
        click_widget(dpy, l_btn);
        pump(app, dpy);
        CHECK(((ShellWidget)l_shell)->shell.popped_up);
        XtDestroyWidget(l_menu);
        pump(app, dpy);
        CHECK(XmHeaderBarGetOverflowMenu(lhb2) == NULL);
        XtVaSetValues(lhb2, XmNwidth, 120, NULL);
        pump(app, dpy);
        click_widget(dpy, l_btn);
        pump(app, dpy);
        XtVaSetValues(lhb2, XmNwidth, 520, NULL);
        pump(app, dpy);
        XtDestroyWidget(lhb2);
        pump(app, dpy);

        /* Destroy XmHeaderBar itself while its overflow popup is posted. */
        Widget lhb3 = XmVaCreateManagedHeaderBar(
            board, (char *)"lifeBar3", XmNheaderBarTitle, lt,
            XmNwidth, 130, XmNy, 280, NULL);
        (void)XtVaCreateManagedWidget("lc1", xmPushButtonWidgetClass, lhb3,
                                      XmNheaderBarSlot, XmHEADER_BAR_SLOT_TRAILING,
                                      XmNheaderBarOverflowable, True, NULL);
        pump(app, dpy);
        CHECK(XmHeaderBarGetOverflowCount(lhb3) >= 1);
        l_btn = XmHeaderBarGetOverflowButton(lhb3);
        l_menu = XmHeaderBarGetOverflowMenu(lhb3);
        l_shell = XtParent(l_menu);
        click_widget(dpy, l_btn);
        pump(app, dpy);
        CHECK(((ShellWidget)l_shell)->shell.popped_up);
        XtDestroyWidget(lhb3);
        pump(app, dpy);
        XmStringFree(lt);
    }

    /* Stretched XmHeaderBar inside XmStackLayout: updating subtitle/title must
     * keep trailing controls aligned to the stretched width instead of laying
     * them out at the rejected natural width. */
    {
        Widget stack = XmVaCreateManagedStackLayout(
            board, (char *)"stretchStack",
            XmNorientation, XmVERTICAL,
            XmNspacing, 0,
            XmNmarginWidth, 0,
            XmNmarginHeight, 0,
            XmNstackCrossAlignment, XmSTACK_CROSS_STRETCH,
            XmNx, 0, XmNy, 320,
            XmNwidth, 520, XmNheight, 120,
            NULL);
        XmString st_title = XmStringCreateLocalized((char *)"Magnifier");
        XmString st_sub1 = XmStringCreateLocalized((char *)"150% (Active)");
        XmString st_sub2 = XmStringCreateLocalized((char *)"100% (Normal)");
        Widget shb = XmVaCreateManagedHeaderBar(
            stack, (char *)"stretchHeader",
            XmNheaderBarTitle, st_title,
            XmNheaderBarSubtitle, st_sub1,
            XmNheaderBarTitleAlignment, XmHEADER_BAR_TITLE_BEGINNING,
            XmNmarginWidth, 12,
            XmNmarginHeight, 8,
            NULL);
        Widget s_reset = XtVaCreateManagedWidget(
            "stretchReset", xmPushButtonWidgetClass, shb,
            XmNheaderBarSlot, XmHEADER_BAR_SLOT_TRAILING,
            NULL);
        Widget s_close = XtVaCreateManagedWidget(
            "stretchClose", xmPushButtonWidgetClass, shb,
            XmNheaderBarSlot, XmHEADER_BAR_SLOT_TRAILING,
            NULL);
        Position close_x_before = 0, close_x_after = 0;
        Dimension close_w = 0, shb_w = 0;

        pump(app, dpy);
        XtVaGetValues(shb, XmNwidth, &shb_w, NULL);
        XtVaGetValues(s_close, XmNx, &close_x_before, XmNwidth, &close_w, NULL);
        CHECK(shb_w == 520);
        CHECK((int)close_x_before + (int)close_w >= 500);

        /* Trigger SetValues on subtitle while automatic_width is True and
         * parent XmStackLayout keeps the stretched 520 px width. */
        XtVaSetValues(shb, XmNheaderBarSubtitle, st_sub2, NULL);
        pump(app, dpy);
        XtVaGetValues(shb, XmNwidth, &shb_w, NULL);
        XtVaGetValues(s_close, XmNx, &close_x_after, XmNwidth, &close_w, NULL);
        CHECK(shb_w == 520);
        CHECK(close_x_after == close_x_before);
        CHECK((int)close_x_after + (int)close_w >= 500);

        (void)s_reset;
        XmStringFree(st_title);
        XmStringFree(st_sub1);
        XmStringFree(st_sub2);
        XtDestroyWidget(stack);
        pump(app, dpy);
    }

    {
        Display *display = XtDisplay(shell);
        XtDestroyWidget(shell);
        XtCloseDisplay(display);
    }
    XtDestroyApplicationContext(app);
    printf("PASS header-bar: %u checks\n", checks);
    return EXIT_SUCCESS;
}
