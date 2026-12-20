#include <Xm/XmAll.h>
#include <Xm/StackLayout.h>
#include <Xm/Accessible.h>
#include <Xm/Appearance.h>
#include <Xm/BulletinB.h>
#include <Xm/Label.h>
#include <Xm/PushB.h>
#include <Xm/PushBG.h>
#include <Xm/RowColumn.h>
#include <Xm/TextF.h>
#include <limits.h>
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
        Widget target = ctx->to_destroy;
        ctx->to_destroy = NULL;
        XtDestroyWidget(target);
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

    shell = XtVaAppInitialize(&app, "StackLayoutTest", NULL, 0, &argc, argv,
                              NULL, XmNwidth, 720, XmNheight, 560, NULL);
    dpy = XtDisplay(shell);
    board = XmCreateBulletinBoard(shell, (char *)"board", NULL, 0);
    XtManageChild(board);

    /* 1. Null and wrong-class guards + creation APIs. */
    CHECK(XmStackLayoutGetVisibleChildCount(NULL) == 0);
    CHECK(XmStackLayoutGetVisibleChildCount(board) == 0);
    CHECK(!XmStackLayoutSetChildVisible(NULL, board, False));
    CHECK(!XmStackLayoutSetChildVisible(board, board, False));
    CHECK(!XmStackLayoutIsChildVisible(NULL, board));
    CHECK(!XmStackLayoutIsChildVisible(board, board));
    XmStackLayoutRelayout(NULL);
    XmStackLayoutRelayout(board);

    {
        Widget s1 = XmCreateStackLayout(board, (char *)"sCreate", NULL, 0);
        Widget s2 = XmVaCreateStackLayout(board, (char *)"sVa",
                                          XmNorientation, XmHORIZONTAL, NULL);
        Widget s3 = XmVaCreateManagedStackLayout(board, (char *)"sManaged",
                                                 XmNmarginWidth, 10,
                                                 XmNmarginHeight, 12, NULL);
        Dimension w3 = 0, h3 = 0;
        CHECK(s1 && XmIsStackLayout(s1));
        CHECK(s2 && XmIsStackLayout(s2));
        CHECK(s3 && XmIsStackLayout(s3));
        CHECK(XmStackLayoutGetVisibleChildCount(s3) == 0);
        XtVaGetValues(s3, XmNwidth, &w3, XmNheight, &h3, NULL);
        CHECK(w3 == 20 && h3 == 24);
        CHECK(!XmStackLayoutSetChildVisible(s3, board, False));
        XtDestroyWidget(s1);
        XtDestroyWidget(s2);
        XtDestroyWidget(s3);
    }

    /* 2. Single-child centering (replaces any need for CentreLayout). */
    {
        Widget center_stack = XmVaCreateManagedStackLayout(
            board, (char *)"centerStack",
            XmNx, 0, XmNy, 0, XmNwidth, 300, XmNheight, 200,
            XmNmarginWidth, 10, XmNmarginHeight, 10,
            XmNorientation, XmVERTICAL,
            XmNstackMainAlignment, XmSTACK_ALIGN_CENTER,
            XmNstackCrossAlignment, XmSTACK_CROSS_CENTER,
            NULL);
        Widget child = XtVaCreateManagedWidget(
            "only", xmPushButtonWidgetClass, center_stack,
            XmNwidth, 80, XmNheight, 40, NULL);
        Position cx = 0, cy = 0;
        Dimension cw = 0, ch = 0;
        XtRealizeWidget(shell);
        pump(app, dpy);
        get_rect(child, &cx, &cy, &cw, &ch);
        CHECK(cw == 80 && ch == 40);
        CHECK(cx == 110 && cy == 80);

        /* Switch orientation to horizontal: single child remains centered. */
        XtVaSetValues(center_stack, XmNorientation, XmHORIZONTAL, NULL);
        pump(app, dpy);
        get_rect(child, &cx, &cy, &cw, &ch);
        CHECK(cx == 110 && cy == 80 && cw == 80 && ch == 40);
        XtDestroyWidget(center_stack);
    }

    /* 3. Horizontal stacking, gaps, padding, main/cross alignment, weighted expansion. */
    {
        Widget hstack = XmVaCreateManagedStackLayout(
            board, (char *)"hStack",
            XmNx, 0, XmNy, 0, XmNwidth, 420, XmNheight, 100,
            XmNorientation, XmHORIZONTAL,
            XmNspacing, 10, XmNmarginWidth, 10, XmNmarginHeight, 10,
            XmNstackMainAlignment, XmSTACK_ALIGN_START,
            XmNstackCrossAlignment, XmSTACK_CROSS_CENTER,
            NULL);
        Widget a = XtVaCreateManagedWidget("a", xmPushButtonWidgetClass, hstack,
                                           XmNwidth, 60, XmNheight, 30, NULL);
        Widget b = XtVaCreateManagedWidget("b", xmPushButtonWidgetClass, hstack,
                                           XmNwidth, 80, XmNheight, 40,
                                           XmNstackCrossAlignment, XmSTACK_CROSS_STRETCH,
                                           NULL);
        Widget c = XtVaCreateManagedWidget("c", xmPushButtonWidgetClass, hstack,
                                           XmNwidth, 50, XmNheight, 20,
                                           XmNstackCrossAlignment, XmSTACK_CROSS_END,
                                           NULL);
        Position ax, ay, bx, by, cx, cy;
        Dimension aw, ah, bw, bh, cw, ch;

        pump(app, dpy);
        CHECK(XmStackLayoutGetVisibleChildCount(hstack) == 3);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(ax == 10 && aw == 60 && ah == 30 && ay == 35);
        CHECK(bx == 80 && bw == 80 && bh == 80 && by == 10);
        CHECK(cx == 170 && cw == 50 && ch == 20 && cy == 70);
        CHECK(!rects_overlap(a, b) && !rects_overlap(b, c));

        /* END alignment */
        XtVaSetValues(hstack, XmNstackMainAlignment, XmSTACK_ALIGN_END, NULL);
        pump(app, dpy);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(cx + (int)cw == 410);

        /* SPACE_BETWEEN alignment: a at left pad (10), c ends at right pad (410) */
        XtVaSetValues(hstack, XmNstackMainAlignment, XmSTACK_ALIGN_SPACE_BETWEEN, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(ax == 10 && cx + (int)cw == 410);
        CHECK(bx > ax + (int)aw && cx > bx + (int)bw);

        /* SPACE_AROUND and SPACE_EVENLY */
        XtVaSetValues(hstack, XmNstackMainAlignment, XmSTACK_ALIGN_SPACE_AROUND, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        CHECK(ax > 10);
        XtVaSetValues(hstack, XmNstackMainAlignment, XmSTACK_ALIGN_SPACE_EVENLY, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(ax > 10 && cx + (int)cw < 410);

        /* Weighted surplus expansion with max cap water-filling */
        XtVaSetValues(hstack, XmNstackMainAlignment, XmSTACK_ALIGN_START, NULL);
        XtVaSetValues(a, XmNstackWeight, 1, XmNstackMaxWidth, 100, NULL);
        XtVaSetValues(b, XmNstackWeight, 2, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        get_rect(c, &cx, &cy, &cw, &ch);
        /* Inner width = 400, gaps = 20, total alloc = 380. c=50, a capped at 100, b gets 230! */
        CHECK(aw == 100 && bw == 230 && cw == 50);
        CHECK(cx + (int)cw == 410);

        /* Constrained space: SHRINK respects minWidth then compresses cleanly */
        XtVaSetValues(a, XmNstackWeight, 0, XmNstackMaxWidth, 0, XmNstackMinWidth, 50, NULL);
        XtVaSetValues(b, XmNstackWeight, 0, XmNstackMinWidth, 40, NULL);
        XtVaSetValues(c, XmNstackMinWidth, 30, NULL);
        XtVaSetValues(hstack, XmNwidth, 160, NULL); /* inner=140, gaps=20, mins=120 */
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(aw >= 50 && bw >= 40 && cw >= 30);
        CHECK(cx + (int)cw <= 150);
        CHECK(!rects_overlap(a, b) && !rects_overlap(b, c));

        /* Extreme constraint below sum of mins: deterministic >= 1px, no overlap */
        XtVaSetValues(hstack, XmNwidth, 60, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(aw >= 1 && bw >= 1 && cw >= 1);
        CHECK(!rects_overlap(a, b) && !rects_overlap(b, c));

        /* OVERFLOW_CLIP keeps natural widths */
        XtVaSetValues(hstack, XmNwidth, 120,
                      XmNstackOverflowPolicy, XmSTACK_OVERFLOW_CLIP, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        CHECK(aw == 60 && bw == 80);

        /* Homogeneous + OVERFLOW_CLIP must also preserve natural homogeneous size (80). */
        XtVaSetValues(hstack, XmNwidth, 150,
                      XmNstackHomogeneous, True,
                      XmNstackOverflowPolicy, XmSTACK_OVERFLOW_CLIP, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(aw == 80 && bw == 80 && cw == 80);

        /* Homogeneous mode: exact divisibility (340 - 20 - 20 = 300 -> 100 each)
         * and deterministic remainder distribution (320 -> 94, 93, 93). */
        XtVaSetValues(hstack, XmNwidth, 340,
                      XmNstackOverflowPolicy, XmSTACK_OVERFLOW_SHRINK,
                      XmNstackHomogeneous, True, NULL);
        XtVaSetValues(a, XmNstackExpand, True, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(aw == 100 && bw == 100 && cw == 100);
        XtVaSetValues(hstack, XmNwidth, 320, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(aw == 94 && bw == 93 && cw == 93);

        XtDestroyWidget(hstack);
    }

    /* 4. Child visibility (windowed widget + gadget), dynamic insert/remove. */
    {
        Widget vstack = XmVaCreateManagedStackLayout(
            board, (char *)"vStack",
            XmNx, 0, XmNy, 0, XmNwidth, 240,
            XmNorientation, XmVERTICAL,
            XmNspacing, 10, XmNmarginWidth, 8, XmNmarginHeight, 8,
            NULL);
        Widget w1 = XtVaCreateManagedWidget("w1", xmPushButtonWidgetClass, vstack,
                                            XmNheight, 30, NULL);
        Widget g2 = XtVaCreateManagedWidget("g2", xmPushButtonGadgetClass, vstack,
                                            XmNheight, 30, NULL);
        Widget w3 = XtVaCreateManagedWidget("w3", xmPushButtonWidgetClass, vstack,
                                            XmNheight, 30, NULL);
        Position x1, y1, x2, y2, x3, y3;
        Dimension wd1, ht1, wd2, ht2, wd3, ht3;
        Dimension sh_before = 0, sh_hidden = 0;

        pump(app, dpy);
        CHECK(XmStackLayoutGetVisibleChildCount(vstack) == 3);
        XtVaGetValues(vstack, XmNheight, &sh_before, NULL);
        get_rect(w1, &x1, &y1, &wd1, &ht1);
        get_rect(g2, &x2, &y2, &wd2, &ht2);
        get_rect(w3, &x3, &y3, &wd3, &ht3);
        CHECK(y1 == 8 && y2 == 48 && y3 == 88);
        CHECK(wd1 == 224 && wd2 == 224 && wd3 == 224);

        /* Hide gadget g2: w3 shifts up, total height shrinks, gadget moves offscreen. */
        CHECK(XmStackLayoutSetChildVisible(vstack, g2, False));
        pump(app, dpy);
        CHECK(!XmStackLayoutIsChildVisible(vstack, g2));
        CHECK(XmStackLayoutGetVisibleChildCount(vstack) == 2);
        XtVaGetValues(vstack, XmNheight, &sh_hidden, NULL);
        get_rect(g2, &x2, &y2, &wd2, &ht2);
        get_rect(w3, &x3, &y3, &wd3, &ht3);
        CHECK(sh_hidden < sh_before);
        CHECK(y3 == 48);
        CHECK(x2 < 0 && y2 < 0);

        /* Hide windowed widget w1: unmapped, w3 moves to top margin. */
        CHECK(XmStackLayoutSetChildVisible(vstack, w1, False));
        pump(app, dpy);
        {
            Boolean mapped = True;
            XtVaGetValues(w1, XmNmappedWhenManaged, &mapped, NULL);
            CHECK(!mapped);
            CHECK(XmStackLayoutGetVisibleChildCount(vstack) == 1);
            get_rect(w3, &x3, &y3, &wd3, &ht3);
            CHECK(y3 == 8);
        }

        /* Restore visibility and dynamically add/remove a child. */
        CHECK(XmStackLayoutSetChildVisible(vstack, w1, True));
        CHECK(XmStackLayoutSetChildVisible(vstack, g2, True));
        {
            Widget w4 = XtVaCreateManagedWidget("w4", xmPushButtonWidgetClass, vstack,
                                                XmNheight, 25, NULL);
            pump(app, dpy);
            CHECK(XmStackLayoutGetVisibleChildCount(vstack) == 4);
            XtDestroyWidget(w4);
            pump(app, dpy);
            CHECK(XmStackLayoutGetVisibleChildCount(vstack) == 3);
        }

        /* Xt QueryGeometry and GeometryManager (QueryOnly + real). */
        {
            XtWidgetGeometry qreq = {0}, qrep = {0};
            XtGeometryResult qres;
            XtQueryGeometry(vstack, NULL, &qrep);
            CHECK(qrep.width == 240 && qrep.height >= 126);

            qreq.request_mode = CWHeight | XtCWQueryOnly;
            qreq.height = 50;
            qres = XtMakeGeometryRequest(w1, &qreq, &qrep);
            CHECK(qres == XtGeometryYes);
            get_rect(w1, &x1, &y1, &wd1, &ht1);
            CHECK(ht1 == 30); /* QueryOnly must not mutate child */

            qreq.request_mode = CWHeight;
            qreq.height = 50;
            qres = XtMakeGeometryRequest(w1, &qreq, &qrep);
            CHECK(qres == XtGeometryYes);
            pump(app, dpy);
            get_rect(w1, &x1, &y1, &wd1, &ht1);
            CHECK(ht1 == 50);
        }

        XtDestroyWidget(vstack);
    }

    /* 5. Nested stacks + RTL mirroring + focus traversal + resize storm. */
    {
        Widget rtl_outer = XmVaCreateManagedStackLayout(
            board, (char *)"rtlOuter",
            XmNx, 0, XmNy, 0, XmNwidth, 400, XmNheight, 220,
            XmNorientation, XmVERTICAL,
            XmNlayoutDirection, XmRIGHT_TO_LEFT,
            XmNstackCrossAlignment, XmSTACK_CROSS_START,
            XmNspacing, 8, XmNmarginWidth, 10, XmNmarginHeight, 10,
            NULL);
        Widget rtl_lbl = XtVaCreateManagedWidget("rtlLbl", xmPushButtonWidgetClass, rtl_outer,
                                                 XmNwidth, 100, XmNheight, 30, NULL);
        Widget rtl_row = XmVaCreateManagedStackLayout(
            rtl_outer, (char *)"rtlRow",
            XmNorientation, XmHORIZONTAL,
            XmNlayoutDirection, XmRIGHT_TO_LEFT,
            XmNspacing, 8, XmNmarginWidth, 0, XmNmarginHeight, 0,
            XmNstackCrossAlignment, XmSTACK_CROSS_STRETCH,
            XmNstackCrossAlignment, XmSTACK_CROSS_STRETCH,
            NULL);
        Widget r1 = XtVaCreateManagedWidget("r1", xmPushButtonWidgetClass, rtl_row,
                                            XmNwidth, 70, XmNheight, 30, NULL);
        Widget r2 = XtVaCreateManagedWidget("r2", xmPushButtonWidgetClass, rtl_row,
                                            XmNwidth, 70, XmNheight, 30, NULL);
        Widget r3 = XtVaCreateManagedWidget("r3", xmPushButtonWidgetClass, rtl_row,
                                            XmNwidth, 70, XmNheight, 30, NULL);
        Position lx, ly, x1, y1, x2, y2, x3, y3;
        Dimension lw, lh, w1, h1, w2, h2, w3, h3;

        XtVaSetValues(rtl_row, XmNstackCrossAlignment, XmSTACK_CROSS_STRETCH, NULL);
        pump(app, dpy);
        /* Vertical RTL START aligns rtl_lbl to the right edge (400 - 10 - 100 = 290). */
        get_rect(rtl_lbl, &lx, &ly, &lw, &lh);
        CHECK(lx == 290);
        /* Horizontal RTL places r1 rightmost, then r2, then r3 leftmost. */
        get_rect(r1, &x1, &y1, &w1, &h1);
        get_rect(r2, &x2, &y2, &w2, &h2);
        get_rect(r3, &x3, &y3, &w3, &h3);
        CHECK(x1 > x2 && x2 > x3);
        CHECK(!rects_overlap(r1, r2) && !rects_overlap(r2, r3));

        /* Keyboard focus traversal across visible children, skipping hidden r2 and gadget. */
        CHECK(XmStackLayoutSetChildVisible(rtl_row, r2, False));
        pump(app, dpy);
        CHECK(!XmProcessTraversal(r2, XmTRAVERSE_CURRENT));
        CHECK(XmProcessTraversal(r1, XmTRAVERSE_CURRENT));
        CHECK(XmGetFocusWidget(rtl_row) == r1);
        CHECK(XmProcessTraversal(r1, XmTRAVERSE_NEXT));
        CHECK(XmGetFocusWidget(rtl_row) == r3);

        /* SetValues(XmNwidth, 0) re-enables automatic width without 0-width error;
         * GeometryManager Almost must not resize parent; focused hidden gadget evicts focus;
         * INT_MAX weights must not overflow. */
        {
            Widget auto_sl = XmVaCreateManagedStackLayout(
                board, (char *)"autoStackEdge",
                XmNorientation, XmHORIZONTAL, XmNmarginWidth, 8, XmNmarginHeight, 8,
                XmNwidth, 320, XmNheight, 80, NULL);
            Widget e1 = XtVaCreateManagedWidget(
                "e1", xmPushButtonWidgetClass, auto_sl,
                XmNwidth, 80, XmNheight, 30, XmNstackMaxWidth, 120,
                XmNstackWeight, INT_MAX, NULL);
            Widget eg = XtVaCreateManagedWidget(
                "eg", xmPushButtonGadgetClass, auto_sl,
                XmNwidth, 60, XmNheight, 30, XmNstackWeight, INT_MAX, NULL);
            Dimension sw_auto = 0, sw_after = 0;
            XtWidgetGeometry req = {0}, rep = {0};
            pump(app, dpy);

            /* Re-enable automatic width via XmNwidth=0 */
            XtVaSetValues(auto_sl, XmNwidth, 0, NULL);
            pump(app, dpy);
            XtVaGetValues(auto_sl, XmNwidth, &sw_auto, NULL);
            CHECK(sw_auto >= 140 && sw_auto < 320);

            /* GeometryManager Almost on e1 exceeding maxWidth must NOT resize auto_sl */
            req.request_mode = CWWidth;
            req.width = 200;
            CHECK(XtMakeGeometryRequest(e1, &req, &rep) == XtGeometryAlmost);
            CHECK(rep.width == 120);
            XtVaGetValues(auto_sl, XmNwidth, &sw_after, NULL);
            CHECK(sw_after == sw_auto);

            /* Focusing gadget eg then hiding it must move focus off eg */
            CHECK(XmProcessTraversal(eg, XmTRAVERSE_CURRENT));
            CHECK(XmGetFocusWidget(auto_sl) == eg);
            CHECK(XmStackLayoutSetChildVisible(auto_sl, eg, False));
            pump(app, dpy);
            CHECK(!XmProcessTraversal(eg, XmTRAVERSE_CURRENT));
            CHECK(XmGetFocusWidget(auto_sl) != eg);

            XtDestroyWidget(auto_sl);
        }

        /* Resize storm across wide, narrow, and tiny dimensions. */
        {
            const Dimension sizes[] = {500, 320, 120, 48, 240, 400};
            for (size_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
                XtVaSetValues(rtl_outer, XmNwidth, sizes[s], XmNheight, sizes[s], NULL);
                pump(app, dpy);
                get_rect(r1, &x1, &y1, &w1, &h1);
                get_rect(r3, &x3, &y3, &w3, &h3);
                CHECK(w1 >= 1 && h1 >= 1 && w3 >= 1 && h3 >= 1);
            }
        }

        /* Accessibility projection */
        {
            XmAccessibility *acc = XmAccessibilityCreate(shell, "StackTest");
            XmAccessibleId id;
            XmAccessibleInfo info;
            CHECK(acc != NULL);
            id = XmAccessibilityWidget(acc, rtl_outer);
            CHECK(id != XmACCESSIBLE_NONE);
            memset(&info, 0, sizeof(info));
            CHECK(XmAccessibilityQuery(acc, id, &info));
            CHECK(info.role == XmACCESSIBLE_PANEL);
            CHECK(info.name && strcmp(info.name, "Stack layout") == 0);
            CHECK(info.description && strstr(info.description, "Vertical") != NULL);
            XmAccessibleInfoClear(&info);

            id = XmAccessibilityWidget(acc, rtl_row);
            CHECK(id != XmACCESSIBLE_NONE);
            memset(&info, 0, sizeof(info));
            CHECK(XmAccessibilityQuery(acc, id, &info));
            CHECK(info.role == XmACCESSIBLE_PANEL);
            CHECK(info.description && strstr(info.description, "Horizontal") != NULL);
            XmAccessibleInfoClear(&info);
            XmAccessibilityDestroy(acc);
        }

        /* Appearance profiles, density, and live DPI scaling */
        {
            const XmAppearanceProfile profiles[] = {
                XmAPPEARANCE_CLASSIC, XmAPPEARANCE_MODERN_LIGHT,
                XmAPPEARANCE_HIGH_CONTRAST, XmAPPEARANCE_MODERN_DARK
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
            CHECK(XmApplyAppearanceProfile(dpy, XmAPPEARANCE_CLASSIC));
            pump(app, dpy);
        }

        XtDestroyWidget(rtl_outer);
    }

    /* 6. Callback-triggered destruction safety (destroy sibling + self-destroy). */
    {
        Widget doomed = XmVaCreateManagedStackLayout(
            board, (char *)"doomedStack",
            XmNwidth, 260, XmNheight, 120, NULL);
        Widget b1 = XtVaCreateManagedWidget("b1", xmPushButtonWidgetClass, doomed, NULL);
        Widget b2 = XtVaCreateManagedWidget("b2", xmPushButtonWidgetClass, doomed, NULL);
        DestroyCtx sib_ctx = {0, b2};
        DestroyCtx self_ctx = {0, doomed};
        XmPushButtonCallbackStruct pb = {0};

        XtAddCallback(b1, XmNactivateCallback, on_destroy_target, &sib_ctx);
        pump(app, dpy);
        pb.reason = XmCR_ACTIVATE;
        XtCallCallbacks(b1, XmNactivateCallback, &pb);
        pump(app, dpy);
        CHECK(sib_ctx.count == 1);
        CHECK(XmStackLayoutGetVisibleChildCount(doomed) == 1);

        XtRemoveCallback(b1, XmNactivateCallback, on_destroy_target, &sib_ctx);
        XtAddCallback(b1, XmNactivateCallback, on_destroy_target, &self_ctx);
        XtCallCallbacks(b1, XmNactivateCallback, &pb);
        pump(app, dpy);
        CHECK(self_ctx.count == 1);
    }

    /* 7. Control fixture: XmRowColumn geometry remains unchanged. */
    {
        Widget rc = XtVaCreateManagedWidget(
            "controlRC", xmRowColumnWidgetClass, board,
            XmNorientation, XmVERTICAL, XmNpacking, XmPACK_TIGHT,
            XmNspacing, 6, XmNmarginWidth, 4, XmNmarginHeight, 4, NULL);
        Widget c1 = XtVaCreateManagedWidget("c1", xmPushButtonWidgetClass, rc,
                                            XmNwidth, 90, XmNheight, 26, NULL);
        Widget c2 = XtVaCreateManagedWidget("c2", xmPushButtonWidgetClass, rc,
                                            XmNwidth, 90, XmNheight, 26, NULL);
        Position x1, y1, x2, y2;
        Dimension w1, h1, w2, h2;
        pump(app, dpy);
        get_rect(c1, &x1, &y1, &w1, &h1);
        get_rect(c2, &x2, &y2, &w2, &h2);
        CHECK(y2 > y1 + (int)h1 - 1 && !rects_overlap(c1, c2));
        XtDestroyWidget(rc);
    }

    XtDestroyWidget(shell);
    printf("PASS stack-layout: %u checks\n", checks);
    return EXIT_SUCCESS;
}
