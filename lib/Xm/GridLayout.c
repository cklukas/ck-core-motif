/* Additive WP-32 XmGridLayout explicit rows-and-columns manager. */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <limits.h>
#include <stdint.h>
#include <string.h>
#include <X11/IntrinsicP.h>
#include <Xm/DrawP.h>
#include <Xm/GridLayoutP.h>
#include <Xm/VaSimpleP.h>
#include <Xm/XmP.h>
#include "XmI.h"

#define GL_CONSTR(w) (&((XmGridLayoutConstraintPtr)((w)->core.constraints))->grid)

typedef struct {
    Widget child;
    Position x;
    Position y;
    Dimension width;
    Dimension height;
    Dimension border_width;
    int row;
    int column;
    int row_span;
    int column_span;
    Boolean visible;
} GridRect;

typedef struct {
    unsigned char mode;
    long weight;
    long min_sz;
    long max_sz;
    long size;
    Boolean has_item;
} TrackState;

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
static void relayout_now(XmGridLayoutWidget, Boolean);

#define Offset(field) XtOffsetOf(XmGridLayoutRec, field)
static XtResource resources[] = {
    {XmNgridColumns, XmCGridColumns, XmRInt, sizeof(int),
     Offset(grid.columns), XmRImmediate, (XtPointer)2},
    {XmNgridRows, XmCGridRows, XmRInt, sizeof(int),
     Offset(grid.rows), XmRImmediate, (XtPointer)0},
    {XmNgridColumnGap, XmCGridColumnGap, XmRHorizontalDimension,
     sizeof(Dimension), Offset(grid.column_gap), XmRImmediate, (XtPointer)8},
    {XmNgridRowGap, XmCGridRowGap, XmRVerticalDimension,
     sizeof(Dimension), Offset(grid.row_gap), XmRImmediate, (XtPointer)8},
    {XmNgridAutoFlow, XmCGridAutoFlow, XmRUnsignedChar, sizeof(unsigned char),
     Offset(grid.auto_flow), XmRImmediate, (XtPointer)XmGRID_AUTO_FLOW_ROW},
    {XmNgridHomogeneousColumns, XmCGridHomogeneousColumns, XmRBoolean,
     sizeof(Boolean), Offset(grid.homogeneous_columns), XmRImmediate,
     (XtPointer)False},
    {XmNgridHomogeneousRows, XmCGridHomogeneousRows, XmRBoolean,
     sizeof(Boolean), Offset(grid.homogeneous_rows), XmRImmediate,
     (XtPointer)False},
    {XmNmarginWidth, XmCMarginWidth, XmRHorizontalDimension, sizeof(Dimension),
     Offset(grid.margin_width), XmRImmediate, (XtPointer)8},
    {XmNmarginHeight, XmCMarginHeight, XmRVerticalDimension, sizeof(Dimension),
     Offset(grid.margin_height), XmRImmediate, (XtPointer)8},
    {XmNtraversalOn, XmCTraversalOn, XmRBoolean, sizeof(Boolean),
     Offset(manager.traversal_on), XmRImmediate, (XtPointer)True},
    {XmNshadowThickness, XmCShadowThickness, XmRHorizontalDimension,
     sizeof(Dimension), Offset(manager.shadow_thickness), XmRImmediate,
     (XtPointer)0}
};

