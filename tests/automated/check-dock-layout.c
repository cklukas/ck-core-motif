#include <Xm/XmAll.h>
#include <Xm/DockLayout.h>
#include <Xm/Accessible.h>
#include <Xm/Appearance.h>
#include <Xm/BulletinB.h>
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

static Boolean rects_overlap(Widget a, Widget b)
{
    Position ax, ay, bx, by;
    Dimension aw, ah, bw, bh;
    get_rect(a, &ax, &ay, &aw, &ah);
    get_rect(b, &bx, &by, &bw, &bh);
    return !(ax + (int)aw <= bx || bx + (int)bw <= ax ||
             ay + (int)ah <= by || by + (int)bh <= ay);
}

int main(int argc, char **argv)
{
    XtAppContext app;
    Widget shell, board;
    Display *dpy;

    shell = XtVaAppInitialize(&app, "DockLayoutTest", NULL, 0, &argc, argv,
                              NULL, XmNwidth, 700, XmNheight, 520, NULL);
    dpy = XtDisplay(shell);
    board = XmCreateBulletinBoard(shell, (char *)"board", NULL, 0);
    XtManageChild(board);

    /* 1. Null/wrong-class guards & constructors. */
    CHECK(!XmDockLayoutSetChildArea(board, board, XmDOCK_AREA_TOP));
    CHECK(XmDockLayoutGetChildArea(board, board) == XmDOCK_AREA_CENTER);
    CHECK(XmDockLayoutGetActiveCenter(board) == NULL);
    CHECK(!XmDockLayoutSetChildVisible(board, board, False));
    XmDockLayoutRelayout(NULL);
    XmDockLayoutRelayout(board);

    {
        Widget d1 = XmCreateDockLayout(board, (char *)"d1", NULL, 0);
        Widget d2 = XmVaCreateDockLayout(board, (char *)"d2", NULL);
        Widget d3 = XmVaCreateManagedDockLayout(board, (char *)"d3", NULL);
        CHECK(d1 && XmIsDockLayout(d1));
        CHECK(d2 && XmIsDockLayout(d2));
        CHECK(d3 && XmIsDockLayout(d3));
        XtDestroyWidget(d1);
        XtDestroyWidget(d2);
        XtDestroyWidget(d3);
    }

    /* 2. All 5 dock regions, corner precedence policies, constrained-space center protection. */
    {
        Widget dock = XmVaCreateManagedDockLayout(
            board, (char *)"dock",
            XmNx, 0, XmNy, 0, XmNwidth, 500, XmNheight, 300,
            XmNspacing, 10, XmNmarginWidth, 0, XmNmarginHeight, 0,
            XmNdockCornerPolicy, XmDOCK_CORNER_HORIZONTAL_FIRST,
            XmNdockMinCenterWidth, 60, XmNdockMinCenterHeight, 60,
            NULL);
        Widget top = XtVaCreateManagedWidget(
            "top", xmPushButtonWidgetClass, dock,
            XmNdockArea, XmDOCK_AREA_TOP, XmNheight, 40, XmNdockMinHeight, 24, NULL);
        Widget bottom = XtVaCreateManagedWidget(
            "bottom", xmPushButtonWidgetClass, dock,
            XmNdockArea, XmDOCK_AREA_BOTTOM, XmNheight, 30, XmNdockMinHeight, 20, NULL);
        Widget lead = XtVaCreateManagedWidget(
            "lead", xmPushButtonWidgetClass, dock,
            XmNdockArea, XmDOCK_AREA_LEADING, XmNwidth, 100, XmNdockMinWidth, 50, NULL);
        Widget trail = XtVaCreateManagedWidget(
            "trail", xmPushButtonGadgetClass, dock,
            XmNdockArea, XmDOCK_AREA_TRAILING, XmNwidth, 90, XmNdockMinWidth, 40, NULL);
        Widget center = XtVaCreateManagedWidget(
            "center", xmPushButtonWidgetClass, dock,
            XmNdockArea, XmDOCK_AREA_CENTER, NULL);
        Position tx, ty, bx, by, lx, ly, rx, ry, cx, cy;
        Dimension tw, th, bw, bh, lw, lh, rw, rh, cw, ch;

        XtRealizeWidget(shell);
        pump(app, dpy);

        CHECK(XmDockLayoutGetActiveCenter(dock) == center);
        CHECK(XmDockLayoutGetChildArea(dock, top) == XmDOCK_AREA_TOP);
        get_rect(top, &tx, &ty, &tw, &th);
        get_rect(bottom, &bx, &by, &bw, &bh);
        get_rect(lead, &lx, &ly, &lw, &lh);
        get_rect(trail, &rx, &ry, &rw, &rh);
        get_rect(center, &cx, &cy, &cw, &ch);

        /* HORIZONTAL_FIRST: top/bottom span full 500px; lead/trail sit in [50..260] (h=210);
         * center gets x=110..399 (w=290), y=50..259 (h=210). */
        CHECK(tx == 0 && ty == 0 && tw == 500 && th == 40);
        CHECK(bx == 0 && by == 270 && bw == 500 && bh == 30);
        CHECK(lx == 0 && ly == 50 && lw == 100 && lh == 210);
        CHECK(rx == 410 && ry == 50 && rw == 90 && rh == 210);
        CHECK(cx == 110 && cy == 50 && cw == 290 && ch == 210);
        CHECK(!rects_overlap(top, lead) && !rects_overlap(lead, center) &&
              !rects_overlap(center, trail) && !rects_overlap(center, bottom));

        /* VERTICAL_FIRST: lead/trail span full 300px height; top/bottom span between them (w=290)! */
        XtVaSetValues(dock, XmNdockCornerPolicy, XmDOCK_CORNER_VERTICAL_FIRST, NULL);
        pump(app, dpy);
        get_rect(top, &tx, &ty, &tw, &th);
        get_rect(lead, &lx, &ly, &lw, &lh);
        get_rect(trail, &rx, &ry, &rw, &rh);
        get_rect(center, &cx, &cy, &cw, &ch);
        CHECK(lx == 0 && ly == 0 && lw == 100 && lh == 300);
        CHECK(rx == 410 && ry == 0 && rw == 90 && rh == 300);
        CHECK(tx == 110 && tw == 290 && ty == 0);
        CHECK(cx == 110 && cy == 50 && cw == 290 && ch == 210);

        /* CHILD_ORDER: top (created 1st) spans full 500, bottom (2nd) spans 500,
         * lead (3rd) spans 210 between top/bottom! */
        XtVaSetValues(dock, XmNdockCornerPolicy, XmDOCK_CORNER_CHILD_ORDER, NULL);
        pump(app, dpy);
        get_rect(top, &tx, &ty, &tw, &th);
        get_rect(lead, &lx, &ly, &lw, &lh);
        CHECK(tw == 500 && lh == 210);

        /* Edge vs Center constrained-space protection: shrink width to 180!
         * Edges (100+90=190) + gaps (20) + minCenter (60) > 180 -> edges shrink to protect center >= 60! */
        XtVaSetValues(dock, XmNdockCornerPolicy, XmDOCK_CORNER_HORIZONTAL_FIRST,
                      XmNwidth, 180, XmNheight, 140, NULL);
        pump(app, dpy);
        get_rect(lead, &lx, &ly, &lw, &lh);
        get_rect(trail, &rx, &ry, &rw, &rh);
        get_rect(center, &cx, &cy, &cw, &ch);
        CHECK(cw >= 60 && ch >= 60);
        CHECK(!rects_overlap(lead, center) && !rects_overlap(center, trail));

        /* Dynamic area switch: move trail to TOP -> stacks beneath top! */
        XtVaSetValues(dock, XmNwidth, 500, XmNheight, 300, NULL);
        CHECK(XmDockLayoutSetChildArea(dock, trail, XmDOCK_AREA_TOP));
        CHECK(XmDockLayoutGetChildArea(dock, trail) == XmDOCK_AREA_TOP);
        pump(app, dpy);
        get_rect(top, &tx, &ty, &tw, &th);
        get_rect(trail, &rx, &ry, &rw, &rh);
        CHECK(ry >= ty + (int)th && rw == 500);

        /* Accessibility projection */
        {
            XmAccessibility *acc = XmAccessibilityCreate(shell, "DockTest");
            XmAccessibleId id = XmAccessibilityWidget(acc, dock);
            XmAccessibleInfo info;
            CHECK(id != XmACCESSIBLE_NONE);
            memset(&info, 0, sizeof(info));
            CHECK(XmAccessibilityQuery(acc, id, &info));
            CHECK(info.role == XmACCESSIBLE_PANEL);
            CHECK(info.name && strcmp(info.name, "Dock layout") == 0);
            XmAccessibleInfoClear(&info);
            XmAccessibilityDestroy(acc);
        }

        XtDestroyWidget(dock);
    }

    /* 3. Center conflict policies: LAST_WINS, FIRST_WINS, STACK. */
    {
        Widget dock = XmVaCreateManagedDockLayout(
            board, (char *)"conflictDock",
            XmNx, 0, XmNy, 0, XmNwidth, 360, XmNheight, 220,
            XmNspacing, 10,
            XmNdockCenterPolicy, XmDOCK_CENTER_LAST_WINS, NULL);
        Widget c1 = XtVaCreateManagedWidget("c1", xmPushButtonWidgetClass, dock,
                                            XmNdockArea, XmDOCK_AREA_CENTER, NULL);
        Widget c2 = XtVaCreateManagedWidget("c2", xmPushButtonWidgetClass, dock,
                                            XmNdockArea, XmDOCK_AREA_CENTER, NULL);
        Boolean m1 = True, m2 = True;
        Position x1, y1, x2, y2;
        Dimension w1, h1, w2, h2;

        pump(app, dpy);
        CHECK(XmDockLayoutGetActiveCenter(dock) == c2);
        XtVaGetValues(c1, XmNmappedWhenManaged, &m1, NULL);
        XtVaGetValues(c2, XmNmappedWhenManaged, &m2, NULL);
        CHECK(!m1 && m2);

        XtVaSetValues(dock, XmNdockCenterPolicy, XmDOCK_CENTER_FIRST_WINS, NULL);
        pump(app, dpy);
        CHECK(XmDockLayoutGetActiveCenter(dock) == c1);
        XtVaGetValues(c1, XmNmappedWhenManaged, &m1, NULL);
        XtVaGetValues(c2, XmNmappedWhenManaged, &m2, NULL);
        CHECK(m1 && !m2);

        XtVaSetValues(dock, XmNdockCenterPolicy, XmDOCK_CENTER_STACK, NULL);
        pump(app, dpy);
        XtVaGetValues(c1, XmNmappedWhenManaged, &m1, NULL);
        XtVaGetValues(c2, XmNmappedWhenManaged, &m2, NULL);
        CHECK(m1 && m2);
        get_rect(c1, &x1, &y1, &w1, &h1);
        get_rect(c2, &x2, &y2, &w2, &h2);
        CHECK(!rects_overlap(c1, c2) && y2 > y1 + (int)h1);

        /* Hiding active center under LAST_WINS promotes the next visible center */
        XtVaSetValues(dock, XmNdockCenterPolicy, XmDOCK_CENTER_LAST_WINS, NULL);
        pump(app, dpy);
        CHECK(XmDockLayoutGetActiveCenter(dock) == c2);
        CHECK(XmDockLayoutSetChildVisible(dock, c2, False));
        pump(app, dpy);
        CHECK(XmDockLayoutGetActiveCenter(dock) == c1);

        /* Extreme tiny sizes (5x5, 1x1) remain bounded without error */
        XtVaSetValues(dock, XmNwidth, 5, XmNheight, 5, NULL);
        pump(app, dpy);
        XtVaSetValues(dock, XmNwidth, 1, XmNheight, 1, NULL);
        pump(app, dpy);

        XtDestroyWidget(dock);
    }

    /* 3b. Edge regressions: XmNwidth=0 auto-sizing, GeometryManager Almost side-effect
     * freedom, and focused hidden gadget eviction. */
    {
        Widget ed = XmVaCreateManagedDockLayout(
            board, (char *)"edgeDock",
            XmNwidth, 320, XmNheight, 160, XmNspacing, 6, NULL);
        Widget lead = XtVaCreateManagedWidget(
            "el", xmPushButtonWidgetClass, ed,
            XmNdockArea, XmDOCK_AREA_LEADING,
            XmNwidth, 80, XmNheight, 30, XmNdockMaxWidth, 120, NULL);
        Widget cg = XtVaCreateManagedWidget(
            "ecg", xmPushButtonGadgetClass, ed,
            XmNdockArea, XmDOCK_AREA_CENTER, XmNwidth, 80, XmNheight, 30, NULL);
        Dimension dw0 = 0, dw1 = 0;
        XtWidgetGeometry req = {0}, rep = {0};
        pump(app, dpy);

        XtVaSetValues(ed, XmNwidth, 0, NULL);
        pump(app, dpy);
        XtVaGetValues(ed, XmNwidth, &dw0, NULL);
        CHECK(dw0 >= 140 && dw0 < 320);

        req.request_mode = CWWidth;
        req.width = 200;
        CHECK(XtMakeGeometryRequest(lead, &req, &rep) == XtGeometryAlmost);
        CHECK(rep.width == 120);
        XtVaGetValues(ed, XmNwidth, &dw1, NULL);
        CHECK(dw1 == dw0);

        CHECK(XmProcessTraversal(cg, XmTRAVERSE_CURRENT));
        CHECK(XmGetFocusWidget(ed) == cg);
        CHECK(XmDockLayoutSetChildVisible(ed, cg, False));
        pump(app, dpy);
        CHECK(XmGetFocusWidget(ed) != cg);

        XtDestroyWidget(ed);
    }

    /* 4. RTL mirroring + focus traversal + appearance/DPI + callback destruction. */
    {
        Widget rtl = XmVaCreateManagedDockLayout(
            board, (char *)"rtlDock",
            XmNx, 0, XmNy, 0, XmNwidth, 400, XmNheight, 180,
            XmNlayoutDirection, XmRIGHT_TO_LEFT,
            XmNspacing, 10, NULL);
        Widget lead = XtVaCreateManagedWidget(
            "rLead", xmPushButtonWidgetClass, rtl,
            XmNdockArea, XmDOCK_AREA_LEADING, XmNwidth, 80, NULL);
        Widget trail = XtVaCreateManagedWidget(
            "rTrail", xmPushButtonWidgetClass, rtl,
            XmNdockArea, XmDOCK_AREA_TRAILING, XmNwidth, 60, NULL);
        Widget center = XtVaCreateManagedWidget(
            "rCenter", xmPushButtonWidgetClass, rtl,
            XmNdockArea, XmDOCK_AREA_CENTER, NULL);
        Position lx, ly, rx, ry, cx, cy;
        Dimension lw, lh, rw, rh, cw, ch;

        pump(app, dpy);
        get_rect(lead, &lx, &ly, &lw, &lh);
        get_rect(trail, &rx, &ry, &rw, &rh);
        get_rect(center, &cx, &cy, &cw, &ch);
        /* RTL: LEADING is on physical RIGHT (320), TRAILING on physical LEFT (0), CENTER in middle (70..309). */
        CHECK(rx == 0 && cx == 70 && lx == 320);
        CHECK(!rects_overlap(trail, center) && !rects_overlap(center, lead));

        /* Focus traversal */
        CHECK(XmProcessTraversal(lead, XmTRAVERSE_CURRENT));
        CHECK(XmGetFocusWidget(rtl) == lead);
        CHECK(XmProcessTraversal(center, XmTRAVERSE_CURRENT));
        CHECK(XmGetFocusWidget(rtl) == center);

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

        /* Callback-triggered self destruction */
        {
            DestroyCtx self = {0, rtl};
            XmPushButtonCallbackStruct pb = {0};
            XtAddCallback(center, XmNactivateCallback, on_destroy_target, &self);
            pb.reason = XmCR_ACTIVATE;
            XtCallCallbacks(center, XmNactivateCallback, &pb);
            pump(app, dpy);
            CHECK(self.count == 1);
        }
    }

    XtDestroyWidget(shell);
    printf("PASS dock-layout: %u checks\n", checks);
    return EXIT_SUCCESS;
}
