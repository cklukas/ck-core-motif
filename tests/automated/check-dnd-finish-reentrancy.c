/* Installed-prefix regression for re-entrant XmDragCancel / teardown during FinishAction. */
#include <Xm/DragC.h>
#include <Xm/DropSMgr.h>
#include <Xm/DropTrans.h>
#include <Xm/Label.h>
#include <Xm/Xm.h>
#include <X11/extensions/XTest.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static XtAppContext app;
static Display *display;
static Widget source;
static Widget dest;
static Widget dc;
static Atom target_atom;
static const char *mode;
static int finished = 0;

static void timeout_cb(XtPointer c, XtIntervalId *id)
{
    (void)c;
    (void)id;
    XtAppSetExitFlag(app);
}

static Boolean convert_cb(Widget w, Atom *sel, Atom *target, Atom *type_ret,
                          XtPointer *val_ret, unsigned long *len_ret, int *fmt_ret)
{
    (void)w;
    (void)sel;
    (void)target;
    (void)type_ret;
    (void)val_ret;
    (void)len_ret;
    (void)fmt_ret;
    return False;
}

static void drop_cb(Widget w, XtPointer c, XtPointer call_data)
{
    XmDropProcCallback d = (XmDropProcCallback)call_data;
    (void)w;
    (void)c;
    if (d != NULL && d->dragContext != NULL && strcmp(mode, "cancel-in-drop") == 0) {
        XmDragCancel(d->dragContext);
    }
}

static void top_leave_cb(Widget w, XtPointer c, XtPointer call_data)
{
    (void)c;
    (void)call_data;
    if (strcmp(mode, "cancel-in-top-leave") == 0) {
        XmDragCancel(w);
    }
}

static void site_leave_cb(Widget w, XtPointer c, XtPointer call_data)
{
    (void)w;
    (void)c;
    (void)call_data;
    if (strcmp(mode, "destroy-source-in-site-leave") == 0 && source != NULL) {
        Widget s = source;
        source = NULL;
        XtDestroyWidget(s);
    }
}

static void finish_cb(Widget w, XtPointer c, XtPointer call_data)
{
    (void)w;
    (void)c;
    (void)call_data;
    finished++;
    XtAppAddTimeOut(app, 50, timeout_cb, NULL);
}

static void move_and_drop(XtPointer c, XtIntervalId *id)
{
    Window root = RootWindowOfScreen(XtScreen(dest));
    Window child;
    int dx, dy;

    (void)c;
    (void)id;
    XTranslateCoordinates(display, XtWindow(dest), root, 20, 20, &dx, &dy, &child);
    XTestFakeMotionEvent(display, -1, dx, dy, CurrentTime);
    XFlush(display);
    XSync(display, False);
    XTestFakeButtonEvent(display, Button1, False, CurrentTime);
    XFlush(display);
}

static void start_drag(XtPointer c, XtIntervalId *id)
{
    XEvent ev;
    Arg args[4];
    Cardinal n = 0;
    Window root = RootWindowOfScreen(XtScreen(source));
    Window child;
    int sx, sy;

    (void)c;
    (void)id;
    XTranslateCoordinates(display, XtWindow(source), root, 10, 10, &sx, &sy, &child);
    XWarpPointer(display, None, root, 0, 0, 0, 0, sx, sy);
    XTestFakeButtonEvent(display, Button1, True, CurrentTime);
    XSync(display, False);
    memset(&ev, 0, sizeof(ev));
    ev.type = ButtonPress;
    ev.xbutton.display = display;
    ev.xbutton.window = XtWindow(source);
    ev.xbutton.root = root;
    ev.xbutton.time = CurrentTime;
    ev.xbutton.x = 10;
    ev.xbutton.y = 10;
    ev.xbutton.x_root = sx;
    ev.xbutton.y_root = sy;
    ev.xbutton.button = Button1;
    ev.xbutton.same_screen = True;
    XtSetArg(args[n], XmNexportTargets, &target_atom); n++;
    XtSetArg(args[n], XmNnumExportTargets, 1); n++;
    XtSetArg(args[n], XmNconvertProc, convert_cb); n++;
    XtSetArg(args[n], XmNdragOperations, XmDROP_COPY); n++;
    dc = XmDragStart(source, &ev, args, n);
    if (dc != NULL) {
        XtAddCallback(dc, XmNtopLevelLeaveCallback, top_leave_cb, NULL);
        XtAddCallback(dc, XmNdropSiteLeaveCallback, site_leave_cb, NULL);
        XtAddCallback(dc, XmNdragDropFinishCallback, finish_cb, NULL);
    }
    XtAppAddTimeOut(app, 60, move_and_drop, NULL);
}

int main(int argc, char **argv)
{
    Widget s_shell, d_shell;
    Arg dargs[4];
    Cardinal dn = 0;

    mode = argc > 1 ? argv[1] : "cancel-in-top-leave";
    s_shell = XtVaAppInitialize(&app, "DndFinishReentrancy", NULL, 0, &argc, argv, NULL,
                                XmNx, 20, XmNy, 20, XmNwidth, 100, XmNheight, 100, NULL);
    display = XtDisplay(s_shell);
    target_atom = XInternAtom(display, "STRING", False);
    source = XtVaCreateManagedWidget("src", xmLabelWidgetClass, s_shell,
                                     XmNwidth, 100, XmNheight, 100, NULL);
    d_shell = XtVaAppCreateShell("destShell", "DndFinishReentrancy", topLevelShellWidgetClass,
                                 display, XmNx, 200, XmNy, 20, XmNwidth, 100, XmNheight, 100, NULL);
    dest = XtVaCreateManagedWidget("dst", xmLabelWidgetClass, d_shell,
                                   XmNwidth, 100, XmNheight, 100, NULL);
    XtSetArg(dargs[dn], XmNimportTargets, &target_atom); dn++;
    XtSetArg(dargs[dn], XmNnumImportTargets, 1); dn++;
    XtSetArg(dargs[dn], XmNdropSiteOperations, XmDROP_COPY); dn++;
    XtSetArg(dargs[dn], XmNdropProc, drop_cb); dn++;
    XmDropSiteRegister(dest, dargs, dn);
    XtRealizeWidget(s_shell);
    XtRealizeWidget(d_shell);
    XtAppAddTimeOut(app, 100, start_drag, NULL);
    XtAppAddTimeOut(app, 4000, timeout_cb, NULL);
    XtAppMainLoop(app);
    XtDestroyWidget(d_shell);
    XtDestroyWidget(s_shell);
    XtCloseDisplay(display);
    XtDestroyApplicationContext(app);
    if (finished != 1) {
        fprintf(stderr, "FAIL %s: expected finished=1, got %d\n", mode, finished);
        return 1;
    }
    printf("PASS %s (finished=%d)\n", mode, finished);
    return 0;
}
