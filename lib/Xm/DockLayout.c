/* Additive WP-33 XmDockLayout edge-and-center docking manager. */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <limits.h>
#include <stdint.h>
#include <string.h>
#include <X11/IntrinsicP.h>
#include <Xm/DockLayoutP.h>
#include <Xm/DrawP.h>
#include <Xm/VaSimpleP.h>
#include <Xm/XmP.h>
#include "XmI.h"

#define DL_CONSTR(w) (&((XmDockLayoutConstraintPtr)((w)->core.constraints))->dock)

typedef struct {
    Widget child;
    Position x;
    Position y;
    Dimension width;
    Dimension height;
    Dimension border_width;
    Boolean visible;
} DockRect;

static void Initialize(Widget, Widget, ArgList, Cardinal *);
static void Destroy(Widget);
static void Resize(Widget);
static void Redisplay(Widget, XEvent *, Region);
static void ChangeManaged(Widget);
static Boolean SetValues(Widget, Widget, Widget, ArgList, Cardinal *);
static XtGeometryResult GeometryManager(Widget, XtWidgetGeometry *,
                                        XtWidgetGeometry *);
static XtGeometryResult QueryGeometry(Widget, XtWidgetGeometry *,
                                      XtWidgetGeometry *);
static void ConstraintInitialize(Widget, Widget, ArgList, Cardinal *);
static void ConstraintDestroy(Widget);
static Boolean ConstraintSetValues(Widget, Widget, Widget, ArgList, Cardinal *);
static void relayout_now(XmDockLayoutWidget, Boolean);

#define Offset(field) XtOffsetOf(XmDockLayoutRec, field)
static XtResource resources[] = {
    {XmNspacing, XmCSpacing, XmRHorizontalDimension, sizeof(Dimension),
     Offset(dock.spacing), XmRImmediate, (XtPointer)6},
    {XmNmarginWidth, XmCMarginWidth, XmRHorizontalDimension, sizeof(Dimension),
     Offset(dock.margin_width), XmRImmediate, (XtPointer)0},
    {XmNmarginHeight, XmCMarginHeight, XmRVerticalDimension, sizeof(Dimension),
     Offset(dock.margin_height), XmRImmediate, (XtPointer)0},
    {XmNdockCornerPolicy, XmCDockCornerPolicy, XmRUnsignedChar,
     sizeof(unsigned char), Offset(dock.corner_policy), XmRImmediate,
     (XtPointer)XmDOCK_CORNER_HORIZONTAL_FIRST},
    {XmNdockCenterPolicy, XmCDockCenterPolicy, XmRUnsignedChar,
     sizeof(unsigned char), Offset(dock.center_policy), XmRImmediate,
     (XtPointer)XmDOCK_CENTER_LAST_WINS},
    {XmNdockMinCenterWidth, XmCDockMinCenterWidth, XmRHorizontalDimension,
     sizeof(Dimension), Offset(dock.min_center_width), XmRImmediate,
     (XtPointer)48},
    {XmNdockMinCenterHeight, XmCDockMinCenterHeight, XmRVerticalDimension,
     sizeof(Dimension), Offset(dock.min_center_height), XmRImmediate,
     (XtPointer)48},
    {XmNtraversalOn, XmCTraversalOn, XmRBoolean, sizeof(Boolean),
     Offset(manager.traversal_on), XmRImmediate, (XtPointer)True},
    {XmNshadowThickness, XmCShadowThickness, XmRHorizontalDimension,
     sizeof(Dimension), Offset(manager.shadow_thickness), XmRImmediate,
     (XtPointer)0}
};

