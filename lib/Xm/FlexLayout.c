/* Additive WP-31 XmFlexLayout bounded flex/flow layout manager. */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <limits.h>
#include <stdint.h>
#include <string.h>
#include <X11/IntrinsicP.h>
#include <Xm/DrawP.h>
#include <Xm/FlexLayoutP.h>
#include <Xm/VaSimpleP.h>
#include <Xm/XmP.h>
#include "XmI.h"

#define FL_CONSTR(w) (&((XmFlexLayoutConstraintPtr)((w)->core.constraints))->flex)

typedef struct {
    Widget child;
    Position x;
    Position y;
    Dimension width;
    Dimension height;
    Dimension border_width;
    Boolean visible;
} FlexRect;

typedef struct {
    Cardinal start;
    Cardinal count;
    long cross_size;
    long used_main;
    long gap;
} FlexLine;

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
static void relayout_now(XmFlexLayoutWidget, Boolean);

#define Offset(field) XtOffsetOf(XmFlexLayoutRec, field)
static XtResource resources[] = {
    {XmNflexDirection, XmCFlexDirection, XmRUnsignedChar, sizeof(unsigned char),
     Offset(flex.direction), XmRImmediate, (XtPointer)XmFLEX_DIRECTION_ROW},
    {XmNflexWrap, XmCFlexWrap, XmRUnsignedChar, sizeof(unsigned char),
     Offset(flex.wrap), XmRImmediate, (XtPointer)XmFLEX_WRAP_NONE},
    {XmNflexJustifyContent, XmCFlexJustifyContent, XmRUnsignedChar,
     sizeof(unsigned char), Offset(flex.justify_content), XmRImmediate,
     (XtPointer)XmFLEX_JUSTIFY_START},
    {XmNflexAlignItems, XmCFlexAlignItems, XmRUnsignedChar,
     sizeof(unsigned char), Offset(flex.align_items), XmRImmediate,
     (XtPointer)XmFLEX_ALIGN_STRETCH},
    {XmNflexAlignContent, XmCFlexAlignContent, XmRUnsignedChar,
     sizeof(unsigned char), Offset(flex.align_content), XmRImmediate,
     (XtPointer)XmFLEX_CONTENT_START},
    {XmNflexMainGap, XmCFlexMainGap, XmRHorizontalDimension, sizeof(Dimension),
     Offset(flex.main_gap), XmRImmediate, (XtPointer)8},
    {XmNflexCrossGap, XmCFlexCrossGap, XmRVerticalDimension, sizeof(Dimension),
     Offset(flex.cross_gap), XmRImmediate, (XtPointer)8},
    {XmNmarginWidth, XmCMarginWidth, XmRHorizontalDimension, sizeof(Dimension),
     Offset(flex.margin_width), XmRImmediate, (XtPointer)8},
    {XmNmarginHeight, XmCMarginHeight, XmRVerticalDimension, sizeof(Dimension),
     Offset(flex.margin_height), XmRImmediate, (XtPointer)8},
    {XmNtraversalOn, XmCTraversalOn, XmRBoolean, sizeof(Boolean),
     Offset(manager.traversal_on), XmRImmediate, (XtPointer)True},
    {XmNshadowThickness, XmCShadowThickness, XmRHorizontalDimension,
     sizeof(Dimension), Offset(manager.shadow_thickness), XmRImmediate,
     (XtPointer)0}
};