static XmSyntheticResource synthetic_resources[] = {
    {XmNgridColumnGap, sizeof(Dimension), Offset(grid.column_gap),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNgridRowGap, sizeof(Dimension), Offset(grid.row_gap),
     XmeFromVerticalPixels, XmeToVerticalPixels},
    {XmNmarginWidth, sizeof(Dimension), Offset(grid.margin_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNmarginHeight, sizeof(Dimension), Offset(grid.margin_height),
     XmeFromVerticalPixels, XmeToVerticalPixels}
};

#define COffset(field) XtOffsetOf(XmGridLayoutConstraintRec, grid.field)
static XtResource constraint_resources[] = {
    {XmNgridRow, XmCGridRow, XmRInt, sizeof(int),
     COffset(row), XmRImmediate, (XtPointer)(intptr_t)XmGRID_AUTO},
    {XmNgridColumn, XmCGridColumn, XmRInt, sizeof(int),
     COffset(column), XmRImmediate, (XtPointer)(intptr_t)XmGRID_AUTO},
    {XmNgridRowSpan, XmCGridRowSpan, XmRInt, sizeof(int),
     COffset(row_span), XmRImmediate, (XtPointer)1},
    {XmNgridColumnSpan, XmCGridColumnSpan, XmRInt, sizeof(int),
     COffset(column_span), XmRImmediate, (XtPointer)1},
    {XmNgridHorizontalAlignment, XmCGridHorizontalAlignment, XmRUnsignedChar,
     sizeof(unsigned char), COffset(horizontal_alignment), XmRImmediate,
     (XtPointer)XmGRID_ALIGN_STRETCH},
    {XmNgridVerticalAlignment, XmCGridVerticalAlignment, XmRUnsignedChar,
     sizeof(unsigned char), COffset(vertical_alignment), XmRImmediate,
     (XtPointer)XmGRID_ALIGN_STRETCH},
    {XmNgridVisible, XmCGridVisible, XmRBoolean, sizeof(Boolean),
     COffset(visible), XmRImmediate, (XtPointer)True},
    {XmNgridMinWidth, XmCGridMinWidth, XmRHorizontalDimension,
     sizeof(Dimension), COffset(min_width), XmRImmediate, (XtPointer)0},
    {XmNgridMinHeight, XmCGridMinHeight, XmRVerticalDimension,
     sizeof(Dimension), COffset(min_height), XmRImmediate, (XtPointer)0},
    {XmNgridMaxWidth, XmCGridMaxWidth, XmRHorizontalDimension,
     sizeof(Dimension), COffset(max_width), XmRImmediate, (XtPointer)0},
    {XmNgridMaxHeight, XmCGridMaxHeight, XmRVerticalDimension,
     sizeof(Dimension), COffset(max_height), XmRImmediate, (XtPointer)0}
};

static XmSyntheticResource constraint_synthetic_resources[] = {
    {XmNgridMinWidth, sizeof(Dimension), COffset(min_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNgridMinHeight, sizeof(Dimension), COffset(min_height),
     XmeFromVerticalPixels, XmeToVerticalPixels},
    {XmNgridMaxWidth, sizeof(Dimension), COffset(max_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNgridMaxHeight, sizeof(Dimension), COffset(max_height),
     XmeFromVerticalPixels, XmeToVerticalPixels}
};

externaldef(xmgridlayoutclassrec) XmGridLayoutClassRec xmGridLayoutClassRec = {
    {.superclass = (WidgetClass)&xmManagerClassRec,
     .class_name = "XmGridLayout",
     .widget_size = sizeof(XmGridLayoutRec),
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
     .constraint_size = sizeof(XmGridLayoutConstraintRec),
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

externaldef(xmgridlayoutwidgetclass) WidgetClass xmGridLayoutWidgetClass =
    (WidgetClass)&xmGridLayoutClassRec;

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

static int clamp_track_count(int v, int min_v)
{
    if (v < min_v)
        return min_v;
    if (v > XmGRID_MAX_TRACKS)
        return XmGRID_MAX_TRACKS;
    return v;
}

static int normalize_index(int v)
{
    if (v < 0)
        return XmGRID_AUTO;
    if (v >= XmGRID_MAX_TRACKS)
        return XmGRID_MAX_TRACKS - 1;
    return v;
}

static int normalize_span(int v)
{
    if (v < 1)
        return 1;
    if (v > XmGRID_MAX_TRACKS)
        return XmGRID_MAX_TRACKS;
    return v;
}

static unsigned char normalize_align(unsigned char a)
{
    return (a <= XmGRID_ALIGN_STRETCH) ? a : XmGRID_ALIGN_STRETCH;
}

static unsigned char normalize_flow(unsigned char f)
{
    return (f == XmGRID_AUTO_FLOW_COLUMN) ? XmGRID_AUTO_FLOW_COLUMN
                                          : XmGRID_AUTO_FLOW_ROW;
}

static Boolean is_rtl(XmGridLayoutWidget gl)
{
    return XmDirectionMatch(_XmGetLayoutDirection((Widget)gl), XmRIGHT_TO_LEFT);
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
    XmGridLayoutConstraintPart *c = GL_CONSTR(child);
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

static void init_track(TrackState *t, const XmGridTrackSpec *specs,
                       Cardinal num_specs, Cardinal idx)
{
    if (specs && idx < num_specs) {
        unsigned char m = specs[idx].mode;
        if (m > XmGRID_TRACK_FLEX)
            m = XmGRID_TRACK_AUTO;
        t->mode = m;
        t->min_sz = (long)specs[idx].min_size;
        t->max_sz = (specs[idx].max_size > 0) ? (long)specs[idx].max_size
                                              : (long)SHRT_MAX;
        if (t->max_sz < t->min_sz)
            t->max_sz = t->min_sz;
        if (m == XmGRID_TRACK_FIXED) {
            long v = (long)specs[idx].value;
            if (v < t->min_sz) v = t->min_sz;
            if (v > t->max_sz) v = t->max_sz;
            t->size = v;
            t->weight = 0;
        } else if (m == XmGRID_TRACK_FLEX) {
            t->size = t->min_sz;
            t->weight = (specs[idx].value > 0) ? (long)specs[idx].value : 1L;
        } else {
            t->size = t->min_sz;
            t->weight = 0;
        }
    } else {
        t->mode = XmGRID_TRACK_AUTO;
        t->weight = 0;
        t->min_sz = 0;
        t->max_sz = (long)SHRT_MAX;
        t->size = 0;
    }
    t->has_item = False;
}

static Boolean rect_free(const unsigned char *occ, int rows, int cols,
                         int r, int c, int rs, int cs)
{
    for (int rr = r; rr < r + rs; ++rr) {
        if (rr >= rows)
            continue;
        for (int cc = c; cc < c + cs; ++cc) {
            if (cc >= cols)
                continue;
            if (occ[rr * cols + cc])
                return False;
        }
    }
    return True;
}

static void mark_rect(unsigned char **occ_ptr, int *occ_rows, int *occ_cols,
                      int r, int c, int rs, int cs)
{
    int need_r = MIN(XmGRID_MAX_TRACKS, MAX(*occ_rows, r + rs));
    int need_c = MIN(XmGRID_MAX_TRACKS, MAX(*occ_cols, c + cs));
    if (need_r > *occ_rows || need_c > *occ_cols) {
        unsigned char *next = (unsigned char *)XtCalloc(
            (size_t)need_r * (size_t)need_c, 1);
        if (!next)
            return;
        if (*occ_ptr) {
            for (int rr = 0; rr < *occ_rows; ++rr) {
                memcpy(next + rr * need_c, *occ_ptr + rr * (*occ_cols),
                       (size_t)(*occ_cols));
            }
            XtFree((char *)*occ_ptr);
        }
        *occ_ptr = next;
        *occ_rows = need_r;
        *occ_cols = need_c;
    }
    if (!*occ_ptr)
        return;
    for (int rr = r; rr < MIN(*occ_rows, r + rs); ++rr) {
        for (int cc = c; cc < MIN(*occ_cols, c + cs); ++cc)
            (*occ_ptr)[rr * (*occ_cols) + cc] = 1;
    }
}

/* Shrink tracks of a given mode down to their floors to cover deficit. */
static void shrink_track_pass(TrackState *tracks, Cardinal n,
                              unsigned char mode_filter, Boolean ignore_mode,
                              Boolean to_one_px, long *deficit)
{
    Boolean *frozen;
    if (*deficit <= 0L || n == 0)
        return;
    frozen = (Boolean *)XtCalloc(n, sizeof(*frozen));
    if (!frozen)
        return;
    for (Cardinal i = 0; i < n; ++i) {
        long flr = to_one_px ? (tracks[i].has_item ? 1L : 0L)
                             : MAX(tracks[i].min_sz, tracks[i].has_item ? 1L : 0L);
        Boolean match = ignore_mode || (tracks[i].mode == mode_filter);
        frozen[i] = (!match || tracks[i].size <= flr);
    }
    for (Cardinal iter = 0; iter < n && *deficit > 0L; ++iter) {
        long slack_sum = 0L;
        Boolean floored_any = False;
        for (Cardinal i = 0; i < n; ++i) {
            if (!frozen[i]) {
                long flr = to_one_px ? (tracks[i].has_item ? 1L : 0L)
                                     : MAX(tracks[i].min_sz, tracks[i].has_item ? 1L : 0L);
                slack_sum += (tracks[i].size - flr);
            }
        }
        if (slack_sum <= 0L)
            break;
        if (*deficit >= slack_sum) {
            for (Cardinal i = 0; i < n; ++i) {
                if (!frozen[i]) {
                    long flr = to_one_px ? (tracks[i].has_item ? 1L : 0L)
                                         : MAX(tracks[i].min_sz, tracks[i].has_item ? 1L : 0L);
                    *deficit -= (tracks[i].size - flr);
                    tracks[i].size = flr;
                    frozen[i] = True;
                }
            }
            break;
        }
        {
            long pass_def = *deficit;
            for (Cardinal i = 0; i < n; ++i) {
                long flr, slack, cut;
                if (frozen[i])
                    continue;
                flr = to_one_px ? (tracks[i].has_item ? 1L : 0L)
                                : MAX(tracks[i].min_sz, tracks[i].has_item ? 1L : 0L);
                slack = tracks[i].size - flr;
                cut = (pass_def * slack) / slack_sum;
                if (cut >= slack) {
                    tracks[i].size = flr;
                    *deficit -= slack;
                    frozen[i] = True;
                    floored_any = True;
                }
            }
        }
        if (floored_any)
            continue;
        {
            long taken = 0L;
            for (Cardinal i = 0; i < n; ++i) {
                long flr, slack, cut;
                if (frozen[i])
                    continue;
                flr = to_one_px ? (tracks[i].has_item ? 1L : 0L)
                                : MAX(tracks[i].min_sz, tracks[i].has_item ? 1L : 0L);
                slack = tracks[i].size - flr;
                cut = (*deficit * slack) / slack_sum;
                tracks[i].size -= cut;
                taken += cut;
            }
            *deficit -= taken;
            for (Cardinal i = 0; i < n && *deficit > 0L; ++i) {
                long flr = to_one_px ? (tracks[i].has_item ? 1L : 0L)
                                     : MAX(tracks[i].min_sz, tracks[i].has_item ? 1L : 0L);
                if (!frozen[i] && tracks[i].size > flr) {
                    tracks[i].size -= 1L;
                    *deficit -= 1L;
                }
            }
            break;
        }
    }
    XtFree((char *)frozen);
}

static void distribute_axis(TrackState *tracks, Cardinal n, long avail,
                            Boolean homogeneous, long *gap_io)
{
    long total_tracks = 0L;
    long total_gaps;
    long free_space;

    if (n == 0)
        return;

    if (homogeneous) {
        long max_t = 0L;
        for (Cardinal i = 0; i < n; ++i) {
            if (tracks[i].size > max_t)
                max_t = tracks[i].size;
        }
        for (Cardinal i = 0; i < n; ++i) {
            long v = max_t;
            if (v < tracks[i].min_sz) v = tracks[i].min_sz;
            if (v > tracks[i].max_sz) v = tracks[i].max_sz;
            tracks[i].size = v;
        }
    }

    for (Cardinal i = 0; i < n; ++i)
        total_tracks += tracks[i].size;
    total_gaps = (long)(n - 1U) * (*gap_io);
    free_space = avail - (total_tracks + total_gaps);

    if (free_space > 0L) {
        Boolean *frozen = (Boolean *)XtCalloc(n, sizeof(*frozen));
        Boolean any_flex = False;
        if (!frozen)
            return;
        for (Cardinal i = 0; i < n; ++i) {
            if (tracks[i].mode == XmGRID_TRACK_FLEX && tracks[i].weight > 0)
                any_flex = True;
        }
        if (any_flex || homogeneous) {
            long rem = free_space;
            for (Cardinal i = 0; i < n; ++i) {
                long w = any_flex ? ((tracks[i].mode == XmGRID_TRACK_FLEX) ? tracks[i].weight : 0L)
                                  : 1L;
                frozen[i] = (w <= 0L || tracks[i].size >= tracks[i].max_sz);
            }
            for (Cardinal iter = 0; iter < n && rem > 0L; ++iter) {
                uint64_t wsum = 0;
                Boolean capped_any = False;
                for (Cardinal i = 0; i < n; ++i) {
                    if (!frozen[i])
                        wsum += any_flex ? (uint64_t)tracks[i].weight : 1ULL;
                }
                if (wsum == 0)
                    break;
                {
                    long pass_rem = rem;
                    for (Cardinal i = 0; i < n; ++i) {
                        uint64_t wt;
                        long share;
                        if (frozen[i])
                            continue;
                        wt = any_flex ? (uint64_t)tracks[i].weight : 1ULL;
                        share = mul_div_floor_u64(pass_rem, wt, wsum);
                        if (tracks[i].size + share >= tracks[i].max_sz) {
                            long delta = tracks[i].max_sz - tracks[i].size;
                            tracks[i].size = tracks[i].max_sz;
                            rem -= delta;
                            frozen[i] = True;
                            capped_any = True;
                        }
                    }
                }
                if (capped_any)
                    continue;
                {
                    long dist = 0L;
                    for (Cardinal i = 0; i < n; ++i) {
                        uint64_t wt;
                        long share;
                        if (frozen[i])
                            continue;
                        wt = any_flex ? (uint64_t)tracks[i].weight : 1ULL;
                        share = mul_div_floor_u64(rem, wt, wsum);
                        tracks[i].size += share;
                        dist += share;
                    }
                    rem -= dist;
                    for (Cardinal i = 0; i < n && rem > 0L; ++i) {
                        if (!frozen[i] && tracks[i].size < tracks[i].max_sz) {
                            tracks[i].size += 1L;
                            rem -= 1L;
                        }
                    }
                    break;
                }
            }
        }
        XtFree((char *)frozen);
    } else if (free_space < 0L) {
        /* Over-constrained deterministic shrink order:
         * 1. FLEX down to min -> 2. AUTO down to min -> 3. FIXED down to min ->
         * 4. Gaps down to 0 -> 5. All tracks down to 1px (for non-empty tracks). */
        long deficit = -free_space;
        shrink_track_pass(tracks, n, XmGRID_TRACK_FLEX, False, False, &deficit);
        shrink_track_pass(tracks, n, XmGRID_TRACK_AUTO, False, False, &deficit);
        shrink_track_pass(tracks, n, XmGRID_TRACK_FIXED, False, False, &deficit);
        if (deficit > 0L && n > 1U && *gap_io > 0L) {
            long max_gc = (long)(n - 1U) * (*gap_io);
            if (deficit >= max_gc) {
                deficit -= max_gc;
                *gap_io = 0L;
            } else {
                *gap_io = (max_gc - deficit) / (long)(n - 1U);
                deficit = 0L;
            }
        }
        shrink_track_pass(tracks, n, 0, True, True, &deficit);
    }
}

/* Pure side-effect-free grid solver. */
static Cardinal solve_grid(XmGridLayoutWidget gl, Dimension avail_w,
                           Dimension avail_h, Boolean use_avail_w,
                           Boolean use_avail_h, Widget req_child,
                           const XtWidgetGeometry *req_geom,
                           GridRect *out_rects, Dimension *nat_w_out,
                           Dimension *nat_h_out, Cardinal *cols_out,
                           Cardinal *rows_out)
{
    Cardinal total = gl->composite.num_children;
    Boolean rtl = is_rtl(gl);
    long shadow = (long)gl->manager.shadow_thickness;
    long pad_x = shadow + (long)gl->grid.margin_width;
    long pad_y = shadow + (long)gl->grid.margin_height;
    long col_gap = (long)gl->grid.column_gap;
    long row_gap = (long)gl->grid.row_gap;
    int explicit_cols = clamp_track_count(
        MAX(gl->grid.columns, (int)gl->grid.num_col_tracks), 1);
    int explicit_rows = clamp_track_count(
        MAX(gl->grid.rows, (int)gl->grid.num_row_tracks), 0);
    Cardinal vis_n = 0;

    Cardinal *vis_idx = NULL;
    int *p_row = NULL, *p_col = NULL, *p_rspan = NULL, *p_cspan = NULL;
    long *pref_w = NULL, *pref_h = NULL;
    Dimension *bws = NULL;
    unsigned char *occ = NULL;
    int occ_rows = MAX(1, explicit_rows);
    int occ_cols = MAX(1, explicit_cols);
    TrackState *cols = NULL, *rows = NULL;
    long *col_pos = NULL, *row_pos = NULL;
    Cardinal n_cols, n_rows;

    if (out_rects) {
        for (Cardinal i = 0; i < total; ++i) {
            Widget ch = gl->composite.children[i];
            out_rects[i].child = ch;
            out_rects[i].x = ch ? ch->core.x : 0;
            out_rects[i].y = ch ? ch->core.y : 0;
            out_rects[i].width = ch ? ch->core.width : 1;
            out_rects[i].height = ch ? ch->core.height : 1;
            out_rects[i].border_width = ch ? ch->core.border_width : 0;
            out_rects[i].row = XmGRID_AUTO;
            out_rects[i].column = XmGRID_AUTO;
            out_rects[i].row_span = 1;
            out_rects[i].column_span = 1;
            out_rects[i].visible = False;
        }
    }

    for (Cardinal i = 0; i < total; ++i) {
        Widget ch = gl->composite.children[i];
        if (is_layout_child(ch) && GL_CONSTR(ch)->visible)
            ++vis_n;
    }

    if (vis_n == 0) {
        n_cols = (Cardinal)explicit_cols;
        n_rows = (Cardinal)explicit_rows;
        cols = n_cols ? (TrackState *)XtCalloc(n_cols, sizeof(*cols)) : NULL;
        rows = n_rows ? (TrackState *)XtCalloc(n_rows, sizeof(*rows)) : NULL;
        {
            long tw = 0L, th = 0L;
            if (cols) {
                for (Cardinal i = 0; i < n_cols; ++i) {
                    init_track(&cols[i], gl->grid.col_tracks, gl->grid.num_col_tracks, i);
                    tw += cols[i].size;
                }
                if (n_cols > 1U && tw > 0L)
                    tw += (long)(n_cols - 1U) * col_gap;
            }
            if (rows) {
                for (Cardinal i = 0; i < n_rows; ++i) {
                    init_track(&rows[i], gl->grid.row_tracks, gl->grid.num_row_tracks, i);
                    th += rows[i].size;
                }
                if (n_rows > 1U && th > 0L)
                    th += (long)(n_rows - 1U) * row_gap;
            }
            *nat_w_out = clamp_dim(MAX(1L, tw + 2L * pad_x));
            *nat_h_out = clamp_dim(MAX(1L, th + 2L * pad_y));
        }
        if (cols_out) *cols_out = n_cols;
        if (rows_out) *rows_out = n_rows;
        XtFree((char *)cols);
        XtFree((char *)rows);
        return total;
    }

    vis_idx = (Cardinal *)XtCalloc(vis_n, sizeof(*vis_idx));
    p_row = (int *)XtCalloc(vis_n, sizeof(*p_row));
    p_col = (int *)XtCalloc(vis_n, sizeof(*p_col));
    p_rspan = (int *)XtCalloc(vis_n, sizeof(*p_rspan));
    p_cspan = (int *)XtCalloc(vis_n, sizeof(*p_cspan));
    pref_w = (long *)XtCalloc(vis_n, sizeof(*pref_w));
    pref_h = (long *)XtCalloc(vis_n, sizeof(*pref_h));
    bws = (Dimension *)XtCalloc(vis_n, sizeof(*bws));
    occ = (unsigned char *)XtCalloc((size_t)occ_rows * (size_t)occ_cols, 1);

    if (!vis_idx || !p_row || !p_col || !p_rspan || !p_cspan ||
        !pref_w || !pref_h || !bws || !occ) {
        *nat_w_out = clamp_dim(MAX(1L, 2L * pad_x));
        *nat_h_out = clamp_dim(MAX(1L, 2L * pad_y));
        if (cols_out) *cols_out = (Cardinal)explicit_cols;
        if (rows_out) *rows_out = (Cardinal)explicit_rows;
        goto cleanup;
    }

    /* Gather visible children and validate constraints. */
    {
        Cardinal k = 0;
        for (Cardinal i = 0; i < total; ++i) {
            Widget ch = gl->composite.children[i];
            XmGridLayoutConstraintPart *c;
            long pw = 1, ph = 1;
            Dimension bw = 0;

            if (!is_layout_child(ch) || !GL_CONSTR(ch)->visible)
                continue;
            c = GL_CONSTR(ch);
            child_preferred(ch, (ch == req_child) ? req_geom : NULL, &pw, &ph, &bw);
            vis_idx[k] = i;
            p_row[k] = normalize_index(c->row);
            p_col[k] = normalize_index(c->column);
            p_rspan[k] = normalize_span(c->row_span);
            p_cspan[k] = normalize_span(c->column_span);
            pref_w[k] = pw + 2L * (long)bw;
            pref_h[k] = ph + 2L * (long)bw;
            bws[k] = bw;
            ++k;
        }
    }

    /* Phase 1: Explicitly positioned items (both row >= 0 and column >= 0). */
    for (Cardinal k = 0; k < vis_n; ++k) {
        if (p_row[k] != XmGRID_AUTO && p_col[k] != XmGRID_AUTO) {
            if (p_row[k] + p_rspan[k] > XmGRID_MAX_TRACKS)
                p_rspan[k] = MAX(1, XmGRID_MAX_TRACKS - p_row[k]);
            if (p_col[k] + p_cspan[k] > XmGRID_MAX_TRACKS)
                p_cspan[k] = MAX(1, XmGRID_MAX_TRACKS - p_col[k]);
            mark_rect(&occ, &occ_rows, &occ_cols, p_row[k], p_col[k],
                      p_rspan[k], p_cspan[k]);
        }
    }

    /* Phase 2: Partially explicit items (fixed row or fixed column). */
    for (Cardinal k = 0; k < vis_n; ++k) {
        if (p_row[k] != XmGRID_AUTO && p_col[k] == XmGRID_AUTO) {
            int r = p_row[k];
            int rs = MIN(p_rspan[k], MAX(1, XmGRID_MAX_TRACKS - r));
            int cs = MIN(p_cspan[k], MAX(1, XmGRID_MAX_TRACKS));
            int c = 0;
            while (c + cs <= XmGRID_MAX_TRACKS &&
                   !rect_free(occ, occ_rows, occ_cols, r, c, rs, cs))
                ++c;
            if (c + cs > XmGRID_MAX_TRACKS) {
                c = MAX(0, XmGRID_MAX_TRACKS - cs);
            }
            p_col[k] = c;
            p_rspan[k] = rs;
            p_cspan[k] = cs;
            mark_rect(&occ, &occ_rows, &occ_cols, r, c, rs, cs);
        } else if (p_row[k] == XmGRID_AUTO && p_col[k] != XmGRID_AUTO) {
            int c = p_col[k];
            int cs = MIN(p_cspan[k], MAX(1, XmGRID_MAX_TRACKS - c));
            int rs = MIN(p_rspan[k], MAX(1, XmGRID_MAX_TRACKS));
            int r = 0;
            while (r + rs <= XmGRID_MAX_TRACKS &&
                   !rect_free(occ, occ_rows, occ_cols, r, c, rs, cs))
                ++r;
            if (r + rs > XmGRID_MAX_TRACKS)
                r = MAX(0, XmGRID_MAX_TRACKS - rs);
            p_row[k] = r;
            p_rspan[k] = rs;
            p_cspan[k] = cs;
            mark_rect(&occ, &occ_rows, &occ_cols, r, c, rs, cs);
        }
    }

    /* Phase 3: Fully auto-placed items (row == AUTO && column == AUTO). */
    {
        int flow_cols = MAX(1, occ_cols);
        int flow_rows = MAX(1, explicit_rows > 0 ? explicit_rows : occ_rows);
        Boolean col_flow = (gl->grid.auto_flow == XmGRID_AUTO_FLOW_COLUMN);

        for (Cardinal k = 0; k < vis_n; ++k) {
            if (p_row[k] != XmGRID_AUTO || p_col[k] != XmGRID_AUTO)
                continue;
            if (!col_flow) {
                int cs = MIN(p_cspan[k], flow_cols);
                int rs = MIN(p_rspan[k], XmGRID_MAX_TRACKS);
                int placed_r = 0, placed_c = 0;
                Boolean found = False;
                for (int r = 0; r + rs <= XmGRID_MAX_TRACKS && !found; ++r) {
                    for (int c = 0; c + cs <= flow_cols; ++c) {
                        if (rect_free(occ, occ_rows, occ_cols, r, c, rs, cs)) {
                            placed_r = r;
                            placed_c = c;
                            found = True;
                            break;
                        }
                    }
                }
                p_row[k] = placed_r;
                p_col[k] = placed_c;
                p_rspan[k] = rs;
                p_cspan[k] = cs;
                mark_rect(&occ, &occ_rows, &occ_cols, placed_r, placed_c, rs, cs);
            } else {
                int rs = MIN(p_rspan[k], flow_rows);
                int cs = MIN(p_cspan[k], XmGRID_MAX_TRACKS);
                int placed_r = 0, placed_c = 0;
                Boolean found = False;
                for (int c = 0; c + cs <= XmGRID_MAX_TRACKS && !found; ++c) {
                    for (int r = 0; r + rs <= flow_rows; ++r) {
                        if (rect_free(occ, occ_rows, occ_cols, r, c, rs, cs)) {
                            placed_r = r;
                            placed_c = c;
                            found = True;
                            break;
                        }
                    }
                }
                p_row[k] = placed_r;
                p_col[k] = placed_c;
                p_rspan[k] = rs;
                p_cspan[k] = cs;
                mark_rect(&occ, &occ_rows, &occ_cols, placed_r, placed_c, rs, cs);
            }
        }
    }

    n_cols = (Cardinal)MAX(explicit_cols, occ_cols);
    n_rows = (Cardinal)MAX(MAX(1, explicit_rows), occ_rows);
    if (cols_out) *cols_out = n_cols;
    if (rows_out) *rows_out = n_rows;

    cols = (TrackState *)XtCalloc(n_cols, sizeof(*cols));
    rows = (TrackState *)XtCalloc(n_rows, sizeof(*rows));
    col_pos = (long *)XtCalloc(n_cols, sizeof(*col_pos));
    row_pos = (long *)XtCalloc(n_rows, sizeof(*row_pos));
    if (!cols || !rows || !col_pos || !row_pos) {
        *nat_w_out = clamp_dim(MAX(1L, 2L * pad_x));
        *nat_h_out = clamp_dim(MAX(1L, 2L * pad_y));
        goto cleanup;
    }

    for (Cardinal i = 0; i < n_cols; ++i)
        init_track(&cols[i], gl->grid.col_tracks, gl->grid.num_col_tracks, i);
    for (Cardinal i = 0; i < n_rows; ++i)
        init_track(&rows[i], gl->grid.row_tracks, gl->grid.num_row_tracks, i);

    /* Intrinsic sizing: single-span items first, then multi-span items. */
    for (int pass = 0; pass < 2; ++pass) {
        for (Cardinal k = 0; k < vis_n; ++k) {
            int r0 = p_row[k], c0 = p_col[k];
            int rs = p_rspan[k], cs = p_cspan[k];
            if (pass == 0) {
                for (int cc = c0; cc < c0 + cs && (Cardinal)cc < n_cols; ++cc)
                    cols[cc].has_item = True;
                for (int rr = r0; rr < r0 + rs && (Cardinal)rr < n_rows; ++rr)
                    rows[rr].has_item = True;
            }
            if ((pass == 0 && cs == 1) || (pass == 1 && cs > 1)) {
                if (cs == 1 && (Cardinal)c0 < n_cols) {
                    if (cols[c0].mode != XmGRID_TRACK_FIXED) {
                        long want = MIN(pref_w[k], cols[c0].max_sz);
                        if (want > cols[c0].size)
                            cols[c0].size = want;
                    }
                } else if (cs > 1) {
                    long cur = (long)(cs - 1) * col_gap;
                    long def;
                    for (int cc = c0; cc < c0 + cs && (Cardinal)cc < n_cols; ++cc)
                        cur += cols[cc].size;
                    def = pref_w[k] - cur;
                    if (def > 0L) {
                        /* Prefer FLEX tracks, then AUTO tracks in span. */
                        int targets = 0;
                        unsigned char pref_mode = XmGRID_TRACK_FLEX;
                        for (int cc = c0; cc < c0 + cs && (Cardinal)cc < n_cols; ++cc) {
                            if (cols[cc].mode == XmGRID_TRACK_FLEX &&
                                cols[cc].size < cols[cc].max_sz)
                                ++targets;
                        }
                        if (targets == 0) {
                            pref_mode = XmGRID_TRACK_AUTO;
                            for (int cc = c0; cc < c0 + cs && (Cardinal)cc < n_cols; ++cc) {
                                if (cols[cc].mode == XmGRID_TRACK_AUTO &&
                                    cols[cc].size < cols[cc].max_sz)
                                    ++targets;
                            }
                        }
                        if (targets > 0) {
                            long add = def / targets;
                            long rem = def % targets;
                            for (int cc = c0; cc < c0 + cs && (Cardinal)cc < n_cols; ++cc) {
                                if (cols[cc].mode == pref_mode &&
                                    cols[cc].size < cols[cc].max_sz) {
                                    long delta = add + (rem > 0L ? 1L : 0L);
                                    if (rem > 0L) --rem;
                                    cols[cc].size = MIN(cols[cc].max_sz,
                                                        cols[cc].size + delta);
                                }
                            }
                        }
                    }
                }
            }
            if ((pass == 0 && rs == 1) || (pass == 1 && rs > 1)) {
                if (rs == 1 && (Cardinal)r0 < n_rows) {
                    if (rows[r0].mode != XmGRID_TRACK_FIXED) {
                        long want = MIN(pref_h[k], rows[r0].max_sz);
                        if (want > rows[r0].size)
                            rows[r0].size = want;
                    }
                } else if (rs > 1) {
                    long cur = (long)(rs - 1) * row_gap;
                    long def;
                    for (int rr = r0; rr < r0 + rs && (Cardinal)rr < n_rows; ++rr)
                        cur += rows[rr].size;
                    def = pref_h[k] - cur;
                    if (def > 0L) {
                        int targets = 0;
                        unsigned char pref_mode = XmGRID_TRACK_FLEX;
                        for (int rr = r0; rr < r0 + rs && (Cardinal)rr < n_rows; ++rr) {
                            if (rows[rr].mode == XmGRID_TRACK_FLEX &&
                                rows[rr].size < rows[rr].max_sz)
                                ++targets;
                        }
                        if (targets == 0) {
                            pref_mode = XmGRID_TRACK_AUTO;
                            for (int rr = r0; rr < r0 + rs && (Cardinal)rr < n_rows; ++rr) {
                                if (rows[rr].mode == XmGRID_TRACK_AUTO &&
                                    rows[rr].size < rows[rr].max_sz)
                                    ++targets;
                            }
                        }
                        if (targets > 0) {
                            long add = def / targets;
                            long rem = def % targets;
                            for (int rr = r0; rr < r0 + rs && (Cardinal)rr < n_rows; ++rr) {
                                if (rows[rr].mode == pref_mode &&
                                    rows[rr].size < rows[rr].max_sz) {
                                    long delta = add + (rem > 0L ? 1L : 0L);
                                    if (rem > 0L) --rem;
                                    rows[rr].size = MIN(rows[rr].max_sz,
                                                        rows[rr].size + delta);
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    /* Compute natural container dimensions. */
    {
        long sum_c = 0L, sum_r = 0L;
        if (gl->grid.homogeneous_columns) {
            long mx = 0L;
            for (Cardinal i = 0; i < n_cols; ++i)
                if (cols[i].size > mx) mx = cols[i].size;
            for (Cardinal i = 0; i < n_cols; ++i) {
                long v = mx;
                if (v < cols[i].min_sz) v = cols[i].min_sz;
                if (v > cols[i].max_sz) v = cols[i].max_sz;
                sum_c += v;
            }
        } else {
            for (Cardinal i = 0; i < n_cols; ++i)
                sum_c += cols[i].size;
        }
        if (gl->grid.homogeneous_rows) {
            long mx = 0L;
            for (Cardinal i = 0; i < n_rows; ++i)
                if (rows[i].size > mx) mx = rows[i].size;
            for (Cardinal i = 0; i < n_rows; ++i) {
                long v = mx;
                if (v < rows[i].min_sz) v = rows[i].min_sz;
                if (v > rows[i].max_sz) v = rows[i].max_sz;
                sum_r += v;
            }
        } else {
            for (Cardinal i = 0; i < n_rows; ++i)
                sum_r += rows[i].size;
        }
        if (n_cols > 1U)
            sum_c += (long)(n_cols - 1U) * col_gap;
        if (n_rows > 1U)
            sum_r += (long)(n_rows - 1U) * row_gap;
        *nat_w_out = clamp_dim(MAX(1L, sum_c + 2L * pad_x));
        *nat_h_out = clamp_dim(MAX(1L, sum_r + 2L * pad_y));
    }

    if (!out_rects)
        goto cleanup;

    /* Distribute available space along columns and rows. */
    {
        long box_w = use_avail_w ? (long)avail_w : (long)*nat_w_out;
        long box_h = use_avail_h ? (long)avail_h : (long)*nat_h_out;
        long eff_px = MIN(pad_x, MAX(0L, (box_w - 1L) / 2L));
        long eff_py = MIN(pad_y, MAX(0L, (box_h - 1L) / 2L));
        long inner_w = MAX(1L, box_w - 2L * eff_px);
        long inner_h = MAX(1L, box_h - 2L * eff_py);
        long eff_cgap = col_gap;
        long eff_rgap = row_gap;

        distribute_axis(cols, n_cols, inner_w, gl->grid.homogeneous_columns, &eff_cgap);
        distribute_axis(rows, n_rows, inner_h, gl->grid.homogeneous_rows, &eff_rgap);

        if (!rtl) {
            long x = eff_px;
            for (Cardinal i = 0; i < n_cols; ++i) {
                col_pos[i] = x;
                x += cols[i].size + eff_cgap;
            }
        } else {
            long rx = eff_px + inner_w;
            for (Cardinal i = 0; i < n_cols; ++i) {
                rx -= cols[i].size;
                col_pos[i] = rx;
                rx -= eff_cgap;
            }
        }
        {
            long y = eff_py;
            for (Cardinal i = 0; i < n_rows; ++i) {
                row_pos[i] = y;
                y += rows[i].size + eff_rgap;
            }
        }

        for (Cardinal k = 0; k < vis_n; ++k) {
            Cardinal ci = vis_idx[k];
            Widget ch = gl->composite.children[ci];
            XmGridLayoutConstraintPart *c = GL_CONSTR(ch);
            int r0 = p_row[k], c0 = p_col[k];
            int rs = p_rspan[k], cs = p_cspan[k];
            long bw2 = 2L * (long)bws[k];
            long cell_w = (long)(cs - 1) * eff_cgap;
            long cell_h = (long)(rs - 1) * eff_rgap;
            long cell_x, cell_y;
            long alloc_w, alloc_h, off_x = 0L, off_y = 0L;
            unsigned char ha = normalize_align(c->horizontal_alignment);
            unsigned char va = normalize_align(c->vertical_alignment);

            for (int cc = c0; cc < c0 + cs && (Cardinal)cc < n_cols; ++cc)
                cell_w += cols[cc].size;
            for (int rr = r0; rr < r0 + rs && (Cardinal)rr < n_rows; ++rr)
                cell_h += rows[rr].size;

            if (!rtl) {
                cell_x = col_pos[c0];
            } else {
                int c_end = MIN((int)n_cols - 1, c0 + cs - 1);
                cell_x = col_pos[c_end];
            }
            cell_y = row_pos[r0];

            if (ha == XmGRID_ALIGN_STRETCH) {
                long lo_w = (c->min_width > 0) ? (long)c->min_width + bw2 : 1L + bw2;
                long hi_w = (c->max_width > 0) ? (long)c->max_width + bw2 : (long)SHRT_MAX;
                if (hi_w < lo_w)
                    hi_w = lo_w;
                alloc_w = MIN(cell_w, hi_w);
            } else {
                alloc_w = MIN(pref_w[k], cell_w);
            }
            if (va == XmGRID_ALIGN_STRETCH) {
                long lo_h = (c->min_height > 0) ? (long)c->min_height + bw2 : 1L + bw2;
                long hi_h = (c->max_height > 0) ? (long)c->max_height + bw2 : (long)SHRT_MAX;
                if (hi_h < lo_h)
                    hi_h = lo_h;
                alloc_h = MIN(cell_h, hi_h);
            } else {
                alloc_h = MIN(pref_h[k], cell_h);
            }
            if (alloc_w < 1L + bw2) alloc_w = 1L + bw2;
            if (alloc_h < 1L + bw2) alloc_h = 1L + bw2;

            switch (ha) {
            case XmGRID_ALIGN_CENTER:
                off_x = (cell_w - alloc_w) / 2L;
                break;
            case XmGRID_ALIGN_END:
                off_x = rtl ? 0L : (cell_w - alloc_w);
                break;
            case XmGRID_ALIGN_START:
                off_x = rtl ? (cell_w - alloc_w) : 0L;
                break;
            case XmGRID_ALIGN_STRETCH:
            default:
                off_x = rtl ? (cell_w - alloc_w) : 0L;
                break;
            }
            switch (va) {
            case XmGRID_ALIGN_CENTER:
                off_y = (cell_h - alloc_h) / 2L;
                break;
            case XmGRID_ALIGN_END:
                off_y = cell_h - alloc_h;
                break;
            case XmGRID_ALIGN_START:
            case XmGRID_ALIGN_STRETCH:
            default:
                off_y = 0L;
                break;
            }

            out_rects[ci].x = clamp_pos(cell_x + off_x);
            out_rects[ci].y = clamp_pos(cell_y + off_y);
            out_rects[ci].width = clamp_dim(MAX(1L, alloc_w - bw2));
            out_rects[ci].height = clamp_dim(MAX(1L, alloc_h - bw2));
            out_rects[ci].border_width = bws[k];
            out_rects[ci].row = r0;
            out_rects[ci].column = c0;
            out_rects[ci].row_span = rs;
            out_rects[ci].column_span = cs;
            out_rects[ci].visible = True;
        }
    }

cleanup:
    XtFree((char *)vis_idx);
    XtFree((char *)p_row);
    XtFree((char *)p_col);
    XtFree((char *)p_rspan);
    XtFree((char *)p_cspan);
    XtFree((char *)pref_w);
    XtFree((char *)pref_h);
    XtFree((char *)bws);
    XtFree((char *)occ);
    XtFree((char *)cols);
    XtFree((char *)rows);
    XtFree((char *)col_pos);
    XtFree((char *)row_pos);
    return total;
}

static Boolean apply_rects(XmGridLayoutWidget gl, const GridRect *rects,
                           Cardinal count)
{
    Widget focused = XtIsRealized((Widget)gl) ? XmGetFocusWidget((Widget)gl) : NULL;
    Boolean hidden_focused = False;
    for (Cardinal i = 0; i < count; ++i) {
        Widget ch = rects[i].child;
        if (!ch || ch->core.being_destroyed || !XtIsRectObj(ch) || !XtIsManaged(ch))
            continue;
        if (ch->core.constraints) {
            XmGridLayoutConstraintPart *c = GL_CONSTR(ch);
            c->resolved_valid = rects[i].visible;
            c->resolved_row = rects[i].row;
            c->resolved_column = rects[i].column;
            c->resolved_row_span = rects[i].row_span;
            c->resolved_column_span = rects[i].column_span;
        }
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

static void relayout_now(XmGridLayoutWidget gl, Boolean negotiate_parent)
{
    Cardinal total;
    GridRect *rects = NULL;
    Dimension nat_w = 1, nat_h = 1;
    Cardinal rcols = 0, rrows = 0;
    Boolean hidden_focused = False;

    if (!gl || gl->core.being_destroyed || gl->grid.initializing ||
        gl->grid.laying_out)
        return;

    gl->grid.laying_out = True;
    total = gl->composite.num_children;
    if (total > 0)
        rects = (GridRect *)XtCalloc(total, sizeof(*rects));

    if (negotiate_parent && (gl->grid.automatic_width || gl->grid.automatic_height)) {
        solve_grid(gl, gl->core.width, gl->core.height, False, False,
                   NULL, NULL, NULL, &nat_w, &nat_h, &rcols, &rrows);
        {
            Dimension want_w = gl->grid.automatic_width ? nat_w : gl->core.width;
            Dimension want_h = gl->grid.automatic_height ? nat_h : gl->core.height;
            if (want_w != gl->core.width || want_h != gl->core.height) {
                XtWidgetGeometry req = {0}, rep = {0};
                req.request_mode = CWWidth | CWHeight;
                req.width = want_w;
                req.height = want_h;
                if (XtMakeGeometryRequest((Widget)gl, &req, &rep) == XtGeometryAlmost) {
                    if (rep.request_mode & CWWidth)
                        req.width = rep.width;
                    if (rep.request_mode & CWHeight)
                        req.height = rep.height;
                    (void)XtMakeGeometryRequest((Widget)gl, &req, NULL);
                }
            }
        }
    }

    if (total == 0 || rects != NULL) {
        solve_grid(gl, gl->core.width, gl->core.height, True, True,
                   NULL, NULL, rects, &nat_w, &nat_h, &rcols, &rrows);
        gl->grid.resolved_cols = rcols;
        gl->grid.resolved_rows = rrows;
        if (rects != NULL)
            hidden_focused = apply_rects(gl, rects, total);
    }

    XtFree((char *)rects);
    gl->grid.laying_out = False;
    if (hidden_focused && !gl->core.being_destroyed)
        XmeNavigChangeManaged((Widget)gl);
}

static Boolean layout_work_proc(XtPointer closure)
{
    XmGridLayoutWidget gl = (XmGridLayoutWidget)closure;
    gl->grid.layout_work = 0;
    if (!gl->core.being_destroyed)
        relayout_now(gl, True);
    return True;
}

static void schedule_layout(XmGridLayoutWidget gl)
{
    if (!gl || gl->core.being_destroyed || gl->grid.initializing ||
        gl->grid.layout_work)
        return;
    gl->grid.layout_work = XtAppAddWorkProc(
        XtWidgetToApplicationContext((Widget)gl), layout_work_proc, gl);
}

static void Initialize(Widget request, Widget widget, ArgList args,
                       Cardinal *num_args)
{
    XmGridLayoutWidget gl = (XmGridLayoutWidget)widget;
    Dimension nat_w = 1, nat_h = 1;
    Cardinal rcols = 0, rrows = 0;
    (void)args;
    (void)num_args;

    gl->grid.initializing = True;
    gl->grid.laying_out = False;
    gl->grid.processing_constraints = False;
    gl->grid.layout_work = 0;
    gl->grid.col_tracks = NULL;
    gl->grid.num_col_tracks = 0;
    gl->grid.row_tracks = NULL;
    gl->grid.num_row_tracks = 0;
    gl->grid.automatic_width = (request->core.width == 0);
    gl->grid.automatic_height = (request->core.height == 0);
    gl->grid.columns = clamp_track_count(gl->grid.columns, 1);
    gl->grid.rows = clamp_track_count(gl->grid.rows, 0);
    gl->grid.auto_flow = normalize_flow(gl->grid.auto_flow);

    solve_grid(gl, gl->core.width, gl->core.height, False, False,
               NULL, NULL, NULL, &nat_w, &nat_h, &rcols, &rrows);
    gl->grid.resolved_cols = rcols;
    gl->grid.resolved_rows = rrows;
    if (gl->grid.automatic_width)
        gl->core.width = nat_w;
    if (gl->grid.automatic_height)
        gl->core.height = nat_h;
    gl->grid.initializing = False;
}

static void Destroy(Widget widget)
{
    XmGridLayoutWidget gl = (XmGridLayoutWidget)widget;
    if (gl->grid.layout_work) {
        XtRemoveWorkProc(gl->grid.layout_work);
        gl->grid.layout_work = 0;
    }
    XtFree((char *)gl->grid.col_tracks);
    gl->grid.col_tracks = NULL;
    gl->grid.num_col_tracks = 0;
    XtFree((char *)gl->grid.row_tracks);
    gl->grid.row_tracks = NULL;
    gl->grid.num_row_tracks = 0;
}

static void Resize(Widget widget)
{
    relayout_now((XmGridLayoutWidget)widget, False);
}

static void Redisplay(Widget widget, XEvent *event, Region region)
{
    XmGridLayoutWidget gl = (XmGridLayoutWidget)widget;
    XmeRedisplayGadgets(widget, event, region);
    if (XtIsRealized(widget) && !gl->core.being_destroyed &&
        gl->manager.shadow_thickness > 0 && gl->core.width > 0 &&
        gl->core.height > 0) {
        XmeDrawShadows(XtDisplay(widget), XtWindow(widget),
                       gl->manager.top_shadow_GC, gl->manager.bottom_shadow_GC,
                       0, 0, gl->core.width, gl->core.height,
                       gl->manager.shadow_thickness, XmSHADOW_OUT);
    }
}

static void ChangeManaged(Widget widget)
{
    XmGridLayoutWidget gl = (XmGridLayoutWidget)widget;
    if (!gl->grid.initializing && !gl->grid.laying_out && !gl->core.being_destroyed) {
        relayout_now(gl, True);
        XmeNavigChangeManaged(widget);
    }
}

static Boolean SetValues(Widget old_w, Widget req_w, Widget new_w,
                         ArgList args, Cardinal *num_args)
{
    XmGridLayoutWidget old = (XmGridLayoutWidget)old_w;
    XmGridLayoutWidget gl = (XmGridLayoutWidget)new_w;
    Boolean layout_changed = False;
    Boolean redraw = False;
    (void)req_w;

    if (args && num_args) {
        for (Cardinal i = 0; i < *num_args; ++i) {
            if (!args[i].name)
                continue;
            if (!strcmp(args[i].name, XmNwidth))
                gl->grid.automatic_width = ((Dimension)args[i].value == 0);
            else if (!strcmp(args[i].name, XmNheight))
                gl->grid.automatic_height = ((Dimension)args[i].value == 0);
        }
    }

    gl->grid.columns = clamp_track_count(gl->grid.columns, 1);
    gl->grid.rows = clamp_track_count(gl->grid.rows, 0);
    gl->grid.auto_flow = normalize_flow(gl->grid.auto_flow);

    if (old->grid.columns != gl->grid.columns ||
        old->grid.rows != gl->grid.rows ||
        old->grid.column_gap != gl->grid.column_gap ||
        old->grid.row_gap != gl->grid.row_gap ||
        old->grid.auto_flow != gl->grid.auto_flow ||
        old->grid.homogeneous_columns != gl->grid.homogeneous_columns ||
        old->grid.homogeneous_rows != gl->grid.homogeneous_rows ||
        old->grid.margin_width != gl->grid.margin_width ||
        old->grid.margin_height != gl->grid.margin_height ||
        old->grid.automatic_width != gl->grid.automatic_width ||
        old->grid.automatic_height != gl->grid.automatic_height ||
        old->core.width != gl->core.width ||
        old->core.height != gl->core.height ||
        gl->core.width == 0 || gl->core.height == 0 ||
        old->manager.shadow_thickness != gl->manager.shadow_thickness ||
        old->manager.string_direction != gl->manager.string_direction) {
        layout_changed = True;
    }

    if (old->manager.shadow_thickness != gl->manager.shadow_thickness)
        redraw = True;

    if (layout_changed) {
        Dimension nat_w = 1, nat_h = 1;
        Cardinal rcols = 0, rrows = 0;
        solve_grid(gl, gl->core.width, gl->core.height, False, False,
                   NULL, NULL, NULL, &nat_w, &nat_h, &rcols, &rrows);
        if (gl->grid.automatic_width)
            gl->core.width = nat_w;
        if (gl->grid.automatic_height)
            gl->core.height = nat_h;
        if (gl->core.width == old->core.width && gl->core.height == old->core.height)
            relayout_now(gl, False);
        else
            schedule_layout(gl);
    }

    return redraw;
}

static XtGeometryResult GeometryManager(Widget child, XtWidgetGeometry *request,
                                        XtWidgetGeometry *reply)
{
    XmGridLayoutWidget gl = (XmGridLayoutWidget)XtParent(child);
    Boolean query_only = (request->request_mode & XtCWQueryOnly) != 0;
    Cardinal total;
    GridRect *rects = NULL;
    Dimension nat_w = 1, nat_h = 1;
    Cardinal rcols = 0, rrows = 0;
    Cardinal child_idx;
    XtGeometryResult result = XtGeometryNo;

    if (!gl || gl->core.being_destroyed || gl->grid.laying_out)
        return XtGeometryNo;
    if (gl->grid.processing_constraints) {
        gl->grid.processing_constraints = False;
        relayout_now(gl, True);
        return XtGeometryNo;
    }
    if ((request->request_mode & (CWX | CWY | CWSibling | CWStackMode)) &&
        !(request->request_mode & (CWWidth | CWHeight | CWBorderWidth)))
        return XtGeometryNo;
    if (!(request->request_mode & (CWWidth | CWHeight | CWBorderWidth)))
        return XtGeometryNo;

    total = gl->composite.num_children;
    child_idx = total;
    for (Cardinal i = 0; i < total; ++i) {
        if (gl->composite.children[i] == child) {
            child_idx = i;
            break;
        }
    }
    if (child_idx == total)
        return XtGeometryNo;

    rects = (GridRect *)XtCalloc(total, sizeof(*rects));
    if (!rects)
        return XtGeometryNo;

    gl->grid.laying_out = True;
    solve_grid(gl, gl->core.width, gl->core.height, False, False,
               child, request, NULL, &nat_w, &nat_h, &rcols, &rrows);

    {
        Dimension target_w = gl->core.width;
        Dimension target_h = gl->core.height;
        Boolean need_parent_resize = False;
        Boolean hidden_focused = False;

        if (gl->grid.automatic_width || gl->grid.automatic_height) {
            Dimension want_w = gl->grid.automatic_width ? nat_w : gl->core.width;
            Dimension want_h = gl->grid.automatic_height ? nat_h : gl->core.height;
            if (want_w != gl->core.width || want_h != gl->core.height) {
                XtWidgetGeometry preq = {0}, prep = {0};
                XtGeometryResult pres;
                preq.request_mode = CWWidth | CWHeight | XtCWQueryOnly;
                preq.width = want_w;
                preq.height = want_h;
                pres = XtMakeGeometryRequest((Widget)gl, &preq, &prep);
                if (pres == XtGeometryYes) {
                    target_w = want_w;
                    target_h = want_h;
                    need_parent_resize = True;
                } else if (pres == XtGeometryAlmost) {
                    target_w = (prep.request_mode & CWWidth) ? prep.width : gl->core.width;
                    target_h = (prep.request_mode & CWHeight) ? prep.height : gl->core.height;
                    need_parent_resize = (target_w != gl->core.width || target_h != gl->core.height);
                }
            }
        }

        solve_grid(gl, target_w, target_h, True, True,
                   child, request, rects, &nat_w, &nat_h, &rcols, &rrows);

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
                        pres = XtMakeGeometryRequest((Widget)gl, &preq, &prep);
                        if (pres == XtGeometryAlmost) {
                            if (prep.request_mode & CWWidth) preq.width = prep.width;
                            if (prep.request_mode & CWHeight) preq.height = prep.height;
                            (void)XtMakeGeometryRequest((Widget)gl, &preq, NULL);
                        }
                        if (gl->core.width != target_w || gl->core.height != target_h) {
                            solve_grid(gl, gl->core.width, gl->core.height, True, True,
                                       child, request, rects, &nat_w, &nat_h, &rcols, &rrows);
                        }
                    }
                    gl->grid.resolved_cols = rcols;
                    gl->grid.resolved_rows = rrows;
                    hidden_focused = apply_rects(gl, rects, total);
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
        gl->grid.laying_out = False;
        if (hidden_focused && !gl->core.being_destroyed)
            XmeNavigChangeManaged((Widget)gl);
        return result;
    }
}

static XtGeometryResult QueryGeometry(Widget widget, XtWidgetGeometry *request,
                                      XtWidgetGeometry *reply)
{
    XmGridLayoutWidget gl = (XmGridLayoutWidget)widget;
    Dimension nat_w = 1, nat_h = 1;
    Cardinal rcols = 0, rrows = 0;

    solve_grid(gl, gl->core.width, gl->core.height, False, False,
               NULL, NULL, NULL, &nat_w, &nat_h, &rcols, &rrows);
    reply->request_mode = CWWidth | CWHeight;
    reply->width = gl->grid.automatic_width ? nat_w : gl->core.width;
    reply->height = gl->grid.automatic_height ? nat_h : gl->core.height;
    return XmeReplyToQueryGeometry(widget, request, reply);
}

static void ConstraintInitialize(Widget request, Widget new_w, ArgList args,
                                 Cardinal *num_args)
{
    XmGridLayoutConstraintPart *c = GL_CONSTR(new_w);
    (void)args;
    (void)num_args;
    c->row = normalize_index(c->row);
    c->column = normalize_index(c->column);
    c->row_span = normalize_span(c->row_span);
    c->column_span = normalize_span(c->column_span);
    c->horizontal_alignment = normalize_align(c->horizontal_alignment);
    c->vertical_alignment = normalize_align(c->vertical_alignment);
    c->explicit_width = request->core.width;
    c->explicit_height = request->core.height;
    c->resolved_row = XmGRID_AUTO;
    c->resolved_column = XmGRID_AUTO;
    c->resolved_row_span = 1;
    c->resolved_column_span = 1;
    c->resolved_valid = False;
}

static void ConstraintDestroy(Widget child)
{
    Widget parent = XtParent(child);
    if (parent && XmIsGridLayout(parent) && !parent->core.being_destroyed)
        schedule_layout((XmGridLayoutWidget)parent);
}

static Boolean ConstraintSetValues(Widget old_w, Widget req_w, Widget new_w,
                                   ArgList args, Cardinal *num_args)
{
    XmGridLayoutWidget gl = (XmGridLayoutWidget)XtParent(new_w);
    XmGridLayoutConstraintPart *old_c = GL_CONSTR(old_w);
    XmGridLayoutConstraintPart *new_c = GL_CONSTR(new_w);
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

    new_c->row = normalize_index(new_c->row);
    new_c->column = normalize_index(new_c->column);
    new_c->row_span = normalize_span(new_c->row_span);
    new_c->column_span = normalize_span(new_c->column_span);
    new_c->horizontal_alignment = normalize_align(new_c->horizontal_alignment);
    new_c->vertical_alignment = normalize_align(new_c->vertical_alignment);

    if (old_c->row != new_c->row ||
        old_c->column != new_c->column ||
        old_c->row_span != new_c->row_span ||
        old_c->column_span != new_c->column_span ||
        old_c->horizontal_alignment != new_c->horizontal_alignment ||
        old_c->vertical_alignment != new_c->vertical_alignment ||
        old_c->visible != new_c->visible ||
        old_c->min_width != new_c->min_width ||
        old_c->min_height != new_c->min_height ||
        old_c->max_width != new_c->max_width ||
        old_c->max_height != new_c->max_height) {
        changed = True;
    }

    if (changed && gl && !gl->core.being_destroyed && !gl->grid.initializing) {
        if (XtIsManaged(new_w)) {
            gl->grid.processing_constraints = True;
            if (new_w->core.x == old_w->core.x) {
                if (new_w->core.x < SHRT_MAX)
                    new_w->core.x++;
                else
                    new_w->core.x--;
            }
        } else {
            schedule_layout(gl);
        }
    }
    return False;
}

void _XmGridLayoutRefreshGeometry(Widget widget)
{
    if (widget && XmIsGridLayout(widget) && !widget->core.being_destroyed)
        relayout_now((XmGridLayoutWidget)widget, True);
}

static Boolean set_tracks(XmGridLayoutWidget gl, XmGridTrackSpec **dst,
                          Cardinal *dst_count, int *dim_count,
                          const XmGridTrackSpec *tracks, Cardinal count,
                          int min_dim)
{
    XmGridTrackSpec *copy = NULL;
    if (count > 0 && !tracks)
        return False;
    if (count > (Cardinal)XmGRID_MAX_TRACKS)
        count = (Cardinal)XmGRID_MAX_TRACKS;
    if (count > 0) {
        copy = (XmGridTrackSpec *)XtCalloc(count, sizeof(*copy));
        if (!copy)
            return False;
        memcpy(copy, tracks, (size_t)count * sizeof(*copy));
    }
    XtFree((char *)*dst);
    *dst = copy;
    *dst_count = count;
    if (count > 0)
        *dim_count = MAX(min_dim, (int)count);
    relayout_now(gl, True);
    return True;
}

Boolean XmGridLayoutSetColumnTracks(Widget grid, const XmGridTrackSpec *tracks,
                                    Cardinal count)
{
    if (!grid || !XmIsGridLayout(grid) || grid->core.being_destroyed)
        return False;
    return set_tracks((XmGridLayoutWidget)grid,
                      &((XmGridLayoutWidget)grid)->grid.col_tracks,
                      &((XmGridLayoutWidget)grid)->grid.num_col_tracks,
                      &((XmGridLayoutWidget)grid)->grid.columns,
                      tracks, count, 1);
}

Boolean XmGridLayoutSetRowTracks(Widget grid, const XmGridTrackSpec *tracks,
                                 Cardinal count)
{
    if (!grid || !XmIsGridLayout(grid) || grid->core.being_destroyed)
        return False;
    return set_tracks((XmGridLayoutWidget)grid,
                      &((XmGridLayoutWidget)grid)->grid.row_tracks,
                      &((XmGridLayoutWidget)grid)->grid.num_row_tracks,
                      &((XmGridLayoutWidget)grid)->grid.rows,
                      tracks, count, 0);
}

Cardinal XmGridLayoutGetColumnCount(Widget grid)
{
    if (!grid || !XmIsGridLayout(grid) || grid->core.being_destroyed)
        return 0;
    return ((XmGridLayoutWidget)grid)->grid.resolved_cols;
}

Cardinal XmGridLayoutGetRowCount(Widget grid)
{
    if (!grid || !XmIsGridLayout(grid) || grid->core.being_destroyed)
        return 0;
    return ((XmGridLayoutWidget)grid)->grid.resolved_rows;
}

Boolean XmGridLayoutGetChildPlacement(Widget grid, Widget child,
                                      int *row, int *column,
                                      int *row_span, int *column_span)
{
    XmGridLayoutConstraintPart *c;
    if (!grid || !XmIsGridLayout(grid) || grid->core.being_destroyed ||
        !child || child->core.being_destroyed || XtParent(child) != grid ||
        !child->core.constraints)
        return False;
    c = GL_CONSTR(child);
    if (!c->resolved_valid)
        return False;
    if (row) *row = c->resolved_row;
    if (column) *column = c->resolved_column;
    if (row_span) *row_span = c->resolved_row_span;
    if (column_span) *column_span = c->resolved_column_span;
    return True;
}

Boolean XmGridLayoutSetChildVisible(Widget grid, Widget child, Boolean visible)
{
    if (!grid || !XmIsGridLayout(grid) || grid->core.being_destroyed ||
        !child || child->core.being_destroyed || XtParent(child) != grid ||
        !child->core.constraints)
        return False;
    XtVaSetValues(child, XmNgridVisible, visible ? True : False, NULL);
    relayout_now((XmGridLayoutWidget)grid, True);
    return True;
}

void XmGridLayoutRelayout(Widget grid)
{
    if (grid && XmIsGridLayout(grid) && !grid->core.being_destroyed)
        relayout_now((XmGridLayoutWidget)grid, True);
}

Widget XmCreateGridLayout(Widget parent, char *name, ArgList args,
                          Cardinal arg_count)
{
    return XtCreateWidget(name, xmGridLayoutWidgetClass, parent, args, arg_count);
}

Widget XmVaCreateGridLayout(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmGridLayoutWidgetClass, parent, False,
                               var, count);
    va_end(var);
    return widget;
}

Widget XmVaCreateManagedGridLayout(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmGridLayoutWidgetClass, parent, True,
                               var, count);
    va_end(var);
    return widget;
}
