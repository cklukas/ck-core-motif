/* Additive WP-30 XmStackLayout horizontal/vertical stacking manager. */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <limits.h>
#include <stdint.h>
#include <string.h>
#include <X11/IntrinsicP.h>
#include <Xm/DrawP.h>
#include <Xm/StackLayoutP.h>
#include <Xm/VaSimpleP.h>
#include <Xm/XmP.h>
#include "XmI.h"

#define SL_CONSTR(w) (&((XmStackLayoutConstraintPtr)((w)->core.constraints))->stack)

typedef struct {
    Widget child;
    Position x;
    Position y;
    Dimension width;
    Dimension height;
    Dimension border_width;
    Boolean visible;
} StackRect;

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
static void relayout_now(XmStackLayoutWidget, Boolean);

#define Offset(field) XtOffsetOf(XmStackLayoutRec, field)
static XtResource resources[] = {
    {XmNorientation, XmCOrientation, XmROrientation, sizeof(unsigned char),
     Offset(stack.orientation), XmRImmediate, (XtPointer)XmVERTICAL},
    {XmNspacing, XmCSpacing, XmRHorizontalDimension, sizeof(Dimension),
     Offset(stack.spacing), XmRImmediate, (XtPointer)8},
    {XmNmarginWidth, XmCMarginWidth, XmRHorizontalDimension, sizeof(Dimension),
     Offset(stack.margin_width), XmRImmediate, (XtPointer)8},
    {XmNmarginHeight, XmCMarginHeight, XmRVerticalDimension, sizeof(Dimension),
     Offset(stack.margin_height), XmRImmediate, (XtPointer)8},
    {XmNstackMainAlignment, XmCStackMainAlignment, XmRUnsignedChar,
     sizeof(unsigned char), Offset(stack.main_alignment), XmRImmediate,
     (XtPointer)XmSTACK_ALIGN_START},
    {XmNstackCrossAlignment, XmCStackCrossAlignment, XmRUnsignedChar,
     sizeof(unsigned char), Offset(stack.cross_alignment), XmRImmediate,
     (XtPointer)XmSTACK_CROSS_STRETCH},
    {XmNstackHomogeneous, XmCStackHomogeneous, XmRBoolean, sizeof(Boolean),
     Offset(stack.homogeneous), XmRImmediate, (XtPointer)False},
    {XmNstackOverflowPolicy, XmCStackOverflowPolicy, XmRUnsignedChar,
     sizeof(unsigned char), Offset(stack.overflow_policy), XmRImmediate,
     (XtPointer)XmSTACK_OVERFLOW_SHRINK},
    {XmNtraversalOn, XmCTraversalOn, XmRBoolean, sizeof(Boolean),
     Offset(manager.traversal_on), XmRImmediate, (XtPointer)True},
    {XmNshadowThickness, XmCShadowThickness, XmRHorizontalDimension,
     sizeof(Dimension), Offset(manager.shadow_thickness), XmRImmediate,
     (XtPointer)0}
};

