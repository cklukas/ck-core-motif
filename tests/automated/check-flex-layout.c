#include <Xm/XmAll.h>
#include <Xm/FlexLayout.h>
#include <Xm/Accessible.h>
#include <Xm/Appearance.h>
#include <Xm/BulletinB.h>
#include <Xm/PushB.h>
#include <Xm/PushBG.h>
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

    shell = XtVaAppInitialize(&app, "FlexLayoutTest", NULL, 0, &argc, argv,
                              NULL, XmNwidth, 720, XmNheight, 560, NULL);
    dpy = XtDisplay(shell);
    board = XmCreateBulletinBoard(shell, (char *)"board", NULL, 0);
    XtManageChild(board);

    /* 1. Null/wrong-class guards and constructors including XmCreateFlowLayout. */
    CHECK(XmFlexLayoutGetLineCount(NULL) == 0);
    CHECK(XmFlexLayoutGetLineCount(board) == 0);
    CHECK(XmFlexLayoutGetVisibleChildCount(board) == 0);
    CHECK(!XmFlexLayoutSetChildVisible(board, board, False));
    XmFlexLayoutRelayout(NULL);
    XmFlexLayoutRelayout(board);

    {
        Widget f1 = XmCreateFlexLayout(board, (char *)"f1", NULL, 0);
        Widget f2 = XmVaCreateFlexLayout(board, (char *)"f2",
                                         XmNflexDirection, XmFLEX_DIRECTION_COLUMN, NULL);
        Widget f3 = XmVaCreateManagedFlexLayout(board, (char *)"f3", NULL);
        Widget flow = XmCreateFlowLayout(board, (char *)"flowInit", NULL, 0);
        unsigned char dir = 99, wrap = 99, al = 99;
        CHECK(f1 && XmIsFlexLayout(f1));
        CHECK(f2 && XmIsFlexLayout(f2));
        CHECK(f3 && XmIsFlexLayout(f3));
        CHECK(flow && XmIsFlexLayout(flow));
        XtVaGetValues(flow, XmNflexDirection, &dir, XmNflexWrap, &wrap,
                      XmNflexAlignItems, &al, NULL);
        CHECK(dir == XmFLEX_DIRECTION_ROW);
        CHECK(wrap == XmFLEX_WRAP_WRAP);
        CHECK(al == XmFLEX_ALIGN_CENTER);
        XtDestroyWidget(f1);
        XtDestroyWidget(f2);
        XtDestroyWidget(f3);
        XtDestroyWidget(flow);

        /* Verify caller-supplied args override XmCreateFlowLayout defaults. */
        {
            Arg ov_args[3];
            Widget flow_ov;
            XtSetArg(ov_args[0], XmNflexDirection, XmFLEX_DIRECTION_COLUMN);
            XtSetArg(ov_args[1], XmNflexWrap, XmFLEX_WRAP_WRAP_REVERSE);
            XtSetArg(ov_args[2], XmNflexAlignItems, XmFLEX_ALIGN_STRETCH);
            flow_ov = XmCreateFlowLayout(board, (char *)"flowOv", ov_args, 3);
            XtVaGetValues(flow_ov, XmNflexDirection, &dir, XmNflexWrap, &wrap,
                          XmNflexAlignItems, &al, NULL);
            CHECK(dir == XmFLEX_DIRECTION_COLUMN);
            CHECK(wrap == XmFLEX_WRAP_WRAP_REVERSE);
            CHECK(al == XmFLEX_ALIGN_STRETCH);
            XtDestroyWidget(flow_ov);
        }
    }

    /* 2. Single-line mixed fixed/flexible grow, shrink, basis, min/max, alignSelf. */
    {
        Widget flex = XmVaCreateManagedFlexLayout(
            board, (char *)"flexRow",
            XmNx, 0, XmNy, 0, XmNwidth, 440, XmNheight, 100,
            XmNflexDirection, XmFLEX_DIRECTION_ROW,
            XmNflexWrap, XmFLEX_WRAP_NONE,
            XmNflexMainGap, 10, XmNflexCrossGap, 10,
            XmNmarginWidth, 10, XmNmarginHeight, 10,
            XmNflexAlignItems, XmFLEX_ALIGN_CENTER,
            NULL);
        /* inner_w = 420, gaps = 20 -> usable = 400. */
        Widget a = XtVaCreateManagedWidget(
            "a", xmPushButtonWidgetClass, flex,
            XmNflexBasis, 60, XmNflexGrow, 0, XmNflexShrink, 0,
            XmNheight, 30, NULL);
        Widget b = XtVaCreateManagedWidget(
            "b", xmPushButtonWidgetClass, flex,
            XmNflexBasis, 80, XmNflexGrow, 1, XmNflexShrink, 1,
            XmNflexMaxWidth, 150, XmNflexMinWidth, 50,
            XmNflexAlignSelf, XmFLEX_ALIGN_STRETCH,
            XmNheight, 30, NULL);
        Widget c = XtVaCreateManagedWidget(
            "c", xmPushButtonWidgetClass, flex,
            XmNflexBasis, 80, XmNflexGrow, 2, XmNflexShrink, 2,
            XmNflexMinWidth, 40,
            XmNflexAlignSelf, XmFLEX_ALIGN_END,
            XmNheight, 24, NULL);
        Position ax, ay, bx, by, cx, cy;
        Dimension aw, ah, bw, bh, cw, ch;

        XtRealizeWidget(shell);
        pump(app, dpy);
        CHECK(XmFlexLayoutGetLineCount(flex) == 1);
        CHECK(XmFlexLayoutGetVisibleChildCount(flex) == 3);

        /* Base sum = 60 + 80 + 80 = 220, surplus = 180.
         * b (grow=1) wants +60 -> 140 (< max 150), c (grow=2) wants +120 -> 200! */
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(aw == 60 && bw == 140 && cw == 200);
        CHECK(ay == 35 && by == 10 && bh == 80 && cy == 66);
        CHECK(!rects_overlap(a, b) && !rects_overlap(b, c));

        /* Increase container to 540 (usable=500, surplus=280):
         * b hits max 150 (+70), leftover 210 goes to c -> 290! */
        XtVaSetValues(flex, XmNwidth, 540, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(aw == 60 && bw == 150 && cw == 290);

        /* Shrink container to 200 (inner=180, gaps=20, usable=160, base=220, deficit=60):
         * a has shrink=0 -> stays 60!
         * b (shrink=1, base=80 -> wt=80), c (shrink=2, base=80 -> wt=160), ratio 1:2:
         * b loses 20 -> 60 (>= min 50), c loses 40 -> 40 (== min 40)! */
        XtVaSetValues(flex, XmNwidth, 200, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(aw == 60 && bw == 60 && cw == 40);
        CHECK(!rects_overlap(a, b) && !rects_overlap(b, c));

        /* Extreme over-constraint (width=90): deterministic >=1px, non-overlapping. */
        XtVaSetValues(flex, XmNwidth, 90, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(aw >= 1 && bw >= 1 && cw >= 1);
        CHECK(!rects_overlap(a, b) && !rects_overlap(b, c));

        /* ROW_REVERSE places a rightmost, c leftmost. */
        XtVaSetValues(flex, XmNwidth, 440,
                      XmNflexDirection, XmFLEX_DIRECTION_ROW_REVERSE, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(ax > bx && bx > cx);

        /* COLUMN and COLUMN_REVERSE */
        XtVaSetValues(flex, XmNwidth, 160, XmNheight, 360,
                      XmNflexDirection, XmFLEX_DIRECTION_COLUMN, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(b, &bx, &by, &bw, &bh);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(ay < by && by < cy);
        XtVaSetValues(flex, XmNflexDirection, XmFLEX_DIRECTION_COLUMN_REVERSE, NULL);
        pump(app, dpy);
        get_rect(a, &ax, &ay, &aw, &ah);
        get_rect(c, &cx, &cy, &cw, &ch);
        CHECK(ay > cy);

        XtDestroyWidget(flex);
    }

    /* 3. FlowLayout wrapping thresholds, WRAP_REVERSE, alignContent, height-for-width. */
    {
        Arg args[6];
        int n = 0;
        XtSetArg(args[n], XmNx, 0); ++n;
        XtSetArg(args[n], XmNy, 0); ++n;
        XtSetArg(args[n], XmNwidth, 320); ++n;
        XtSetArg(args[n], XmNflexMainGap, 10); ++n;
        XtSetArg(args[n], XmNflexCrossGap, 10); ++n;
        XtSetArg(args[n], XmNmarginWidth, 10); ++n;
        Widget flow = XmCreateFlowLayout(board, (char *)"flow", args, n);
        XtVaSetValues(flow, XmNmarginHeight, 10, NULL);
        XtManageChild(flow);

        /* Inner width = 300. Five 90x30 items -> 3 fit on line 1 (90+10+90+10+90=290),
         * 2 wrap to line 2! */
        Widget items[5];
        for (int i = 0; i < 5; ++i) {
            char nm[16];
            snprintf(nm, sizeof(nm), "it%d", i);
            items[i] = XtVaCreateManagedWidget(
                nm, (i == 2) ? xmPushButtonGadgetClass : xmPushButtonWidgetClass,
                flow, XmNwidth, 90, XmNheight, 30, NULL);
        }
        Position x0, y0, x2, y2, x3, y3, x4, y4;
        Dimension w0, h0, w2, h2, w3, h3, w4, h4;
        Dimension fh_2lines = 0, fh_3lines = 0;

        pump(app, dpy);
        CHECK(XmFlexLayoutGetLineCount(flow) == 2);
        get_rect(items[0], &x0, &y0, &w0, &h0);
        get_rect(items[2], &x2, &y2, &w2, &h2);
        get_rect(items[3], &x3, &y3, &w3, &h3);
        get_rect(items[4], &x4, &y4, &w4, &h4);
        CHECK(y0 == y2 && y3 == y4 && y3 > y0 + (int)h0);
        CHECK(x0 < x2 && x3 < x4);
        XtVaGetValues(flow, XmNheight, &fh_2lines, NULL);
        CHECK(fh_2lines == 90); /* 10 + 30 + 10 + 30 + 10 */

        /* Narrow width to 210 (inner=190): 2 items per line (90+10+90=190) -> 3 lines! */
        XtVaSetValues(flow, XmNwidth, 210, NULL);
        pump(app, dpy);
        CHECK(XmFlexLayoutGetLineCount(flow) == 3);
        XtVaGetValues(flow, XmNheight, &fh_3lines, NULL);
        CHECK(fh_3lines == 130); /* 10 + 30 + 10 + 30 + 10 + 30 + 10 */

        /* QueryGeometry height-for-width check (wide vs narrow, non-mutating). */
        {
            XtWidgetGeometry qin = {0}, qout = {0};
            qin.request_mode = CWWidth;
            qin.width = 520; /* all 5 fit on 1 line: 5*90 + 4*10 = 490 <= 500 */
            XtQueryGeometry(flow, &qin, &qout);
            CHECK(qout.height == 50);
            qin.width = 120; /* 1 per line -> 5 lines: 5*30 + 4*10 + 20 = 210 */
            XtQueryGeometry(flow, &qin, &qout);
            CHECK(qout.height == 210);
        }

        /* WRAP_REVERSE puts line 0 below line 1. */
        XtVaSetValues(flow, XmNwidth, 320, XmNheight, 200,
                      XmNflexWrap, XmFLEX_WRAP_WRAP_REVERSE,
                      XmNflexAlignContent, XmFLEX_CONTENT_SPACE_BETWEEN, NULL);
        pump(app, dpy);
        CHECK(XmFlexLayoutGetLineCount(flow) == 2);
        get_rect(items[0], &x0, &y0, &w0, &h0);
        get_rect(items[3], &x3, &y3, &w3, &h3);
        CHECK(y0 > y3);

        /* Hide middle gadget child dynamically & verify reflow. */
        CHECK(XmFlexLayoutSetChildVisible(flow, items[2], False));
        pump(app, dpy);
        CHECK(XmFlexLayoutGetVisibleChildCount(flow) == 4);

        /* Resize storm: zero loops, deterministic bounded geometry. */
        {
            const Dimension widths[] = {540, 320, 210, 120, 48, 250, 400};
            for (size_t s = 0; s < sizeof(widths) / sizeof(widths[0]); ++s) {
                XtVaSetValues(flow, XmNwidth, widths[s], NULL);
                pump(app, dpy);
                CHECK(XmFlexLayoutGetLineCount(flow) >= 1);
            }
        }

        /* Accessibility check: wrapping flex reports "Flow layout". */
        {
            XmAccessibility *acc = XmAccessibilityCreate(shell, "FlexTest");
            XmAccessibleId id = XmAccessibilityWidget(acc, flow);
            XmAccessibleInfo info;
            CHECK(id != XmACCESSIBLE_NONE);
            memset(&info, 0, sizeof(info));
            CHECK(XmAccessibilityQuery(acc, id, &info));
            CHECK(info.role == XmACCESSIBLE_PANEL);
            CHECK(info.name && strcmp(info.name, "Flow layout") == 0);
            XmAccessibleInfoClear(&info);
            XmAccessibilityDestroy(acc);
        }

        XtDestroyWidget(flow);
    }

    /* 4. RTL mirroring, focus traversal, Xt GeometryManager, appearance & DPI. */
    {
        Widget rtl_flex = XmVaCreateManagedFlexLayout(
            board, (char *)"rtlFlex",
            XmNx, 0, XmNy, 0, XmNwidth, 400, XmNheight, 90,
            XmNlayoutDirection, XmRIGHT_TO_LEFT,
            XmNflexDirection, XmFLEX_DIRECTION_ROW,
            XmNflexMainGap, 10, XmNmarginWidth, 10, XmNmarginHeight, 10,
            NULL);
        Widget r1 = XtVaCreateManagedWidget("r1", xmPushButtonWidgetClass, rtl_flex,
                                            XmNwidth, 70, XmNheight, 30, NULL);
        Widget r2 = XtVaCreateManagedWidget("r2", xmPushButtonWidgetClass, rtl_flex,
                                            XmNwidth, 70, XmNheight, 30, NULL);
        Widget r3 = XtVaCreateManagedWidget("r3", xmPushButtonWidgetClass, rtl_flex,
                                            XmNwidth, 70, XmNheight, 30, NULL);
        Position x1, y1, x2, y2, x3, y3;
        Dimension w1, h1, w2, h2, w3, h3;
        XtWidgetGeometry qreq = {0}, qrep = {0};

        pump(app, dpy);
        get_rect(r1, &x1, &y1, &w1, &h1);
        get_rect(r2, &x2, &y2, &w2, &h2);
        get_rect(r3, &x3, &y3, &w3, &h3);
        /* RTL ROW places r1 rightmost, r2 middle, r3 leftmost. */
        CHECK(x1 > x2 && x2 > x3);
        CHECK(!rects_overlap(r1, r2) && !rects_overlap(r2, r3));

        /* GeometryManager QueryOnly does not mutate r1. */
        qreq.request_mode = CWWidth | XtCWQueryOnly;
        qreq.width = 100;
        CHECK(XtMakeGeometryRequest(r1, &qreq, &qrep) == XtGeometryYes);
        get_rect(r1, &x1, &y1, &w1, &h1);
        CHECK(w1 == 70);

        /* Focus traversal across children + hidden focused gadget eviction +
         * GeometryManager Almost side-effect freedom + INT_MAX shrink overflow safety. */
        CHECK(XmProcessTraversal(r1, XmTRAVERSE_CURRENT));
        CHECK(XmGetFocusWidget(rtl_flex) == r1);
        CHECK(XmProcessTraversal(r3, XmTRAVERSE_CURRENT));
        CHECK(XmGetFocusWidget(rtl_flex) == r3);

        {
            Widget edge_fl = XmVaCreateManagedFlexLayout(
                board, (char *)"edgeFlex",
                XmNflexDirection, XmFLEX_DIRECTION_ROW,
                XmNflexMainGap, 0, XmNmarginWidth, 0, XmNmarginHeight, 0, NULL);
            Widget e1 = XtVaCreateManagedWidget(
                "e1", xmPushButtonWidgetClass, edge_fl,
                XmNwidth, 80, XmNheight, 30, XmNflexMaxWidth, 120, NULL);
            Widget eg = XtVaCreateManagedWidget(
                "eg", xmPushButtonGadgetClass, edge_fl,
                XmNwidth, 60, XmNheight, 30, NULL);
            Dimension fw0 = 0, fw1 = 0;
            XtWidgetGeometry req = {0}, rep = {0};
            pump(app, dpy);
            XtVaGetValues(edge_fl, XmNwidth, &fw0, NULL);
            req.request_mode = CWWidth;
            req.width = 200;
            CHECK(XtMakeGeometryRequest(e1, &req, &rep) == XtGeometryAlmost);
            CHECK(rep.width == 120);
            XtVaGetValues(edge_fl, XmNwidth, &fw1, NULL);
            CHECK(fw1 == fw0);

            CHECK(XmProcessTraversal(eg, XmTRAVERSE_CURRENT));
            CHECK(XmGetFocusWidget(edge_fl) == eg);
            CHECK(XmFlexLayoutSetChildVisible(edge_fl, eg, False));
            pump(app, dpy);
            CHECK(XmGetFocusWidget(edge_fl) != eg);
            XtDestroyWidget(edge_fl);
        }

        /* Large shrink weight overflow safety: shrink=0 fixed item must remain 100px
         * even alongside 10 items with basis=30000 and shrink=INT_MAX. */
        {
            Widget ovf = XmVaCreateManagedFlexLayout(
                board, (char *)"ovfFlex",
                XmNwidth, 500, XmNheight, 80,
                XmNflexDirection, XmFLEX_DIRECTION_ROW,
                XmNflexMainGap, 0, XmNmarginWidth, 0, NULL);
            Widget fixed = XtVaCreateManagedWidget(
                "fixed", xmPushButtonWidgetClass, ovf,
                XmNflexBasis, 100, XmNflexShrink, 0, NULL);
            Widget big[10];
            Dimension wf = 0, wb0 = 0;
            for (int i = 0; i < 10; ++i) {
                char nm[16];
                snprintf(nm, sizeof(nm), "b%d", i);
                big[i] = XtVaCreateManagedWidget(
                    nm, xmPushButtonWidgetClass, ovf,
                    XmNflexBasis, 30000, XmNflexShrink, INT_MAX, NULL);
            }
            pump(app, dpy);
            XtVaGetValues(fixed, XmNwidth, &wf, NULL);
            XtVaGetValues(big[0], XmNwidth, &wb0, NULL);
            CHECK(wf == 100 && wb0 == 40);
            XtDestroyWidget(ovf);
        }

        /* Appearance profiles, density, and live DPI scale */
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

        XtDestroyWidget(rtl_flex);
    }

    /* 5. Callback-triggered destruction safety. */
    {
        Widget doomed = XmVaCreateManagedFlexLayout(
            board, (char *)"doomedFlex",
            XmNwidth, 300, XmNheight, 80, NULL);
        Widget b1 = XtVaCreateManagedWidget("b1", xmPushButtonWidgetClass, doomed, NULL);
        Widget b2 = XtVaCreateManagedWidget("b2", xmPushButtonWidgetClass, doomed, NULL);
        DestroyCtx sib = {0, b2};
        DestroyCtx self = {0, doomed};
        XmPushButtonCallbackStruct pb = {0};

        XtAddCallback(b1, XmNactivateCallback, on_destroy_target, &sib);
        pump(app, dpy);
        pb.reason = XmCR_ACTIVATE;
        XtCallCallbacks(b1, XmNactivateCallback, &pb);
        pump(app, dpy);
        CHECK(sib.count == 1 && XmFlexLayoutGetVisibleChildCount(doomed) == 1);

        XtRemoveCallback(b1, XmNactivateCallback, on_destroy_target, &sib);
        XtAddCallback(b1, XmNactivateCallback, on_destroy_target, &self);
        XtCallCallbacks(b1, XmNactivateCallback, &pb);
        pump(app, dpy);
        CHECK(self.count == 1);
    }

    XtDestroyWidget(shell);
    printf("PASS flex-layout: %u checks\n", checks);
    return EXIT_SUCCESS;
}
