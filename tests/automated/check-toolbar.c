#include <X11/IntrinsicP.h>
#include <X11/ShellP.h>
#include <X11/keysym.h>
#include <Xm/Accessible.h>
#include <Xm/List.h>
#include <Xm/PushB.h>
#include <Xm/RowColumn.h>
#include <Xm/Toolbar.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks;
static unsigned callbacks;
static const char *last_id;

#define CHECK(x) do { \
    if (!(x)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); \
        return EXIT_FAILURE; \
    } \
    ++checks; \
} while (0)

static void activated(Widget widget, XtPointer client, XtPointer call)
{
    XmToolbarCallbackStruct *callback = (XmToolbarCallbackStruct *)call;
    (void)widget;
    (void)client;
    ++callbacks;
    last_id = callback ? callback->id : NULL;
}

static void pump(XtAppContext app, Display *dpy)
{
    XSync(dpy, False);
    for (int i = 0; i < 64 && XtAppPending(app); ++i)
        XtAppProcessEvent(app, XtIMAll);
    XSync(dpy, False);
}

int main(int argc, char **argv)
{
    XtAppContext app;
    Widget shell, row, list, toolbar, blank_overflow_toolbar;
    XmString fixed, important, secondary, seldom;
    XmToolbarAction actions[4], replacement;
    int *positions = NULL, count = 0;
    XmAccessibility *accessibility;
    XmAccessibleInfo info;
    XmAccessibleId id;

    (void)argv;
    shell = XtVaAppInitialize(&app, "ToolbarTest", NULL, 0, &argc, argv,
                              NULL, XmNwidth, 360, XmNheight, 140, NULL);
    row = XmCreateRowColumn(shell, (char *)"row", NULL, 0);
    XtManageChild(row);
    /* A null optional overflow label must construct a usable toolbar just as
     * a later SetValues update to NULL does. */
    blank_overflow_toolbar = XmVaCreateManagedToolbar(
        row, (char *)"blankOverflowToolbar", XmNtoolbarOverflowLabel,
        NULL, NULL);
    CHECK(blank_overflow_toolbar != NULL);
    list = XmCreateList(row, (char *)"items", NULL, 0);
    fixed = XmStringCreateLocalized((char *)"Keep selected");
    XmListAddItem(list, fixed, 0);
    XmStringFree(fixed);
    XtManageChild(list);
    XmListSelectPos(list, 1, False);

    fixed = XmStringCreateLocalized((char *)"Fixed");
    important = XmStringCreateLocalized((char *)"Important");
    secondary = XmStringCreateLocalized((char *)"Secondary action");
    seldom = XmStringCreateLocalized((char *)"Seldom used action");
    actions[0] = (XmToolbarAction){"fixed", fixed, NULL, False, 0, NULL};
    actions[1] = (XmToolbarAction){"important", important, NULL, True, 10, NULL};
    actions[2] = (XmToolbarAction){"secondary", secondary, NULL, True, 5, NULL};
    actions[3] = (XmToolbarAction){"seldom", seldom, NULL, True, 1, NULL};
    toolbar = XmVaCreateManagedToolbar(row, (char *)"toolbar",
                                      XmNwidth, 120, XmNheight, 32, NULL);
    XtAddCallback(toolbar, XmNtoolbarActivateCallback, activated, NULL);
    XmToolbarSetActions(toolbar, actions, 4);
    {
        Pixmap icons[4] = {None, None, None, None};
        XmToolbarSetActionIcons(toolbar, icons, 4);
    }
    XmStringFree(fixed);
    XmStringFree(important);
    XmStringFree(secondary);
    XmStringFree(seldom);

    CHECK(XmToolbarGetActionCount(toolbar) == 4);
    XtRealizeWidget(shell);
    XSync(XtDisplay(shell), False);
    XtResizeWidget(toolbar, 120, 32, 0);
    XSync(XtDisplay(shell), False);
    CHECK(XmToolbarGetVisibleActionCount(toolbar) >= 1);
    CHECK(XmToolbarGetOverflowCount(toolbar) > 0);
    CHECK(XmToolbarGetVisibleActionCount(toolbar) +
              XmToolbarGetOverflowCount(toolbar) == 4);
    {
        Widget button = XmToolbarGetActionButton(toolbar, 0, False);
        XtWidgetGeometry request = {0}, reply = {0};
        XtGeometryHandler gm =
            ((CompositeWidgetClass)XtClass(toolbar))->composite_class.geometry_manager;
        CHECK(button != NULL && gm != NULL);
        request.request_mode = CWWidth | CWHeight;
        request.width = button->core.width;
        request.height = button->core.height;
        CHECK(XtMakeGeometryRequest(button, &request, &reply) == XtGeometryYes);
        /* Verify the composite geometry manager directly: matching non-query
         * requests return XtGeometryDone (which Xt maps to XtGeometryYes for
         * XtMakeGeometryRequest callers) and query-only requests return Yes. */
        CHECK(gm(button, &request, &reply) == XtGeometryDone);
        request.request_mode = CWWidth | CWHeight | XtCWQueryOnly;
        CHECK(gm(button, &request, &reply) == XtGeometryYes);
    }

    XmToolbarInvoke(toolbar, 1, NULL);
    CHECK(callbacks == 1 && last_id && strcmp(last_id, "important") == 0);

    /* Exercise real pointer hover/click, keyboard Space, popup state,
     * overflow menu activation, and live label/sensitivity synchronization. */
    {
        Display *dpy = XtDisplay(shell);
        Widget ov_btn = XtNameToWidget(toolbar, (char *)"overflow");
        Widget act3_btn = XmToolbarGetActionButton(toolbar, 3, False);
        Widget ov_item = XmToolbarGetActionButton(toolbar, 3, True);
        Widget ov_menu, menu_shell;
        XmString updated_lbl, menu_lbl = NULL;
        char *menu_txt = NULL;
        Position rx = 0, ry = 0;
        XEvent ev;

        XtVaSetValues(row, XmNresizeWidth, False, NULL);
        XtResizeWidget(row, 120, 140, 0);
        XtResizeWidget(toolbar, 120, 32, 0);
        pump(app, dpy);
        CHECK(XmToolbarGetOverflowCount(toolbar) > 0);
        CHECK(ov_btn != NULL && XmIsPushButton(ov_btn) && XtIsManaged(ov_btn));
        CHECK(act3_btn != NULL && ov_item != NULL);
        ov_menu = XtParent(ov_item);
        CHECK(ov_menu != NULL && XmIsRowColumn(ov_menu));
        menu_shell = XtParent(ov_menu);
        CHECK(menu_shell != NULL && XtIsShell(menu_shell));

        /* Mutating the primary action button while overflowed updates the
         * synchronized overflow menu entry immediately. */
        updated_lbl = XmStringCreateLocalized((char *)"Export PDF");
        XtVaSetValues(act3_btn, XmNlabelString, updated_lbl, NULL);
        XmStringFree(updated_lbl);
        XtSetSensitive(act3_btn, False);
        pump(app, dpy);

        XtVaGetValues(ov_item, XmNlabelString, &menu_lbl, NULL);
        CHECK(menu_lbl != NULL);
        menu_txt = XmStringUnparse(menu_lbl, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                                   NULL, 0, XmOUTPUT_ALL);
        XmStringFree(menu_lbl);
        CHECK(menu_txt != NULL && strcmp(menu_txt, "Export PDF") == 0);
        XtFree(menu_txt);
        CHECK(!XtIsSensitive(ov_item));

        XtSetSensitive(act3_btn, True);
        pump(app, dpy);
        CHECK(XtIsSensitive(ov_item));

        /* Real pointer hover + click on overflow button must not crash under
         * ASan and must pop up the overflow popup menu cleanly. */
        CHECK(XmToolbarGetOverflowCount(toolbar) > 0);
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
        XtDispatchEvent(&ev);
        pump(app, dpy);
        CHECK(((ShellWidget)menu_shell)->shell.popped_up);

        /* Activating the overflow menu entry dispatches the toolbar action. */
        XtCallCallbacks(ov_item, XmNactivateCallback, NULL);
        CHECK(callbacks == 2 && last_id && strcmp(last_id, "seldom") == 0);

        XtUnmanageChild(ov_menu);
        pump(app, dpy);
        CHECK(!((ShellWidget)menu_shell)->shell.popped_up);

        /* Keyboard Space on focused overflow button also pops up the menu. */
        CHECK(XmProcessTraversal(ov_btn, XmTRAVERSE_CURRENT));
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
        XtUnmanageChild(ov_menu);
        pump(app, dpy);

        /* Insensitive toolbar must not pop up the overflow menu. */
        XtSetSensitive(toolbar, False);
        pump(app, dpy);
        XtCallCallbacks(ov_btn, XmNactivateCallback, NULL);
        pump(app, dpy);
        CHECK(!((ShellWidget)menu_shell)->shell.popped_up);
        XtSetSensitive(toolbar, True);
        XtVaSetValues(row, XmNresizeWidth, True, NULL);
        pump(app, dpy);
    }

    XtResizeWidget(toolbar, 900, 32, 0);
    XSync(XtDisplay(shell), False);
    CHECK(XmToolbarGetVisibleActionCount(toolbar) == 4);
    CHECK(XmToolbarGetOverflowCount(toolbar) == 0);

    accessibility = XmAccessibilityCreate(shell, "ToolbarTest");
    CHECK(accessibility != NULL);
    id = XmAccessibilityWidget(accessibility, toolbar);
    CHECK(XmAccessibilityQuery(accessibility, id, &info));
    CHECK(info.role == XmACCESSIBLE_PANEL && info.action_count == 0 &&
          info.name != NULL &&
          strcmp(info.name, "Toolbar") == 0);
    XmAccessibleInfoClear(&info);
    XmAccessibilityDestroy(accessibility);

    replacement = (XmToolbarAction){"replacement", NULL, NULL, True, 1, NULL};
    important = XmStringCreateLocalized((char *)"Replacement");
    replacement.label = important;
    XmToolbarSetActions(toolbar, &replacement, 1);
    XmStringFree(important);
    CHECK(XmToolbarGetActionCount(toolbar) == 1);
    CHECK(XmToolbarGetOverflowCount(toolbar) == 0);
    CHECK(XmListGetSelectedPos(list, &positions, &count) && count == 1 &&
          positions[0] == 1);
    XtFree((char *)positions);
    {
        Display *display = XtDisplay(shell);
        XtDestroyWidget(shell);
        XtCloseDisplay(display);
    }
    XtDestroyApplicationContext(app);
    printf("PASS toolbar: %u checks\n", checks);
    return EXIT_SUCCESS;
}