static XmSyntheticResource synthetic_resources[] = {
    {XmNspacing, sizeof(Dimension), Offset(stack.spacing),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNmarginWidth, sizeof(Dimension), Offset(stack.margin_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNmarginHeight, sizeof(Dimension), Offset(stack.margin_height),
     XmeFromVerticalPixels, XmeToVerticalPixels}
};

#define COffset(field) XtOffsetOf(XmStackLayoutConstraintRec, stack.field)
static XtResource constraint_resources[] = {
    {XmNstackVisible, XmCStackVisible, XmRBoolean, sizeof(Boolean),
     COffset(visible), XmRImmediate, (XtPointer)True},
    {XmNstackExpand, XmCStackExpand, XmRBoolean, sizeof(Boolean),
     COffset(expand), XmRImmediate, (XtPointer)False},
    {XmNstackWeight, XmCStackWeight, XmRInt, sizeof(int),
     COffset(weight), XmRImmediate, (XtPointer)0},
    {XmNstackCrossAlignment, XmCStackCrossAlignment, XmRUnsignedChar,
     sizeof(unsigned char), COffset(cross_alignment), XmRImmediate,
     (XtPointer)XmSTACK_CROSS_INHERIT},
    {XmNstackMinWidth, XmCStackMinWidth, XmRHorizontalDimension,
     sizeof(Dimension), COffset(min_width), XmRImmediate, (XtPointer)0},
    {XmNstackMinHeight, XmCStackMinHeight, XmRVerticalDimension,
     sizeof(Dimension), COffset(min_height), XmRImmediate, (XtPointer)0},
    {XmNstackMaxWidth, XmCStackMaxWidth, XmRHorizontalDimension,
     sizeof(Dimension), COffset(max_width), XmRImmediate, (XtPointer)0},
    {XmNstackMaxHeight, XmCStackMaxHeight, XmRVerticalDimension,
     sizeof(Dimension), COffset(max_height), XmRImmediate, (XtPointer)0}
};

static XmSyntheticResource constraint_synthetic_resources[] = {
    {XmNstackMinWidth, sizeof(Dimension), COffset(min_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNstackMinHeight, sizeof(Dimension), COffset(min_height),
     XmeFromVerticalPixels, XmeToVerticalPixels},
    {XmNstackMaxWidth, sizeof(Dimension), COffset(max_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNstackMaxHeight, sizeof(Dimension), COffset(max_height),
     XmeFromVerticalPixels, XmeToVerticalPixels}
};

externaldef(xmstacklayoutclassrec) XmStackLayoutClassRec xmStackLayoutClassRec = {
    {.superclass = (WidgetClass)&xmManagerClassRec,
     .class_name = "XmStackLayout",
     .widget_size = sizeof(XmStackLayoutRec),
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
     .constraint_size = sizeof(XmStackLayoutConstraintRec),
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

externaldef(xmstacklayoutwidgetclass) WidgetClass xmStackLayoutWidgetClass =
    (WidgetClass)&xmStackLayoutClassRec;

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

static unsigned char normalize_orientation(unsigned char orient)
{
    return (orient == XmHORIZONTAL) ? XmHORIZONTAL : XmVERTICAL;
}

static unsigned char normalize_main_align(unsigned char align)
{
    return (align <= XmSTACK_ALIGN_SPACE_EVENLY) ? align : XmSTACK_ALIGN_START;
}

static unsigned char normalize_cross_align(unsigned char align, Boolean allow_inherit)
{
    if (allow_inherit && align == XmSTACK_CROSS_INHERIT)
        return XmSTACK_CROSS_INHERIT;
    return (align <= XmSTACK_CROSS_STRETCH) ? align : XmSTACK_CROSS_STRETCH;
}

static unsigned char normalize_overflow(unsigned char policy)
{
    return (policy == XmSTACK_OVERFLOW_CLIP) ? XmSTACK_OVERFLOW_CLIP
                                             : XmSTACK_OVERFLOW_SHRINK;
}

static Boolean is_rtl(XmStackLayoutWidget sl)
{
    return XmDirectionMatch(_XmGetLayoutDirection((Widget)sl), XmRIGHT_TO_LEFT);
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
    XmStackLayoutConstraintPart *c = SL_CONSTR(child);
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

static int effective_weight(const XmStackLayoutConstraintPart *c)
{
    if (c->weight > 0)
        return c->weight;
    return c->expand ? 1 : 0;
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
        long off_x = -(long)w - 32L;
        long off_y = -(long)h - 32L;
        XmeConfigureObject(child, clamp_pos(off_x), clamp_pos(off_y), w, h,
                           child->core.border_width);
    }
}

/* Pure layout solver with zero side effects. Returns number of entries filled
 * in out_rects (one per composite child when out_rects != NULL). */
static Cardinal solve_stack(XmStackLayoutWidget sl, Dimension avail_w,
                            Dimension avail_h, Boolean use_avail_w,
                            Boolean use_avail_h, Widget req_child,
                            const XtWidgetGeometry *req_geom,
                            StackRect *out_rects, Dimension *nat_w_out,
                            Dimension *nat_h_out, Cardinal *vis_count_out)
{
    Cardinal total = sl->composite.num_children;
    Boolean horiz = sl->stack.orientation == XmHORIZONTAL;
    Boolean rtl = is_rtl(sl);
    long mw = (long)sl->stack.margin_width;
    long mh = (long)sl->stack.margin_height;
    long shadow = (long)sl->manager.shadow_thickness;
    long pad_x = shadow + mw;
    long pad_y = shadow + mh;
    long base_gap = (long)sl->stack.spacing;
    Cardinal vis_n = 0;

    Cardinal *vis_idx = NULL;
    long *main_pref = NULL, *cross_pref = NULL;
    long *main_min = NULL, *main_max = NULL;
    long *cross_min = NULL, *cross_max = NULL;
    long *main_alloc = NULL, *cross_alloc = NULL;
    Dimension *bws = NULL;
    int *weights = NULL;
    unsigned char *caligns = NULL;
    Boolean *frozen = NULL;

    if (out_rects) {
        for (Cardinal i = 0; i < total; ++i) {
            Widget ch = sl->composite.children[i];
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
        Widget ch = sl->composite.children[i];
        if (is_layout_child(ch) && SL_CONSTR(ch)->visible)
            ++vis_n;
    }
    if (vis_count_out)
        *vis_count_out = vis_n;

    if (vis_n == 0) {
        *nat_w_out = clamp_dim(MAX(1L, 2L * pad_x));
        *nat_h_out = clamp_dim(MAX(1L, 2L * pad_y));
        return total;
    }

    vis_idx = (Cardinal *)XtCalloc(vis_n, sizeof(*vis_idx));
    main_pref = (long *)XtCalloc(vis_n, sizeof(*main_pref));
    cross_pref = (long *)XtCalloc(vis_n, sizeof(*cross_pref));
    main_min = (long *)XtCalloc(vis_n, sizeof(*main_min));
    main_max = (long *)XtCalloc(vis_n, sizeof(*main_max));
    cross_min = (long *)XtCalloc(vis_n, sizeof(*cross_min));
    cross_max = (long *)XtCalloc(vis_n, sizeof(*cross_max));
    main_alloc = (long *)XtCalloc(vis_n, sizeof(*main_alloc));
    cross_alloc = (long *)XtCalloc(vis_n, sizeof(*cross_alloc));
    bws = (Dimension *)XtCalloc(vis_n, sizeof(*bws));
    weights = (int *)XtCalloc(vis_n, sizeof(*weights));
    caligns = (unsigned char *)XtCalloc(vis_n, sizeof(*caligns));
    frozen = (Boolean *)XtCalloc(vis_n, sizeof(*frozen));

    if (!vis_idx || !main_pref || !cross_pref || !main_min || !main_max ||
        !cross_min || !cross_max || !main_alloc || !cross_alloc || !bws ||
        !weights || !caligns || !frozen) {
        *nat_w_out = clamp_dim(MAX(1L, 2L * pad_x));
        *nat_h_out = clamp_dim(MAX(1L, 2L * pad_y));
        goto cleanup;
    }

    {
        Cardinal k = 0;
        long max_main_nat = 1L;
        long max_cross_nat = 1L;
        long sum_main_nat = 0L;

        for (Cardinal i = 0; i < total; ++i) {
            Widget ch = sl->composite.children[i];
            XmStackLayoutConstraintPart *c;
            long pw = 1, ph = 1;
            Dimension bw = 0;
            long m_min, m_max, c_min, c_max;
            unsigned char ca;

            if (!is_layout_child(ch) || !SL_CONSTR(ch)->visible)
                continue;
            c = SL_CONSTR(ch);
            child_preferred(ch, (ch == req_child) ? req_geom : NULL, &pw, &ph, &bw);
            vis_idx[k] = i;
            bws[k] = bw;
            weights[k] = effective_weight(c);
            ca = (c->cross_alignment == XmSTACK_CROSS_INHERIT)
                     ? sl->stack.cross_alignment
                     : c->cross_alignment;
            caligns[k] = normalize_cross_align(ca, False);

            if (horiz) {
                main_pref[k] = pw + 2L * (long)bw;
                cross_pref[k] = ph + 2L * (long)bw;
                m_min = (c->min_width > 0 ? (long)c->min_width : 1L) + 2L * (long)bw;
                m_max = (c->max_width > 0 ? (long)c->max_width + 2L * (long)bw : (long)SHRT_MAX);
                c_min = (c->min_height > 0 ? (long)c->min_height : 1L) + 2L * (long)bw;
                c_max = (c->max_height > 0 ? (long)c->max_height + 2L * (long)bw : (long)SHRT_MAX);
            } else {
                main_pref[k] = ph + 2L * (long)bw;
                cross_pref[k] = pw + 2L * (long)bw;
                m_min = (c->min_height > 0 ? (long)c->min_height : 1L) + 2L * (long)bw;
                m_max = (c->max_height > 0 ? (long)c->max_height + 2L * (long)bw : (long)SHRT_MAX);
                c_min = (c->min_width > 0 ? (long)c->min_width : 1L) + 2L * (long)bw;
                c_max = (c->max_width > 0 ? (long)c->max_width + 2L * (long)bw : (long)SHRT_MAX);
            }
            if (m_max < m_min) m_max = m_min;
            if (c_max < c_min) c_max = c_min;
            main_min[k] = m_min;
            main_max[k] = m_max;
            cross_min[k] = c_min;
            cross_max[k] = c_max;
            if (main_pref[k] > max_main_nat) max_main_nat = main_pref[k];
            if (cross_pref[k] > max_cross_nat) max_cross_nat = cross_pref[k];
            sum_main_nat += main_pref[k];
            ++k;
        }

        if (sl->stack.homogeneous) {
            sum_main_nat = max_main_nat * (long)vis_n;
            for (Cardinal j = 0; j < vis_n; ++j) {
                long v = max_main_nat;
                if (v < main_min[j]) v = main_min[j];
                if (v > main_max[j]) v = main_max[j];
                main_pref[j] = v;
            }
            sum_main_nat = 0L;
            for (Cardinal j = 0; j < vis_n; ++j)
                sum_main_nat += main_pref[j];
        }

        {
            long nat_main_total = sum_main_nat + (long)(vis_n - 1U) * base_gap;
            long nat_w_l = horiz ? (nat_main_total + 2L * pad_x)
                                 : (max_cross_nat + 2L * pad_x);
            long nat_h_l = horiz ? (max_cross_nat + 2L * pad_y)
                                 : (nat_main_total + 2L * pad_y);
            *nat_w_out = clamp_dim(nat_w_l);
            *nat_h_out = clamp_dim(nat_h_l);
        }

        if (!out_rects)
            goto cleanup;

        {
            long box_w = use_avail_w ? (long)avail_w : (long)*nat_w_out;
            long box_h = use_avail_h ? (long)avail_h : (long)*nat_h_out;
            long eff_pad_x = MIN(pad_x, MAX(0L, (box_w - 1L) / 2L));
            long eff_pad_y = MIN(pad_y, MAX(0L, (box_h - 1L) / 2L));
            long inner_w = MAX(1L, box_w - 2L * eff_pad_x);
            long inner_h = MAX(1L, box_h - 2L * eff_pad_y);
            long avail_main = horiz ? inner_w : inner_h;
            long avail_cross = horiz ? inner_h : inner_w;
            long gap = base_gap;
            long sum_alloc = 0L;

            for (Cardinal j = 0; j < vis_n; ++j) {
                main_alloc[j] = main_pref[j];
                sum_alloc += main_alloc[j];
            }

            if (sl->stack.homogeneous) {
                long usable = avail_main - (long)(vis_n - 1U) * gap;
                if (usable < (long)vis_n && sl->stack.overflow_policy == XmSTACK_OVERFLOW_SHRINK) {
                    gap = 0L;
                    usable = avail_main;
                }
                if (usable >= (long)vis_n) {
                    Boolean any_expand = False;
                    for (Cardinal j = 0; j < vis_n; ++j) {
                        if (weights[j] > 0)
                            any_expand = True;
                    }
                    if (any_expand ||
                        (usable < sum_alloc &&
                         sl->stack.overflow_policy == XmSTACK_OVERFLOW_SHRINK)) {
                        long min_total = 0L;
                        long share = usable / (long)vis_n;
                        long rem = usable % (long)vis_n;
                        for (Cardinal j = 0; j < vis_n; ++j)
                            min_total += main_min[j];
                        sum_alloc = 0L;
                        for (Cardinal j = 0; j < vis_n; ++j) {
                            long v = share + ((long)j < rem ? 1L : 0L);
                            if (v < 1L) v = 1L;
                            if (v > main_max[j]) v = main_max[j];
                            if (usable >= min_total && v < main_min[j]) v = main_min[j];
                            main_alloc[j] = v;
                            sum_alloc += v;
                        }
                    }
                }
            }

            /* Surplus distribution among expandable children (water-filling). */
            {
                long total_gaps = (long)(vis_n - 1U) * gap;
                long free_space = avail_main - (sum_alloc + total_gaps);

                if (free_space > 0L) {
                    long rem_free = free_space;
                    for (Cardinal j = 0; j < vis_n; ++j)
                        frozen[j] = (weights[j] <= 0 || main_alloc[j] >= main_max[j]);

                    for (Cardinal iter = 0; iter < vis_n && rem_free > 0L; ++iter) {
                        uint64_t wsum = 0;
                        Cardinal active = 0;
                        Boolean capped_any = False;
                        for (Cardinal j = 0; j < vis_n; ++j) {
                            if (!frozen[j]) {
                                wsum += (uint64_t)weights[j];
                                ++active;
                            }
                        }
                        if (wsum == 0 || active == 0)
                            break;

                        /* Check if any unfrozen item hits its max_main cap. */
                        {
                            long pass_free = rem_free;
                            for (Cardinal j = 0; j < vis_n; ++j) {
                                long share;
                                if (frozen[j])
                                    continue;
                                share = mul_div_floor_u64(pass_free, (uint64_t)weights[j], wsum);
                                if (main_alloc[j] + share >= main_max[j]) {
                                    long delta = main_max[j] - main_alloc[j];
                                    main_alloc[j] = main_max[j];
                                    rem_free -= delta;
                                    frozen[j] = True;
                                    capped_any = True;
                                }
                            }
                        }
                        if (capped_any)
                            continue;

                        /* No caps hit: distribute exact shares + deterministic remainder. */
                        {
                            long distributed = 0L;
                            for (Cardinal j = 0; j < vis_n; ++j) {
                                long share;
                                if (frozen[j])
                                    continue;
                                share = mul_div_floor_u64(rem_free, (uint64_t)weights[j], wsum);
                                main_alloc[j] += share;
                                distributed += share;
                            }
                            rem_free -= distributed;
                            for (Cardinal j = 0; j < vis_n && rem_free > 0L; ++j) {
                                if (!frozen[j] && main_alloc[j] < main_max[j]) {
                                    main_alloc[j] += 1L;
                                    rem_free -= 1L;
                                }
                            }
                            break;
                        }
                    }
                } else if (free_space < 0L &&
                           sl->stack.overflow_policy == XmSTACK_OVERFLOW_SHRINK) {
                    long deficit = -free_space;
                    /* Pass 1: shrink children above their main_min floors. */
                    for (Cardinal j = 0; j < vis_n; ++j)
                        frozen[j] = (main_alloc[j] <= main_min[j]);

                    for (Cardinal iter = 0; iter < vis_n && deficit > 0L; ++iter) {
                        long slack_sum = 0L;
                        Boolean floored_any = False;
                        for (Cardinal j = 0; j < vis_n; ++j) {
                            if (!frozen[j])
                                slack_sum += (main_alloc[j] - main_min[j]);
                        }
                        if (slack_sum <= 0L)
                            break;
                        if (deficit >= slack_sum) {
                            for (Cardinal j = 0; j < vis_n; ++j) {
                                if (!frozen[j]) {
                                    deficit -= (main_alloc[j] - main_min[j]);
                                    main_alloc[j] = main_min[j];
                                    frozen[j] = True;
                                }
                            }
                            break;
                        }
                        {
                            long pass_def = deficit;
                            for (Cardinal j = 0; j < vis_n; ++j) {
                                long slack, cut;
                                if (frozen[j])
                                    continue;
                                slack = main_alloc[j] - main_min[j];
                                cut = (pass_def * slack) / slack_sum;
                                if (cut >= slack) {
                                    main_alloc[j] = main_min[j];
                                    deficit -= slack;
                                    frozen[j] = True;
                                    floored_any = True;
                                }
                            }
                        }
                        if (floored_any)
                            continue;
                        {
                            long taken = 0L;
                            for (Cardinal j = 0; j < vis_n; ++j) {
                                long slack, cut;
                                if (frozen[j])
                                    continue;
                                slack = main_alloc[j] - main_min[j];
                                cut = (deficit * slack) / slack_sum;
                                main_alloc[j] -= cut;
                                taken += cut;
                            }
                            deficit -= taken;
                            for (Cardinal j = 0; j < vis_n && deficit > 0L; ++j) {
                                if (!frozen[j] && main_alloc[j] > main_min[j]) {
                                    main_alloc[j] -= 1L;
                                    deficit -= 1L;
                                }
                            }
                            break;
                        }
                    }

                    /* Pass 2: compress gaps down to 0 if still over-constrained. */
                    if (deficit > 0L && vis_n > 1U && gap > 0L) {
                        long max_gap_cut = (long)(vis_n - 1U) * gap;
                        if (deficit >= max_gap_cut) {
                            deficit -= max_gap_cut;
                            gap = 0L;
                        } else {
                            long new_total_gap = max_gap_cut - deficit;
                            gap = new_total_gap / (long)(vis_n - 1U);
                            deficit = 0L;
                        }
                    }

                    /* Pass 3: compress remaining floors down toward 1px each. */
                    if (deficit > 0L) {
                        long hard_slack = 0L;
                        for (Cardinal j = 0; j < vis_n; ++j) {
                            long floor1 = 1L + 2L * (long)bws[j];
                            if (main_alloc[j] > floor1)
                                hard_slack += (main_alloc[j] - floor1);
                        }
                        if (hard_slack > 0L) {
                            long to_cut = MIN(deficit, hard_slack);
                            long taken = 0L;
                            for (Cardinal j = 0; j < vis_n; ++j) {
                                long floor1 = 1L + 2L * (long)bws[j];
                                long slack = MAX(0L, main_alloc[j] - floor1);
                                long cut = (to_cut * slack) / hard_slack;
                                main_alloc[j] -= cut;
                                taken += cut;
                            }
                            to_cut -= taken;
                            for (Cardinal j = 0; j < vis_n && to_cut > 0L; ++j) {
                                long floor1 = 1L + 2L * (long)bws[j];
                                if (main_alloc[j] > floor1) {
                                    main_alloc[j] -= 1L;
                                    to_cut -= 1L;
                                }
                            }
                        }
                    }
                }
            }

            /* Cross-axis sizing per child. */
            for (Cardinal j = 0; j < vis_n; ++j) {
                long csize;
                if (caligns[j] == XmSTACK_CROSS_STRETCH) {
                    csize = avail_cross;
                    if (csize < cross_min[j]) csize = cross_min[j];
                    if (csize > cross_max[j]) csize = cross_max[j];
                    if (csize > avail_cross &&
                        sl->stack.overflow_policy == XmSTACK_OVERFLOW_SHRINK)
                        csize = avail_cross;
                } else {
                    csize = cross_pref[j];
                    if (sl->stack.overflow_policy == XmSTACK_OVERFLOW_SHRINK &&
                        csize > avail_cross)
                        csize = avail_cross;
                }
                if (csize < 1L + 2L * (long)bws[j])
                    csize = 1L + 2L * (long)bws[j];
                cross_alloc[j] = csize;
            }

            /* Main-axis positioning with alignment & RTL support. */
            {
                long used_main = 0L;
                long lead_offset = 0L;
                long step_gap = gap;
                long gap_rem = 0L;
                long surplus;

                for (Cardinal j = 0; j < vis_n; ++j)
                    used_main += main_alloc[j];
                used_main += (long)(vis_n - 1U) * gap;
                surplus = MAX(0L, avail_main - used_main);

                switch (sl->stack.main_alignment) {
                case XmSTACK_ALIGN_CENTER:
                    lead_offset = surplus / 2L;
                    break;
                case XmSTACK_ALIGN_END:
                    lead_offset = surplus;
                    break;
                case XmSTACK_ALIGN_SPACE_BETWEEN:
                    if (vis_n > 1U) {
                        step_gap = gap + surplus / (long)(vis_n - 1U);
                        gap_rem = surplus % (long)(vis_n - 1U);
                    }
                    break;
                case XmSTACK_ALIGN_SPACE_AROUND:
                    if (vis_n > 0U) {
                        long unit = surplus / (long)vis_n;
                        long rem = surplus % (long)vis_n;
                        lead_offset = unit / 2L;
                        step_gap = gap + unit;
                        gap_rem = rem;
                    }
                    break;
                case XmSTACK_ALIGN_SPACE_EVENLY:
                    if (vis_n > 0U) {
                        long slots = (long)vis_n + 1L;
                        long unit = surplus / slots;
                        long rem = surplus % slots;
                        lead_offset = unit + (rem > 0L ? 1L : 0L);
                        step_gap = gap + unit;
                        gap_rem = (rem > 1L) ? (rem - 1L) : 0L;
                    }
                    break;
                case XmSTACK_ALIGN_START:
                default:
                    lead_offset = 0L;
                    break;
                }

                {
                    long cursor = lead_offset;
                    for (Cardinal j = 0; j < vis_n; ++j) {
                        Cardinal ci = vis_idx[j];
                        long bw2 = 2L * (long)bws[j];
                        long m_sz = main_alloc[j];
                        long c_sz = cross_alloc[j];
                        long c_off = 0L;
                        long px, py, w_inner, h_inner;

                        switch (caligns[j]) {
                        case XmSTACK_CROSS_CENTER:
                            c_off = (avail_cross - c_sz) / 2L;
                            break;
                        case XmSTACK_CROSS_END:
                            c_off = avail_cross - c_sz;
                            break;
                        case XmSTACK_CROSS_START:
                        case XmSTACK_CROSS_STRETCH:
                        default:
                            c_off = 0L;
                            break;
                        }

                        if (horiz) {
                            if (rtl)
                                px = eff_pad_x + inner_w - cursor - m_sz;
                            else
                                px = eff_pad_x + cursor;
                            py = eff_pad_y + c_off;
                            w_inner = MAX(1L, m_sz - bw2);
                            h_inner = MAX(1L, c_sz - bw2);
                        } else {
                            if (rtl && caligns[j] == XmSTACK_CROSS_START)
                                px = eff_pad_x + (inner_w - c_sz);
                            else if (rtl && caligns[j] == XmSTACK_CROSS_END)
                                px = eff_pad_x;
                            else
                                px = eff_pad_x + c_off;
                            py = eff_pad_y + cursor;
                            w_inner = MAX(1L, c_sz - bw2);
                            h_inner = MAX(1L, m_sz - bw2);
                        }

                        out_rects[ci].x = clamp_pos(px);
                        out_rects[ci].y = clamp_pos(py);
                        out_rects[ci].width = clamp_dim(w_inner);
                        out_rects[ci].height = clamp_dim(h_inner);
                        out_rects[ci].border_width = bws[j];
                        out_rects[ci].visible = True;

                        cursor += m_sz + step_gap + ((long)j < gap_rem ? 1L : 0L);
                    }
                }
            }
        }
    }

cleanup:
    XtFree((char *)vis_idx);
    XtFree((char *)main_pref);
    XtFree((char *)cross_pref);
    XtFree((char *)main_min);
    XtFree((char *)main_max);
    XtFree((char *)cross_min);
    XtFree((char *)cross_max);
    XtFree((char *)main_alloc);
    XtFree((char *)cross_alloc);
    XtFree((char *)bws);
    XtFree((char *)weights);
    XtFree((char *)caligns);
    XtFree((char *)frozen);
    return total;
}

static Boolean apply_rects(XmStackLayoutWidget sl, const StackRect *rects,
                           Cardinal count)
{
    Widget focused = XtIsRealized((Widget)sl) ? XmGetFocusWidget((Widget)sl) : NULL;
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

static void relayout_now(XmStackLayoutWidget sl, Boolean negotiate_parent)
{
    Cardinal total;
    StackRect *rects = NULL;
    Dimension nat_w = 1, nat_h = 1;
    Cardinal vis_count = 0;
    Boolean hidden_focused = False;

    if (!sl || sl->core.being_destroyed || sl->stack.initializing ||
        sl->stack.laying_out)
        return;

    sl->stack.laying_out = True;
    total = sl->composite.num_children;
    if (total > 0)
        rects = (StackRect *)XtCalloc(total, sizeof(*rects));

    if (negotiate_parent && (sl->stack.automatic_width || sl->stack.automatic_height)) {
        solve_stack(sl, sl->core.width, sl->core.height, False, False,
                    NULL, NULL, NULL, &nat_w, &nat_h, &vis_count);
        {
            Dimension want_w = sl->stack.automatic_width ? nat_w : sl->core.width;
            Dimension want_h = sl->stack.automatic_height ? nat_h : sl->core.height;
            if (want_w != sl->core.width || want_h != sl->core.height) {
                XtWidgetGeometry req = {0}, rep = {0};
                req.request_mode = CWWidth | CWHeight;
                req.width = want_w;
                req.height = want_h;
                if (XtMakeGeometryRequest((Widget)sl, &req, &rep) == XtGeometryAlmost) {
                    if (rep.request_mode & CWWidth)
                        req.width = rep.width;
                    if (rep.request_mode & CWHeight)
                        req.height = rep.height;
                    (void)XtMakeGeometryRequest((Widget)sl, &req, NULL);
                }
            }
        }
    }

    if (total == 0 || rects != NULL) {
        solve_stack(sl, sl->core.width, sl->core.height, True, True,
                    NULL, NULL, rects, &nat_w, &nat_h, &vis_count);
        sl->stack.visible_count = vis_count;
        if (rects != NULL)
            hidden_focused = apply_rects(sl, rects, total);
    }

    XtFree((char *)rects);
    sl->stack.laying_out = False;
    if (hidden_focused && !sl->core.being_destroyed)
        XmeNavigChangeManaged((Widget)sl);
}

static Boolean layout_work_proc(XtPointer closure)
{
    XmStackLayoutWidget sl = (XmStackLayoutWidget)closure;
    sl->stack.layout_work = 0;
    if (!sl->core.being_destroyed)
        relayout_now(sl, True);
    return True;
}

static void schedule_layout(XmStackLayoutWidget sl)
{
    if (!sl || sl->core.being_destroyed || sl->stack.initializing ||
        sl->stack.layout_work)
        return;
    sl->stack.layout_work = XtAppAddWorkProc(
        XtWidgetToApplicationContext((Widget)sl), layout_work_proc, sl);
}

static void Initialize(Widget request, Widget widget, ArgList args,
                       Cardinal *num_args)
{
    XmStackLayoutWidget sl = (XmStackLayoutWidget)widget;
    Dimension nat_w = 1, nat_h = 1;
    Cardinal vis = 0;
    (void)args;
    (void)num_args;

    sl->stack.initializing = True;
    sl->stack.laying_out = False;
    sl->stack.processing_constraints = False;
    sl->stack.layout_work = 0;
    sl->stack.visible_count = 0;
    sl->stack.automatic_width = (request->core.width == 0);
    sl->stack.automatic_height = (request->core.height == 0);
    sl->stack.orientation = normalize_orientation(sl->stack.orientation);
    sl->stack.main_alignment = normalize_main_align(sl->stack.main_alignment);
    sl->stack.cross_alignment = normalize_cross_align(sl->stack.cross_alignment, False);
    sl->stack.overflow_policy = normalize_overflow(sl->stack.overflow_policy);

    solve_stack(sl, sl->core.width, sl->core.height, False, False,
                NULL, NULL, NULL, &nat_w, &nat_h, &vis);
    if (sl->stack.automatic_width)
        sl->core.width = nat_w;
    if (sl->stack.automatic_height)
        sl->core.height = nat_h;
    sl->stack.initializing = False;
}

static void Destroy(Widget widget)
{
    XmStackLayoutWidget sl = (XmStackLayoutWidget)widget;
    if (sl->stack.layout_work) {
        XtRemoveWorkProc(sl->stack.layout_work);
        sl->stack.layout_work = 0;
    }
}

static void Resize(Widget widget)
{
    relayout_now((XmStackLayoutWidget)widget, False);
}

static void Redisplay(Widget widget, XEvent *event, Region region)
{
    XmStackLayoutWidget sl = (XmStackLayoutWidget)widget;
    XmeRedisplayGadgets(widget, event, region);
    if (XtIsRealized(widget) && !sl->core.being_destroyed &&
        sl->manager.shadow_thickness > 0 && sl->core.width > 0 &&
        sl->core.height > 0) {
        XmeDrawShadows(XtDisplay(widget), XtWindow(widget),
                       sl->manager.top_shadow_GC, sl->manager.bottom_shadow_GC,
                       0, 0, sl->core.width, sl->core.height,
                       sl->manager.shadow_thickness, XmSHADOW_OUT);
    }
}

static void ChangeManaged(Widget widget)
{
    XmStackLayoutWidget sl = (XmStackLayoutWidget)widget;
    if (!sl->stack.initializing && !sl->stack.laying_out && !sl->core.being_destroyed) {
        relayout_now(sl, True);
        XmeNavigChangeManaged(widget);
    }
}

static Boolean SetValues(Widget old_w, Widget req_w, Widget new_w,
                         ArgList args, Cardinal *num_args)
{
    XmStackLayoutWidget old = (XmStackLayoutWidget)old_w;
    XmStackLayoutWidget sl = (XmStackLayoutWidget)new_w;
    Boolean layout_changed = False;
    Boolean redraw = False;
    (void)req_w;

    if (args && num_args) {
        for (Cardinal i = 0; i < *num_args; ++i) {
            if (!args[i].name)
                continue;
            if (!strcmp(args[i].name, XmNwidth))
                sl->stack.automatic_width = ((Dimension)args[i].value == 0);
            else if (!strcmp(args[i].name, XmNheight))
                sl->stack.automatic_height = ((Dimension)args[i].value == 0);
        }
    }

    sl->stack.orientation = normalize_orientation(sl->stack.orientation);
    sl->stack.main_alignment = normalize_main_align(sl->stack.main_alignment);
    sl->stack.cross_alignment = normalize_cross_align(sl->stack.cross_alignment, False);
    sl->stack.overflow_policy = normalize_overflow(sl->stack.overflow_policy);

    if (old->stack.orientation != sl->stack.orientation ||
        old->stack.spacing != sl->stack.spacing ||
        old->stack.margin_width != sl->stack.margin_width ||
        old->stack.margin_height != sl->stack.margin_height ||
        old->stack.main_alignment != sl->stack.main_alignment ||
        old->stack.cross_alignment != sl->stack.cross_alignment ||
        old->stack.homogeneous != sl->stack.homogeneous ||
        old->stack.overflow_policy != sl->stack.overflow_policy ||
        old->stack.automatic_width != sl->stack.automatic_width ||
        old->stack.automatic_height != sl->stack.automatic_height ||
        old->core.width != sl->core.width ||
        old->core.height != sl->core.height ||
        sl->core.width == 0 || sl->core.height == 0 ||
        old->manager.shadow_thickness != sl->manager.shadow_thickness ||
        old->manager.string_direction != sl->manager.string_direction) {
        layout_changed = True;
    }

    if (old->manager.shadow_thickness != sl->manager.shadow_thickness)
        redraw = True;

    if (layout_changed) {
        Dimension nat_w = 1, nat_h = 1;
        Cardinal vis = 0;
        solve_stack(sl, sl->core.width, sl->core.height, False, False,
                    NULL, NULL, NULL, &nat_w, &nat_h, &vis);
        if (sl->stack.automatic_width)
            sl->core.width = nat_w;
        if (sl->stack.automatic_height)
            sl->core.height = nat_h;
        if (sl->core.width == old->core.width && sl->core.height == old->core.height)
            relayout_now(sl, False);
        else
            schedule_layout(sl);
    }

    return redraw;
}

static XtGeometryResult GeometryManager(Widget child, XtWidgetGeometry *request,
                                        XtWidgetGeometry *reply)
{
    XmStackLayoutWidget sl = (XmStackLayoutWidget)XtParent(child);
    Boolean query_only = (request->request_mode & XtCWQueryOnly) != 0;
    Cardinal total;
    StackRect *rects = NULL;
    Dimension nat_w = 1, nat_h = 1;
    Cardinal vis = 0;
    Cardinal child_idx;
    XtGeometryResult result = XtGeometryNo;

    if (!sl || sl->core.being_destroyed || sl->stack.laying_out)
        return XtGeometryNo;
    if (sl->stack.processing_constraints) {
        sl->stack.processing_constraints = False;
        relayout_now(sl, True);
        return XtGeometryNo;
    }
    if ((request->request_mode & (CWX | CWY | CWSibling | CWStackMode)) &&
        !(request->request_mode & (CWWidth | CWHeight | CWBorderWidth)))
        return XtGeometryNo;
    if (!(request->request_mode & (CWWidth | CWHeight | CWBorderWidth)))
        return XtGeometryNo;

    total = sl->composite.num_children;
    child_idx = total;
    for (Cardinal i = 0; i < total; ++i) {
        if (sl->composite.children[i] == child) {
            child_idx = i;
            break;
        }
    }
    if (child_idx == total)
        return XtGeometryNo;

    rects = (StackRect *)XtCalloc(total, sizeof(*rects));
    if (!rects)
        return XtGeometryNo;

    sl->stack.laying_out = True;
    solve_stack(sl, sl->core.width, sl->core.height, False, False,
                child, request, NULL, &nat_w, &nat_h, &vis);

    {
        Dimension target_w = sl->core.width;
        Dimension target_h = sl->core.height;
        Boolean need_parent_resize = False;
        Boolean hidden_focused = False;

        if (sl->stack.automatic_width || sl->stack.automatic_height) {
            Dimension want_w = sl->stack.automatic_width ? nat_w : sl->core.width;
            Dimension want_h = sl->stack.automatic_height ? nat_h : sl->core.height;
            if (want_w != sl->core.width || want_h != sl->core.height) {
                XtWidgetGeometry preq = {0}, prep = {0};
                XtGeometryResult pres;
                preq.request_mode = CWWidth | CWHeight | XtCWQueryOnly;
                preq.width = want_w;
                preq.height = want_h;
                pres = XtMakeGeometryRequest((Widget)sl, &preq, &prep);
                if (pres == XtGeometryYes) {
                    target_w = want_w;
                    target_h = want_h;
                    need_parent_resize = True;
                } else if (pres == XtGeometryAlmost) {
                    target_w = (prep.request_mode & CWWidth) ? prep.width : sl->core.width;
                    target_h = (prep.request_mode & CWHeight) ? prep.height : sl->core.height;
                    need_parent_resize = (target_w != sl->core.width || target_h != sl->core.height);
                }
            }
        }

        solve_stack(sl, target_w, target_h, True, True,
                    child, request, rects, &nat_w, &nat_h, &vis);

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
                        pres = XtMakeGeometryRequest((Widget)sl, &preq, &prep);
                        if (pres == XtGeometryAlmost) {
                            if (prep.request_mode & CWWidth) preq.width = prep.width;
                            if (prep.request_mode & CWHeight) preq.height = prep.height;
                            (void)XtMakeGeometryRequest((Widget)sl, &preq, NULL);
                        }
                        if (sl->core.width != target_w || sl->core.height != target_h) {
                            solve_stack(sl, sl->core.width, sl->core.height, True, True,
                                        child, request, rects, &nat_w, &nat_h, &vis);
                        }
                    }
                    sl->stack.visible_count = vis;
                    hidden_focused = apply_rects(sl, rects, total);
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
        sl->stack.laying_out = False;
        if (hidden_focused && !sl->core.being_destroyed)
            XmeNavigChangeManaged((Widget)sl);
        return result;
    }
}

static XtGeometryResult QueryGeometry(Widget widget, XtWidgetGeometry *request,
                                      XtWidgetGeometry *reply)
{
    XmStackLayoutWidget sl = (XmStackLayoutWidget)widget;
    Dimension nat_w = 1, nat_h = 1;
    Cardinal vis = 0;

    solve_stack(sl, sl->core.width, sl->core.height, False, False,
                NULL, NULL, NULL, &nat_w, &nat_h, &vis);
    reply->request_mode = CWWidth | CWHeight;
    reply->width = sl->stack.automatic_width ? nat_w : sl->core.width;
    reply->height = sl->stack.automatic_height ? nat_h : sl->core.height;
    return XmeReplyToQueryGeometry(widget, request, reply);
}

static void ConstraintInitialize(Widget request, Widget new_w, ArgList args,
                                 Cardinal *num_args)
{
    XmStackLayoutConstraintPart *c = SL_CONSTR(new_w);
    (void)args;
    (void)num_args;
    if (c->weight < 0)
        c->weight = 0;
    c->cross_alignment = normalize_cross_align(c->cross_alignment, True);
    c->explicit_width = request->core.width;
    c->explicit_height = request->core.height;
}

static void ConstraintDestroy(Widget child)
{
    Widget parent = XtParent(child);
    if (parent && XmIsStackLayout(parent) && !parent->core.being_destroyed)
        schedule_layout((XmStackLayoutWidget)parent);
}

static Boolean ConstraintSetValues(Widget old_w, Widget req_w, Widget new_w,
                                   ArgList args, Cardinal *num_args)
{
    XmStackLayoutWidget sl = (XmStackLayoutWidget)XtParent(new_w);
    XmStackLayoutConstraintPart *old_c = SL_CONSTR(old_w);
    XmStackLayoutConstraintPart *new_c = SL_CONSTR(new_w);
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

    if (new_c->weight < 0)
        new_c->weight = 0;
    new_c->cross_alignment = normalize_cross_align(new_c->cross_alignment, True);

    if (old_c->visible != new_c->visible ||
        old_c->expand != new_c->expand ||
        old_c->weight != new_c->weight ||
        old_c->cross_alignment != new_c->cross_alignment ||
        old_c->min_width != new_c->min_width ||
        old_c->min_height != new_c->min_height ||
        old_c->max_width != new_c->max_width ||
        old_c->max_height != new_c->max_height) {
        changed = True;
    }

    if (changed && sl && !sl->core.being_destroyed && !sl->stack.initializing) {
        if (XtIsManaged(new_w)) {
            sl->stack.processing_constraints = True;
            if (new_w->core.x == old_w->core.x) {
                if (new_w->core.x < SHRT_MAX)
                    new_w->core.x++;
                else
                    new_w->core.x--;
            }
        } else {
            schedule_layout(sl);
        }
    }
    return False;
}

void _XmStackLayoutRefreshGeometry(Widget widget)
{
    if (widget && XmIsStackLayout(widget) && !widget->core.being_destroyed)
        relayout_now((XmStackLayoutWidget)widget, True);
}

Cardinal XmStackLayoutGetVisibleChildCount(Widget stack)
{
    XmStackLayoutWidget sl;
    Cardinal count = 0;
    if (!stack || !XmIsStackLayout(stack) || stack->core.being_destroyed)
        return 0;
    sl = (XmStackLayoutWidget)stack;
    for (Cardinal i = 0; i < sl->composite.num_children; ++i) {
        Widget ch = sl->composite.children[i];
        if (is_layout_child(ch) && SL_CONSTR(ch)->visible)
            ++count;
    }
    return count;
}

Boolean XmStackLayoutSetChildVisible(Widget stack, Widget child, Boolean visible)
{
    if (!stack || !XmIsStackLayout(stack) || stack->core.being_destroyed ||
        !child || child->core.being_destroyed || XtParent(child) != stack ||
        !child->core.constraints)
        return False;
    XtVaSetValues(child, XmNstackVisible, visible ? True : False, NULL);
    relayout_now((XmStackLayoutWidget)stack, True);
    return True;
}

Boolean XmStackLayoutIsChildVisible(Widget stack, Widget child)
{
    if (!stack || !XmIsStackLayout(stack) || stack->core.being_destroyed ||
        !child || child->core.being_destroyed || XtParent(child) != stack ||
        !child->core.constraints)
        return False;
    return is_layout_child(child) && SL_CONSTR(child)->visible;
}

void XmStackLayoutRelayout(Widget stack)
{
    if (stack && XmIsStackLayout(stack) && !stack->core.being_destroyed)
        relayout_now((XmStackLayoutWidget)stack, True);
}

Widget XmCreateStackLayout(Widget parent, char *name, ArgList args,
                           Cardinal arg_count)
{
    return XtCreateWidget(name, xmStackLayoutWidgetClass, parent, args, arg_count);
}

Widget XmVaCreateStackLayout(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmStackLayoutWidgetClass, parent, False,
                               var, count);
    va_end(var);
    return widget;
}

Widget XmVaCreateManagedStackLayout(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmStackLayoutWidgetClass, parent, True,
                               var, count);
    va_end(var);
    return widget;
}
