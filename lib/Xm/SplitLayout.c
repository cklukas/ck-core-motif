/* Additive WP-33 XmSplitLayout modern two-pane split manager.
 * Preserves XmPanedWindow completely untouched. */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <X11/IntrinsicP.h>
#include <X11/cursorfont.h>
#include <Xm/Appearance.h>
#include <Xm/DrawP.h>
#include <Xm/PrimitiveP.h>
#include <Xm/SplitLayoutP.h>
#include <Xm/VaSimpleP.h>
#include <Xm/XmP.h>
#include "CallbackI.h"
#include "XmI.h"

#define SP_CONSTR(w) (&((XmSplitLayoutConstraintPtr)((w)->core.constraints))->split)

/* ---- Internal focusable divider primitive (never exported publicly) ---- */

typedef struct {
    XtPointer extension;
} SplitDividerClassPart;

typedef struct {
    CoreClassPart core_class;
    XmPrimitiveClassPart primitive_class;
    SplitDividerClassPart divider_class;
} SplitDividerClassRec;

typedef struct {
    Cursor cursor;
    GC draw_gc;
    Boolean dragging;
    Boolean hovered;
    int drag_start_root;
    long drag_start_pos;
    long drag_current_pos;
    unsigned char cursor_orient;
} SplitDividerPart;

typedef struct {
    CorePart core;
    XmPrimitivePart primitive;
    SplitDividerPart divider;
} SplitDividerRec, *SplitDividerWidget;

static void DividerInitialize(Widget, Widget, ArgList, Cardinal *);
static void DividerRealize(Widget, XtValueMask *, XSetWindowAttributes *);
static void DividerDestroy(Widget);
static void DividerRedisplay(Widget, XEvent *, Region);
static void DividerArm(Widget, XEvent *, String *, Cardinal *);
static void DividerDrag(Widget, XEvent *, String *, Cardinal *);
static void DividerRelease(Widget, XEvent *, String *, Cardinal *);
static void DividerKey(Widget, XEvent *, String *, Cardinal *);
static void DividerEnter(Widget, XEvent *, String *, Cardinal *);
static void DividerLeave(Widget, XEvent *, String *, Cardinal *);
static void DividerUnmap(Widget, XEvent *, String *, Cardinal *);

static char divider_translations[] =
    "<Unmap>: SplitDividerUnmap() PrimitiveUnmap()\n"
    "<FocusIn>: PrimitiveFocusIn()\n"
    "<FocusOut>: PrimitiveFocusOut()\n"
    "<Btn1Down>: SplitDividerArm()\n"
    "<Btn1Motion>: SplitDividerDrag()\n"
    "<Btn1Up>: SplitDividerRelease()\n"
    "<EnterWindow>: SplitDividerEnter()\n"
    "<LeaveWindow>: SplitDividerLeave()\n"
    "s ~m ~a <Key>Tab: PrimitivePrevTabGroup()\n"
    "~m ~a <Key>Tab: PrimitiveNextTabGroup()\n"
    ":s <Key>osfLeft: SplitDividerKey(left, fine)\n"
    ":<Key>osfLeft: SplitDividerKey(left, normal)\n"
    ":s <Key>Left: SplitDividerKey(left, fine)\n"
    ":<Key>Left: SplitDividerKey(left, normal)\n"
    ":s <Key>osfRight: SplitDividerKey(right, fine)\n"
    ":<Key>osfRight: SplitDividerKey(right, normal)\n"
    ":s <Key>Right: SplitDividerKey(right, fine)\n"
    ":<Key>Right: SplitDividerKey(right, normal)\n"
    ":s <Key>osfUp: SplitDividerKey(up, fine)\n"
    ":<Key>osfUp: SplitDividerKey(up, normal)\n"
    ":s <Key>Up: SplitDividerKey(up, fine)\n"
    ":<Key>Up: SplitDividerKey(up, normal)\n"
    ":s <Key>osfDown: SplitDividerKey(down, fine)\n"
    ":<Key>osfDown: SplitDividerKey(down, normal)\n"
    ":s <Key>Down: SplitDividerKey(down, fine)\n"
    ":<Key>Down: SplitDividerKey(down, normal)\n"
    ":<Key>osfPageUp: SplitDividerKey(dec, page)\n"
    ":<Key>Prior: SplitDividerKey(dec, page)\n"
    ":<Key>osfPageDown: SplitDividerKey(inc, page)\n"
    ":<Key>Next: SplitDividerKey(inc, page)\n"
    ":<Key>osfBeginLine: SplitDividerKey(min, extreme)\n"
    ":<Key>Home: SplitDividerKey(min, extreme)\n"
    ":<Key>osfEndLine: SplitDividerKey(max, extreme)\n"
    ":<Key>End: SplitDividerKey(max, extreme)\n"
    ":<Key>Return: SplitDividerKey(reset, normal)\n"
    ":<Key>space: SplitDividerKey(reset, normal)";

static XtActionsRec divider_actions[] = {
    {"SplitDividerArm", DividerArm},
    {"SplitDividerDrag", DividerDrag},
    {"SplitDividerRelease", DividerRelease},
    {"SplitDividerKey", DividerKey},
    {"SplitDividerEnter", DividerEnter},
    {"SplitDividerLeave", DividerLeave},
    {"SplitDividerUnmap", DividerUnmap}
};

static XtResource divider_resources[] = {
    {XmNtraversalOn, XmCTraversalOn, XmRBoolean, sizeof(Boolean),
     XtOffsetOf(SplitDividerRec, primitive.traversal_on), XmRImmediate,
     (XtPointer)True},
    {XmNnavigationType, XmCNavigationType, XmRNavigationType,
     sizeof(unsigned char),
     XtOffsetOf(SplitDividerRec, primitive.navigation_type), XmRImmediate,
     (XtPointer)XmTAB_GROUP},
    {XmNhighlightThickness, XmCHighlightThickness, XmRHorizontalDimension,
     sizeof(Dimension),
     XtOffsetOf(SplitDividerRec, primitive.highlight_thickness), XmRImmediate,
     (XtPointer)2},
    {XmNshadowThickness, XmCShadowThickness, XmRHorizontalDimension,
     sizeof(Dimension),
     XtOffsetOf(SplitDividerRec, primitive.shadow_thickness), XmRImmediate,
     (XtPointer)0}
};

static SplitDividerClassRec splitDividerClassRec = {
    {.superclass = (WidgetClass)&xmPrimitiveClassRec,
     .class_name = "XmSplitDivider",
     .widget_size = sizeof(SplitDividerRec),
     .initialize = DividerInitialize,
     .realize = DividerRealize,
     .actions = divider_actions,
     .num_actions = XtNumber(divider_actions),
     .resources = divider_resources,
     .num_resources = XtNumber(divider_resources),
     .compress_motion = True,
     .compress_exposure = XtExposeCompressMaximal,
     .compress_enterleave = True,
     .destroy = DividerDestroy,
     .expose = DividerRedisplay,
     .set_values_almost = XtInheritSetValuesAlmost,
     .version = XtVersion,
     .tm_table = divider_translations},
    {.border_highlight = XmInheritBorderHighlight,
     .border_unhighlight = XmInheritBorderUnhighlight,
     .translations = NULL},
    {NULL}
};

static WidgetClass splitDividerWidgetClass = (WidgetClass)&splitDividerClassRec;