static XmSyntheticResource synthetic_resources[] = {
    {XmNspacing, sizeof(Dimension), Offset(dock.spacing),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNmarginWidth, sizeof(Dimension), Offset(dock.margin_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNmarginHeight, sizeof(Dimension), Offset(dock.margin_height),
     XmeFromVerticalPixels, XmeToVerticalPixels},
    {XmNdockMinCenterWidth, sizeof(Dimension), Offset(dock.min_center_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNdockMinCenterHeight, sizeof(Dimension), Offset(dock.min_center_height),
     XmeFromVerticalPixels, XmeToVerticalPixels}
};

#define COffset(field) XtOffsetOf(XmDockLayoutConstraintRec, dock.field)
static XtResource constraint_resources[] = {
    {XmNdockArea, XmCDockArea, XmRUnsignedChar, sizeof(unsigned char),
     COffset(area), XmRImmediate, (XtPointer)XmDOCK_AREA_CENTER},
    {XmNdockVisible, XmCDockVisible, XmRBoolean, sizeof(Boolean),
     COffset(visible), XmRImmediate, (XtPointer)True},
    {XmNdockMinWidth, XmCDockMinWidth, XmRHorizontalDimension,
     sizeof(Dimension), COffset(min_width), XmRImmediate, (XtPointer)0},
    {XmNdockMinHeight, XmCDockMinHeight, XmRVerticalDimension,
     sizeof(Dimension), COffset(min_height), XmRImmediate, (XtPointer)0},
    {XmNdockMaxWidth, XmCDockMaxWidth, XmRHorizontalDimension,
     sizeof(Dimension), COffset(max_width), XmRImmediate, (XtPointer)0},
    {XmNdockMaxHeight, XmCDockMaxHeight, XmRVerticalDimension,
     sizeof(Dimension), COffset(max_height), XmRImmediate, (XtPointer)0}
};

static XmSyntheticResource constraint_synthetic_resources[] = {
    {XmNdockMinWidth, sizeof(Dimension), COffset(min_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNdockMinHeight, sizeof(Dimension), COffset(min_height),
     XmeFromVerticalPixels, XmeToVerticalPixels},
    {XmNdockMaxWidth, sizeof(Dimension), COffset(max_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNdockMaxHeight, sizeof(Dimension), COffset(max_height),
     XmeFromVerticalPixels, XmeToVerticalPixels}
};

externaldef(xmdocklayoutclassrec) XmDockLayoutClassRec xmDockLayoutClassRec = {
    {.superclass = (WidgetClass)&xmManagerClassRec,
     .class_name = "XmDockLayout",
     .widget_size = sizeof(XmDockLayoutRec),
     .initialize = Initialize,
     .realize = XtInheritRealize,
     .resources = resources,
     .num_resources = XtNumber(resources),
     .compress_motion = True,
     .compress_exposure = XtExposeCompressMultiple,
     .compress_enterleave = True,
     .destroy = Destroy,
     .resize = Resize,
     .expose = Redisplay,
     .set_values = SetValues,
     .set_values_almost = XtInheritSetValuesAlmost,
     .version = XtVersion,
     .tm_table = XtInheritTranslations,
     .query_geometry = QueryGeometry},
    {.geometry_manager = GeometryManager,
     .change_managed = ChangeManaged,
     .insert_child = XtInheritInsertChild,
     .delete_child = XtInheritDeleteChild},
    {.resources = constraint_resources,
     .num_resources = XtNumber(constraint_resources),
     .constraint_size = sizeof(XmDockLayoutConstraintRec),
     .initialize = ConstraintInitialize,
     .destroy = ConstraintDestroy,
     .set_values = ConstraintSetValues},
    {.translations = XtInheritTranslations,
     .syn_resources = synthetic_resources,
     .num_syn_resources = XtNumber(synthetic_resources),
     .syn_constraint_resources = constraint_synthetic_resources,
     .num_syn_constraint_resources = XtNumber(constraint_synthetic_resources),
     .parent_process = XmInheritParentProcess},
    {NULL}
};

externaldef(xmdocklayoutwidgetclass) WidgetClass xmDockLayoutWidgetClass =
    (WidgetClass)&xmDockLayoutClassRec;

static Dimension clamp_dim(long value)
{
    if (value < 1L)
        return 1;
    if (value > (long)SHRT_MAX)
        return (Dimension)SHRT_MAX;
    return (Dimension)value;
}

static Position clamp_pos(long value)
{
    if (value < (long)SHRT_MIN)
        return (Position)SHRT_MIN;
    if (value > (long)SHRT_MAX)
        return (Position)SHRT_MAX;
    return (Position)value;
}

static unsigned char normalize_area(unsigned char a)
{
    return (a <= XmDOCK_AREA_TRAILING) ? a : XmDOCK_AREA_CENTER;
}

static unsigned char normalize_corner(unsigned char p)
{
    return (p <= XmDOCK_CORNER_CHILD_ORDER) ? p : XmDOCK_CORNER_HORIZONTAL_FIRST;
}

static unsigned char normalize_center(unsigned char p)
{
    return (p <= XmDOCK_CENTER_STACK) ? p : XmDOCK_CENTER_LAST_WINS;
}

static Boolean is_rtl(XmDockLayoutWidget dl)
{
    return XmDirectionMatch(_XmGetLayoutDirection((Widget)dl), XmRIGHT_TO_LEFT);
}

static Boolean is_layout_child(Widget child)
{
    return child != NULL && !child->core.being_destroyed &&
           XtIsRectObj(child) && XtIsManaged(child) &&
           child->core.constraints != NULL;
}

static void clamp_minmax(Dimension min_v, Dimension max_v, long *val)
{
    long lo = (min_v > 0) ? (long)min_v : 1L;
    long hi = (max_v > 0) ? (long)max_v : (long)SHRT_MAX;
    if (hi < lo) hi = lo;
    if (*val < lo) *val = lo;
    if (*val > hi) *val = hi;
}

static void child_preferred(Widget child, const XtWidgetGeometry *override_req,
                            long *out_w, long *out_h, Dimension *out_bw)
{
    XmDockLayoutConstraintPart *c = DL_CONSTR(child);
    XtWidgetGeometry q = {0};
    long w, h;
    Dimension bw = child->core.border_width;

    if (override_req && (override_req->request_mode & CWBorderWidth))
        bw = override_req->border_width;

    XtQueryGeometry(child, NULL, &q);
    w = (q.request_mode & CWWidth) ? (long)q.width : (long)child->core.width;
    h = (q.request_mode & CWHeight) ? (long)q.height : (long)child->core.height;
    if (c->explicit_width > 0) w = (long)c->explicit_width;
    if (c->explicit_height > 0) h = (long)c->explicit_height;
    if (override_req) {
        if (override_req->request_mode & CWWidth) w = (long)override_req->width;
        if (override_req->request_mode & CWHeight) h = (long)override_req->height;
    }
    if (w < 1L) w = 1L;
    if (h < 1L) h = 1L;
    clamp_minmax(c->min_width, c->max_width, &w);
    clamp_minmax(c->min_height, c->max_height, &h);
    *out_w = w;
    *out_h = h;
    *out_bw = bw;
}

static void set_child_visible(Widget child, Boolean visible)
{
    if (!child || child->core.being_destroyed)
        return;
    if (XtIsWidget(child)) {
        XtSetMappedWhenManaged(child, visible);
    } else if (!visible) {
        Dimension w = child->core.width ? child->core.width : 1;
        Dimension h = child->core.height ? child->core.height : 1;
        XmeConfigureObject(child, clamp_pos(-(long)w - 32L),
                           clamp_pos(-(long)h - 32L), w, h,
                           child->core.border_width);
    }
}

/* Shrink an array of edge allocations to fit within budget = avail - reserve - gaps. */
static void fit_edges(long *alloc, const long *mins, Cardinal n, long avail,
                      long reserve, long *gap_io)
{
    long sum = 0L;
    long gap_count = (reserve > 0L) ? (long)n : (n > 0U ? (long)(n - 1U) : 0L);
    long total_gaps;
    long budget;
    long deficit;

    if (n == 0U)
        return;

    for (Cardinal i = 0; i < n; ++i)
        sum += alloc[i];
    total_gaps = gap_count * (*gap_io);
    budget = avail - reserve - total_gaps;
    if (sum <= budget)
        return;

    deficit = sum - budget;

    /* Pass 1: shrink edges down to their declared min floors. */
    {
        long slack_sum = 0L;
        for (Cardinal i = 0; i < n; ++i)
            if (alloc[i] > mins[i])
                slack_sum += (alloc[i] - mins[i]);
        if (slack_sum > 0L) {
            long cut_total = MIN(deficit, slack_sum);
            long taken = 0L;
            for (Cardinal i = 0; i < n; ++i) {
                long slack = MAX(0L, alloc[i] - mins[i]);
                long cut = (cut_total * slack) / slack_sum;
                alloc[i] -= cut;
                taken += cut;
            }
            cut_total -= taken;
            for (Cardinal i = 0; i < n && cut_total > 0L; ++i) {
                if (alloc[i] > mins[i]) {
                    alloc[i] -= 1L;
                    cut_total -= 1L;
                }
            }
            deficit -= MIN(deficit, slack_sum);
        }
    }

    /* Pass 2: compress gaps toward 0. */
    if (deficit > 0L && gap_count > 0L && *gap_io > 0L) {
        long max_gc = gap_count * (*gap_io);
        if (deficit >= max_gc) {
            deficit -= max_gc;
            *gap_io = 0L;
        } else {
            *gap_io = (max_gc - deficit) / gap_count;
            deficit = 0L;
        }
    }

    /* Pass 3: compress remaining edge allocations proportionally toward 1px,
     * keeping reserve bounded if container itself is smaller than reserve + n. */
    if (deficit > 0L) {
        long hard_budget = MAX((long)n, avail - MIN(reserve, MAX(0L, avail - (long)n)));
        long cur = 0L;
        for (Cardinal i = 0; i < n; ++i) cur += alloc[i];
        if (cur > hard_budget) {
            long need_cut = cur - hard_budget;
            long hard_slack = 0L;
            for (Cardinal i = 0; i < n; ++i)
                if (alloc[i] > 1L) hard_slack += (alloc[i] - 1L);
            if (hard_slack > 0L) {
                long to_cut = MIN(need_cut, hard_slack);
                long taken = 0L;
                for (Cardinal i = 0; i < n; ++i) {
                    long slack = MAX(0L, alloc[i] - 1L);
                    long cut = (to_cut * slack) / hard_slack;
                    alloc[i] -= cut;
                    taken += cut;
                }
                to_cut -= taken;
                for (Cardinal i = 0; i < n && to_cut > 0L; ++i) {
                    if (alloc[i] > 1L) {
                        alloc[i] -= 1L;
                        to_cut -= 1L;
                    }
                }
            }
        }
    }
}

static Cardinal solve_dock(XmDockLayoutWidget dl, Dimension avail_w,
                           Dimension avail_h, Boolean use_avail_w,
                           Boolean use_avail_h, Widget req_child,
                           const XtWidgetGeometry *req_geom,
                           DockRect *out_rects, Dimension *nat_w_out,
                           Dimension *nat_h_out, Widget *active_center_out)
{
    Cardinal total = dl->composite.num_children;
    Boolean rtl = is_rtl(dl);
    long shadow = (long)dl->manager.shadow_thickness;
    long pad_x = shadow + (long)dl->dock.margin_width;
    long pad_y = shadow + (long)dl->dock.margin_height;
    long base_gap = (long)dl->dock.spacing;
    unsigned char corner = normalize_corner(dl->dock.corner_policy);
    unsigned char cpol = normalize_center(dl->dock.center_policy);

    Cardinal *edge_idx = NULL, *center_idx = NULL;
    Cardinal edge_n = 0, center_n = 0;
    long *pw_arr = NULL, *ph_arr = NULL;
    Dimension *bw_arr = NULL;
    Widget active_center = NULL;

    if (out_rects) {
        for (Cardinal i = 0; i < total; ++i) {
            Widget ch = dl->composite.children[i];
            out_rects[i].child = ch;
            out_rects[i].x = ch ? ch->core.x : 0;
            out_rects[i].y = ch ? ch->core.y : 0;
            out_rects[i].width = ch ? ch->core.width : 1;
            out_rects[i].height = ch ? ch->core.height : 1;
            out_rects[i].border_width = ch ? ch->core.border_width : 0;
            out_rects[i].visible = False;
        }
    }

    if (total == 0) {
        *nat_w_out = clamp_dim(MAX(1L, 2L * pad_x));
        *nat_h_out = clamp_dim(MAX(1L, 2L * pad_y));
        if (active_center_out) *active_center_out = NULL;
        return 0;
    }

    edge_idx = (Cardinal *)XtCalloc(total, sizeof(*edge_idx));
    center_idx = (Cardinal *)XtCalloc(total, sizeof(*center_idx));
    pw_arr = (long *)XtCalloc(total, sizeof(*pw_arr));
    ph_arr = (long *)XtCalloc(total, sizeof(*ph_arr));
    bw_arr = (Dimension *)XtCalloc(total, sizeof(*bw_arr));
    if (!edge_idx || !center_idx || !pw_arr || !ph_arr || !bw_arr) {
        *nat_w_out = clamp_dim(MAX(1L, 2L * pad_x));
        *nat_h_out = clamp_dim(MAX(1L, 2L * pad_y));
        if (active_center_out) *active_center_out = NULL;
        goto cleanup;
    }

    for (Cardinal i = 0; i < total; ++i) {
        Widget ch = dl->composite.children[i];
        unsigned char area;
        if (!is_layout_child(ch) || !DL_CONSTR(ch)->visible)
            continue;
        child_preferred(ch, (ch == req_child) ? req_geom : NULL,
                        &pw_arr[i], &ph_arr[i], &bw_arr[i]);
        pw_arr[i] += 2L * (long)bw_arr[i];
        ph_arr[i] += 2L * (long)bw_arr[i];
        area = normalize_area(DL_CONSTR(ch)->area);
        if (area == XmDOCK_AREA_CENTER)
            center_idx[center_n++] = i;
        else
            edge_idx[edge_n++] = i;
    }

    /* Resolve center conflict policy. */
    {
        Cardinal active_centers_n = 0;
        if (center_n > 0) {
            if (cpol == XmDOCK_CENTER_FIRST_WINS) {
                active_center = dl->composite.children[center_idx[0]];
                active_centers_n = 1;
            } else if (cpol == XmDOCK_CENTER_LAST_WINS) {
                active_center = dl->composite.children[center_idx[center_n - 1]];
                center_idx[0] = center_idx[center_n - 1];
                active_centers_n = 1;
            } else {
                active_center = dl->composite.children[center_idx[0]];
                active_centers_n = center_n;
            }
        }
        if (active_center_out)
            *active_center_out = active_center;

        /* Compute natural bounding size. */
        {
            long sum_tb = 0L, max_tb_w = 0L;
            long sum_lr = 0L, max_lr_h = 0L;
            long c_nat_w = 0L, c_nat_h = 0L;
            Cardinal tb_cnt = 0, lr_cnt = 0;

            for (Cardinal e = 0; e < edge_n; ++e) {
                Cardinal ci = edge_idx[e];
                unsigned char a = normalize_area(DL_CONSTR(dl->composite.children[ci])->area);
                if (a == XmDOCK_AREA_TOP || a == XmDOCK_AREA_BOTTOM) {
                    if (tb_cnt > 0) sum_tb += base_gap;
                    sum_tb += ph_arr[ci];
                    if (pw_arr[ci] > max_tb_w) max_tb_w = pw_arr[ci];
                    ++tb_cnt;
                } else {
                    if (lr_cnt > 0) sum_lr += base_gap;
                    sum_lr += pw_arr[ci];
                    if (ph_arr[ci] > max_lr_h) max_lr_h = ph_arr[ci];
                    ++lr_cnt;
                }
            }
            for (Cardinal c = 0; c < active_centers_n; ++c) {
                Cardinal ci = center_idx[c];
                if (pw_arr[ci] > c_nat_w) c_nat_w = pw_arr[ci];
                if (c > 0) c_nat_h += base_gap;
                c_nat_h += ph_arr[ci];
            }
            if (active_centers_n > 0) {
                if (c_nat_w < (long)dl->dock.min_center_width)
                    c_nat_w = (long)dl->dock.min_center_width;
                if (c_nat_h < (long)dl->dock.min_center_height)
                    c_nat_h = (long)dl->dock.min_center_height;
            }

            {
                long mid_w = sum_lr + c_nat_w +
                             ((lr_cnt > 0 && active_centers_n > 0) ? base_gap : 0L);
                long mid_h = MAX(max_lr_h, c_nat_h);
                long total_w = MAX(max_tb_w, mid_w);
                long total_h = sum_tb + mid_h +
                               ((tb_cnt > 0 && (lr_cnt > 0 || active_centers_n > 0)) ? base_gap : 0L);
                *nat_w_out = clamp_dim(MAX(1L, total_w + 2L * pad_x));
                *nat_h_out = clamp_dim(MAX(1L, total_h + 2L * pad_y));
            }
        }

        if (!out_rects)
            goto cleanup;

        /* Lay out edges and center inside actual container box. */
        {
            long box_w = use_avail_w ? (long)avail_w : (long)*nat_w_out;
            long box_h = use_avail_h ? (long)avail_h : (long)*nat_h_out;
            long eff_px = MIN(pad_x, MAX(0L, (box_w - 1L) / 2L));
            long eff_py = MIN(pad_y, MAX(0L, (box_h - 1L) / 2L));
            long rem_x = eff_px;
            long rem_y = eff_py;
            long rem_w = MAX(1L, box_w - 2L * eff_px);
            long rem_h = MAX(1L, box_h - 2L * eff_py);
            long res_cw = (active_centers_n > 0) ? (long)dl->dock.min_center_width : 0L;
            long res_ch = (active_centers_n > 0) ? (long)dl->dock.min_center_height : 0L;

            /* Build ordered list of edge indices according to corner_policy. */
            Cardinal *ord = edge_n ? (Cardinal *)XtCalloc(edge_n, sizeof(*ord)) : NULL;
            long *tb_alloc = NULL, *tb_min = NULL, *lr_alloc = NULL, *lr_min = NULL;
            Cardinal *tb_list = NULL, *lr_list = NULL;
            Cardinal tb_n = 0, lr_n = 0;
            long gap_v = base_gap, gap_h = base_gap;

            if (edge_n > 0 && ord) {
                tb_list = (Cardinal *)XtCalloc(edge_n, sizeof(*tb_list));
                lr_list = (Cardinal *)XtCalloc(edge_n, sizeof(*lr_list));
                tb_alloc = (long *)XtCalloc(edge_n, sizeof(*tb_alloc));
                tb_min = (long *)XtCalloc(edge_n, sizeof(*tb_min));
                lr_alloc = (long *)XtCalloc(edge_n, sizeof(*lr_alloc));
                lr_min = (long *)XtCalloc(edge_n, sizeof(*lr_min));

                if (tb_list && lr_list && tb_alloc && tb_min && lr_alloc && lr_min) {
                    for (Cardinal e = 0; e < edge_n; ++e) {
                        Cardinal ci = edge_idx[e];
                        Widget ch = dl->composite.children[ci];
                        XmDockLayoutConstraintPart *c = DL_CONSTR(ch);
                        unsigned char a = normalize_area(c->area);
                        if (a == XmDOCK_AREA_TOP || a == XmDOCK_AREA_BOTTOM) {
                            tb_list[tb_n] = ci;
                            tb_alloc[tb_n] = ph_arr[ci];
                            tb_min[tb_n] = (c->min_height > 0 ? (long)c->min_height : 1L) +
                                           2L * (long)bw_arr[ci];
                            ++tb_n;
                        } else {
                            lr_list[lr_n] = ci;
                            lr_alloc[lr_n] = pw_arr[ci];
                            lr_min[lr_n] = (c->min_width > 0 ? (long)c->min_width : 1L) +
                                           2L * (long)bw_arr[ci];
                            ++lr_n;
                        }
                    }

                    /* Fit TB heights against rem_h (reserving center height if center exists). */
                    fit_edges(tb_alloc, tb_min, tb_n, rem_h,
                              (active_centers_n > 0 || lr_n > 0) ? MAX(res_ch, lr_n > 0 ? 1L : 0L) : 0L,
                              &gap_v);
                    /* Fit LR widths against rem_w (reserving center width if center exists). */
                    fit_edges(lr_alloc, lr_min, lr_n, rem_w, res_cw, &gap_h);

                    /* Map allocated thickness back into pw_arr / ph_arr for edge placement. */
                    for (Cardinal i = 0; i < tb_n; ++i)
                        ph_arr[tb_list[i]] = tb_alloc[i];
                    for (Cardinal i = 0; i < lr_n; ++i)
                        pw_arr[lr_list[i]] = lr_alloc[i];

                    /* Determine edge peel order from corner_policy. */
                    {
                        Cardinal k = 0;
                        if (corner == XmDOCK_CORNER_HORIZONTAL_FIRST) {
                            for (Cardinal i = 0; i < tb_n; ++i) ord[k++] = tb_list[i];
                            for (Cardinal i = 0; i < lr_n; ++i) ord[k++] = lr_list[i];
                        } else if (corner == XmDOCK_CORNER_VERTICAL_FIRST) {
                            for (Cardinal i = 0; i < lr_n; ++i) ord[k++] = lr_list[i];
                            for (Cardinal i = 0; i < tb_n; ++i) ord[k++] = tb_list[i];
                        } else {
                            for (Cardinal i = 0; i < edge_n; ++i) ord[k++] = edge_idx[i];
                        }
                    }

                    /* Peel each edge child off (rem_x, rem_y, rem_w, rem_h). */
                    for (Cardinal e = 0; e < edge_n; ++e) {
                        Cardinal ci = ord[e];
                        Widget ch = dl->composite.children[ci];
                        unsigned char a = normalize_area(DL_CONSTR(ch)->area);
                        long bw2 = 2L * (long)bw_arr[ci];
                        long px = rem_x, py = rem_y, w_sz = rem_w, h_sz = rem_h;

                        if (a == XmDOCK_AREA_TOP) {
                            h_sz = MIN(ph_arr[ci], MAX(1L, rem_h));
                            px = rem_x;
                            py = rem_y;
                            w_sz = MAX(1L, rem_w);
                            rem_y += h_sz + gap_v;
                            rem_h = MAX(1L, rem_h - h_sz - gap_v);
                        } else if (a == XmDOCK_AREA_BOTTOM) {
                            h_sz = MIN(ph_arr[ci], MAX(1L, rem_h));
                            px = rem_x;
                            py = rem_y + rem_h - h_sz;
                            w_sz = MAX(1L, rem_w);
                            rem_h = MAX(1L, rem_h - h_sz - gap_v);
                        } else if ((a == XmDOCK_AREA_LEADING && !rtl) ||
                                   (a == XmDOCK_AREA_TRAILING && rtl)) {
                            /* Physical left edge */
                            w_sz = MIN(pw_arr[ci], MAX(1L, rem_w));
                            px = rem_x;
                            py = rem_y;
                            h_sz = MAX(1L, rem_h);
                            rem_x += w_sz + gap_h;
                            rem_w = MAX(1L, rem_w - w_sz - gap_h);
                        } else {
                            /* Physical right edge */
                            w_sz = MIN(pw_arr[ci], MAX(1L, rem_w));
                            px = rem_x + rem_w - w_sz;
                            py = rem_y;
                            h_sz = MAX(1L, rem_h);
                            rem_w = MAX(1L, rem_w - w_sz - gap_h);
                        }

                        out_rects[ci].x = clamp_pos(px);
                        out_rects[ci].y = clamp_pos(py);
                        out_rects[ci].width = clamp_dim(MAX(1L, w_sz - bw2));
                        out_rects[ci].height = clamp_dim(MAX(1L, h_sz - bw2));
                        out_rects[ci].border_width = bw_arr[ci];
                        out_rects[ci].visible = True;
                    }
                }
            }
            XtFree((char *)ord);
            XtFree((char *)tb_list);
            XtFree((char *)lr_list);
            XtFree((char *)tb_alloc);
            XtFree((char *)tb_min);
            XtFree((char *)lr_alloc);
            XtFree((char *)lr_min);

            /* Place active center child(ren) inside remaining (rem_x, rem_y, rem_w, rem_h). */
            if (active_centers_n == 1U) {
                Cardinal ci = center_idx[0];
                long bw2 = 2L * (long)bw_arr[ci];
                out_rects[ci].x = clamp_pos(rem_x);
                out_rects[ci].y = clamp_pos(rem_y);
                out_rects[ci].width = clamp_dim(MAX(1L, rem_w - bw2));
                out_rects[ci].height = clamp_dim(MAX(1L, rem_h - bw2));
                out_rects[ci].border_width = bw_arr[ci];
                out_rects[ci].visible = True;
            } else if (active_centers_n > 1U) {
                long cgap = base_gap;
                long usable_ch = rem_h - (long)(active_centers_n - 1U) * cgap;
                if (usable_ch < (long)active_centers_n) {
                    cgap = 0L;
                    usable_ch = MAX((long)active_centers_n, rem_h);
                }
                {
                    long each = usable_ch / (long)active_centers_n;
                    long rem_px = usable_ch % (long)active_centers_n;
                    long cy = rem_y;
                    for (Cardinal c = 0; c < active_centers_n; ++c) {
                        Cardinal ci = center_idx[c];
                        long bw2 = 2L * (long)bw_arr[ci];
                        long ch_h = each + ((long)c < rem_px ? 1L : 0L);
                        out_rects[ci].x = clamp_pos(rem_x);
                        out_rects[ci].y = clamp_pos(cy);
                        out_rects[ci].width = clamp_dim(MAX(1L, rem_w - bw2));
                        out_rects[ci].height = clamp_dim(MAX(1L, ch_h - bw2));
                        out_rects[ci].border_width = bw_arr[ci];
                        out_rects[ci].visible = True;
                        cy += ch_h + cgap;
                    }
                }
            }
        }
    }

cleanup:
    XtFree((char *)edge_idx);
    XtFree((char *)center_idx);
    XtFree((char *)pw_arr);
    XtFree((char *)ph_arr);
    XtFree((char *)bw_arr);
    return total;
}

static Boolean apply_rects(XmDockLayoutWidget dl, const DockRect *rects,
                           Cardinal count)
{
    Widget focused = XtIsRealized((Widget)dl) ? XmGetFocusWidget((Widget)dl) : NULL;
    Boolean hidden_focused = False;
    for (Cardinal i = 0; i < count; ++i) {
        Widget ch = rects[i].child;
        if (!ch || ch->core.being_destroyed || !XtIsRectObj(ch) || !XtIsManaged(ch))
            continue;
        if (!rects[i].visible) {
            set_child_visible(ch, False);
            if (focused == ch)
                hidden_focused = True;
            continue;
        }
        set_child_visible(ch, True);
        XmeConfigureObject(ch, rects[i].x, rects[i].y, rects[i].width,
                           rects[i].height, rects[i].border_width);
    }
    return hidden_focused;
}

static void relayout_now(XmDockLayoutWidget dl, Boolean negotiate_parent)
{
    Cardinal total;
    DockRect *rects = NULL;
    Dimension nat_w = 1, nat_h = 1;
    Widget active = NULL;
    Boolean hidden_focused = False;

    if (!dl || dl->core.being_destroyed || dl->dock.initializing ||
        dl->dock.laying_out)
        return;

    dl->dock.laying_out = True;
    total = dl->composite.num_children;
    if (total > 0)
        rects = (DockRect *)XtCalloc(total, sizeof(*rects));

    if (negotiate_parent && (dl->dock.automatic_width || dl->dock.automatic_height)) {
        solve_dock(dl, dl->core.width, dl->core.height, False, False,
                   NULL, NULL, NULL, &nat_w, &nat_h, &active);
        {
            Dimension want_w = dl->dock.automatic_width ? nat_w : dl->core.width;
            Dimension want_h = dl->dock.automatic_height ? nat_h : dl->core.height;
            if (want_w != dl->core.width || want_h != dl->core.height) {
                XtWidgetGeometry req = {0}, rep = {0};
                req.request_mode = CWWidth | CWHeight;
                req.width = want_w;
                req.height = want_h;
                if (XtMakeGeometryRequest((Widget)dl, &req, &rep) == XtGeometryAlmost) {
                    if (rep.request_mode & CWWidth) req.width = rep.width;
                    if (rep.request_mode & CWHeight) req.height = rep.height;
                    (void)XtMakeGeometryRequest((Widget)dl, &req, NULL);
                }
            }
        }
    }

    if (total == 0 || rects != NULL) {
        solve_dock(dl, dl->core.width, dl->core.height, True, True,
                   NULL, NULL, rects, &nat_w, &nat_h, &active);
        dl->dock.active_center = active;
        if (rects != NULL)
            hidden_focused = apply_rects(dl, rects, total);
    }

    XtFree((char *)rects);
    dl->dock.laying_out = False;
    if (hidden_focused && !dl->core.being_destroyed)
        XmeNavigChangeManaged((Widget)dl);
}

static Boolean layout_work_proc(XtPointer closure)
{
    XmDockLayoutWidget dl = (XmDockLayoutWidget)closure;
    dl->dock.layout_work = 0;
    if (!dl->core.being_destroyed)
        relayout_now(dl, True);
    return True;
}

static void schedule_layout(XmDockLayoutWidget dl)
{
    if (!dl || dl->core.being_destroyed || dl->dock.initializing ||
        dl->dock.layout_work)
        return;
    dl->dock.layout_work = XtAppAddWorkProc(
        XtWidgetToApplicationContext((Widget)dl), layout_work_proc, dl);
}

static void Initialize(Widget request, Widget widget, ArgList args,
                       Cardinal *num_args)
{
    XmDockLayoutWidget dl = (XmDockLayoutWidget)widget;
    Dimension nat_w = 1, nat_h = 1;
    Widget active = NULL;
    (void)args;
    (void)num_args;

    dl->dock.initializing = True;
    dl->dock.laying_out = False;
    dl->dock.processing_constraints = False;
    dl->dock.layout_work = 0;
    dl->dock.active_center = NULL;
    dl->dock.automatic_width = (request->core.width == 0);
    dl->dock.automatic_height = (request->core.height == 0);
    dl->dock.corner_policy = normalize_corner(dl->dock.corner_policy);
    dl->dock.center_policy = normalize_center(dl->dock.center_policy);

    solve_dock(dl, dl->core.width, dl->core.height, False, False,
               NULL, NULL, NULL, &nat_w, &nat_h, &active);
    if (dl->dock.automatic_width)
        dl->core.width = nat_w;
    if (dl->dock.automatic_height)
        dl->core.height = nat_h;
    dl->dock.initializing = False;
}

static void Destroy(Widget widget)
{
    XmDockLayoutWidget dl = (XmDockLayoutWidget)widget;
    if (dl->dock.layout_work) {
        XtRemoveWorkProc(dl->dock.layout_work);
        dl->dock.layout_work = 0;
    }
    dl->dock.active_center = NULL;
}

static void Resize(Widget widget)
{
    relayout_now((XmDockLayoutWidget)widget, False);
}

static void Redisplay(Widget widget, XEvent *event, Region region)
{
    XmDockLayoutWidget dl = (XmDockLayoutWidget)widget;
    XmeRedisplayGadgets(widget, event, region);
    if (XtIsRealized(widget) && !dl->core.being_destroyed &&
        dl->manager.shadow_thickness > 0 && dl->core.width > 0 &&
        dl->core.height > 0) {
        XmeDrawShadows(XtDisplay(widget), XtWindow(widget),
                       dl->manager.top_shadow_GC, dl->manager.bottom_shadow_GC,
                       0, 0, dl->core.width, dl->core.height,
                       dl->manager.shadow_thickness, XmSHADOW_OUT);
    }
}

static void ChangeManaged(Widget widget)
{
    XmDockLayoutWidget dl = (XmDockLayoutWidget)widget;
    if (!dl->dock.initializing && !dl->dock.laying_out && !dl->core.being_destroyed) {
        relayout_now(dl, True);
        XmeNavigChangeManaged(widget);
    }
}

static Boolean SetValues(Widget old_w, Widget req_w, Widget new_w,
                         ArgList args, Cardinal *num_args)
{
    XmDockLayoutWidget old = (XmDockLayoutWidget)old_w;
    XmDockLayoutWidget dl = (XmDockLayoutWidget)new_w;
    Boolean layout_changed = False;
    Boolean redraw = False;
    (void)req_w;

    if (args && num_args) {
        for (Cardinal i = 0; i < *num_args; ++i) {
            if (!args[i].name)
                continue;
            if (!strcmp(args[i].name, XmNwidth))
                dl->dock.automatic_width = ((Dimension)args[i].value == 0);
            else if (!strcmp(args[i].name, XmNheight))
                dl->dock.automatic_height = ((Dimension)args[i].value == 0);
        }
    }

    dl->dock.corner_policy = normalize_corner(dl->dock.corner_policy);
    dl->dock.center_policy = normalize_center(dl->dock.center_policy);

    if (old->dock.spacing != dl->dock.spacing ||
        old->dock.margin_width != dl->dock.margin_width ||
        old->dock.margin_height != dl->dock.margin_height ||
        old->dock.corner_policy != dl->dock.corner_policy ||
        old->dock.center_policy != dl->dock.center_policy ||
        old->dock.min_center_width != dl->dock.min_center_width ||
        old->dock.min_center_height != dl->dock.min_center_height ||
        old->dock.automatic_width != dl->dock.automatic_width ||
        old->dock.automatic_height != dl->dock.automatic_height ||
        old->core.width != dl->core.width ||
        old->core.height != dl->core.height ||
        dl->core.width == 0 || dl->core.height == 0 ||
        old->manager.shadow_thickness != dl->manager.shadow_thickness ||
        old->manager.string_direction != dl->manager.string_direction) {
        layout_changed = True;
    }
    if (old->manager.shadow_thickness != dl->manager.shadow_thickness)
        redraw = True;

    if (layout_changed) {
        Dimension nat_w = 1, nat_h = 1;
        Widget active = NULL;
        solve_dock(dl, dl->core.width, dl->core.height, False, False,
                   NULL, NULL, NULL, &nat_w, &nat_h, &active);
        if (dl->dock.automatic_width)
            dl->core.width = nat_w;
        if (dl->dock.automatic_height)
            dl->core.height = nat_h;
        if (dl->core.width == old->core.width && dl->core.height == old->core.height)
            relayout_now(dl, False);
        else
            schedule_layout(dl);
    }

    return redraw;
}

static XtGeometryResult GeometryManager(Widget child, XtWidgetGeometry *request,
                                        XtWidgetGeometry *reply)
{
    XmDockLayoutWidget dl = (XmDockLayoutWidget)XtParent(child);
    Boolean query_only = (request->request_mode & XtCWQueryOnly) != 0;
    Cardinal total;
    DockRect *rects = NULL;
    Dimension nat_w = 1, nat_h = 1;
    Widget active = NULL;
    Cardinal child_idx;
    XtGeometryResult result = XtGeometryNo;

    if (!dl || dl->core.being_destroyed || dl->dock.laying_out)
        return XtGeometryNo;
    if (dl->dock.processing_constraints) {
        dl->dock.processing_constraints = False;
        relayout_now(dl, True);
        return XtGeometryNo;
    }
    if ((request->request_mode & (CWX | CWY | CWSibling | CWStackMode)) &&
        !(request->request_mode & (CWWidth | CWHeight | CWBorderWidth)))
        return XtGeometryNo;
    if (!(request->request_mode & (CWWidth | CWHeight | CWBorderWidth)))
        return XtGeometryNo;

    total = dl->composite.num_children;
    child_idx = total;
    for (Cardinal i = 0; i < total; ++i) {
        if (dl->composite.children[i] == child) {
            child_idx = i;
            break;
        }
    }
    if (child_idx == total)
        return XtGeometryNo;

    rects = (DockRect *)XtCalloc(total, sizeof(*rects));
    if (!rects)
        return XtGeometryNo;

    dl->dock.laying_out = True;
    solve_dock(dl, dl->core.width, dl->core.height, False, False,
               child, request, NULL, &nat_w, &nat_h, &active);

    {
        Dimension target_w = dl->core.width;
        Dimension target_h = dl->core.height;
        Boolean need_parent_resize = False;
        Boolean hidden_focused = False;

        if (dl->dock.automatic_width || dl->dock.automatic_height) {
            Dimension want_w = dl->dock.automatic_width ? nat_w : dl->core.width;
            Dimension want_h = dl->dock.automatic_height ? nat_h : dl->core.height;
            if (want_w != dl->core.width || want_h != dl->core.height) {
                XtWidgetGeometry preq = {0}, prep = {0};
                XtGeometryResult pres;
                preq.request_mode = CWWidth | CWHeight | XtCWQueryOnly;
                preq.width = want_w;
                preq.height = want_h;
                pres = XtMakeGeometryRequest((Widget)dl, &preq, &prep);
                if (pres == XtGeometryYes) {
                    target_w = want_w;
                    target_h = want_h;
                    need_parent_resize = True;
                } else if (pres == XtGeometryAlmost) {
                    target_w = (prep.request_mode & CWWidth) ? prep.width : dl->core.width;
                    target_h = (prep.request_mode & CWHeight) ? prep.height : dl->core.height;
                    need_parent_resize = (target_w != dl->core.width || target_h != dl->core.height);
                }
            }
        }

        solve_dock(dl, target_w, target_h, True, True,
                   child, request, rects, &nat_w, &nat_h, &active);

        {
            Dimension cw = rects[child_idx].width;
            Dimension ch = rects[child_idx].height;
            Dimension cbw = rects[child_idx].border_width;
            Boolean match = True;

            if ((request->request_mode & CWWidth) && request->width != cw)
                match = False;
            if ((request->request_mode & CWHeight) && request->height != ch)
                match = False;
            if ((request->request_mode & CWBorderWidth) && request->border_width != cbw)
                match = False;
            if (request->request_mode & (CWX | CWY))
                match = False;

            if (reply) {
                reply->request_mode = CWWidth | CWHeight | CWBorderWidth;
                reply->width = cw;
                reply->height = ch;
                reply->border_width = cbw;
            }

            if (match) {
                if (query_only) {
                    result = XtGeometryYes;
                } else {
                    if (need_parent_resize) {
                        XtWidgetGeometry preq = {0}, prep = {0};
                        XtGeometryResult pres;
                        preq.request_mode = CWWidth | CWHeight;
                        preq.width = target_w;
                        preq.height = target_h;
                        pres = XtMakeGeometryRequest((Widget)dl, &preq, &prep);
                        if (pres == XtGeometryAlmost) {
                            if (prep.request_mode & CWWidth) preq.width = prep.width;
                            if (prep.request_mode & CWHeight) preq.height = prep.height;
                            (void)XtMakeGeometryRequest((Widget)dl, &preq, NULL);
                        }
                        if (dl->core.width != target_w || dl->core.height != target_h) {
                            solve_dock(dl, dl->core.width, dl->core.height, True, True,
                                       child, request, rects, &nat_w, &nat_h, &active);
                        }
                    }
                    dl->dock.active_center = active;
                    hidden_focused = apply_rects(dl, rects, total);
                    result = XtGeometryDone;
                }
            } else if (cw != child->core.width || ch != child->core.height ||
                       cbw != child->core.border_width) {
                result = XtGeometryAlmost;
            } else {
                result = XtGeometryNo;
            }
        }

        XtFree((char *)rects);
        dl->dock.laying_out = False;
        if (hidden_focused && !dl->core.being_destroyed)
            XmeNavigChangeManaged((Widget)dl);
        return result;
    }
}

static XtGeometryResult QueryGeometry(Widget widget, XtWidgetGeometry *request,
                                      XtWidgetGeometry *reply)
{
    XmDockLayoutWidget dl = (XmDockLayoutWidget)widget;
    Dimension nat_w = 1, nat_h = 1;
    Widget active = NULL;

    solve_dock(dl, dl->core.width, dl->core.height, False, False,
               NULL, NULL, NULL, &nat_w, &nat_h, &active);
    reply->request_mode = CWWidth | CWHeight;
    reply->width = dl->dock.automatic_width ? nat_w : dl->core.width;
    reply->height = dl->dock.automatic_height ? nat_h : dl->core.height;
    return XmeReplyToQueryGeometry(widget, request, reply);
}

static void ConstraintInitialize(Widget request, Widget new_w, ArgList args,
                                 Cardinal *num_args)
{
    XmDockLayoutConstraintPart *c = DL_CONSTR(new_w);
    (void)args;
    (void)num_args;
    c->area = normalize_area(c->area);
    c->explicit_width = request->core.width;
    c->explicit_height = request->core.height;
}

static void ConstraintDestroy(Widget child)
{
    Widget parent = XtParent(child);
    if (!parent || !XmIsDockLayout(parent))
        return;
    {
        XmDockLayoutWidget dl = (XmDockLayoutWidget)parent;
        if (dl->dock.active_center == child)
            dl->dock.active_center = NULL;
        if (!dl->core.being_destroyed)
            schedule_layout(dl);
    }
}

static Boolean ConstraintSetValues(Widget old_w, Widget req_w, Widget new_w,
                                   ArgList args, Cardinal *num_args)
{
    XmDockLayoutWidget dl = (XmDockLayoutWidget)XtParent(new_w);
    XmDockLayoutConstraintPart *old_c = DL_CONSTR(old_w);
    XmDockLayoutConstraintPart *new_c = DL_CONSTR(new_w);
    Boolean changed = False;
    (void)req_w;

    if (args && num_args) {
        for (Cardinal i = 0; i < *num_args; ++i) {
            if (!args[i].name)
                continue;
            if (!strcmp(args[i].name, XmNwidth)) {
                new_c->explicit_width = (Dimension)args[i].value;
                changed = True;
            } else if (!strcmp(args[i].name, XmNheight)) {
                new_c->explicit_height = (Dimension)args[i].value;
                changed = True;
            }
        }
    }

    new_c->area = normalize_area(new_c->area);

    if (old_c->area != new_c->area ||
        old_c->visible != new_c->visible ||
        old_c->min_width != new_c->min_width ||
        old_c->min_height != new_c->min_height ||
        old_c->max_width != new_c->max_width ||
        old_c->max_height != new_c->max_height) {
        changed = True;
    }

    if (changed && dl && !dl->core.being_destroyed && !dl->dock.initializing) {
        if (XtIsManaged(new_w)) {
            dl->dock.processing_constraints = True;
            if (new_w->core.x == old_w->core.x) {
                if (new_w->core.x < SHRT_MAX)
                    new_w->core.x++;
                else
                    new_w->core.x--;
            }
        } else {
            schedule_layout(dl);
        }
    }
    return False;
}

void _XmDockLayoutRefreshGeometry(Widget widget)
{
    if (widget && XmIsDockLayout(widget) && !widget->core.being_destroyed)
        relayout_now((XmDockLayoutWidget)widget, True);
}

Boolean XmDockLayoutSetChildArea(Widget dock, Widget child, unsigned char area)
{
    if (!dock || !XmIsDockLayout(dock) || dock->core.being_destroyed ||
        !child || child->core.being_destroyed || XtParent(child) != dock ||
        !child->core.constraints)
        return False;
    XtVaSetValues(child, XmNdockArea, normalize_area(area), NULL);
    relayout_now((XmDockLayoutWidget)dock, True);
    return True;
}

unsigned char XmDockLayoutGetChildArea(Widget dock, Widget child)
{
    if (!dock || !XmIsDockLayout(dock) || dock->core.being_destroyed ||
        !child || child->core.being_destroyed || XtParent(child) != dock ||
        !child->core.constraints)
        return XmDOCK_AREA_CENTER;
    return DL_CONSTR(child)->area;
}

Widget XmDockLayoutGetActiveCenter(Widget dock)
{
    XmDockLayoutWidget dl;
    if (!dock || !XmIsDockLayout(dock) || dock->core.being_destroyed)
        return NULL;
    dl = (XmDockLayoutWidget)dock;
    if (dl->dock.active_center && !dl->dock.active_center->core.being_destroyed &&
        XtIsManaged(dl->dock.active_center) &&
        dl->dock.active_center->core.constraints &&
        DL_CONSTR(dl->dock.active_center)->visible &&
        DL_CONSTR(dl->dock.active_center)->area == XmDOCK_AREA_CENTER)
        return dl->dock.active_center;
    return NULL;
}

Boolean XmDockLayoutSetChildVisible(Widget dock, Widget child, Boolean visible)
{
    if (!dock || !XmIsDockLayout(dock) || dock->core.being_destroyed ||
        !child || child->core.being_destroyed || XtParent(child) != dock ||
        !child->core.constraints)
        return False;
    XtVaSetValues(child, XmNdockVisible, visible ? True : False, NULL);
    relayout_now((XmDockLayoutWidget)dock, True);
    return True;
}

void XmDockLayoutRelayout(Widget dock)
{
    if (dock && XmIsDockLayout(dock) && !dock->core.being_destroyed)
        relayout_now((XmDockLayoutWidget)dock, True);
}

Widget XmCreateDockLayout(Widget parent, char *name, ArgList args,
                          Cardinal arg_count)
{
    return XtCreateWidget(name, xmDockLayoutWidgetClass, parent, args, arg_count);
}

Widget XmVaCreateDockLayout(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmDockLayoutWidgetClass, parent, False,
                               var, count);
    va_end(var);
    return widget;
}

Widget XmVaCreateManagedDockLayout(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmDockLayoutWidgetClass, parent, True,
                               var, count);
    va_end(var);
    return widget;
}