static XmSyntheticResource synthetic_resources[] = {
    {XmNflexMainGap, sizeof(Dimension), Offset(flex.main_gap),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNflexCrossGap, sizeof(Dimension), Offset(flex.cross_gap),
     XmeFromVerticalPixels, XmeToVerticalPixels},
    {XmNmarginWidth, sizeof(Dimension), Offset(flex.margin_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNmarginHeight, sizeof(Dimension), Offset(flex.margin_height),
     XmeFromVerticalPixels, XmeToVerticalPixels}
};

#define COffset(field) XtOffsetOf(XmFlexLayoutConstraintRec, flex.field)
static XtResource constraint_resources[] = {
    {XmNflexGrow, XmCFlexGrow, XmRInt, sizeof(int),
     COffset(grow), XmRImmediate, (XtPointer)0},
    {XmNflexShrink, XmCFlexShrink, XmRInt, sizeof(int),
     COffset(shrink), XmRImmediate, (XtPointer)1},
    {XmNflexBasis, XmCFlexBasis, XmRHorizontalDimension, sizeof(Dimension),
     COffset(basis), XmRImmediate, (XtPointer)0},
    {XmNflexAlignSelf, XmCFlexAlignSelf, XmRUnsignedChar,
     sizeof(unsigned char), COffset(align_self), XmRImmediate,
     (XtPointer)XmFLEX_ALIGN_AUTO},
    {XmNflexMinWidth, XmCFlexMinWidth, XmRHorizontalDimension,
     sizeof(Dimension), COffset(min_width), XmRImmediate, (XtPointer)0},
    {XmNflexMinHeight, XmCFlexMinHeight, XmRVerticalDimension,
     sizeof(Dimension), COffset(min_height), XmRImmediate, (XtPointer)0},
    {XmNflexMaxWidth, XmCFlexMaxWidth, XmRHorizontalDimension,
     sizeof(Dimension), COffset(max_width), XmRImmediate, (XtPointer)0},
    {XmNflexMaxHeight, XmCFlexMaxHeight, XmRVerticalDimension,
     sizeof(Dimension), COffset(max_height), XmRImmediate, (XtPointer)0},
    {XmNflexVisible, XmCFlexVisible, XmRBoolean, sizeof(Boolean),
     COffset(visible), XmRImmediate, (XtPointer)True}
};

static XmSyntheticResource constraint_synthetic_resources[] = {
    {XmNflexBasis, sizeof(Dimension), COffset(basis),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNflexMinWidth, sizeof(Dimension), COffset(min_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNflexMinHeight, sizeof(Dimension), COffset(min_height),
     XmeFromVerticalPixels, XmeToVerticalPixels},
    {XmNflexMaxWidth, sizeof(Dimension), COffset(max_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNflexMaxHeight, sizeof(Dimension), COffset(max_height),
     XmeFromVerticalPixels, XmeToVerticalPixels}
};

externaldef(xmflexlayoutclassrec) XmFlexLayoutClassRec xmFlexLayoutClassRec = {
    {.superclass = (WidgetClass)&xmManagerClassRec,
     .class_name = "XmFlexLayout",
     .widget_size = sizeof(XmFlexLayoutRec),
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
     .constraint_size = sizeof(XmFlexLayoutConstraintRec),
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

externaldef(xmflexlayoutwidgetclass) WidgetClass xmFlexLayoutWidgetClass =
    (WidgetClass)&xmFlexLayoutClassRec;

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

static long mul_div_floor_u64(long amount, uint64_t weight, uint64_t wsum)
{
    if (amount <= 0L || weight == 0 || wsum == 0)
        return 0L;
    if (weight >= wsum)
        return amount;
    if ((uint64_t)amount <= UINT64_MAX / weight)
        return (long)(((uint64_t)amount * weight) / wsum);
    {
        double v = (double)amount * ((double)weight / (double)wsum);
        if (v < 0.0)
            return 0L;
        if (v > (double)amount)
            return amount;
        return (long)v;
    }
}

static unsigned char normalize_direction(unsigned char d)
{
    return (d <= XmFLEX_DIRECTION_COLUMN_REVERSE) ? d : XmFLEX_DIRECTION_ROW;
}

static unsigned char normalize_wrap(unsigned char w)
{
    return (w <= XmFLEX_WRAP_WRAP_REVERSE) ? w : XmFLEX_WRAP_NONE;
}

static unsigned char normalize_justify(unsigned char j)
{
    return (j <= XmFLEX_JUSTIFY_SPACE_EVENLY) ? j : XmFLEX_JUSTIFY_START;
}

static unsigned char normalize_align(unsigned char a, Boolean allow_auto)
{
    if (allow_auto && a == XmFLEX_ALIGN_AUTO)
        return XmFLEX_ALIGN_AUTO;
    return (a <= XmFLEX_ALIGN_STRETCH) ? a : XmFLEX_ALIGN_STRETCH;
}

static unsigned char normalize_content(unsigned char c)
{
    return (c <= XmFLEX_CONTENT_STRETCH) ? c : XmFLEX_CONTENT_START;
}

static Boolean is_row_dir(unsigned char d)
{
    return d == XmFLEX_DIRECTION_ROW || d == XmFLEX_DIRECTION_ROW_REVERSE;
}

static Boolean is_reverse_dir(unsigned char d)
{
    return d == XmFLEX_DIRECTION_ROW_REVERSE ||
           d == XmFLEX_DIRECTION_COLUMN_REVERSE;
}

static Boolean is_rtl(XmFlexLayoutWidget fl)
{
    return XmDirectionMatch(_XmGetLayoutDirection((Widget)fl), XmRIGHT_TO_LEFT);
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
    if (hi < lo)
        hi = lo;
    if (*val < lo)
        *val = lo;
    if (*val > hi)
        *val = hi;
}

static void child_preferred(Widget child, const XtWidgetGeometry *override_req,
                            long *out_w, long *out_h, Dimension *out_bw)
{
    XmFlexLayoutConstraintPart *c = FL_CONSTR(child);
    XtWidgetGeometry q = {0};
    long w, h;
    Dimension bw = child->core.border_width;

    if (override_req && (override_req->request_mode & CWBorderWidth))
        bw = override_req->border_width;

    XtQueryGeometry(child, NULL, &q);
    w = (q.request_mode & CWWidth) ? (long)q.width : (long)child->core.width;
    h = (q.request_mode & CWHeight) ? (long)q.height : (long)child->core.height;
    if (c->explicit_width > 0)
        w = (long)c->explicit_width;
    if (c->explicit_height > 0)
        h = (long)c->explicit_height;
    if (override_req) {
        if (override_req->request_mode & CWWidth)
            w = (long)override_req->width;
        if (override_req->request_mode & CWHeight)
            h = (long)override_req->height;
    }
    if (w < 1L)
        w = 1L;
    if (h < 1L)
        h = 1L;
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

/* Pure bounded flex/flow solver. Zero side effects, O(N) line breaking and
 * bounded water-filling per line. */
static Cardinal solve_flex(XmFlexLayoutWidget fl, Dimension avail_w,
                           Dimension avail_h, Boolean has_avail_w,
                           Boolean has_avail_h, Widget req_child,
                           const XtWidgetGeometry *req_geom,
                           FlexRect *out_rects, Dimension *nat_w_out,
                           Dimension *nat_h_out, Cardinal *lines_out,
                           Cardinal *vis_out)
{
    Cardinal total = fl->composite.num_children;
    Boolean row = is_row_dir(fl->flex.direction);
    Boolean rev = is_reverse_dir(fl->flex.direction);
    Boolean rtl = is_rtl(fl);
    Boolean wrapping = (fl->flex.wrap != XmFLEX_WRAP_NONE);
    Boolean wrap_rev = (fl->flex.wrap == XmFLEX_WRAP_WRAP_REVERSE);
    long shadow = (long)fl->manager.shadow_thickness;
    long pad_x = shadow + (long)fl->flex.margin_width;
    long pad_y = shadow + (long)fl->flex.margin_height;
    long main_gap = (long)fl->flex.main_gap;
    long cross_gap = (long)fl->flex.cross_gap;
    Cardinal vis_n = 0;

    Cardinal *vis_idx = NULL;
    long *base_main = NULL, *base_cross = NULL;
    long *main_min = NULL, *main_max = NULL;
    long *cross_min = NULL, *cross_max = NULL;
    long *main_alloc = NULL, *cross_alloc = NULL;
    Dimension *bws = NULL;
    int *grows = NULL, *shrinks = NULL;
    unsigned char *aligns = NULL;
    Boolean *frozen = NULL;
    FlexLine *lines = NULL;

    if (out_rects) {
        for (Cardinal i = 0; i < total; ++i) {
            Widget ch = fl->composite.children[i];
            out_rects[i].child = ch;
            out_rects[i].x = ch ? ch->core.x : 0;
            out_rects[i].y = ch ? ch->core.y : 0;
            out_rects[i].width = ch ? ch->core.width : 1;
            out_rects[i].height = ch ? ch->core.height : 1;
            out_rects[i].border_width = ch ? ch->core.border_width : 0;
            out_rects[i].visible = False;
        }
    }

    for (Cardinal i = 0; i < total; ++i) {
        Widget ch = fl->composite.children[i];
        if (is_layout_child(ch) && FL_CONSTR(ch)->visible)
            ++vis_n;
    }
    if (vis_out)
        *vis_out = vis_n;
    if (lines_out)
        *lines_out = 0;

    if (vis_n == 0) {
        *nat_w_out = clamp_dim(MAX(1L, 2L * pad_x));
        *nat_h_out = clamp_dim(MAX(1L, 2L * pad_y));
        return total;
    }

    vis_idx = (Cardinal *)XtCalloc(vis_n, sizeof(*vis_idx));
    base_main = (long *)XtCalloc(vis_n, sizeof(*base_main));
    base_cross = (long *)XtCalloc(vis_n, sizeof(*base_cross));
    main_min = (long *)XtCalloc(vis_n, sizeof(*main_min));
    main_max = (long *)XtCalloc(vis_n, sizeof(*main_max));
    cross_min = (long *)XtCalloc(vis_n, sizeof(*cross_min));
    cross_max = (long *)XtCalloc(vis_n, sizeof(*cross_max));
    main_alloc = (long *)XtCalloc(vis_n, sizeof(*main_alloc));
    cross_alloc = (long *)XtCalloc(vis_n, sizeof(*cross_alloc));
    bws = (Dimension *)XtCalloc(vis_n, sizeof(*bws));
    grows = (int *)XtCalloc(vis_n, sizeof(*grows));
    shrinks = (int *)XtCalloc(vis_n, sizeof(*shrinks));
    aligns = (unsigned char *)XtCalloc(vis_n, sizeof(*aligns));
    frozen = (Boolean *)XtCalloc(vis_n, sizeof(*frozen));
    lines = (FlexLine *)XtCalloc(vis_n, sizeof(*lines));

    if (!vis_idx || !base_main || !base_cross || !main_min || !main_max ||
        !cross_min || !cross_max || !main_alloc || !cross_alloc || !bws ||
        !grows || !shrinks || !aligns || !frozen || !lines) {
        *nat_w_out = clamp_dim(MAX(1L, 2L * pad_x));
        *nat_h_out = clamp_dim(MAX(1L, 2L * pad_y));
        goto cleanup;
    }

    {
        Cardinal k = 0;
        for (Cardinal i = 0; i < total; ++i) {
            Widget ch = fl->composite.children[i];
            XmFlexLayoutConstraintPart *c;
            long pw = 1, ph = 1;
            Dimension bw = 0;
            long m_min, m_max, c_min, c_max, bm, bc;
            unsigned char al;

            if (!is_layout_child(ch) || !FL_CONSTR(ch)->visible)
                continue;
            c = FL_CONSTR(ch);
            child_preferred(ch, (ch == req_child) ? req_geom : NULL, &pw, &ph, &bw);
            vis_idx[k] = i;
            bws[k] = bw;
            grows[k] = (c->grow > 0) ? c->grow : 0;
            shrinks[k] = (c->shrink > 0) ? c->shrink : 0;
            al = (c->align_self == XmFLEX_ALIGN_AUTO)
                     ? fl->flex.align_items
                     : c->align_self;
            aligns[k] = normalize_align(al, False);

            if (row) {
                m_min = (c->min_width > 0 ? (long)c->min_width : 1L) + 2L * (long)bw;
                m_max = (c->max_width > 0 ? (long)c->max_width + 2L * (long)bw : (long)SHRT_MAX);
                c_min = (c->min_height > 0 ? (long)c->min_height : 1L) + 2L * (long)bw;
                c_max = (c->max_height > 0 ? (long)c->max_height + 2L * (long)bw : (long)SHRT_MAX);
                bm = (c->basis > 0 ? (long)c->basis : pw) + 2L * (long)bw;
                bc = ph + 2L * (long)bw;
            } else {
                m_min = (c->min_height > 0 ? (long)c->min_height : 1L) + 2L * (long)bw;
                m_max = (c->max_height > 0 ? (long)c->max_height + 2L * (long)bw : (long)SHRT_MAX);
                c_min = (c->min_width > 0 ? (long)c->min_width : 1L) + 2L * (long)bw;
                c_max = (c->max_width > 0 ? (long)c->max_width + 2L * (long)bw : (long)SHRT_MAX);
                bm = (c->basis > 0 ? (long)c->basis : ph) + 2L * (long)bw;
                bc = pw + 2L * (long)bw;
            }
            if (m_max < m_min) m_max = m_min;
            if (c_max < c_min) c_max = c_min;
            if (bm < m_min) bm = m_min;
            if (bm > m_max) bm = m_max;
            if (bc < c_min) bc = c_min;
            if (bc > c_max) bc = c_max;

            main_min[k] = m_min;
            main_max[k] = m_max;
            cross_min[k] = c_min;
            cross_max[k] = c_max;
            base_main[k] = bm;
            base_cross[k] = bc;
            ++k;
        }
    }

    /* Determine wrapping main-axis budget (bounded when wrapping & main size known). */
    {
        Boolean has_main_bound = row ? has_avail_w : has_avail_h;
        long main_pad = row ? pad_x : pad_y;
        long cross_pad = row ? pad_y : pad_x;
        long bound_box_main = row ? (long)avail_w : (long)avail_h;
        long wrap_limit = LONG_MAX;
        Cardinal num_lines = 0;

        if (wrapping && has_main_bound) {
            long eff_mp = MIN(main_pad, MAX(0L, (bound_box_main - 1L) / 2L));
            wrap_limit = MAX(1L, bound_box_main - 2L * eff_mp);
        }

        /* Build flex lines deterministically: at least 1 child per line. */
        {
            Cardinal idx = 0;
            while (idx < vis_n) {
                Cardinal start = idx;
                long used = base_main[idx];
                long max_c = base_cross[idx];
                ++idx;
                if (!wrapping) {
                    while (idx < vis_n) {
                        used += main_gap + base_main[idx];
                        if (base_cross[idx] > max_c)
                            max_c = base_cross[idx];
                        ++idx;
                    }
                } else {
                    while (idx < vis_n) {
                        long candidate = used + main_gap + base_main[idx];
                        if (candidate > wrap_limit)
                            break;
                        used = candidate;
                        if (base_cross[idx] > max_c)
                            max_c = base_cross[idx];
                        ++idx;
                    }
                }
                lines[num_lines].start = start;
                lines[num_lines].count = idx - start;
                lines[num_lines].cross_size = max_c;
                lines[num_lines].used_main = used;
                lines[num_lines].gap = main_gap;
                ++num_lines;
            }
        }

        if (lines_out)
            *lines_out = num_lines;

        /* Compute natural size from lines. */
        {
            long max_line_main = 1L;
            long sum_line_cross = 0L;
            for (Cardinal li = 0; li < num_lines; ++li) {
                if (lines[li].used_main > max_line_main)
                    max_line_main = lines[li].used_main;
                sum_line_cross += lines[li].cross_size;
            }
            if (num_lines > 1U)
                sum_line_cross += (long)(num_lines - 1U) * cross_gap;
            if (row) {
                *nat_w_out = clamp_dim(max_line_main + 2L * pad_x);
                *nat_h_out = clamp_dim(sum_line_cross + 2L * pad_y);
            } else {
                *nat_w_out = clamp_dim(sum_line_cross + 2L * pad_x);
                *nat_h_out = clamp_dim(max_line_main + 2L * pad_y);
            }
        }

        if (!out_rects)
            goto cleanup;

        /* Allocate inside actual container box. */
        {
            long box_w = has_avail_w ? (long)avail_w : (long)*nat_w_out;
            long box_h = has_avail_h ? (long)avail_h : (long)*nat_h_out;
            long eff_px = MIN(pad_x, MAX(0L, (box_w - 1L) / 2L));
            long eff_py = MIN(pad_y, MAX(0L, (box_h - 1L) / 2L));
            long inner_w = MAX(1L, box_w - 2L * eff_px);
            long inner_h = MAX(1L, box_h - 2L * eff_py);
            long avail_main = row ? inner_w : inner_h;
            long avail_cross = row ? inner_h : inner_w;
            (void)cross_pad;

            /* 1. Resolve main-axis grow / shrink per line (bounded water-filling). */
            for (Cardinal li = 0; li < num_lines; ++li) {
                Cardinal st = lines[li].start;
                Cardinal cnt = lines[li].count;
                long gap = main_gap;
                long sum_base = 0L;
                long free_space;

                for (Cardinal j = 0; j < cnt; ++j) {
                    main_alloc[st + j] = base_main[st + j];
                    sum_base += main_alloc[st + j];
                }
                free_space = avail_main - (sum_base + (long)(cnt - 1U) * gap);

                if (free_space > 0L) {
                    long rem = free_space;
                    for (Cardinal j = 0; j < cnt; ++j)
                        frozen[st + j] = (grows[st + j] <= 0 ||
                                          main_alloc[st + j] >= main_max[st + j]);
                    for (Cardinal iter = 0; iter < cnt && rem > 0L; ++iter) {
                        uint64_t wsum = 0;
                        Boolean capped_any = False;
                        for (Cardinal j = 0; j < cnt; ++j) {
                            if (!frozen[st + j])
                                wsum += (uint64_t)grows[st + j];
                        }
                        if (wsum == 0)
                            break;
                        {
                            long pass_rem = rem;
                            for (Cardinal j = 0; j < cnt; ++j) {
                                long share;
                                if (frozen[st + j])
                                    continue;
                                share = mul_div_floor_u64(pass_rem, (uint64_t)grows[st + j], wsum);
                                if (main_alloc[st + j] + share >= main_max[st + j]) {
                                    long delta = main_max[st + j] - main_alloc[st + j];
                                    main_alloc[st + j] = main_max[st + j];
                                    rem -= delta;
                                    frozen[st + j] = True;
                                    capped_any = True;
                                }
                            }
                        }
                        if (capped_any)
                            continue;
                        {
                            long distributed = 0L;
                            for (Cardinal j = 0; j < cnt; ++j) {
                                long share;
                                if (frozen[st + j])
                                    continue;
                                share = mul_div_floor_u64(rem, (uint64_t)grows[st + j], wsum);
                                main_alloc[st + j] += share;
                                distributed += share;
                            }
                            rem -= distributed;
                            for (Cardinal j = 0; j < cnt && rem > 0L; ++j) {
                                if (!frozen[st + j] && main_alloc[st + j] < main_max[st + j]) {
                                    main_alloc[st + j] += 1L;
                                    rem -= 1L;
                                }
                            }
                            break;
                        }
                    }
                } else if (free_space < 0L) {
                    long deficit = -free_space;
                    /* Pass 1: shrink weighted by (shrink * base_main) down to main_min. */
                    for (Cardinal j = 0; j < cnt; ++j)
                        frozen[st + j] = (shrinks[st + j] <= 0 ||
                                          main_alloc[st + j] <= main_min[st + j]);
                    for (Cardinal iter = 0; iter < cnt && deficit > 0L; ++iter) {
                        uint64_t wsum = 0;
                        Boolean floored_any = False;
                        for (Cardinal j = 0; j < cnt; ++j) {
                            if (!frozen[st + j])
                                wsum += (uint64_t)shrinks[st + j] *
                                        (uint64_t)MAX(1L, base_main[st + j]);
                        }
                        if (wsum == 0)
                            break;
                        {
                            long pass_def = deficit;
                            for (Cardinal j = 0; j < cnt; ++j) {
                                uint64_t wt;
                                long slack, cut;
                                if (frozen[st + j])
                                    continue;
                                wt = (uint64_t)shrinks[st + j] *
                                     (uint64_t)MAX(1L, base_main[st + j]);
                                slack = main_alloc[st + j] - main_min[st + j];
                                cut = mul_div_floor_u64(pass_def, wt, wsum);
                                if (cut >= slack) {
                                    main_alloc[st + j] = main_min[st + j];
                                    deficit -= slack;
                                    frozen[st + j] = True;
                                    floored_any = True;
                                }
                            }
                        }
                        if (floored_any)
                            continue;
                        {
                            long taken = 0L;
                            for (Cardinal j = 0; j < cnt; ++j) {
                                uint64_t wt;
                                long cut;
                                if (frozen[st + j])
                                    continue;
                                wt = (uint64_t)shrinks[st + j] *
                                     (uint64_t)MAX(1L, base_main[st + j]);
                                cut = mul_div_floor_u64(deficit, wt, wsum);
                                main_alloc[st + j] -= cut;
                                taken += cut;
                            }
                            deficit -= taken;
                            for (Cardinal j = 0; j < cnt && deficit > 0L; ++j) {
                                if (!frozen[st + j] && main_alloc[st + j] > main_min[st + j]) {
                                    main_alloc[st + j] -= 1L;
                                    deficit -= 1L;
                                }
                            }
                            break;
                        }
                    }

                    /* Pass 2: if line still overflows (e.g. shrink=0 or min floors
                     * exceed avail_main), compress gaps then clamp cleanly >= 1px. */
                    if (deficit > 0L && cnt > 1U && gap > 0L) {
                        long max_gap_cut = (long)(cnt - 1U) * gap;
                        if (deficit >= max_gap_cut) {
                            deficit -= max_gap_cut;
                            gap = 0L;
                        } else {
                            gap = (max_gap_cut - deficit) / (long)(cnt - 1U);
                            deficit = 0L;
                        }
                    }
                    if (deficit > 0L) {
                        long hard_slack = 0L;
                        for (Cardinal j = 0; j < cnt; ++j) {
                            long f1 = 1L + 2L * (long)bws[st + j];
                            if (main_alloc[st + j] > f1)
                                hard_slack += (main_alloc[st + j] - f1);
                        }
                        if (hard_slack > 0L) {
                            long to_cut = MIN(deficit, hard_slack);
                            long taken = 0L;
                            for (Cardinal j = 0; j < cnt; ++j) {
                                long f1 = 1L + 2L * (long)bws[st + j];
                                long slack = MAX(0L, main_alloc[st + j] - f1);
                                long cut = (to_cut * slack) / hard_slack;
                                main_alloc[st + j] -= cut;
                                taken += cut;
                            }
                            to_cut -= taken;
                            for (Cardinal j = 0; j < cnt && to_cut > 0L; ++j) {
                                long f1 = 1L + 2L * (long)bws[st + j];
                                if (main_alloc[st + j] > f1) {
                                    main_alloc[st + j] -= 1L;
                                    to_cut -= 1L;
                                }
                            }
                        }
                    }
                }

                lines[li].gap = gap;
                lines[li].used_main = (long)(cnt - 1U) * gap;
                for (Cardinal j = 0; j < cnt; ++j)
                    lines[li].used_main += main_alloc[st + j];
            }

            /* 2. Resolve line cross sizes and alignContent distribution. */
            {
                long line_cross_lead = 0L;
                long line_cross_gap = cross_gap;
                long line_cross_rem = 0L;

                if (num_lines == 1U) {
                    lines[0].cross_size = avail_cross;
                } else {
                    long sum_c = (long)(num_lines - 1U) * cross_gap;
                    long surplus;
                    for (Cardinal li = 0; li < num_lines; ++li)
                        sum_c += lines[li].cross_size;
                    surplus = MAX(0L, avail_cross - sum_c);

                    switch (fl->flex.align_content) {
                    case XmFLEX_CONTENT_CENTER:
                        line_cross_lead = surplus / 2L;
                        break;
                    case XmFLEX_CONTENT_END:
                        line_cross_lead = surplus;
                        break;
                    case XmFLEX_CONTENT_SPACE_BETWEEN:
                        line_cross_gap = cross_gap + surplus / (long)(num_lines - 1U);
                        line_cross_rem = surplus % (long)(num_lines - 1U);
                        break;
                    case XmFLEX_CONTENT_SPACE_AROUND: {
                        long unit = surplus / (long)num_lines;
                        line_cross_lead = unit / 2L;
                        line_cross_gap = cross_gap + unit;
                        line_cross_rem = surplus % (long)num_lines;
                        break;
                    }
                    case XmFLEX_CONTENT_STRETCH: {
                        long extra = surplus / (long)num_lines;
                        long rem = surplus % (long)num_lines;
                        for (Cardinal li = 0; li < num_lines; ++li)
                            lines[li].cross_size += extra + ((long)li < rem ? 1L : 0L);
                        break;
                    }
                    case XmFLEX_CONTENT_START:
                    default:
                        break;
                    }
                }

                /* 3. Place children within each line. */
                {
                    long cross_cursor = line_cross_lead;
                    for (Cardinal lstep = 0; lstep < num_lines; ++lstep) {
                        Cardinal li = wrap_rev ? (num_lines - 1U - lstep) : lstep;
                        Cardinal st = lines[li].start;
                        Cardinal cnt = lines[li].count;
                        long l_cross = lines[li].cross_size;
                        long l_gap = lines[li].gap;
                        long surplus = MAX(0L, avail_main - lines[li].used_main);
                        long main_lead = 0L;
                        long main_step_gap = l_gap;
                        long main_gap_rem = 0L;
                        Boolean visual_rev = row ? (rtl ^ rev) : rev;

                        switch (fl->flex.justify_content) {
                        case XmFLEX_JUSTIFY_CENTER:
                            main_lead = surplus / 2L;
                            break;
                        case XmFLEX_JUSTIFY_END:
                            main_lead = surplus;
                            break;
                        case XmFLEX_JUSTIFY_SPACE_BETWEEN:
                            if (cnt > 1U) {
                                main_step_gap = l_gap + surplus / (long)(cnt - 1U);
                                main_gap_rem = surplus % (long)(cnt - 1U);
                            }
                            break;
                        case XmFLEX_JUSTIFY_SPACE_AROUND: {
                            long unit = surplus / (long)cnt;
                            main_lead = unit / 2L;
                            main_step_gap = l_gap + unit;
                            main_gap_rem = surplus % (long)cnt;
                            break;
                        }
                        case XmFLEX_JUSTIFY_SPACE_EVENLY: {
                            long slots = (long)cnt + 1L;
                            long unit = surplus / slots;
                            long rem = surplus % slots;
                            main_lead = unit + (rem > 0L ? 1L : 0L);
                            main_step_gap = l_gap + unit;
                            main_gap_rem = (rem > 1L) ? (rem - 1L) : 0L;
                            break;
                        }
                        case XmFLEX_JUSTIFY_START:
                        default:
                            break;
                        }

                        {
                            long m_cursor = main_lead;
                            for (Cardinal j = 0; j < cnt; ++j) {
                                Cardinal k = st + j;
                                Cardinal ci = vis_idx[k];
                                long bw2 = 2L * (long)bws[k];
                                long m_sz = main_alloc[k];
                                long c_sz;
                                long c_off = 0L;
                                long px, py, w_inner, h_inner;

                                if (aligns[k] == XmFLEX_ALIGN_STRETCH) {
                                    c_sz = l_cross;
                                    if (c_sz < cross_min[k]) c_sz = cross_min[k];
                                    if (c_sz > cross_max[k]) c_sz = cross_max[k];
                                    if (c_sz > l_cross) c_sz = l_cross;
                                } else {
                                    c_sz = MIN(base_cross[k], l_cross);
                                }
                                if (c_sz < 1L + bw2)
                                    c_sz = 1L + bw2;
                                cross_alloc[k] = c_sz;

                                switch (aligns[k]) {
                                case XmFLEX_ALIGN_CENTER:
                                    c_off = (l_cross - c_sz) / 2L;
                                    break;
                                case XmFLEX_ALIGN_END:
                                    c_off = l_cross - c_sz;
                                    break;
                                case XmFLEX_ALIGN_START:
                                case XmFLEX_ALIGN_STRETCH:
                                default:
                                    c_off = 0L;
                                    break;
                                }

                                if (row) {
                                    if (visual_rev)
                                        px = eff_px + inner_w - m_cursor - m_sz;
                                    else
                                        px = eff_px + m_cursor;
                                    py = eff_py + cross_cursor + c_off;
                                    w_inner = MAX(1L, m_sz - bw2);
                                    h_inner = MAX(1L, c_sz - bw2);
                                } else {
                                    long x_band = rtl
                                                      ? (eff_px + inner_w - cross_cursor - l_cross)
                                                      : (eff_px + cross_cursor);
                                    if (rtl && aligns[k] == XmFLEX_ALIGN_START)
                                        px = x_band + (l_cross - c_sz);
                                    else if (rtl && aligns[k] == XmFLEX_ALIGN_END)
                                        px = x_band;
                                    else
                                        px = x_band + c_off;
                                    if (visual_rev)
                                        py = eff_py + inner_h - m_cursor - m_sz;
                                    else
                                        py = eff_py + m_cursor;
                                    w_inner = MAX(1L, c_sz - bw2);
                                    h_inner = MAX(1L, m_sz - bw2);
                                }

                                out_rects[ci].x = clamp_pos(px);
                                out_rects[ci].y = clamp_pos(py);
                                out_rects[ci].width = clamp_dim(w_inner);
                                out_rects[ci].height = clamp_dim(h_inner);
                                out_rects[ci].border_width = bws[k];
                                out_rects[ci].visible = True;

                                m_cursor += m_sz + main_step_gap +
                                            ((long)j < main_gap_rem ? 1L : 0L);
                            }
                        }

                        cross_cursor += l_cross + line_cross_gap +
                                        ((long)lstep < line_cross_rem ? 1L : 0L);
                    }
                }
            }
        }
    }

cleanup:
    XtFree((char *)vis_idx);
    XtFree((char *)base_main);
    XtFree((char *)base_cross);
    XtFree((char *)main_min);
    XtFree((char *)main_max);
    XtFree((char *)cross_min);
    XtFree((char *)cross_max);
    XtFree((char *)main_alloc);
    XtFree((char *)cross_alloc);
    XtFree((char *)bws);
    XtFree((char *)grows);
    XtFree((char *)shrinks);
    XtFree((char *)aligns);
    XtFree((char *)frozen);
    XtFree((char *)lines);
    return total;
}

static Boolean apply_rects(XmFlexLayoutWidget fl, const FlexRect *rects,
                           Cardinal count)
{
    Widget focused = XtIsRealized((Widget)fl) ? XmGetFocusWidget((Widget)fl) : NULL;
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

static void relayout_now(XmFlexLayoutWidget fl, Boolean negotiate_parent)
{
    Cardinal total;
    FlexRect *rects = NULL;
    Dimension nat_w = 1, nat_h = 1;
    Cardinal lines = 0, vis = 0;
    Boolean hidden_focused = False;

    if (!fl || fl->core.being_destroyed || fl->flex.initializing ||
        fl->flex.laying_out)
        return;

    fl->flex.laying_out = True;
    total = fl->composite.num_children;
    if (total > 0)
        rects = (FlexRect *)XtCalloc(total, sizeof(*rects));

    if (negotiate_parent && (fl->flex.automatic_width || fl->flex.automatic_height)) {
        Boolean bound_w = !fl->flex.automatic_width;
        Boolean bound_h = !fl->flex.automatic_height;
        solve_flex(fl, fl->core.width, fl->core.height, bound_w, bound_h,
                   NULL, NULL, NULL, &nat_w, &nat_h, &lines, &vis);
        {
            Dimension want_w = fl->flex.automatic_width ? nat_w : fl->core.width;
            Dimension want_h = fl->flex.automatic_height ? nat_h : fl->core.height;
            if (want_w != fl->core.width || want_h != fl->core.height) {
                XtWidgetGeometry req = {0}, rep = {0};
                req.request_mode = CWWidth | CWHeight;
                req.width = want_w;
                req.height = want_h;
                if (XtMakeGeometryRequest((Widget)fl, &req, &rep) == XtGeometryAlmost) {
                    if (rep.request_mode & CWWidth)
                        req.width = rep.width;
                    if (rep.request_mode & CWHeight)
                        req.height = rep.height;
                    (void)XtMakeGeometryRequest((Widget)fl, &req, NULL);
                }
            }
        }
    }

    if (total == 0 || rects != NULL) {
        solve_flex(fl, fl->core.width, fl->core.height, True, True,
                   NULL, NULL, rects, &nat_w, &nat_h, &lines, &vis);
        fl->flex.line_count = lines;
        fl->flex.visible_count = vis;
        if (rects != NULL)
            hidden_focused = apply_rects(fl, rects, total);
    }

    XtFree((char *)rects);
    fl->flex.laying_out = False;
    if (hidden_focused && !fl->core.being_destroyed)
        XmeNavigChangeManaged((Widget)fl);
}

static Boolean layout_work_proc(XtPointer closure)
{
    XmFlexLayoutWidget fl = (XmFlexLayoutWidget)closure;
    fl->flex.layout_work = 0;
    if (!fl->core.being_destroyed)
        relayout_now(fl, True);
    return True;
}

static void schedule_layout(XmFlexLayoutWidget fl)
{
    if (!fl || fl->core.being_destroyed || fl->flex.initializing ||
        fl->flex.layout_work)
        return;
    fl->flex.layout_work = XtAppAddWorkProc(
        XtWidgetToApplicationContext((Widget)fl), layout_work_proc, fl);
}

static void Initialize(Widget request, Widget widget, ArgList args,
                       Cardinal *num_args)
{
    XmFlexLayoutWidget fl = (XmFlexLayoutWidget)widget;
    Dimension nat_w = 1, nat_h = 1;
    Cardinal lines = 0, vis = 0;
    (void)args;
    (void)num_args;

    fl->flex.initializing = True;
    fl->flex.laying_out = False;
    fl->flex.processing_constraints = False;
    fl->flex.layout_work = 0;
    fl->flex.line_count = 0;
    fl->flex.visible_count = 0;
    fl->flex.automatic_width = (request->core.width == 0);
    fl->flex.automatic_height = (request->core.height == 0);
    fl->flex.direction = normalize_direction(fl->flex.direction);
    fl->flex.wrap = normalize_wrap(fl->flex.wrap);
    fl->flex.justify_content = normalize_justify(fl->flex.justify_content);
    fl->flex.align_items = normalize_align(fl->flex.align_items, False);
    fl->flex.align_content = normalize_content(fl->flex.align_content);

    solve_flex(fl, fl->core.width, fl->core.height,
               !fl->flex.automatic_width, !fl->flex.automatic_height,
               NULL, NULL, NULL, &nat_w, &nat_h, &lines, &vis);
    if (fl->flex.automatic_width)
        fl->core.width = nat_w;
    if (fl->flex.automatic_height)
        fl->core.height = nat_h;
    fl->flex.initializing = False;
}

static void Destroy(Widget widget)
{
    XmFlexLayoutWidget fl = (XmFlexLayoutWidget)widget;
    if (fl->flex.layout_work) {
        XtRemoveWorkProc(fl->flex.layout_work);
        fl->flex.layout_work = 0;
    }
}

static void Resize(Widget widget)
{
    relayout_now((XmFlexLayoutWidget)widget, False);
}

static void Redisplay(Widget widget, XEvent *event, Region region)
{
    XmFlexLayoutWidget fl = (XmFlexLayoutWidget)widget;
    XmeRedisplayGadgets(widget, event, region);
    if (XtIsRealized(widget) && !fl->core.being_destroyed &&
        fl->manager.shadow_thickness > 0 && fl->core.width > 0 &&
        fl->core.height > 0) {
        XmeDrawShadows(XtDisplay(widget), XtWindow(widget),
                       fl->manager.top_shadow_GC, fl->manager.bottom_shadow_GC,
                       0, 0, fl->core.width, fl->core.height,
                       fl->manager.shadow_thickness, XmSHADOW_OUT);
    }
}

static void ChangeManaged(Widget widget)
{
    XmFlexLayoutWidget fl = (XmFlexLayoutWidget)widget;
    if (!fl->flex.initializing && !fl->flex.laying_out && !fl->core.being_destroyed) {
        relayout_now(fl, True);
        XmeNavigChangeManaged(widget);
    }
}

static Boolean SetValues(Widget old_w, Widget req_w, Widget new_w,
                         ArgList args, Cardinal *num_args)
{
    XmFlexLayoutWidget old = (XmFlexLayoutWidget)old_w;
    XmFlexLayoutWidget fl = (XmFlexLayoutWidget)new_w;
    Boolean layout_changed = False;
    Boolean redraw = False;
    (void)req_w;

    if (args && num_args) {
        for (Cardinal i = 0; i < *num_args; ++i) {
            if (!args[i].name)
                continue;
            if (!strcmp(args[i].name, XmNwidth))
                fl->flex.automatic_width = ((Dimension)args[i].value == 0);
            else if (!strcmp(args[i].name, XmNheight))
                fl->flex.automatic_height = ((Dimension)args[i].value == 0);
        }
    }

    fl->flex.direction = normalize_direction(fl->flex.direction);
    fl->flex.wrap = normalize_wrap(fl->flex.wrap);
    fl->flex.justify_content = normalize_justify(fl->flex.justify_content);
    fl->flex.align_items = normalize_align(fl->flex.align_items, False);
    fl->flex.align_content = normalize_content(fl->flex.align_content);

    if (old->flex.direction != fl->flex.direction ||
        old->flex.wrap != fl->flex.wrap ||
        old->flex.justify_content != fl->flex.justify_content ||
        old->flex.align_items != fl->flex.align_items ||
        old->flex.align_content != fl->flex.align_content ||
        old->flex.main_gap != fl->flex.main_gap ||
        old->flex.cross_gap != fl->flex.cross_gap ||
        old->flex.margin_width != fl->flex.margin_width ||
        old->flex.margin_height != fl->flex.margin_height ||
        old->flex.automatic_width != fl->flex.automatic_width ||
        old->flex.automatic_height != fl->flex.automatic_height ||
        old->core.width != fl->core.width ||
        old->core.height != fl->core.height ||
        fl->core.width == 0 || fl->core.height == 0 ||
        old->manager.shadow_thickness != fl->manager.shadow_thickness ||
        old->manager.string_direction != fl->manager.string_direction) {
        layout_changed = True;
    }

    if (old->manager.shadow_thickness != fl->manager.shadow_thickness)
        redraw = True;

    if (layout_changed) {
        Dimension nat_w = 1, nat_h = 1;
        Cardinal lines = 0, vis = 0;
        solve_flex(fl, fl->core.width, fl->core.height,
                   !fl->flex.automatic_width, !fl->flex.automatic_height,
                   NULL, NULL, NULL, &nat_w, &nat_h, &lines, &vis);
        if (fl->flex.automatic_width)
            fl->core.width = nat_w;
        if (fl->flex.automatic_height)
            fl->core.height = nat_h;
        if (fl->core.width == old->core.width && fl->core.height == old->core.height)
            relayout_now(fl, False);
        else
            schedule_layout(fl);
    }

    return redraw;
}

static XtGeometryResult GeometryManager(Widget child, XtWidgetGeometry *request,
                                        XtWidgetGeometry *reply)
{
    XmFlexLayoutWidget fl = (XmFlexLayoutWidget)XtParent(child);
    Boolean query_only = (request->request_mode & XtCWQueryOnly) != 0;
    Cardinal total;
    FlexRect *rects = NULL;
    Dimension nat_w = 1, nat_h = 1;
    Cardinal lines = 0, vis = 0;
    Cardinal child_idx;
    XtGeometryResult result = XtGeometryNo;

    if (!fl || fl->core.being_destroyed || fl->flex.laying_out)
        return XtGeometryNo;
    if (fl->flex.processing_constraints) {
        fl->flex.processing_constraints = False;
        relayout_now(fl, True);
        return XtGeometryNo;
    }
    if ((request->request_mode & (CWX | CWY | CWSibling | CWStackMode)) &&
        !(request->request_mode & (CWWidth | CWHeight | CWBorderWidth)))
        return XtGeometryNo;
    if (!(request->request_mode & (CWWidth | CWHeight | CWBorderWidth)))
        return XtGeometryNo;

    total = fl->composite.num_children;
    child_idx = total;
    for (Cardinal i = 0; i < total; ++i) {
        if (fl->composite.children[i] == child) {
            child_idx = i;
            break;
        }
    }
    if (child_idx == total)
        return XtGeometryNo;

    rects = (FlexRect *)XtCalloc(total, sizeof(*rects));
    if (!rects)
        return XtGeometryNo;

    fl->flex.laying_out = True;
    solve_flex(fl, fl->core.width, fl->core.height,
               !fl->flex.automatic_width, !fl->flex.automatic_height,
               child, request, NULL, &nat_w, &nat_h, &lines, &vis);

    {
        Dimension target_w = fl->core.width;
        Dimension target_h = fl->core.height;
        Boolean need_parent_resize = False;
        Boolean hidden_focused = False;

        if (fl->flex.automatic_width || fl->flex.automatic_height) {
            Dimension want_w = fl->flex.automatic_width ? nat_w : fl->core.width;
            Dimension want_h = fl->flex.automatic_height ? nat_h : fl->core.height;
            if (want_w != fl->core.width || want_h != fl->core.height) {
                XtWidgetGeometry preq = {0}, prep = {0};
                XtGeometryResult pres;
                preq.request_mode = CWWidth | CWHeight | XtCWQueryOnly;
                preq.width = want_w;
                preq.height = want_h;
                pres = XtMakeGeometryRequest((Widget)fl, &preq, &prep);
                if (pres == XtGeometryYes) {
                    target_w = want_w;
                    target_h = want_h;
                    need_parent_resize = True;
                } else if (pres == XtGeometryAlmost) {
                    target_w = (prep.request_mode & CWWidth) ? prep.width : fl->core.width;
                    target_h = (prep.request_mode & CWHeight) ? prep.height : fl->core.height;
                    need_parent_resize = (target_w != fl->core.width || target_h != fl->core.height);
                }
            }
        }

        solve_flex(fl, target_w, target_h, True, True,
                   child, request, rects, &nat_w, &nat_h, &lines, &vis);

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
                        pres = XtMakeGeometryRequest((Widget)fl, &preq, &prep);
                        if (pres == XtGeometryAlmost) {
                            if (prep.request_mode & CWWidth) preq.width = prep.width;
                            if (prep.request_mode & CWHeight) preq.height = prep.height;
                            (void)XtMakeGeometryRequest((Widget)fl, &preq, NULL);
                        }
                        if (fl->core.width != target_w || fl->core.height != target_h) {
                            solve_flex(fl, fl->core.width, fl->core.height, True, True,
                                       child, request, rects, &nat_w, &nat_h, &lines, &vis);
                        }
                    }
                    fl->flex.line_count = lines;
                    fl->flex.visible_count = vis;
                    hidden_focused = apply_rects(fl, rects, total);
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
        fl->flex.laying_out = False;
        if (hidden_focused && !fl->core.being_destroyed)
            XmeNavigChangeManaged((Widget)fl);
        return result;
    }
}

static XtGeometryResult QueryGeometry(Widget widget, XtWidgetGeometry *request,
                                      XtWidgetGeometry *reply)
{
    XmFlexLayoutWidget fl = (XmFlexLayoutWidget)widget;
    Dimension nat_w = 1, nat_h = 1;
    Cardinal lines = 0, vis = 0;
    Dimension prop_w = fl->core.width;
    Dimension prop_h = fl->core.height;
    Boolean has_w = !fl->flex.automatic_width;
    Boolean has_h = !fl->flex.automatic_height;

    if (request) {
        if (request->request_mode & CWWidth) {
            prop_w = request->width;
            has_w = True;
        }
        if (request->request_mode & CWHeight) {
            prop_h = request->height;
            has_h = True;
        }
    }

    solve_flex(fl, prop_w, prop_h, has_w, has_h,
               NULL, NULL, NULL, &nat_w, &nat_h, &lines, &vis);
    reply->request_mode = CWWidth | CWHeight;
    reply->width = (fl->flex.automatic_width || (request && (request->request_mode & CWWidth)))
                       ? nat_w
                       : fl->core.width;
    reply->height = (fl->flex.automatic_height || (request && (request->request_mode & CWHeight)))
                        ? nat_h
                        : fl->core.height;
    return XmeReplyToQueryGeometry(widget, request, reply);
}

static void ConstraintInitialize(Widget request, Widget new_w, ArgList args,
                                 Cardinal *num_args)
{
    XmFlexLayoutConstraintPart *c = FL_CONSTR(new_w);
    (void)args;
    (void)num_args;
    if (c->grow < 0)
        c->grow = 0;
    if (c->shrink < 0)
        c->shrink = 0;
    c->align_self = normalize_align(c->align_self, True);
    c->explicit_width = request->core.width;
    c->explicit_height = request->core.height;
}

static void ConstraintDestroy(Widget child)
{
    Widget parent = XtParent(child);
    if (parent && XmIsFlexLayout(parent) && !parent->core.being_destroyed)
        schedule_layout((XmFlexLayoutWidget)parent);
}

static Boolean ConstraintSetValues(Widget old_w, Widget req_w, Widget new_w,
                                   ArgList args, Cardinal *num_args)
{
    XmFlexLayoutWidget fl = (XmFlexLayoutWidget)XtParent(new_w);
    XmFlexLayoutConstraintPart *old_c = FL_CONSTR(old_w);
    XmFlexLayoutConstraintPart *new_c = FL_CONSTR(new_w);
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

    if (new_c->grow < 0)
        new_c->grow = 0;
    if (new_c->shrink < 0)
        new_c->shrink = 0;
    new_c->align_self = normalize_align(new_c->align_self, True);

    if (old_c->grow != new_c->grow ||
        old_c->shrink != new_c->shrink ||
        old_c->basis != new_c->basis ||
        old_c->align_self != new_c->align_self ||
        old_c->min_width != new_c->min_width ||
        old_c->min_height != new_c->min_height ||
        old_c->max_width != new_c->max_width ||
        old_c->max_height != new_c->max_height ||
        old_c->visible != new_c->visible) {
        changed = True;
    }

    if (changed && fl && !fl->core.being_destroyed && !fl->flex.initializing) {
        if (XtIsManaged(new_w)) {
            fl->flex.processing_constraints = True;
            if (new_w->core.x == old_w->core.x) {
                if (new_w->core.x < SHRT_MAX)
                    new_w->core.x++;
                else
                    new_w->core.x--;
            }
        } else {
            schedule_layout(fl);
        }
    }
    return False;
}

void _XmFlexLayoutRefreshGeometry(Widget widget)
{
    if (widget && XmIsFlexLayout(widget) && !widget->core.being_destroyed)
        relayout_now((XmFlexLayoutWidget)widget, True);
}

Cardinal XmFlexLayoutGetLineCount(Widget flex)
{
    if (!flex || !XmIsFlexLayout(flex) || flex->core.being_destroyed)
        return 0;
    return ((XmFlexLayoutWidget)flex)->flex.line_count;
}

Cardinal XmFlexLayoutGetVisibleChildCount(Widget flex)
{
    XmFlexLayoutWidget fl;
    Cardinal count = 0;
    if (!flex || !XmIsFlexLayout(flex) || flex->core.being_destroyed)
        return 0;
    fl = (XmFlexLayoutWidget)flex;
    for (Cardinal i = 0; i < fl->composite.num_children; ++i) {
        Widget ch = fl->composite.children[i];
        if (is_layout_child(ch) && FL_CONSTR(ch)->visible)
            ++count;
    }
    return count;
}

Boolean XmFlexLayoutSetChildVisible(Widget flex, Widget child, Boolean visible)
{
    if (!flex || !XmIsFlexLayout(flex) || flex->core.being_destroyed ||
        !child || child->core.being_destroyed || XtParent(child) != flex ||
        !child->core.constraints)
        return False;
    XtVaSetValues(child, XmNflexVisible, visible ? True : False, NULL);
    relayout_now((XmFlexLayoutWidget)flex, True);
    return True;
}

void XmFlexLayoutRelayout(Widget flex)
{
    if (flex && XmIsFlexLayout(flex) && !flex->core.being_destroyed)
        relayout_now((XmFlexLayoutWidget)flex, True);
}

Widget XmCreateFlexLayout(Widget parent, char *name, ArgList args,
                          Cardinal arg_count)
{
    return XtCreateWidget(name, xmFlexLayoutWidgetClass, parent, args, arg_count);
}

Widget XmCreateFlowLayout(Widget parent, char *name, ArgList args,
                          Cardinal arg_count)
{
    Arg defaults[3];
    ArgList merged;
    Widget w;

    XtSetArg(defaults[0], XmNflexDirection, XmFLEX_DIRECTION_ROW);
    XtSetArg(defaults[1], XmNflexWrap, XmFLEX_WRAP_WRAP);
    XtSetArg(defaults[2], XmNflexAlignItems, XmFLEX_ALIGN_CENTER);

    if (!args || arg_count == 0)
        return XtCreateWidget(name, xmFlexLayoutWidgetClass, parent, defaults, 3);
    if (arg_count > UINT_MAX - 3U)
        return NULL;

    merged = (ArgList)XtCalloc((Cardinal)(arg_count + 3U), sizeof(Arg));
    if (!merged)
        return XtCreateWidget(name, xmFlexLayoutWidgetClass, parent, args, arg_count);
    memcpy(merged, defaults, 3U * sizeof(Arg));
    memcpy(merged + 3U, args, (size_t)arg_count * sizeof(Arg));
    w = XtCreateWidget(name, xmFlexLayoutWidgetClass, parent, merged,
                       (Cardinal)(arg_count + 3U));
    XtFree((char *)merged);
    return w;
}

Widget XmVaCreateFlexLayout(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmFlexLayoutWidgetClass, parent, False,
                               var, count);
    va_end(var);
    return widget;
}

Widget XmVaCreateManagedFlexLayout(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmFlexLayoutWidgetClass, parent, True,
                               var, count);
    va_end(var);
    return widget;
}