/* ---- XmSplitLayout manager declarations ---- */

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
static void relayout_now(XmSplitLayoutWidget, Boolean);
static void find_panes(XmSplitLayoutWidget, Widget *, Widget *);
static void apply_interactive_position(XmSplitLayoutWidget, long, Boolean,
                                       Boolean, Boolean, Boolean, XEvent *);
static void sync_divider_cursor(XmSplitLayoutWidget);

#define Offset(field) XtOffsetOf(XmSplitLayoutRec, field)
static XtResource resources[] = {
    {XmNorientation, XmCOrientation, XmROrientation, sizeof(unsigned char),
     Offset(split.orientation), XmRImmediate, (XtPointer)XmHORIZONTAL},
    {XmNsplitDividerThickness, XmCSplitDividerThickness, XmRHorizontalDimension,
     sizeof(Dimension), Offset(split.divider_thickness), XmRImmediate,
     (XtPointer)8},
    {XmNsplitPosition, XmCSplitPosition, XmRHorizontalDimension,
     sizeof(Dimension), Offset(split.split_position), XmRImmediate,
     (XtPointer)0},
    {XmNsplitRatio, XmCSplitRatio, XmRInt, sizeof(int),
     Offset(split.split_ratio), XmRImmediate, (XtPointer)500},
    {XmNsplitResizePolicy, XmCSplitResizePolicy, XmRUnsignedChar,
     sizeof(unsigned char), Offset(split.resize_policy), XmRImmediate,
     (XtPointer)XmSPLIT_RESIZE_PROPORTIONAL},
    {XmNsplitKeyboardStep, XmCSplitKeyboardStep, XmRHorizontalDimension,
     sizeof(Dimension), Offset(split.keyboard_step), XmRImmediate,
     (XtPointer)16},
    {XmNsplitLiveResize, XmCSplitLiveResize, XmRBoolean, sizeof(Boolean),
     Offset(split.live_resize), XmRImmediate, (XtPointer)True},
    {XmNsplitPositionChangedCallback, XmCSplitPositionChangedCallback,
     XmRCallback, sizeof(XtCallbackList),
     Offset(split.position_changed_callback), XmRPointer, (XtPointer)NULL},
    {XmNsplitDragCallback, XmCSplitDragCallback, XmRCallback,
     sizeof(XtCallbackList), Offset(split.drag_callback), XmRPointer,
     (XtPointer)NULL},
    {XmNmarginWidth, XmCMarginWidth, XmRHorizontalDimension, sizeof(Dimension),
     Offset(split.margin_width), XmRImmediate, (XtPointer)0},
    {XmNmarginHeight, XmCMarginHeight, XmRVerticalDimension, sizeof(Dimension),
     Offset(split.margin_height), XmRImmediate, (XtPointer)0},
    {XmNtraversalOn, XmCTraversalOn, XmRBoolean, sizeof(Boolean),
     Offset(manager.traversal_on), XmRImmediate, (XtPointer)True},
    {XmNshadowThickness, XmCShadowThickness, XmRHorizontalDimension,
     sizeof(Dimension), Offset(manager.shadow_thickness), XmRImmediate,
     (XtPointer)0}
};

