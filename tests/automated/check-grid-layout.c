#include <Xm/XmAll.h>
#include <Xm/GridLayout.h>
#include <Xm/Accessible.h>
#include <Xm/Appearance.h>
#include <Xm/BulletinB.h>
#include <Xm/Form.h>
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

    shell = XtVaAppInitialize(&app, "GridLayoutTest", NULL, 0, &argc, argv,
                              NULL, XmNwidth, 760, XmNheight, 580, NULL);
    dpy = XtDisplay(shell);
    board = XmCreateBulletinBoard(shell, (char *)"board", NULL, 0);
    XtManageChild(board);

    /* 1. Null/wrong-class guards & creation APIs. */
    CHECK(!XmGridLayoutSetColumnTracks(NULL, NULL, 0));
    CHECK(!XmGridLayoutSetColumnTracks(board, NULL, 1));
    CHECK(!XmGridLayoutSetRowTracks(board, NULL, 1));
    CHECK(XmGridLayoutGetColumnCount(board) == 0);
    CHECK(XmGridLayoutGetRowCount(board) == 0);
    CHECK(!XmGridLayoutGetChildPlacement(board, board, NULL, NULL, NULL, NULL));
    CHECK(!XmGridLayoutSetChildVisible(board, board, False));
    XmGridLayoutRelayout(NULL);
    XmGridLayoutRelayout(board);

    {
        Widget g1 = XmCreateGridLayout(board, (char *)"g1", NULL, 0);
        Widget g2 = XmVaCreateGridLayout(board, (char *)"g2", XmNgridColumns, 3, NULL);
        Widget g3 = XmVaCreateManagedGridLayout(board, (char *)"g3", NULL);
        CHECK(g1 && XmIsGridLayout(g1));
        CHECK(g2 && XmIsGridLayout(g2));
        CHECK(g3 && XmIsGridLayout(g3));
        CHECK(!XmGridLayoutSetColumnTracks(g3, NULL, 2));
        XtDestroyWidget(g1);
        XtDestroyWidget(g2);
        XtDestroyWidget(g3);
    }

    /* 2. Explicit FIXED/FLEX/AUTO tracks, spanning, alignment, empty tracks. */
    {
        static const XmGridTrackSpec cols[3] = {
            {XmGRID_TRACK_FIXED, 100, 60, 0},
            {XmGRID_TRACK_FLEX, 1, 50, 0},
            {XmGRID_TRACK_FLEX, 2, 50, 0}
        };
        static const XmGridTrackSpec rows[3] = {
            {XmGRID_TRACK_FIXED, 40, 20, 0},
            {XmGRID_TRACK_AUTO, 0, 30, 0},
            {XmGRID_TRACK_FIXED, 36, 20, 0} /* empty track kept at 36px! */
        };
        /* Container width=440, marginWidth=10 -> inner_w=420, gaps=2*10=20 -> usable=400.
         * Col 0 FIXED = 100. Remaining 300 split 1:2 across col 1 (100) and col 2 (200)! */
        Widget grid = XmVaCreateManagedGridLayout(
            board, (char *)"explicitGrid",
            XmNx, 0, XmNy, 0, XmNwidth, 440, XmNheight, 180,
            XmNgridColumnGap, 10, XmNgridRowGap, 10,
            XmNmarginWidth, 10, XmNmarginHeight, 10,
            NULL);
        Widget hdr, side, main_c, foot;
        Position hx, hy, sx, sy, mx, my, fx, fy;
        Dimension hw, hh, sw, sh, mw, mh, fw, fh;
        int r = -9, c = -9, rs = -9, cs = -9;

        CHECK(XmGridLayoutSetColumnTracks(grid, cols, 3));
        CHECK(XmGridLayoutSetRowTracks(grid, rows, 3));

        hdr = XtVaCreateManagedWidget(
            "hdr", xmPushButtonWidgetClass, grid,
            XmNgridRow, 0, XmNgridColumn, 0, XmNgridColumnSpan, 3,
            NULL);
        side = XtVaCreateManagedWidget(
            "side", xmPushButtonWidgetClass, grid,
            XmNgridRow, 1, XmNgridColumn, 0, XmNgridRowSpan, 2,
            NULL);
        main_c = XtVaCreateManagedWidget(
            "main", xmPushButtonWidgetClass, grid,
            XmNgridRow, 1, XmNgridColumn, 1, XmNgridColumnSpan, 2,
            XmNheight, 50,
            NULL);
        foot = XtVaCreateManagedWidget(
            "foot", xmPushButtonGadgetClass, grid,
            XmNgridRow, 2, XmNgridColumn, 2,
            XmNwidth, 80, XmNheight, 24,
            XmNgridHorizontalAlignment, XmGRID_ALIGN_END,
            XmNgridVerticalAlignment, XmGRID_ALIGN_CENTER,
            NULL);

        XtRealizeWidget(shell);
        pump(app, dpy);

        CHECK(XmGridLayoutGetColumnCount(grid) == 3);
        CHECK(XmGridLayoutGetRowCount(grid) == 3);
        CHECK(XmGridLayoutGetChildPlacement(grid, hdr, &r, &c, &rs, &cs));
        CHECK(r == 0 && c == 0 && rs == 1 && cs == 3);
        CHECK(XmGridLayoutGetChildPlacement(grid, side, &r, &c, &rs, &cs));
        CHECK(r == 1 && c == 0 && rs == 2 && cs == 1);

        get_rect(hdr, &hx, &hy, &hw, &hh);
        get_rect(side, &sx, &sy, &sw, &sh);
        get_rect(main_c, &mx, &my, &mw, &mh);
        get_rect(foot, &fx, &fy, &fw, &fh);

        CHECK(hx == 10 && hy == 10 && hw == 420 && hh == 40);
        CHECK(sx == 10 && sy == 60 && sw == 100 && sh == 96); /* row1(50) + gap(10) + row2(36) */
        CHECK(mx == 120 && my == 60 && mw == 310 && mh == 50); /* col1(100) + gap(10) + col2(200) */
        /* foot aligned END in col 2 (x=230..430) with w=80 -> x=350; centered in row2 (y=120..156, h=24) -> y=126 */
        CHECK(fx == 350 && fy == 126 && fw == 80 && fh == 24);
        CHECK(!rects_overlap(hdr, side) && !rects_overlap(side, main_c) &&
              !rects_overlap(main_c, foot));

        /* Over-constrained shrink: width=150 (inner=130, gaps=20, mins=60+50+50=160).
         * Deterministic shrink keeps all cells non-overlapping and >= 1px! */
        XtVaSetValues(grid, XmNwidth, 150, XmNheight, 80, NULL);
        pump(app, dpy);
        get_rect(side, &sx, &sy, &sw, &sh);
        get_rect(main_c, &mx, &my, &mw, &mh);
        CHECK(sw >= 1 && sh >= 1 && mw >= 1 && mh >= 1);
        CHECK(!rects_overlap(side, main_c));

        /* Extreme shrink: width=30, height=30 */
        XtVaSetValues(grid, XmNwidth, 30, XmNheight, 30, NULL);
        pump(app, dpy);
        get_rect(hdr, &hx, &hy, &hw, &hh);
        CHECK(hw >= 1 && hh >= 1);

        XtDestroyWidget(grid);
    }

    /* 3. Deterministic auto-placement (ROW and COLUMN flow) + invalid constraint validation. */
    {
        Widget ag = XmVaCreateManagedGridLayout(
            board, (char *)"autoGrid",
            XmNx, 0, XmNy, 0, XmNwidth, 340, XmNheight, 220,
            XmNgridColumns, 3,
            XmNgridColumnGap, 8, XmNgridRowGap, 8,
            XmNmarginWidth, 8, XmNmarginHeight, 8,
            NULL);
        /* Explicit item occupies (0,1); auto items must flow around it cleanly! */
        Widget pinned = XtVaCreateManagedWidget(
            "pinned", xmPushButtonWidgetClass, ag,
            XmNgridRow, 0, XmNgridColumn, 1, NULL);
        /* Invalid constraints (-5, span 0) must normalize safely to AUTO / 1. */
        Widget a0 = XtVaCreateManagedWidget(
            "a0", xmPushButtonWidgetClass, ag,
            XmNgridRow, -5, XmNgridColumn, -9, XmNgridRowSpan, 0, XmNgridColumnSpan, 0,
            NULL);
        Widget a1 = XtVaCreateManagedWidget("a1", xmPushButtonWidgetClass, ag, NULL);
        Widget a2 = XtVaCreateManagedWidget(
            "a2", xmPushButtonWidgetClass, ag,
            XmNgridColumnSpan, 2, NULL);
        /* Malformed huge index must clamp <= XmGRID_MAX_TRACKS - 1 without OOM. */
        Widget huge = XtVaCreateManagedWidget(
            "huge", xmPushButtonWidgetClass, ag,
            XmNgridRow, 99999, XmNgridColumn, 0, NULL);
        int r, c, rs, cs;

        pump(app, dpy);
        CHECK(XmGridLayoutGetChildPlacement(ag, pinned, &r, &c, &rs, &cs));
        CHECK(r == 0 && c == 1 && rs == 1 && cs == 1);
        CHECK(XmGridLayoutGetChildPlacement(ag, a0, &r, &c, &rs, &cs));
        CHECK(r == 0 && c == 0 && rs == 1 && cs == 1);
        CHECK(XmGridLayoutGetChildPlacement(ag, a1, &r, &c, &rs, &cs));
        CHECK(r == 0 && c == 2 && rs == 1 && cs == 1);
        CHECK(XmGridLayoutGetChildPlacement(ag, a2, &r, &c, &rs, &cs));
        CHECK(r == 1 && c == 0 && rs == 1 && cs == 2);
        CHECK(XmGridLayoutGetChildPlacement(ag, huge, &r, &c, &rs, &cs));
        CHECK(r == XmGRID_MAX_TRACKS - 1 && c == 0);

        /* Destroy huge and switch to COLUMN auto-flow with 2 rows. */
        XtDestroyWidget(huge);
        XtVaSetValues(ag, XmNgridRows, 2, XmNgridAutoFlow, XmGRID_AUTO_FLOW_COLUMN, NULL);
        pump(app, dpy);
        CHECK(XmGridLayoutGetChildPlacement(ag, a0, &r, &c, &rs, &cs));
        CHECK(r == 0 && c == 0);
        CHECK(XmGridLayoutGetChildPlacement(ag, a1, &r, &c, &rs, &cs));
        CHECK(r == 1 && c == 0);

        /* Dynamic visibility hide/show */
        CHECK(XmGridLayoutSetChildVisible(ag, a0, False));
        pump(app, dpy);
        CHECK(!XmGridLayoutGetChildPlacement(ag, a0, &r, &c, &rs, &cs));
        CHECK(XmGridLayoutSetChildVisible(ag, a0, True));
        pump(app, dpy);
        CHECK(XmGridLayoutGetChildPlacement(ag, a0, &r, &c, &rs, &cs));

        XtDestroyWidget(ag);
    }

    /* 4. RTL mirroring, Xt GeometryManager/QueryGeometry, focus, accessibility, appearance. */
    {
        static const XmGridTrackSpec rtl_cols[2] = {
            {XmGRID_TRACK_FIXED, 120, 60, 0},
            {XmGRID_TRACK_FLEX, 1, 80, 0}
        };
        Widget rtl = XmVaCreateManagedGridLayout(
            board, (char *)"rtlGrid",
            XmNx, 0, XmNy, 0, XmNwidth, 400, XmNheight, 140,
            XmNlayoutDirection, XmRIGHT_TO_LEFT,
            XmNgridColumnGap, 10, XmNgridRowGap, 10,
            XmNmarginWidth, 10, XmNmarginHeight, 10,
            NULL);
        Widget c0, c1, span_row;
        Position x0, y0, x1, y1, sx, sy;
        Dimension w0, h0, w1, h1, sw, sh;
        XtWidgetGeometry qreq = {0}, qrep = {0};

        CHECK(XmGridLayoutSetColumnTracks(rtl, rtl_cols, 2));
        c0 = XtVaCreateManagedWidget(
            "c0", xmPushButtonWidgetClass, rtl,
            XmNgridRow, 0, XmNgridColumn, 0,
            XmNwidth, 60, XmNheight, 30,
            XmNgridHorizontalAlignment, XmGRID_ALIGN_START, NULL);
        c1 = XtVaCreateManagedWidget(
            "c1", xmPushButtonWidgetClass, rtl,
            XmNgridRow, 0, XmNgridColumn, 1,
            XmNheight, 30, NULL);
        span_row = XtVaCreateManagedWidget(
            "span", xmPushButtonWidgetClass, rtl,
            XmNgridRow, 1, XmNgridColumn, 0, XmNgridColumnSpan, 2,
            XmNheight, 30, NULL);

        pump(app, dpy);
        get_rect(c0, &x0, &y0, &w0, &h0);
        get_rect(c1, &x1, &y1, &w1, &h1);
        get_rect(span_row, &sx, &sy, &sw, &sh);
        /* In RTL: col 0 is on the RIGHT (x=270..390), c0 START-aligned to right edge (x=330).
         * col 1 is on the LEFT (x=10..260). span spans both (x=10, w=380). */
        CHECK(x0 > x1 && x0 == 330 && w0 == 60);
        CHECK(x1 == 10 && w1 == 250);
        CHECK(sx == 10 && sw == 380);
        CHECK(!rects_overlap(c0, c1) && !rects_overlap(c0, span_row));

        /* QueryOnly geometry request must not mutate c0. */
        qreq.request_mode = CWWidth | XtCWQueryOnly;
        qreq.width = 90;
        CHECK(XtMakeGeometryRequest(c0, &qreq, &qrep) == XtGeometryYes);
        get_rect(c0, &x0, &y0, &w0, &h0);
        CHECK(w0 == 60);

        /* Focus traversal + edge regressions: XmNwidth=0 auto-sizing,
         * contradictory min>max under STRETCH, Almost side-effect freedom,
         * focused hidden gadget eviction, adversarial track specs. */
        CHECK(XmProcessTraversal(c0, XmTRAVERSE_CURRENT));
        CHECK(XmGetFocusWidget(rtl) == c0);
        CHECK(XmProcessTraversal(c1, XmTRAVERSE_CURRENT));
        CHECK(XmGetFocusWidget(rtl) == c1);

        {
            XmGridTrackSpec adv_cols[4] = {
                {XmGRID_TRACK_FLEX, 0, 80, 40},
                {XmGRID_TRACK_FIXED, 0, 40, 20},
                {99, 10, 0, 0},
                {XmGRID_TRACK_AUTO, 0, 0, 0}
            };
            Widget edge_gl = XmVaCreateManagedGridLayout(
                board, (char *)"edgeGrid",
                XmNwidth, 320, XmNheight, 120, XmNgridColumns, 1, NULL);
            Widget mm = XtVaCreateManagedWidget(
                "mm", xmPushButtonWidgetClass, edge_gl,
                XmNgridRow, 0, XmNgridColumn, 0,
                XmNgridMinWidth, 120, XmNgridMaxWidth, 80,
                XmNgridHorizontalAlignment, XmGRID_ALIGN_STRETCH, NULL);
            Widget eg = XtVaCreateManagedWidget(
                "eg", xmPushButtonGadgetClass, edge_gl,
                XmNgridRow, 1, XmNgridColumn, 0,
                XmNwidth, 60, XmNheight, 28, NULL);
            Dimension wm = 0, gw0 = 0, gw1 = 0;
            XtWidgetGeometry req = {0}, rep = {0};
            pump(app, dpy);
            XtVaGetValues(mm, XmNwidth, &wm, NULL);
            CHECK(wm == 120); /* minWidth wins consistently over contradictory maxWidth */

            /* Re-enable automatic width via XmNwidth=0 */
            XtVaSetValues(edge_gl, XmNwidth, 0, NULL);
            pump(app, dpy);
            XtVaGetValues(edge_gl, XmNwidth, &gw0, NULL);
            CHECK(gw0 >= 120 && gw0 < 320);

            /* GeometryManager Almost must not resize parent */
            XtVaSetValues(mm, XmNgridMinWidth, 0, XmNgridMaxWidth, 140, XmNwidth, 80, NULL);
            pump(app, dpy);
            XtVaGetValues(edge_gl, XmNwidth, &gw0, NULL);
            req.request_mode = CWWidth;
            req.width = 240;
            CHECK(XtMakeGeometryRequest(mm, &req, &rep) == XtGeometryAlmost);
            CHECK(rep.width == 140);
            XtVaGetValues(edge_gl, XmNwidth, &gw1, NULL);
            CHECK(gw1 == gw0);

            /* Hiding focused gadget must evict focus */
            CHECK(XmProcessTraversal(eg, XmTRAVERSE_CURRENT));
            CHECK(XmGetFocusWidget(edge_gl) == eg);
            CHECK(XmGridLayoutSetChildVisible(edge_gl, eg, False));
            pump(app, dpy);
            CHECK(XmGetFocusWidget(edge_gl) != eg);

            /* Adversarial track specs */
            CHECK(XmGridLayoutSetColumnTracks(edge_gl, adv_cols, 4));
            pump(app, dpy);
            CHECK(XmGridLayoutGetColumnCount(edge_gl) == 4);
            XtDestroyWidget(edge_gl);
        }

        /* Resize storm */
        {
            const Dimension ws[] = {520, 300, 140, 50, 260, 400};
            for (size_t i = 0; i < sizeof(ws) / sizeof(ws[0]); ++i) {
                XtVaSetValues(rtl, XmNwidth, ws[i], NULL);
                pump(app, dpy);
                get_rect(c1, &x1, &y1, &w1, &h1);
                CHECK(w1 >= 1 && h1 >= 1);
            }
        }

        /* Accessibility projection */
        {
            XmAccessibility *acc = XmAccessibilityCreate(shell, "GridTest");
            XmAccessibleId id = XmAccessibilityWidget(acc, rtl);
            XmAccessibleInfo info;
            CHECK(id != XmACCESSIBLE_NONE);
            memset(&info, 0, sizeof(info));
            CHECK(XmAccessibilityQuery(acc, id, &info));
            CHECK(info.role == XmACCESSIBLE_PANEL);
            CHECK(info.name && strcmp(info.name, "Grid layout") == 0);
            CHECK(info.description && strstr(info.description, "2 by 2") != NULL);
            XmAccessibleInfoClear(&info);
            XmAccessibilityDestroy(acc);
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

        XtDestroyWidget(rtl);
    }

    /* 5. Callback-triggered destruction safety. */
    {
        Widget doomed = XmVaCreateManagedGridLayout(
            board, (char *)"doomedGrid", XmNwidth, 280, XmNheight, 120, NULL);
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
        CHECK(sib.count == 1);

        XtRemoveCallback(b1, XmNactivateCallback, on_destroy_target, &sib);
        XtAddCallback(b1, XmNactivateCallback, on_destroy_target, &self);
        XtCallCallbacks(b1, XmNactivateCallback, &pb);
        pump(app, dpy);
        CHECK(self.count == 1);
    }

    /* 6. Control fixture: existing XmForm attachment geometry unaffected. */
    {
        Widget form = XtVaCreateManagedWidget(
            "controlForm", xmFormWidgetClass, board,
            XmNresizePolicy, XmRESIZE_NONE,
            XmNwidth, 300, XmNheight, 100, NULL);
        Widget left = XtVaCreateManagedWidget(
            "fLeft", xmPushButtonWidgetClass, form,
            XmNleftAttachment, XmATTACH_FORM, XmNleftOffset, 10,
            XmNtopAttachment, XmATTACH_FORM, XmNtopOffset, 10,
            XmNwidth, 80, XmNheight, 30, NULL);
        Widget right = XtVaCreateManagedWidget(
            "fRight", xmPushButtonWidgetClass, form,
            XmNleftAttachment, XmATTACH_WIDGET, XmNleftWidget, left, XmNleftOffset, 10,
            XmNrightAttachment, XmATTACH_FORM, XmNrightOffset, 10,
            XmNtopAttachment, XmATTACH_FORM, XmNtopOffset, 10,
            XmNheight, 30, NULL);
        Position lx, ly, rx, ry;
        Dimension lw, lh, rw, rh;
        pump(app, dpy);
        get_rect(left, &lx, &ly, &lw, &lh);
        get_rect(right, &rx, &ry, &rw, &rh);
        CHECK(lx == 10 && lw == 80 && rx == 100 && rw == 190);
        XtDestroyWidget(form);
    }

    XtDestroyWidget(shell);
    printf("PASS grid-layout: %u checks\n", checks);
    return EXIT_SUCCESS;
}