static XmSyntheticResource synthetic_resources[] = {
    {XmNsplitDividerThickness, sizeof(Dimension),
     Offset(split.divider_thickness), XmeFromHorizontalPixels,
     XmeToHorizontalPixels},
    {XmNsplitPosition, sizeof(Dimension), Offset(split.split_position),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNsplitKeyboardStep, sizeof(Dimension), Offset(split.keyboard_step),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNmarginWidth, sizeof(Dimension), Offset(split.margin_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNmarginHeight, sizeof(Dimension), Offset(split.margin_height),
     XmeFromVerticalPixels, XmeToVerticalPixels}
};

#define COffset(field) XtOffsetOf(XmSplitLayoutConstraintRec, split.field)
static XtResource constraint_resources[] = {
    {XmNsplitPaneMinSize, XmCSplitPaneMinSize, XmRHorizontalDimension,
     sizeof(Dimension), COffset(min_size), XmRImmediate, (XtPointer)48},
    {XmNsplitPaneMaxSize, XmCSplitPaneMaxSize, XmRHorizontalDimension,
     sizeof(Dimension), COffset(max_size), XmRImmediate, (XtPointer)0},
    {XmNsplitPaneCollapsible, XmCSplitPaneCollapsible, XmRBoolean,
     sizeof(Boolean), COffset(collapsible), XmRImmediate, (XtPointer)False},
    {XmNsplitPaneCollapsed, XmCSplitPaneCollapsed, XmRBoolean,
     sizeof(Boolean), COffset(collapsed), XmRImmediate, (XtPointer)False}
};

static XmSyntheticResource constraint_synthetic_resources[] = {
    {XmNsplitPaneMinSize, sizeof(Dimension), COffset(min_size),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNsplitPaneMaxSize, sizeof(Dimension), COffset(max_size),
     XmeFromHorizontalPixels, XmeToHorizontalPixels}
};

externaldef(xmsplitlayoutclassrec) XmSplitLayoutClassRec xmSplitLayoutClassRec = {
    {.superclass = (WidgetClass)&xmManagerClassRec,
     .class_name = "XmSplitLayout",
     .widget_size = sizeof(XmSplitLayoutRec),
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
     .constraint_size = sizeof(XmSplitLayoutConstraintRec),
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

externaldef(xmsplitlayoutwidgetclass) WidgetClass xmSplitLayoutWidgetClass =
    (WidgetClass)&xmSplitLayoutClassRec;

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

static unsigned char normalize_orient(unsigned char o)
{
    return (o == XmVERTICAL) ? XmVERTICAL : XmHORIZONTAL;
}

static unsigned char normalize_policy(unsigned char p)
{
    return (p <= XmSPLIT_RESIZE_KEEP_SECOND) ? p : XmSPLIT_RESIZE_PROPORTIONAL;
}

static int clamp_ratio_mille(int r)
{
    if (r < 0) return 0;
    if (r > 1000) return 1000;
    return r;
}

static Boolean is_rtl(XmSplitLayoutWidget sp)
{
    return XmDirectionMatch(_XmGetLayoutDirection((Widget)sp), XmRIGHT_TO_LEFT);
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

static void find_panes(XmSplitLayoutWidget sp, Widget *first_out,
                       Widget *second_out)
{
    Widget first = NULL, second = NULL;
    for (Cardinal i = 0; i < sp->composite.num_children; ++i) {
        Widget ch = sp->composite.children[i];
        if (!ch || ch->core.being_destroyed || !XtIsRectObj(ch) ||
            !XtIsManaged(ch) || !ch->core.constraints)
            continue;
        if (SP_CONSTR(ch)->is_internal)
            continue;
        if (!first)
            first = ch;
        else if (!second)
            second = ch;
    }
    if (first_out) *first_out = first;
    if (second_out) *second_out = second;
}

static void child_preferred(Widget child, const XtWidgetGeometry *override_req,
                            long *out_w, long *out_h)
{
    XmSplitLayoutConstraintPart *c = SP_CONSTR(child);
    XtWidgetGeometry q = {0};
    long w, h;
    XtQueryGeometry(child, NULL, &q);
    w = (q.request_mode & CWWidth) ? (long)q.width : (long)child->core.width;
    h = (q.request_mode & CWHeight) ? (long)q.height : (long)child->core.height;
    if (c->explicit_width > 0) w = (long)c->explicit_width;
    if (c->explicit_height > 0) h = (long)c->explicit_height;
    if (override_req) {
        if (override_req->request_mode & CWWidth) w = (long)override_req->width;
        if (override_req->request_mode & CWHeight) h = (long)override_req->height;
    }
    *out_w = MAX(1L, w);
    *out_h = MAX(1L, h);
}

/* Compute clamped [lo, hi] range for leading pane size inside usable_span. */
static void compute_bounds(Widget first, Widget second, long usable_span,
                           long *lo_out, long *hi_out)
{
    XmSplitLayoutConstraintPart *c1 = first ? SP_CONSTR(first) : NULL;
    XmSplitLayoutConstraintPart *c2 = second ? SP_CONSTR(second) : NULL;
    long min1 = (c1 && !c1->collapsed) ? (long)c1->min_size : 0L;
    long min2 = (c2 && !c2->collapsed) ? (long)c2->min_size : 0L;
    long max1 = (c1 && c1->max_size > 0) ? (long)c1->max_size : usable_span;
    long max2 = (c2 && c2->max_size > 0) ? (long)c2->max_size : usable_span;
    long lo, hi;

    if (c1 && c1->collapsed) {
        *lo_out = 0L;
        *hi_out = 0L;
        return;
    }
    if (c2 && c2->collapsed) {
        *lo_out = usable_span;
        *hi_out = usable_span;
        return;
    }

    if (c1 && c1->collapsible)
        min1 = 0L;
    if (c2 && c2->collapsible)
        min2 = 0L;

    if (min1 + min2 > usable_span && (min1 + min2) > 0L) {
        long scaled1 = (usable_span * min1) / (min1 + min2);
        long scaled2 = usable_span - scaled1;
        min1 = MAX(1L, scaled1);
        min2 = MAX(1L, scaled2);
        if (min1 + min2 > usable_span) {
            min1 = MAX(0L, usable_span / 2L);
            min2 = MAX(0L, usable_span - min1);
        }
    }

    lo = MAX(min1, usable_span - max2);
    hi = MIN(max1, usable_span - min2);
    if (lo < 0L) lo = 0L;
    if (hi > usable_span) hi = usable_span;
    if (hi < lo) {
        long mid = MAX(0L, MIN(usable_span, (lo + hi) / 2L));
        lo = mid;
        hi = mid;
    }
    *lo_out = lo;
    *hi_out = hi;
}

static long usable_span_for(XmSplitLayoutWidget sp, Dimension w, Dimension h,
                            long *div_th_out)
{
    Boolean horiz = (sp->split.orientation == XmHORIZONTAL);
    long shadow = (long)sp->manager.shadow_thickness;
    long pad_x = shadow + (long)sp->split.margin_width;
    long pad_y = shadow + (long)sp->split.margin_height;
    long eff_px = MIN(pad_x, MAX(0L, ((long)w - 1L) / 2L));
    long eff_py = MIN(pad_y, MAX(0L, ((long)h - 1L) / 2L));
    long main_inner = horiz ? MAX(1L, (long)w - 2L * eff_px)
                            : MAX(1L, (long)h - 2L * eff_py);
    long dth = MAX(2L, (long)sp->split.divider_thickness);
    if (dth >= main_inner)
        dth = MAX(1L, main_inner / 3L);
    if (div_th_out)
        *div_th_out = dth;
    return MAX(0L, main_inner - dth);
}

static void natural_size(XmSplitLayoutWidget sp, Widget req_child,
                         const XtWidgetGeometry *req_geom,
                         Dimension *nat_w_out, Dimension *nat_h_out)
{
    Widget first = NULL, second = NULL;
    Boolean horiz = (sp->split.orientation == XmHORIZONTAL);
    long shadow = (long)sp->manager.shadow_thickness;
    long pad_x = shadow + (long)sp->split.margin_width;
    long pad_y = shadow + (long)sp->split.margin_height;
    long dth = MAX(2L, (long)sp->split.divider_thickness);
    long w1 = 0, h1 = 0, w2 = 0, h2 = 0;

    find_panes(sp, &first, &second);
    if (first && !SP_CONSTR(first)->collapsed) {
        child_preferred(first, (first == req_child) ? req_geom : NULL, &w1, &h1);
        if (horiz)
            w1 = MAX(w1, (long)SP_CONSTR(first)->min_size);
        else
            h1 = MAX(h1, (long)SP_CONSTR(first)->min_size);
    }
    if (second && !SP_CONSTR(second)->collapsed) {
        child_preferred(second, (second == req_child) ? req_geom : NULL, &w2, &h2);
        if (horiz)
            w2 = MAX(w2, (long)SP_CONSTR(second)->min_size);
        else
            h2 = MAX(h2, (long)SP_CONSTR(second)->min_size);
    }
    if (first && second) {
        if (horiz) {
            *nat_w_out = clamp_dim(w1 + dth + w2 + 2L * pad_x);
            *nat_h_out = clamp_dim(MAX(MAX(h1, h2), 48L) + 2L * pad_y);
        } else {
            *nat_w_out = clamp_dim(MAX(MAX(w1, w2), 48L) + 2L * pad_x);
            *nat_h_out = clamp_dim(h1 + dth + h2 + 2L * pad_y);
        }
    } else if (first) {
        *nat_w_out = clamp_dim(MAX(w1, 48L) + 2L * pad_x);
        *nat_h_out = clamp_dim(MAX(h1, 48L) + 2L * pad_y);
    } else {
        *nat_w_out = clamp_dim(MAX(120L, 2L * pad_x));
        *nat_h_out = clamp_dim(MAX(80L, 2L * pad_y));
    }
}

static void relayout_now(XmSplitLayoutWidget sp, Boolean negotiate_parent)
{
    Widget first = NULL, second = NULL;
    Widget focused = NULL;
    Boolean hidden_focused = False;
    Boolean horiz, rtl;
    long shadow, pad_x, pad_y, eff_px, eff_py, inner_w, inner_h;

    if (!sp || sp->core.being_destroyed || sp->split.initializing ||
        sp->split.laying_out)
        return;

    sp->split.laying_out = True;
    if (XtIsRealized((Widget)sp))
        focused = XmGetFocusWidget((Widget)sp);

    if (negotiate_parent && (sp->split.automatic_width || sp->split.automatic_height)) {
        Dimension nat_w = 1, nat_h = 1;
        natural_size(sp, NULL, NULL, &nat_w, &nat_h);
        {
            Dimension want_w = sp->split.automatic_width ? nat_w : sp->core.width;
            Dimension want_h = sp->split.automatic_height ? nat_h : sp->core.height;
            if (want_w != sp->core.width || want_h != sp->core.height) {
                XtWidgetGeometry req = {0}, rep = {0};
                req.request_mode = CWWidth | CWHeight;
                req.width = want_w;
                req.height = want_h;
                if (XtMakeGeometryRequest((Widget)sp, &req, &rep) == XtGeometryAlmost) {
                    if (rep.request_mode & CWWidth) req.width = rep.width;
                    if (rep.request_mode & CWHeight) req.height = rep.height;
                    (void)XtMakeGeometryRequest((Widget)sp, &req, NULL);
                }
            }
        }
    }

    find_panes(sp, &first, &second);
    horiz = (sp->split.orientation == XmHORIZONTAL);
    rtl = is_rtl(sp);
    shadow = (long)sp->manager.shadow_thickness;
    pad_x = shadow + (long)sp->split.margin_width;
    pad_y = shadow + (long)sp->split.margin_height;
    eff_px = MIN(pad_x, MAX(0L, ((long)sp->core.width - 1L) / 2L));
    eff_py = MIN(pad_y, MAX(0L, ((long)sp->core.height - 1L) / 2L));
    inner_w = MAX(1L, (long)sp->core.width - 2L * eff_px);
    inner_h = MAX(1L, (long)sp->core.height - 2L * eff_py);

    /* Hide any extra user children beyond the two split panes. */
    for (Cardinal i = 0; i < sp->composite.num_children; ++i) {
        Widget ch = sp->composite.children[i];
        if (!ch || ch->core.being_destroyed || !XtIsRectObj(ch) ||
            !XtIsManaged(ch) || !ch->core.constraints)
            continue;
        if (SP_CONSTR(ch)->is_internal)
            continue;
        if (ch != first && ch != second) {
            set_child_visible(ch, False);
            if (focused == ch)
                hidden_focused = True;
        }
    }

    if (first && second) {
        long dth = 8L;
        long usable = usable_span_for(sp, sp->core.width, sp->core.height, &dth);
        long lo = 0L, hi = usable;
        long pos;

        Boolean sync_ratio_from_pos = False;

        if (sp->split.divider && !sp->split.divider->core.being_destroyed) {
            if (!XtIsManaged(sp->split.divider))
                XtManageChild(sp->split.divider);
            set_child_visible(sp->split.divider, True);
        }

        compute_bounds(first, second, usable, &lo, &hi);
        if (sp->split.last_usable_span > 0 &&
            sp->split.last_usable_span != (Dimension)usable) {
            if (sp->split.resize_policy == XmSPLIT_RESIZE_KEEP_FIRST) {
                pos = (long)sp->split.split_position;
                sync_ratio_from_pos = True;
            } else if (sp->split.resize_policy == XmSPLIT_RESIZE_KEEP_SECOND) {
                long prev_second = MAX(0L, (long)sp->split.last_usable_span -
                                           (long)sp->split.split_position);
                pos = usable - prev_second;
                sync_ratio_from_pos = True;
            } else {
                pos = (usable * (long)sp->split.split_ratio + 500L) / 1000L;
                sp->split.position_explicit = False;
            }
        } else if (sp->split.position_explicit) {
            pos = (long)sp->split.split_position;
            sync_ratio_from_pos = (sp->split.last_usable_span == 0);
        } else {
            pos = (usable * (long)sp->split.split_ratio + 500L) / 1000L;
        }
        {
            Boolean clamped = (pos < lo || pos > hi);
            if (pos < lo) pos = lo;
            if (pos > hi) pos = hi;

            sp->split.split_position = (Dimension)MIN(pos, (long)SHRT_MAX);
            if (clamped && sp->split.resize_policy == XmSPLIT_RESIZE_PROPORTIONAL)
                sp->split.position_explicit = False;
            if (sync_ratio_from_pos && usable > 0L)
                sp->split.split_ratio = clamp_ratio_mille((int)((pos * 1000L + usable / 2L) / usable));
            sp->split.last_usable_span = (Dimension)MIN(usable, (long)SHRT_MAX);
        }

        {
            long size1 = pos;
            long size2 = MAX(0L, usable - size1);
            Boolean vis1 = !SP_CONSTR(first)->collapsed && size1 > 0L;
            Boolean vis2 = !SP_CONSTR(second)->collapsed && size2 > 0L;
            long bw1 = 2L * (long)first->core.border_width;
            long bw2 = 2L * (long)second->core.border_width;

            if (!vis1 && focused == first)
                hidden_focused = True;
            if (!vis2 && focused == second)
                hidden_focused = True;

            if (horiz) {
                long x1, xd, x2;
                if (!rtl) {
                    x1 = eff_px;
                    xd = eff_px + size1;
                    x2 = eff_px + size1 + dth;
                } else {
                    x2 = eff_px;
                    xd = eff_px + size2;
                    x1 = eff_px + size2 + dth;
                }
                set_child_visible(first, vis1);
                if (vis1)
                    XmeConfigureObject(first, clamp_pos(x1), clamp_pos(eff_py),
                                       clamp_dim(MAX(1L, size1 - bw1)),
                                       clamp_dim(MAX(1L, inner_h - bw1)),
                                       first->core.border_width);
                if (sp->split.divider && !sp->split.divider->core.being_destroyed)
                    XmeConfigureObject(sp->split.divider, clamp_pos(xd),
                                       clamp_pos(eff_py), clamp_dim(dth),
                                       clamp_dim(inner_h), 0);
                set_child_visible(second, vis2);
                if (vis2)
                    XmeConfigureObject(second, clamp_pos(x2), clamp_pos(eff_py),
                                       clamp_dim(MAX(1L, size2 - bw2)),
                                       clamp_dim(MAX(1L, inner_h - bw2)),
                                       second->core.border_width);
            } else {
                long y1 = eff_py;
                long yd = eff_py + size1;
                long y2 = eff_py + size1 + dth;
                set_child_visible(first, vis1);
                if (vis1)
                    XmeConfigureObject(first, clamp_pos(eff_px), clamp_pos(y1),
                                       clamp_dim(MAX(1L, inner_w - bw1)),
                                       clamp_dim(MAX(1L, size1 - bw1)),
                                       first->core.border_width);
                if (sp->split.divider && !sp->split.divider->core.being_destroyed)
                    XmeConfigureObject(sp->split.divider, clamp_pos(eff_px),
                                       clamp_pos(yd), clamp_dim(inner_w),
                                       clamp_dim(dth), 0);
                set_child_visible(second, vis2);
                if (vis2)
                    XmeConfigureObject(second, clamp_pos(eff_px), clamp_pos(y2),
                                       clamp_dim(MAX(1L, inner_w - bw2)),
                                       clamp_dim(MAX(1L, size2 - bw2)),
                                       second->core.border_width);
            }
        }
    } else {
        if (sp->split.divider && !sp->split.divider->core.being_destroyed) {
            SplitDividerWidget dw = (SplitDividerWidget)sp->split.divider;
            dw->divider.dragging = False;
            dw->divider.hovered = False;
            if (XtIsManaged(sp->split.divider)) {
                XtUnmanageChild(sp->split.divider);
                if (focused == sp->split.divider)
                    hidden_focused = True;
            }
        }
        if (first) {
            Boolean vis1 = !SP_CONSTR(first)->collapsed;
            long bw1 = 2L * (long)first->core.border_width;
            set_child_visible(first, vis1);
            if (!vis1 && focused == first)
                hidden_focused = True;
            if (vis1)
                XmeConfigureObject(first, clamp_pos(eff_px), clamp_pos(eff_py),
                                   clamp_dim(MAX(1L, inner_w - bw1)),
                                   clamp_dim(MAX(1L, inner_h - bw1)),
                                   first->core.border_width);
        }
    }

    sp->split.laying_out = False;
    if (hidden_focused && !sp->core.being_destroyed)
        XmeNavigChangeManaged((Widget)sp);
}

static Boolean layout_work_proc(XtPointer closure)
{
    XmSplitLayoutWidget sp = (XmSplitLayoutWidget)closure;
    sp->split.layout_work = 0;
    if (!sp->core.being_destroyed)
        relayout_now(sp, True);
    return True;
}

static void schedule_layout(XmSplitLayoutWidget sp)
{
    if (!sp || sp->core.being_destroyed || sp->split.initializing ||
        sp->split.layout_work)
        return;
    sp->split.layout_work = XtAppAddWorkProc(
        XtWidgetToApplicationContext((Widget)sp), layout_work_proc, sp);
}

static void emit_callback(XmSplitLayoutWidget sp, String name, int reason,
                          XEvent *event, Boolean interactive)
{
    XmSplitLayoutCallbackStruct cb;
    if (!sp || sp->core.being_destroyed)
        return;
    cb.reason = reason;
    cb.event = event;
    cb.split_position = sp->split.split_position;
    cb.split_ratio_mille = sp->split.split_ratio;
    cb.interactive = interactive;
    (void)_XmCallCallbacksUntilDestroyed((Widget)sp, name, &cb);
}

static void apply_interactive_position(XmSplitLayoutWidget sp, long target_pos,
                                       Boolean is_drag, Boolean notify,
                                       Boolean preserve_ratio,
                                       Boolean only_if_moved, XEvent *event)
{
    Widget first = NULL, second = NULL;
    long dth = 8L, usable, lo = 0L, hi = 0L;
    Dimension old_pos;

    if (!sp || sp->core.being_destroyed)
        return;
    find_panes(sp, &first, &second);
    if (!first || !second)
        return;

    usable = usable_span_for(sp, sp->core.width, sp->core.height, &dth);
    compute_bounds(first, second, usable, &lo, &hi);
    if (target_pos < lo) target_pos = lo;
    if (target_pos > hi) target_pos = hi;

    if (is_drag && !sp->split.live_resize) {
        /* Report prospective drag position without mutating committed split_position
         * so DividerRelease commits and fires XmNsplitPositionChangedCallback accurately. */
        SplitDividerWidget dw = (SplitDividerWidget)sp->split.divider;
        long prev_drag = dw ? dw->divider.drag_current_pos : (long)sp->split.split_position;
        if (dw)
            dw->divider.drag_current_pos = target_pos;
        if (target_pos != prev_drag) {
            XmSplitLayoutCallbackStruct cb;
            cb.reason = XmSPLIT_REASON_DRAG;
            cb.event = event;
            cb.split_position = (Dimension)MIN(target_pos, (long)SHRT_MAX);
            cb.split_ratio_mille = (usable > 0L)
                ? clamp_ratio_mille((int)((target_pos * 1000L + usable / 2L) / usable))
                : sp->split.split_ratio;
            cb.interactive = True;
            (void)_XmCallCallbacksUntilDestroyed((Widget)sp, XmNsplitDragCallback, &cb);
        }
        return;
    }

    old_pos = sp->split.split_position;
    if (only_if_moved && (Dimension)MIN(target_pos, (long)SHRT_MAX) == old_pos)
        return;
    sp->split.split_position = (Dimension)MIN(target_pos, (long)SHRT_MAX);
    if (preserve_ratio) {
        sp->split.position_explicit = False;
    } else {
        sp->split.position_explicit = True;
        if (usable > 0L)
            sp->split.split_ratio = clamp_ratio_mille((int)((target_pos * 1000L + usable / 2L) / usable));
    }
    sp->split.last_usable_span = (Dimension)MIN(usable, (long)SHRT_MAX);

    relayout_now(sp, False);

    if (sp->core.being_destroyed)
        return;

    if (is_drag) {
        if (sp->split.split_position != old_pos)
            emit_callback(sp, XmNsplitDragCallback, XmSPLIT_REASON_DRAG, event, True);
    } else if (notify && sp->split.split_position != old_pos) {
        emit_callback(sp, XmNsplitPositionChangedCallback,
                      XmSPLIT_REASON_POSITION_CHANGED, event, event != NULL);
    }
}

/* ---- Internal divider primitive methods ---- */

static void sync_divider_cursor(XmSplitLayoutWidget sp)
{
    SplitDividerWidget dw;
    unsigned char orient;
    Cursor next;

    if (!sp || sp->core.being_destroyed || !sp->split.divider ||
        sp->split.divider->core.being_destroyed ||
        !XtIsRealized(sp->split.divider))
        return;
    dw = (SplitDividerWidget)sp->split.divider;
    orient = sp->split.orientation;
    if (dw->divider.cursor != None && dw->divider.cursor_orient == orient)
        return;
    next = XCreateFontCursor(XtDisplay((Widget)dw),
                             orient == XmHORIZONTAL ? XC_sb_h_double_arrow
                                                    : XC_sb_v_double_arrow);
    if (next != None) {
        XDefineCursor(XtDisplay((Widget)dw), XtWindow((Widget)dw), next);
        if (dw->divider.cursor != None)
            XFreeCursor(XtDisplay((Widget)dw), dw->divider.cursor);
        dw->divider.cursor = next;
        dw->divider.cursor_orient = orient;
    }
}

static void DividerInitialize(Widget req, Widget w, ArgList args, Cardinal *n)
{
    SplitDividerWidget dw = (SplitDividerWidget)w;
    XGCValues vals;
    (void)req;
    (void)args;
    (void)n;
    dw->divider.cursor = None;
    dw->divider.dragging = False;
    dw->divider.hovered = False;
    dw->divider.drag_start_root = 0;
    dw->divider.drag_start_pos = 0;
    dw->divider.drag_current_pos = 0;
    dw->divider.cursor_orient = XmHORIZONTAL;
    vals.foreground = dw->primitive.bottom_shadow_color;
    dw->divider.draw_gc = XtAllocateGC(w, 0, GCForeground, &vals, GCForeground, 0);
}

static void DividerRealize(Widget w, XtValueMask *mask,
                           XSetWindowAttributes *attrs)
{
    Widget parent = XtParent(w);
    (*xmPrimitiveClassRec.core_class.realize)(w, mask, attrs);
    if (parent && XmIsSplitLayout(parent))
        sync_divider_cursor((XmSplitLayoutWidget)parent);
}

static void DividerDestroy(Widget w)
{
    SplitDividerWidget dw = (SplitDividerWidget)w;
    if (dw->divider.cursor != None) {
        XFreeCursor(XtDisplay(w), dw->divider.cursor);
        dw->divider.cursor = None;
    }
    if (dw->divider.draw_gc) {
        XtReleaseGC(w, dw->divider.draw_gc);
        dw->divider.draw_gc = NULL;
    }
}

static void DividerRedisplay(Widget w, XEvent *event, Region region)
{
    SplitDividerWidget dw = (SplitDividerWidget)w;
    Widget parent = XtParent(w);
    Display *dpy = XtDisplay(w);
    Window win = XtWindow(w);
    int wd = (int)w->core.width;
    int ht = (int)w->core.height;
    Boolean horiz = (parent && XmIsSplitLayout(parent))
                        ? (((XmSplitLayoutWidget)parent)->split.orientation == XmHORIZONTAL)
                        : True;
    (void)event;
    (void)region;

    if (!XtIsRealized(w) || w->core.being_destroyed || !dw->divider.draw_gc ||
        wd <= 0 || ht <= 0)
        return;

    XClearWindow(dpy, win);

    /* Center separator line */
    XSetForeground(dpy, dw->divider.draw_gc, dw->primitive.bottom_shadow_color);
    if (horiz) {
        int cx = wd / 2;
        XDrawLine(dpy, win, dw->divider.draw_gc, cx, 0, cx, ht - 1);
    } else {
        int cy = ht / 2;
        XDrawLine(dpy, win, dw->divider.draw_gc, 0, cy, wd - 1, cy);
    }

    /* Centered 3-dot grip indicator */
    XSetForeground(dpy, dw->divider.draw_gc,
                   (dw->divider.dragging || dw->divider.hovered ||
                    dw->primitive.highlighted)
                       ? dw->primitive.foreground
                       : dw->primitive.bottom_shadow_color);
    for (int d = -1; d <= 1; ++d) {
        int gx = horiz ? (wd / 2 - 1) : (wd / 2 + d * 6 - 1);
        int gy = horiz ? (ht / 2 + d * 6 - 1) : (ht / 2 - 1);
        if (gx >= 0 && gy >= 0 && gx + 2 <= wd && gy + 2 <= ht)
            XFillRectangle(dpy, win, dw->divider.draw_gc, gx, gy, 2, 2);
    }

    if (dw->primitive.highlighted && dw->primitive.highlight_thickness > 0) {
        XtWidgetProc hl = ((XmPrimitiveWidgetClass)XtClass(w))
                              ->primitive_class.border_highlight;
        if (hl)
            (*hl)(w);
    }
}

static void DividerEnter(Widget w, XEvent *event, String *params, Cardinal *n)
{
    SplitDividerWidget dw = (SplitDividerWidget)w;
    (void)event;
    (void)params;
    (void)n;
    dw->divider.hovered = True;
    DividerRedisplay(w, NULL, NULL);
}

static void DividerLeave(Widget w, XEvent *event, String *params, Cardinal *n)
{
    SplitDividerWidget dw = (SplitDividerWidget)w;
    (void)event;
    (void)params;
    (void)n;
    dw->divider.hovered = False;
    DividerRedisplay(w, NULL, NULL);
}

static void DividerUnmap(Widget w, XEvent *event, String *params, Cardinal *n)
{
    SplitDividerWidget dw = (SplitDividerWidget)w;
    (void)event;
    (void)params;
    (void)n;
    dw->divider.dragging = False;
    dw->divider.hovered = False;
}

static void DividerArm(Widget w, XEvent *event, String *params, Cardinal *n)
{
    SplitDividerWidget dw = (SplitDividerWidget)w;
    Widget parent = XtParent(w);
    XmSplitLayoutWidget sp;
    (void)params;
    (void)n;

    if (!parent || !XmIsSplitLayout(parent) || parent->core.being_destroyed ||
        !XtIsSensitive(w) || !XtIsSensitive(parent) || !event)
        return;
    sp = (XmSplitLayoutWidget)parent;
    (void)XmProcessTraversal(w, XmTRAVERSE_CURRENT);
    dw->divider.dragging = True;
    dw->divider.drag_start_pos = (long)sp->split.split_position;
    dw->divider.drag_current_pos = dw->divider.drag_start_pos;
    dw->divider.drag_start_root = (sp->split.orientation == XmHORIZONTAL)
                                      ? event->xbutton.x_root
                                      : event->xbutton.y_root;
    DividerRedisplay(w, NULL, NULL);
}

static void DividerDrag(Widget w, XEvent *event, String *params, Cardinal *n)
{
    SplitDividerWidget dw = (SplitDividerWidget)w;
    Widget parent = XtParent(w);
    XmSplitLayoutWidget sp;
    int cur_root;
    long delta;
    (void)params;
    (void)n;

    if (!dw->divider.dragging || !parent || !XmIsSplitLayout(parent) ||
        parent->core.being_destroyed || !event)
        return;
    sp = (XmSplitLayoutWidget)parent;
    cur_root = (sp->split.orientation == XmHORIZONTAL)
                   ? event->xmotion.x_root
                   : event->xmotion.y_root;
    delta = (long)(cur_root - dw->divider.drag_start_root);
    if (sp->split.orientation == XmHORIZONTAL && is_rtl(sp))
        delta = -delta;
    apply_interactive_position(sp, dw->divider.drag_start_pos + delta,
                               True, False, False, True, event);
}

static void DividerRelease(Widget w, XEvent *event, String *params, Cardinal *n)
{
    SplitDividerWidget dw = (SplitDividerWidget)w;
    Widget parent = XtParent(w);
    XmSplitLayoutWidget sp;
    long delta = 0L;
    long target;
    (void)params;
    (void)n;

    if (!dw->divider.dragging)
        return;
    dw->divider.dragging = False;
    if (!parent || !XmIsSplitLayout(parent) || parent->core.being_destroyed)
        return;
    sp = (XmSplitLayoutWidget)parent;
    if (event) {
        int cur_root = (sp->split.orientation == XmHORIZONTAL)
                           ? event->xbutton.x_root
                           : event->xbutton.y_root;
        delta = (long)(cur_root - dw->divider.drag_start_root);
        if (sp->split.orientation == XmHORIZONTAL && is_rtl(sp))
            delta = -delta;
    }
    target = dw->divider.drag_start_pos + delta;
    if (!sp->split.live_resize) {
        apply_interactive_position(sp, target, False, True, False, True, event);
    } else {
        /* Commit position changed notification after live drag. */
        Widget f = NULL, s = NULL;
        find_panes(sp, &f, &s);
        if (f && s) {
            long dth = 8L;
            long usable = usable_span_for(sp, sp->core.width, sp->core.height, &dth);
            long lo = 0L, hi = usable;
            compute_bounds(f, s, usable, &lo, &hi);
            if (target < lo) target = lo;
            if (target > hi) target = hi;
            if (target != dw->divider.drag_start_pos ||
                target != (long)sp->split.split_position) {
                sp->split.split_position = (Dimension)MIN(target, (long)SHRT_MAX);
                sp->split.position_explicit = True;
                if (usable > 0L)
                    sp->split.split_ratio = clamp_ratio_mille((int)((target * 1000L + usable / 2L) / usable));
                sp->split.last_usable_span = (Dimension)MIN(usable, (long)SHRT_MAX);
                relayout_now(sp, False);
                if (!sp->core.being_destroyed && target != dw->divider.drag_start_pos)
                    emit_callback(sp, XmNsplitPositionChangedCallback,
                                  XmSPLIT_REASON_POSITION_CHANGED, event, True);
            }
        }
    }
    if (!w->core.being_destroyed)
        DividerRedisplay(w, NULL, NULL);
}

static void DividerKey(Widget w, XEvent *event, String *params, Cardinal *n)
{
    Widget parent = XtParent(w);
    XmSplitLayoutWidget sp;
    Boolean horiz, rtl;
    long step;
    long cur, target;
    const char *dir;
    const char *mode;

    if (!parent || !XmIsSplitLayout(parent) || parent->core.being_destroyed ||
        !XtIsSensitive(w) || !XtIsSensitive(parent) || !params || !n || *n < 1)
        return;

    sp = (XmSplitLayoutWidget)parent;
    horiz = (sp->split.orientation == XmHORIZONTAL);
    rtl = is_rtl(sp);
    dir = params[0];
    mode = (*n >= 2) ? params[1] : "normal";
    step = MAX(1L, (long)sp->split.keyboard_step);
    if (!strcmp(mode, "fine"))
        step = MAX(1L, step / 4L);
    else if (!strcmp(mode, "page"))
        step = step * 4L;

    cur = (long)sp->split.split_position;
    target = cur;

    if (!strcmp(dir, "left") && horiz) {
        target = cur + (rtl ? step : -step);
    } else if (!strcmp(dir, "right") && horiz) {
        target = cur + (rtl ? -step : step);
    } else if (!strcmp(dir, "up") && !horiz) {
        target = cur - step;
    } else if (!strcmp(dir, "down") && !horiz) {
        target = cur + step;
    } else if (!strcmp(dir, "dec")) {
        target = cur - step;
    } else if (!strcmp(dir, "inc")) {
        target = cur + step;
    } else if (!strcmp(dir, "min")) {
        target = 0L;
    } else if (!strcmp(dir, "max")) {
        target = (long)SHRT_MAX;
    } else if (!strcmp(dir, "reset")) {
        long dth = 8L;
        long usable = usable_span_for(sp, sp->core.width, sp->core.height, &dth);
        sp->split.split_ratio = 500;
        apply_interactive_position(sp, (usable * 500L + 500L) / 1000L,
                                   False, True, True, False, event);
        return;
    } else {
        return;
    }

    apply_interactive_position(sp, target, False, True, False, True, event);
}

/* ---- XmSplitLayout manager methods ---- */

static void Initialize(Widget request, Widget widget, ArgList args,
                       Cardinal *num_args)
{
    XmSplitLayoutWidget sp = (XmSplitLayoutWidget)widget;
    Dimension nat_w = 1, nat_h = 1;
    (void)args;
    (void)num_args;

    sp->split.initializing = True;
    sp->split.laying_out = False;
    sp->split.processing_constraints = False;
    sp->split.creating_internal = False;
    sp->split.layout_work = 0;
    sp->split.last_usable_span = 0;
    sp->split.automatic_width = (request->core.width == 0);
    sp->split.automatic_height = (request->core.height == 0);
    sp->split.orientation = normalize_orient(sp->split.orientation);
    sp->split.resize_policy = normalize_policy(sp->split.resize_policy);
    sp->split.split_ratio = clamp_ratio_mille(sp->split.split_ratio);
    sp->split.position_explicit = (sp->split.split_position > 0);
    if (sp->split.divider_thickness < 2)
        sp->split.divider_thickness = 2;
    if (sp->split.keyboard_step < 1)
        sp->split.keyboard_step = 1;

    sp->split.creating_internal = True;
    sp->split.divider = XtVaCreateWidget(
        "divider", splitDividerWidgetClass, widget,
        XmNwidth, sp->split.divider_thickness,
        XmNheight, sp->split.divider_thickness,
        NULL);
    sp->split.creating_internal = False;

    natural_size(sp, NULL, NULL, &nat_w, &nat_h);
    if (sp->split.automatic_width)
        sp->core.width = nat_w;
    if (sp->split.automatic_height)
        sp->core.height = nat_h;
    sp->split.initializing = False;
}

static void Destroy(Widget widget)
{
    XmSplitLayoutWidget sp = (XmSplitLayoutWidget)widget;
    if (sp->split.layout_work) {
        XtRemoveWorkProc(sp->split.layout_work);
        sp->split.layout_work = 0;
    }
    sp->split.divider = NULL;
}

static void Resize(Widget widget)
{
    relayout_now((XmSplitLayoutWidget)widget, False);
}

static void Redisplay(Widget widget, XEvent *event, Region region)
{
    XmSplitLayoutWidget sp = (XmSplitLayoutWidget)widget;
    XmeRedisplayGadgets(widget, event, region);
    if (XtIsRealized(widget) && !sp->core.being_destroyed &&
        sp->manager.shadow_thickness > 0 && sp->core.width > 0 &&
        sp->core.height > 0) {
        XmeDrawShadows(XtDisplay(widget), XtWindow(widget),
                       sp->manager.top_shadow_GC, sp->manager.bottom_shadow_GC,
                       0, 0, sp->core.width, sp->core.height,
                       sp->manager.shadow_thickness, XmSHADOW_OUT);
    }
}

static void ChangeManaged(Widget widget)
{
    XmSplitLayoutWidget sp = (XmSplitLayoutWidget)widget;
    if (!sp->split.initializing && !sp->split.laying_out && !sp->core.being_destroyed) {
        relayout_now(sp, True);
        XmeNavigChangeManaged(widget);
    }
}

static Boolean SetValues(Widget old_w, Widget req_w, Widget new_w,
                         ArgList args, Cardinal *num_args)
{
    XmSplitLayoutWidget old = (XmSplitLayoutWidget)old_w;
    XmSplitLayoutWidget sp = (XmSplitLayoutWidget)new_w;
    Boolean layout_changed = False;
    Boolean redraw = False;
    Boolean explicit_pos_set = False;
    Boolean explicit_ratio_set = False;
    (void)req_w;

    if (args && num_args) {
        for (Cardinal i = 0; i < *num_args; ++i) {
            if (!args[i].name)
                continue;
            if (!strcmp(args[i].name, XmNwidth))
                sp->split.automatic_width = ((Dimension)args[i].value == 0);
            else if (!strcmp(args[i].name, XmNheight))
                sp->split.automatic_height = ((Dimension)args[i].value == 0);
            else if (!strcmp(args[i].name, XmNsplitPosition))
                explicit_pos_set = True;
            else if (!strcmp(args[i].name, XmNsplitRatio))
                explicit_ratio_set = True;
        }
    }

    sp->split.orientation = normalize_orient(sp->split.orientation);
    sp->split.resize_policy = normalize_policy(sp->split.resize_policy);
    sp->split.split_ratio = clamp_ratio_mille(sp->split.split_ratio);
    if (sp->split.divider_thickness < 2)
        sp->split.divider_thickness = 2;
    if (sp->split.keyboard_step < 1)
        sp->split.keyboard_step = 1;

    if (explicit_pos_set) {
        sp->split.position_explicit = (sp->split.split_position > 0);
        sp->split.last_usable_span = 0;
        layout_changed = True;
    } else if (explicit_ratio_set) {
        sp->split.position_explicit = False;
        sp->split.last_usable_span = 0;
        layout_changed = True;
    }

    if (old->split.orientation != sp->split.orientation) {
        sync_divider_cursor(sp);
        layout_changed = True;
    }
    if (old->split.divider_thickness != sp->split.divider_thickness ||
        old->split.split_position != sp->split.split_position ||
        old->split.split_ratio != sp->split.split_ratio ||
        old->split.resize_policy != sp->split.resize_policy ||
        old->split.margin_width != sp->split.margin_width ||
        old->split.margin_height != sp->split.margin_height ||
        old->split.automatic_width != sp->split.automatic_width ||
        old->split.automatic_height != sp->split.automatic_height ||
        old->core.width != sp->core.width ||
        old->core.height != sp->core.height ||
        sp->core.width == 0 || sp->core.height == 0 ||
        old->manager.shadow_thickness != sp->manager.shadow_thickness ||
        old->manager.string_direction != sp->manager.string_direction) {
        layout_changed = True;
    }
    if (old->manager.shadow_thickness != sp->manager.shadow_thickness)
        redraw = True;

    if (layout_changed) {
        Dimension nat_w = 1, nat_h = 1;
        natural_size(sp, NULL, NULL, &nat_w, &nat_h);
        if (sp->split.automatic_width)
            sp->core.width = nat_w;
        if (sp->split.automatic_height)
            sp->core.height = nat_h;
        if (sp->core.width == old->core.width && sp->core.height == old->core.height)
            relayout_now(sp, False);
        else
            schedule_layout(sp);
    }

    return redraw;
}

static XtGeometryResult GeometryManager(Widget child, XtWidgetGeometry *request,
                                        XtWidgetGeometry *reply)
{
    XmSplitLayoutWidget sp = (XmSplitLayoutWidget)XtParent(child);
    Boolean query_only = (request->request_mode & XtCWQueryOnly) != 0;

    if (!sp || sp->core.being_destroyed || sp->split.laying_out)
        return XtGeometryNo;
    if (sp->split.processing_constraints) {
        sp->split.processing_constraints = False;
        relayout_now(sp, True);
        return XtGeometryNo;
    }
    if ((request->request_mode & (CWX | CWY | CWSibling | CWStackMode)) &&
        !(request->request_mode & (CWWidth | CWHeight)))
        return XtGeometryNo;
    if (!(request->request_mode & (CWWidth | CWHeight)))
        return XtGeometryNo;

    if (query_only) {
        if (reply) {
            reply->request_mode = CWWidth | CWHeight;
            reply->width = child->core.width;
            reply->height = child->core.height;
        }
        if ((!(request->request_mode & CWWidth) || request->width == child->core.width) &&
            (!(request->request_mode & CWHeight) || request->height == child->core.height))
            return XtGeometryYes;
        return XtGeometryNo;
    }

    if ((!(request->request_mode & CWWidth) || request->width == child->core.width) &&
        (!(request->request_mode & CWHeight) || request->height == child->core.height))
        return XtGeometryYes;

    if (reply) {
        reply->request_mode = CWWidth | CWHeight;
        reply->width = child->core.width;
        reply->height = child->core.height;
    }
    return XtGeometryNo;
}

static XtGeometryResult QueryGeometry(Widget widget, XtWidgetGeometry *request,
                                      XtWidgetGeometry *reply)
{
    XmSplitLayoutWidget sp = (XmSplitLayoutWidget)widget;
    Dimension nat_w = 1, nat_h = 1;
    natural_size(sp, NULL, NULL, &nat_w, &nat_h);
    reply->request_mode = CWWidth | CWHeight;
    reply->width = sp->split.automatic_width ? nat_w : sp->core.width;
    reply->height = sp->split.automatic_height ? nat_h : sp->core.height;
    return XmeReplyToQueryGeometry(widget, request, reply);
}

static void ConstraintInitialize(Widget request, Widget new_w, ArgList args,
                                 Cardinal *num_args)
{
    XmSplitLayoutWidget sp = (XmSplitLayoutWidget)XtParent(new_w);
    XmSplitLayoutConstraintPart *c = SP_CONSTR(new_w);
    (void)args;
    (void)num_args;
    c->is_internal = sp->split.creating_internal;
    c->explicit_width = request->core.width;
    c->explicit_height = request->core.height;
}

static void ConstraintDestroy(Widget child)
{
    Widget parent = XtParent(child);
    if (!parent || !XmIsSplitLayout(parent))
        return;
    {
        XmSplitLayoutWidget sp = (XmSplitLayoutWidget)parent;
        if (sp->split.divider == child)
            sp->split.divider = NULL;
        if (!sp->core.being_destroyed)
            schedule_layout(sp);
    }
}

static Boolean ConstraintSetValues(Widget old_w, Widget req_w, Widget new_w,
                                   ArgList args, Cardinal *num_args)
{
    XmSplitLayoutWidget sp = (XmSplitLayoutWidget)XtParent(new_w);
    XmSplitLayoutConstraintPart *old_c = SP_CONSTR(old_w);
    XmSplitLayoutConstraintPart *new_c = SP_CONSTR(new_w);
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

    if (old_c->min_size != new_c->min_size ||
        old_c->max_size != new_c->max_size ||
        old_c->collapsible != new_c->collapsible ||
        old_c->collapsed != new_c->collapsed) {
        changed = True;
    }

    if (changed && sp && !sp->core.being_destroyed && !sp->split.initializing) {
        if (XtIsManaged(new_w)) {
            sp->split.processing_constraints = True;
            if (new_w->core.x == old_w->core.x) {
                if (new_w->core.x < SHRT_MAX)
                    new_w->core.x++;
                else
                    new_w->core.x--;
            }
        } else {
            schedule_layout(sp);
        }
    }
    return False;
}

void _XmSplitLayoutRefreshGeometry(Widget widget)
{
    if (widget && XmIsSplitLayout(widget) && !widget->core.being_destroyed)
        relayout_now((XmSplitLayoutWidget)widget, True);
}

Widget XmSplitLayoutGetFirstPane(Widget split)
{
    Widget first = NULL;
    if (!split || !XmIsSplitLayout(split) || split->core.being_destroyed)
        return NULL;
    find_panes((XmSplitLayoutWidget)split, &first, NULL);
    return first;
}

Widget XmSplitLayoutGetSecondPane(Widget split)
{
    Widget second = NULL;
    if (!split || !XmIsSplitLayout(split) || split->core.being_destroyed)
        return NULL;
    find_panes((XmSplitLayoutWidget)split, NULL, &second);
    return second;
}

Widget XmSplitLayoutGetDivider(Widget split)
{
    if (!split || !XmIsSplitLayout(split) || split->core.being_destroyed)
        return NULL;
    return ((XmSplitLayoutWidget)split)->split.divider;
}

Boolean XmSplitLayoutSetPosition(Widget split, Dimension position,
                                 Boolean notify)
{
    XmSplitLayoutWidget sp;
    if (!split || !XmIsSplitLayout(split) || split->core.being_destroyed)
        return False;
    sp = (XmSplitLayoutWidget)split;
    apply_interactive_position(sp, (long)position, False, notify, False, False, NULL);
    return True;
}

Dimension XmSplitLayoutGetPosition(Widget split)
{
    if (!split || !XmIsSplitLayout(split) || split->core.being_destroyed)
        return 0;
    return ((XmSplitLayoutWidget)split)->split.split_position;
}

Boolean XmSplitLayoutSetRatio(Widget split, double ratio, Boolean notify)
{
    XmSplitLayoutWidget sp;
    long dth = 8L, usable, target;
    int mille;
    if (!split || !XmIsSplitLayout(split) || split->core.being_destroyed ||
        !isfinite(ratio))
        return False;
    sp = (XmSplitLayoutWidget)split;
    if (ratio < 0.0) ratio = 0.0;
    if (ratio > 1.0) ratio = 1.0;
    mille = clamp_ratio_mille((int)llround(ratio * 1000.0));
    sp->split.split_ratio = mille;
    usable = usable_span_for(sp, sp->core.width, sp->core.height, &dth);
    target = (usable * (long)mille + 500L) / 1000L;
    apply_interactive_position(sp, target, False, notify, True, False, NULL);
    if (!sp->core.being_destroyed)
        sp->split.position_explicit = False;
    return True;
}

double XmSplitLayoutGetRatio(Widget split)
{
    if (!split || !XmIsSplitLayout(split) || split->core.being_destroyed)
        return 0.0;
    return (double)((XmSplitLayoutWidget)split)->split.split_ratio / 1000.0;
}

Boolean XmSplitLayoutMoveBy(Widget split, int delta, Boolean notify)
{
    XmSplitLayoutWidget sp;
    if (!split || !XmIsSplitLayout(split) || split->core.being_destroyed)
        return False;
    sp = (XmSplitLayoutWidget)split;
    apply_interactive_position(sp, (long)sp->split.split_position + (long)delta,
                               False, notify, False, True, NULL);
    return True;
}

void XmSplitLayoutRelayout(Widget split)
{
    if (split && XmIsSplitLayout(split) && !split->core.being_destroyed)
        relayout_now((XmSplitLayoutWidget)split, True);
}

Widget XmCreateSplitLayout(Widget parent, char *name, ArgList args,
                           Cardinal arg_count)
{
    return XtCreateWidget(name, xmSplitLayoutWidgetClass, parent, args, arg_count);
}

Widget XmVaCreateSplitLayout(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmSplitLayoutWidgetClass, parent, False,
                               var, count);
    va_end(var);
    return widget;
}

Widget XmVaCreateManagedSplitLayout(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmSplitLayoutWidgetClass, parent, True,
                               var, count);
    va_end(var);
    return widget;
}
