/* Additive WP-33 XmOverlayLayout z-ordered stacking and hit-testing manager. */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <limits.h>
#include <stdint.h>
#include <string.h>
#include <X11/IntrinsicP.h>
#include <X11/extensions/shape.h>
#include <Xm/DrawP.h>
#include <Xm/GadgetP.h>
#include <Xm/OverlayLayoutP.h>
#include <Xm/VaSimpleP.h>
#include <Xm/XmP.h>
#include "XmI.h"

#define OL_CONSTR(w) (&((XmOverlayLayoutConstraintPtr)((w)->core.constraints))->overlay)

typedef struct {
    Widget child;
    Cardinal composite_index;
    int z_order;
    Position x;
    Position y;
    Dimension width;
    Dimension height;
    Dimension border_width;
    Boolean visible;
} OverlayRect;

static void Initialize(Widget, Widget, ArgList, Cardinal *);
static void Realize(Widget, XtValueMask *, XSetWindowAttributes *);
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
static Widget ObjectAtPoint(Widget, Position, Position);
static void relayout_now(XmOverlayLayoutWidget, Boolean);

#define Offset(field) XtOffsetOf(XmOverlayLayoutRec, field)
static XtResource resources[] = {
    {XmNmarginWidth, XmCMarginWidth, XmRHorizontalDimension, sizeof(Dimension),
     Offset(overlay.margin_width), XmRImmediate, (XtPointer)0},
    {XmNmarginHeight, XmCMarginHeight, XmRVerticalDimension, sizeof(Dimension),
     Offset(overlay.margin_height), XmRImmediate, (XtPointer)0},
    {XmNtraversalOn, XmCTraversalOn, XmRBoolean, sizeof(Boolean),
     Offset(manager.traversal_on), XmRImmediate, (XtPointer)True},
    {XmNshadowThickness, XmCShadowThickness, XmRHorizontalDimension,
     sizeof(Dimension), Offset(manager.shadow_thickness), XmRImmediate,
     (XtPointer)0}
};

static XmSyntheticResource synthetic_resources[] = {
    {XmNmarginWidth, sizeof(Dimension), Offset(overlay.margin_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNmarginHeight, sizeof(Dimension), Offset(overlay.margin_height),
     XmeFromVerticalPixels, XmeToVerticalPixels}
};

#define COffset(field) XtOffsetOf(XmOverlayLayoutConstraintRec, overlay.field)
static XtResource constraint_resources[] = {
    {XmNoverlayZOrder, XmCOverlayZOrder, XmRInt, sizeof(int),
     COffset(z_order), XmRImmediate, (XtPointer)0},
    {XmNoverlayHorizontalAlignment, XmCOverlayHorizontalAlignment,
     XmRUnsignedChar, sizeof(unsigned char), COffset(horizontal_alignment),
     XmRImmediate, (XtPointer)XmOVERLAY_ALIGN_FILL},
    {XmNoverlayVerticalAlignment, XmCOverlayVerticalAlignment,
     XmRUnsignedChar, sizeof(unsigned char), COffset(vertical_alignment),
     XmRImmediate, (XtPointer)XmOVERLAY_ALIGN_FILL},
    {XmNoverlayMarginLeft, XmCOverlayMarginLeft, XmRHorizontalDimension,
     sizeof(Dimension), COffset(margin_left), XmRImmediate, (XtPointer)0},
    {XmNoverlayMarginRight, XmCOverlayMarginRight, XmRHorizontalDimension,
     sizeof(Dimension), COffset(margin_right), XmRImmediate, (XtPointer)0},
    {XmNoverlayMarginTop, XmCOverlayMarginTop, XmRVerticalDimension,
     sizeof(Dimension), COffset(margin_top), XmRImmediate, (XtPointer)0},
    {XmNoverlayMarginBottom, XmCOverlayMarginBottom, XmRVerticalDimension,
     sizeof(Dimension), COffset(margin_bottom), XmRImmediate, (XtPointer)0},
    {XmNoverlayVisible, XmCOverlayVisible, XmRBoolean, sizeof(Boolean),
     COffset(visible), XmRImmediate, (XtPointer)True},
    {XmNoverlayPassThrough, XmCOverlayPassThrough, XmRBoolean, sizeof(Boolean),
     COffset(pass_through), XmRImmediate, (XtPointer)False},
    {XmNoverlayIncludeInSize, XmCOverlayIncludeInSize, XmRBoolean,
     sizeof(Boolean), COffset(include_in_size), XmRImmediate, (XtPointer)True}
};

static XmSyntheticResource constraint_synthetic_resources[] = {
    {XmNoverlayMarginLeft, sizeof(Dimension), COffset(margin_left),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNoverlayMarginRight, sizeof(Dimension), COffset(margin_right),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNoverlayMarginTop, sizeof(Dimension), COffset(margin_top),
     XmeFromVerticalPixels, XmeToVerticalPixels},
    {XmNoverlayMarginBottom, sizeof(Dimension), COffset(margin_bottom),
     XmeFromVerticalPixels, XmeToVerticalPixels}
};

static XmManagerClassExtRec overlayManagerClassExtRec = {
    NULL,
    NULLQUARK,
    XmManagerClassExtVersion,
    sizeof(XmManagerClassExtRec),
    XmInheritTraversalChildrenProc,     /* traversal_children */
    ObjectAtPoint                       /* object_at_point */
};

externaldef(xmoverlaylayoutclassrec) XmOverlayLayoutClassRec xmOverlayLayoutClassRec = {
    {.superclass = (WidgetClass)&xmManagerClassRec,
     .class_name = "XmOverlayLayout",
     .widget_size = sizeof(XmOverlayLayoutRec),
     .initialize = Initialize,
     .realize = Realize,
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
     .constraint_size = sizeof(XmOverlayLayoutConstraintRec),
     .initialize = ConstraintInitialize,
     .destroy = ConstraintDestroy,
     .set_values = ConstraintSetValues},
    {.translations = XtInheritTranslations,
     .syn_resources = synthetic_resources,
     .num_syn_resources = XtNumber(synthetic_resources),
     .syn_constraint_resources = constraint_synthetic_resources,
     .num_syn_constraint_resources = XtNumber(constraint_synthetic_resources),
     .parent_process = XmInheritParentProcess,
     .extension = (XtPointer)&overlayManagerClassExtRec},
    {NULL}
};

externaldef(xmoverlaylayoutwidgetclass) WidgetClass xmOverlayLayoutWidgetClass =
    (WidgetClass)&xmOverlayLayoutClassRec;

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

static unsigned char normalize_align(unsigned char a)
{
    return (a <= XmOVERLAY_ALIGN_END) ? a : XmOVERLAY_ALIGN_FILL;
}

static Boolean is_rtl(XmOverlayLayoutWidget ol)
{
    return XmDirectionMatch(_XmGetLayoutDirection((Widget)ol), XmRIGHT_TO_LEFT);
}

static Boolean is_layout_child(Widget child)
{
    return child != NULL && !child->core.being_destroyed &&
           XtIsRectObj(child) && XtIsManaged(child) &&
           child->core.constraints != NULL;
}

static void child_preferred(Widget child, const XtWidgetGeometry *override_req,
                            long *out_w, long *out_h, Dimension *out_bw)
{
    XmOverlayLayoutConstraintPart *c = OL_CONSTR(child);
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
    *out_w = MAX(1L, w);
    *out_h = MAX(1L, h);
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

static void sync_pass_through(Widget child)
{
#ifdef ShapeInput
    int ev_base = 0, err_base = 0;
    if (!child || child->core.being_destroyed || !XtIsWidget(child) ||
        !XtIsRealized(child) || !child->core.constraints)
        return;
    if (!XShapeQueryExtension(XtDisplay(child), &ev_base, &err_base))
        return;
    if (OL_CONSTR(child)->pass_through) {
        XShapeCombineRectangles(XtDisplay(child), XtWindow(child),
                                ShapeInput, 0, 0, NULL, 0, ShapeSet, YXBanded);
    } else {
        XShapeCombineMask(XtDisplay(child), XtWindow(child),
                          ShapeInput, 0, 0, None, ShapeSet);
    }
#else
    (void)child;
#endif
}

/* Stable insertion sort ascending by (z_order, composite_index). */
static void sort_z_order(OverlayRect *rects, Cardinal count)
{
    for (Cardinal i = 1; i < count; ++i) {
        OverlayRect key = rects[i];
        Cardinal j = i;
        while (j > 0 &&
               (rects[j - 1].z_order > key.z_order ||
                (rects[j - 1].z_order == key.z_order &&
                 rects[j - 1].composite_index > key.composite_index))) {
            rects[j] = rects[j - 1];
            --j;
        }
        rects[j] = key;
    }
}

static Cardinal solve_overlay(XmOverlayLayoutWidget ol, Dimension avail_w,
                              Dimension avail_h, Boolean use_avail_w,
                              Boolean use_avail_h, Widget req_child,
                              const XtWidgetGeometry *req_geom,
                              OverlayRect *out_rects, Dimension *nat_w_out,
                              Dimension *nat_h_out)
{
    Cardinal total = ol->composite.num_children;
    Boolean rtl = is_rtl(ol);
    long shadow = (long)ol->manager.shadow_thickness;
    long pad_x = shadow + (long)ol->overlay.margin_width;
    long pad_y = shadow + (long)ol->overlay.margin_height;
    long max_w = 1L, max_h = 1L;
    Boolean any_included = False;

    for (Cardinal i = 0; i < total; ++i) {
        Widget ch = ol->composite.children[i];
        XmOverlayLayoutConstraintPart *c;
        long pw = 1, ph = 1;
        Dimension bw = 0;

        if (!is_layout_child(ch) || !OL_CONSTR(ch)->visible)
            continue;
        c = OL_CONSTR(ch);
        if (!c->include_in_size)
            continue;
        child_preferred(ch, (ch == req_child) ? req_geom : NULL, &pw, &ph, &bw);
        {
            long need_w = pw + 2L * (long)bw + (long)c->margin_left + (long)c->margin_right;
            long need_h = ph + 2L * (long)bw + (long)c->margin_top + (long)c->margin_bottom;
            if (need_w > max_w) max_w = need_w;
            if (need_h > max_h) max_h = need_h;
            any_included = True;
        }
    }

    if (!any_included) {
        max_w = 1L;
        max_h = 1L;
    }
    *nat_w_out = clamp_dim(MAX(1L, max_w + 2L * pad_x));
    *nat_h_out = clamp_dim(MAX(1L, max_h + 2L * pad_y));

    if (!out_rects)
        return total;

    {
        long box_w = use_avail_w ? (long)avail_w : (long)*nat_w_out;
        long box_h = use_avail_h ? (long)avail_h : (long)*nat_h_out;
        long eff_px = MIN(pad_x, MAX(0L, (box_w - 1L) / 2L));
        long eff_py = MIN(pad_y, MAX(0L, (box_h - 1L) / 2L));
        long inner_w = MAX(1L, box_w - 2L * eff_px);
        long inner_h = MAX(1L, box_h - 2L * eff_py);

        for (Cardinal i = 0; i < total; ++i) {
            Widget ch = ol->composite.children[i];
            out_rects[i].child = ch;
            out_rects[i].composite_index = i;
            out_rects[i].z_order = (ch && ch->core.constraints) ? OL_CONSTR(ch)->z_order : 0;
            out_rects[i].x = ch ? ch->core.x : 0;
            out_rects[i].y = ch ? ch->core.y : 0;
            out_rects[i].width = ch ? ch->core.width : 1;
            out_rects[i].height = ch ? ch->core.height : 1;
            out_rects[i].border_width = ch ? ch->core.border_width : 0;
            out_rects[i].visible = False;

            if (!is_layout_child(ch) || !OL_CONSTR(ch)->visible)
                continue;

            {
                XmOverlayLayoutConstraintPart *c = OL_CONSTR(ch);
                long pw = 1, ph = 1;
                Dimension bw = 0;
                long ml = rtl ? (long)c->margin_right : (long)c->margin_left;
                long mr = rtl ? (long)c->margin_left : (long)c->margin_right;
                long mt = (long)c->margin_top;
                long mb = (long)c->margin_bottom;
                long avail_cw = MAX(1L, inner_w - ml - mr);
                long avail_ch = MAX(1L, inner_h - mt - mb);
                long bw2, alloc_w, alloc_h, off_x = 0L, off_y = 0L;
                unsigned char ha = normalize_align(c->horizontal_alignment);
                unsigned char va = normalize_align(c->vertical_alignment);

                child_preferred(ch, (ch == req_child) ? req_geom : NULL, &pw, &ph, &bw);
                bw2 = 2L * (long)bw;
                alloc_w = (ha == XmOVERLAY_ALIGN_FILL) ? avail_cw : MIN(pw + bw2, avail_cw);
                alloc_h = (va == XmOVERLAY_ALIGN_FILL) ? avail_ch : MIN(ph + bw2, avail_ch);
                if (alloc_w < 1L + bw2) alloc_w = 1L + bw2;
                if (alloc_h < 1L + bw2) alloc_h = 1L + bw2;

                switch (ha) {
                case XmOVERLAY_ALIGN_CENTER:
                    off_x = (avail_cw - alloc_w) / 2L;
                    break;
                case XmOVERLAY_ALIGN_END:
                    off_x = rtl ? 0L : (avail_cw - alloc_w);
                    break;
                case XmOVERLAY_ALIGN_START:
                    off_x = rtl ? (avail_cw - alloc_w) : 0L;
                    break;
                case XmOVERLAY_ALIGN_FILL:
                default:
                    off_x = 0L;
                    break;
                }
                switch (va) {
                case XmOVERLAY_ALIGN_CENTER:
                    off_y = (avail_ch - alloc_h) / 2L;
                    break;
                case XmOVERLAY_ALIGN_END:
                    off_y = avail_ch - alloc_h;
                    break;
                case XmOVERLAY_ALIGN_START:
                case XmOVERLAY_ALIGN_FILL:
                default:
                    off_y = 0L;
                    break;
                }

                out_rects[i].x = clamp_pos(eff_px + ml + off_x);
                out_rects[i].y = clamp_pos(eff_py + mt + off_y);
                out_rects[i].width = clamp_dim(MAX(1L, alloc_w - bw2));
                out_rects[i].height = clamp_dim(MAX(1L, alloc_h - bw2));
                out_rects[i].border_width = bw;
                out_rects[i].visible = True;
            }
        }
        sort_z_order(out_rects, total);
    }

    return total;
}

static void sync_x_stacking(XmOverlayLayoutWidget ol, const OverlayRect *sorted,
                            Cardinal count)
{
    Window *wins;
    Cardinal wn = 0;

    if (!XtIsRealized((Widget)ol) || ol->core.being_destroyed || count == 0)
        return;

    wins = (Window *)XtCalloc(count, sizeof(*wins));
    if (!wins)
        return;

    /* XRestackWindows expects top-to-bottom order (highest z_order first). */
    for (Cardinal i = count; i > 0; --i) {
        Widget ch = sorted[i - 1].child;
        if (sorted[i - 1].visible && ch && !ch->core.being_destroyed &&
            XtIsWidget(ch) && XtIsRealized(ch) && XtWindow(ch) != None) {
            wins[wn++] = XtWindow(ch);
        }
    }
    if (wn > 1U)
        XRestackWindows(XtDisplay((Widget)ol), wins, (int)wn);
    XtFree((char *)wins);
}

static Boolean apply_rects(XmOverlayLayoutWidget ol, const OverlayRect *sorted,
                           Cardinal count)
{
    Widget focused = XtIsRealized((Widget)ol) ? XmGetFocusWidget((Widget)ol) : NULL;
    Boolean hidden_focused = False;
    /* Resize strictly back-to-front (lowest z_order first, highest last). */
    for (Cardinal i = 0; i < count; ++i) {
        Widget ch = sorted[i].child;
        if (!ch || ch->core.being_destroyed || !XtIsRectObj(ch) || !XtIsManaged(ch))
            continue;
        if (!sorted[i].visible) {
            set_child_visible(ch, False);
            if (focused == ch)
                hidden_focused = True;
            continue;
        }
        set_child_visible(ch, True);
        XmeConfigureObject(ch, sorted[i].x, sorted[i].y, sorted[i].width,
                           sorted[i].height, sorted[i].border_width);
        sync_pass_through(ch);
    }
    sync_x_stacking(ol, sorted, count);
    return hidden_focused;
}

static void relayout_now(XmOverlayLayoutWidget ol, Boolean negotiate_parent)
{
    Cardinal total;
    OverlayRect *rects = NULL;
    Dimension nat_w = 1, nat_h = 1;
    Boolean hidden_focused = False;

    if (!ol || ol->core.being_destroyed || ol->overlay.initializing ||
        ol->overlay.laying_out)
        return;

    ol->overlay.laying_out = True;
    total = ol->composite.num_children;
    if (total > 0)
        rects = (OverlayRect *)XtCalloc(total, sizeof(*rects));

    if (negotiate_parent && (ol->overlay.automatic_width || ol->overlay.automatic_height)) {
        solve_overlay(ol, ol->core.width, ol->core.height, False, False,
                      NULL, NULL, NULL, &nat_w, &nat_h);
        {
            Dimension want_w = ol->overlay.automatic_width ? nat_w : ol->core.width;
            Dimension want_h = ol->overlay.automatic_height ? nat_h : ol->core.height;
            if (want_w != ol->core.width || want_h != ol->core.height) {
                XtWidgetGeometry req = {0}, rep = {0};
                req.request_mode = CWWidth | CWHeight;
                req.width = want_w;
                req.height = want_h;
                if (XtMakeGeometryRequest((Widget)ol, &req, &rep) == XtGeometryAlmost) {
                    if (rep.request_mode & CWWidth)
                        req.width = rep.width;
                    if (rep.request_mode & CWHeight)
                        req.height = rep.height;
                    (void)XtMakeGeometryRequest((Widget)ol, &req, NULL);
                }
            }
        }
    }

    if (total == 0 || rects != NULL) {
        solve_overlay(ol, ol->core.width, ol->core.height, True, True,
                      NULL, NULL, rects, &nat_w, &nat_h);
        if (rects != NULL)
            hidden_focused = apply_rects(ol, rects, total);
    }

    XtFree((char *)rects);
    ol->overlay.laying_out = False;
    if (hidden_focused && !ol->core.being_destroyed)
        XmeNavigChangeManaged((Widget)ol);
}

static Boolean layout_work_proc(XtPointer closure)
{
    XmOverlayLayoutWidget ol = (XmOverlayLayoutWidget)closure;
    ol->overlay.layout_work = 0;
    if (!ol->core.being_destroyed)
        relayout_now(ol, True);
    return True;
}

static void schedule_layout(XmOverlayLayoutWidget ol)
{
    if (!ol || ol->core.being_destroyed || ol->overlay.initializing ||
        ol->overlay.layout_work)
        return;
    ol->overlay.layout_work = XtAppAddWorkProc(
        XtWidgetToApplicationContext((Widget)ol), layout_work_proc, ol);
}

static void sync_x_stacking_current(XmOverlayLayoutWidget ol)
{
    Cardinal total;
    OverlayRect *order;

    if (!ol || ol->core.being_destroyed || !XtIsRealized((Widget)ol))
        return;
    total = ol->composite.num_children;
    if (total == 0)
        return;
    order = (OverlayRect *)XtCalloc(total, sizeof(*order));
    if (!order)
        return;
    for (Cardinal i = 0; i < total; ++i) {
        Widget ch = ol->composite.children[i];
        order[i].child = ch;
        order[i].composite_index = i;
        order[i].z_order = (ch && ch->core.constraints) ? OL_CONSTR(ch)->z_order : 0;
        order[i].visible = is_layout_child(ch) && OL_CONSTR(ch)->visible;
        if (order[i].visible)
            sync_pass_through(ch);
    }
    sort_z_order(order, total);
    sync_x_stacking(ol, order, total);
    XtFree((char *)order);
}

static void substructure_handler(Widget w, XtPointer client, XEvent *event,
                                 Boolean *cont)
{
    XmOverlayLayoutWidget ol = (XmOverlayLayoutWidget)w;
    (void)client;
    (void)cont;
    if (!ol || ol->core.being_destroyed || ol->overlay.laying_out || !event)
        return;
    if (event->type == CreateNotify || event->type == MapNotify)
        sync_x_stacking_current(ol);
}

static void Initialize(Widget request, Widget widget, ArgList args,
                       Cardinal *num_args)
{
    XmOverlayLayoutWidget ol = (XmOverlayLayoutWidget)widget;
    Dimension nat_w = 1, nat_h = 1;
    (void)args;
    (void)num_args;

    ol->overlay.initializing = True;
    ol->overlay.laying_out = False;
    ol->overlay.processing_constraints = False;
    ol->overlay.layout_work = 0;
    ol->overlay.automatic_width = (request->core.width == 0);
    ol->overlay.automatic_height = (request->core.height == 0);

    XtAddEventHandler(widget, SubstructureNotifyMask, False,
                      substructure_handler, NULL);

    solve_overlay(ol, ol->core.width, ol->core.height, False, False,
                  NULL, NULL, NULL, &nat_w, &nat_h);
    if (ol->overlay.automatic_width)
        ol->core.width = nat_w;
    if (ol->overlay.automatic_height)
        ol->core.height = nat_h;
    ol->overlay.initializing = False;
}

static void Realize(Widget widget, XtValueMask *mask,
                    XSetWindowAttributes *attrs)
{
    XmOverlayLayoutWidget ol = (XmOverlayLayoutWidget)widget;
    (*xmManagerClassRec.core_class.realize)(widget, mask, attrs);
    /* Realize windowed children before restacking so XRestackWindows and
     * ShapeInput apply immediately in exact z_order (avoiding libXt's
     * reverse-child realization stacking inversion). */
    for (Cardinal i = 0; i < ol->composite.num_children; ++i) {
        Widget ch = ol->composite.children[i];
        if (ch && !ch->core.being_destroyed && XtIsWidget(ch) && !XtIsRealized(ch))
            XtRealizeWidget(ch);
    }
    relayout_now(ol, False);
}

static void Destroy(Widget widget)
{
    XmOverlayLayoutWidget ol = (XmOverlayLayoutWidget)widget;
    XtRemoveEventHandler(widget, SubstructureNotifyMask, False,
                         substructure_handler, NULL);
    if (ol->overlay.layout_work) {
        XtRemoveWorkProc(ol->overlay.layout_work);
        ol->overlay.layout_work = 0;
    }
}

static void Resize(Widget widget)
{
    relayout_now((XmOverlayLayoutWidget)widget, False);
}

static void Redisplay(Widget widget, XEvent *event, Region region)
{
    XmOverlayLayoutWidget ol = (XmOverlayLayoutWidget)widget;
    Cardinal total = ol->composite.num_children;

    if (ol->core.being_destroyed)
        return;

    /* Draw managed visible gadget layers in back-to-front z-order. */
    if (total > 0) {
        OverlayRect *order = (OverlayRect *)XtCalloc(total, sizeof(*order));
        if (order) {
            for (Cardinal i = 0; i < total; ++i) {
                Widget ch = ol->composite.children[i];
                order[i].child = ch;
                order[i].composite_index = i;
                order[i].z_order = (ch && ch->core.constraints) ? OL_CONSTR(ch)->z_order : 0;
                order[i].visible = is_layout_child(ch) && OL_CONSTR(ch)->visible;
            }
            sort_z_order(order, total);
            for (Cardinal i = 0; i < total; ++i) {
                Widget ch = order[i].child;
                if (order[i].visible && XmIsGadget(ch)) {
                    XtExposeProc exp_proc = XtClass(ch)->core_class.expose;
                    if (exp_proc)
                        (*exp_proc)(ch, event, region);
                }
            }
            XtFree((char *)order);
        } else {
            XmeRedisplayGadgets(widget, event, region);
        }
    }

    if (XtIsRealized(widget) && ol->manager.shadow_thickness > 0 &&
        ol->core.width > 0 && ol->core.height > 0) {
        XmeDrawShadows(XtDisplay(widget), XtWindow(widget),
                       ol->manager.top_shadow_GC, ol->manager.bottom_shadow_GC,
                       0, 0, ol->core.width, ol->core.height,
                       ol->manager.shadow_thickness, XmSHADOW_OUT);
    }
}

static void ChangeManaged(Widget widget)
{
    XmOverlayLayoutWidget ol = (XmOverlayLayoutWidget)widget;
    if (!ol->overlay.initializing && !ol->overlay.laying_out && !ol->core.being_destroyed) {
        relayout_now(ol, True);
        XmeNavigChangeManaged(widget);
    }
}

static Boolean SetValues(Widget old_w, Widget req_w, Widget new_w,
                         ArgList args, Cardinal *num_args)
{
    XmOverlayLayoutWidget old = (XmOverlayLayoutWidget)old_w;
    XmOverlayLayoutWidget ol = (XmOverlayLayoutWidget)new_w;
    Boolean layout_changed = False;
    Boolean redraw = False;
    (void)req_w;

    if (args && num_args) {
        for (Cardinal i = 0; i < *num_args; ++i) {
            if (!args[i].name)
                continue;
            if (!strcmp(args[i].name, XmNwidth))
                ol->overlay.automatic_width = ((Dimension)args[i].value == 0);
            else if (!strcmp(args[i].name, XmNheight))
                ol->overlay.automatic_height = ((Dimension)args[i].value == 0);
        }
    }

    if (old->overlay.margin_width != ol->overlay.margin_width ||
        old->overlay.margin_height != ol->overlay.margin_height ||
        old->overlay.automatic_width != ol->overlay.automatic_width ||
        old->overlay.automatic_height != ol->overlay.automatic_height ||
        old->core.width != ol->core.width ||
        old->core.height != ol->core.height ||
        ol->core.width == 0 || ol->core.height == 0 ||
        old->manager.shadow_thickness != ol->manager.shadow_thickness ||
        old->manager.string_direction != ol->manager.string_direction) {
        layout_changed = True;
    }
    if (old->manager.shadow_thickness != ol->manager.shadow_thickness)
        redraw = True;

    if (layout_changed) {
        Dimension nat_w = 1, nat_h = 1;
        solve_overlay(ol, ol->core.width, ol->core.height, False, False,
                      NULL, NULL, NULL, &nat_w, &nat_h);
        if (ol->overlay.automatic_width)
            ol->core.width = nat_w;
        if (ol->overlay.automatic_height)
            ol->core.height = nat_h;
        if (ol->core.width == old->core.width && ol->core.height == old->core.height)
            relayout_now(ol, False);
        else
            schedule_layout(ol);
    }

    return redraw;
}

static XtGeometryResult GeometryManager(Widget child, XtWidgetGeometry *request,
                                        XtWidgetGeometry *reply)
{
    XmOverlayLayoutWidget ol = (XmOverlayLayoutWidget)XtParent(child);
    Boolean query_only = (request->request_mode & XtCWQueryOnly) != 0;
    Cardinal total;
    OverlayRect *rects = NULL;
    Dimension nat_w = 1, nat_h = 1;
    Cardinal sorted_idx;
    XtGeometryResult result = XtGeometryNo;

    if (!ol || ol->core.being_destroyed || ol->overlay.laying_out)
        return XtGeometryNo;
    if (ol->overlay.processing_constraints) {
        ol->overlay.processing_constraints = False;
        relayout_now(ol, True);
        return XtGeometryNo;
    }
    if ((request->request_mode & (CWX | CWY | CWSibling | CWStackMode)) &&
        !(request->request_mode & (CWWidth | CWHeight | CWBorderWidth)))
        return XtGeometryNo;
    if (!(request->request_mode & (CWWidth | CWHeight | CWBorderWidth)))
        return XtGeometryNo;

    total = ol->composite.num_children;
    rects = (OverlayRect *)XtCalloc(total, sizeof(*rects));
    if (!rects)
        return XtGeometryNo;

    ol->overlay.laying_out = True;
    solve_overlay(ol, ol->core.width, ol->core.height, False, False,
                  child, request, NULL, &nat_w, &nat_h);

    {
        Dimension target_w = ol->core.width;
        Dimension target_h = ol->core.height;
        Boolean need_parent_resize = False;
        Boolean hidden_focused = False;

        if (ol->overlay.automatic_width || ol->overlay.automatic_height) {
            Dimension want_w = ol->overlay.automatic_width ? nat_w : ol->core.width;
            Dimension want_h = ol->overlay.automatic_height ? nat_h : ol->core.height;
            if (want_w != ol->core.width || want_h != ol->core.height) {
                XtWidgetGeometry preq = {0}, prep = {0};
                XtGeometryResult pres;
                preq.request_mode = CWWidth | CWHeight | XtCWQueryOnly;
                preq.width = want_w;
                preq.height = want_h;
                pres = XtMakeGeometryRequest((Widget)ol, &preq, &prep);
                if (pres == XtGeometryYes) {
                    target_w = want_w;
                    target_h = want_h;
                    need_parent_resize = True;
                } else if (pres == XtGeometryAlmost) {
                    target_w = (prep.request_mode & CWWidth) ? prep.width : ol->core.width;
                    target_h = (prep.request_mode & CWHeight) ? prep.height : ol->core.height;
                    need_parent_resize = (target_w != ol->core.width || target_h != ol->core.height);
                }
            }
        }

        solve_overlay(ol, target_w, target_h, True, True,
                      child, request, rects, &nat_w, &nat_h);

        sorted_idx = total;
        for (Cardinal i = 0; i < total; ++i) {
            if (rects[i].child == child) {
                sorted_idx = i;
                break;
            }
        }
        if (sorted_idx < total) {
            Dimension cw = rects[sorted_idx].width;
            Dimension ch = rects[sorted_idx].height;
            Dimension cbw = rects[sorted_idx].border_width;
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
                        pres = XtMakeGeometryRequest((Widget)ol, &preq, &prep);
                        if (pres == XtGeometryAlmost) {
                            if (prep.request_mode & CWWidth) preq.width = prep.width;
                            if (prep.request_mode & CWHeight) preq.height = prep.height;
                            (void)XtMakeGeometryRequest((Widget)ol, &preq, NULL);
                        }
                        if (ol->core.width != target_w || ol->core.height != target_h) {
                            solve_overlay(ol, ol->core.width, ol->core.height, True, True,
                                          child, request, rects, &nat_w, &nat_h);
                        }
                    }
                    hidden_focused = apply_rects(ol, rects, total);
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
        ol->overlay.laying_out = False;
        if (hidden_focused && !ol->core.being_destroyed)
            XmeNavigChangeManaged((Widget)ol);
        return result;
    }
}

static XtGeometryResult QueryGeometry(Widget widget, XtWidgetGeometry *request,
                                      XtWidgetGeometry *reply)
{
    XmOverlayLayoutWidget ol = (XmOverlayLayoutWidget)widget;
    Dimension nat_w = 1, nat_h = 1;

    solve_overlay(ol, ol->core.width, ol->core.height, False, False,
                  NULL, NULL, NULL, &nat_w, &nat_h);
    reply->request_mode = CWWidth | CWHeight;
    reply->width = ol->overlay.automatic_width ? nat_w : ol->core.width;
    reply->height = ol->overlay.automatic_height ? nat_h : ol->core.height;
    return XmeReplyToQueryGeometry(widget, request, reply);
}

static void ConstraintInitialize(Widget request, Widget new_w, ArgList args,
                                 Cardinal *num_args)
{
    XmOverlayLayoutConstraintPart *c = OL_CONSTR(new_w);
    (void)args;
    (void)num_args;
    c->horizontal_alignment = normalize_align(c->horizontal_alignment);
    c->vertical_alignment = normalize_align(c->vertical_alignment);
    c->explicit_width = request->core.width;
    c->explicit_height = request->core.height;
}

static void ConstraintDestroy(Widget child)
{
    Widget parent = XtParent(child);
    if (parent && XmIsOverlayLayout(parent) && !parent->core.being_destroyed)
        schedule_layout((XmOverlayLayoutWidget)parent);
}

static Boolean ConstraintSetValues(Widget old_w, Widget req_w, Widget new_w,
                                   ArgList args, Cardinal *num_args)
{
    XmOverlayLayoutWidget ol = (XmOverlayLayoutWidget)XtParent(new_w);
    XmOverlayLayoutConstraintPart *old_c = OL_CONSTR(old_w);
    XmOverlayLayoutConstraintPart *new_c = OL_CONSTR(new_w);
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

    new_c->horizontal_alignment = normalize_align(new_c->horizontal_alignment);
    new_c->vertical_alignment = normalize_align(new_c->vertical_alignment);

    if (old_c->z_order != new_c->z_order ||
        old_c->horizontal_alignment != new_c->horizontal_alignment ||
        old_c->vertical_alignment != new_c->vertical_alignment ||
        old_c->margin_left != new_c->margin_left ||
        old_c->margin_right != new_c->margin_right ||
        old_c->margin_top != new_c->margin_top ||
        old_c->margin_bottom != new_c->margin_bottom ||
        old_c->visible != new_c->visible ||
        old_c->pass_through != new_c->pass_through ||
        old_c->include_in_size != new_c->include_in_size) {
        changed = True;
    }

    if (old_c->pass_through != new_c->pass_through)
        sync_pass_through(new_w);

    if (old_c->z_order != new_c->z_order && XmIsGadget(new_w) &&
        ol && !ol->core.being_destroyed && XtIsRealized((Widget)ol)) {
        XClearArea(XtDisplay((Widget)ol), XtWindow((Widget)ol), 0, 0, 0, 0, True);
    }

    if (changed && ol && !ol->core.being_destroyed && !ol->overlay.initializing) {
        if (XtIsManaged(new_w)) {
            ol->overlay.processing_constraints = True;
            if (new_w->core.x == old_w->core.x) {
                if (new_w->core.x < SHRT_MAX)
                    new_w->core.x++;
                else
                    new_w->core.x--;
            }
        } else {
            schedule_layout(ol);
        }
    }
    return False;
}

void _XmOverlayLayoutRefreshGeometry(Widget widget)
{
    if (widget && XmIsOverlayLayout(widget) && !widget->core.being_destroyed)
        relayout_now((XmOverlayLayoutWidget)widget, True);
}

Boolean XmOverlayLayoutSetChildZOrder(Widget overlay, Widget child, int z_order)
{
    if (!overlay || !XmIsOverlayLayout(overlay) || overlay->core.being_destroyed ||
        !child || child->core.being_destroyed || XtParent(child) != overlay ||
        !child->core.constraints)
        return False;
    XtVaSetValues(child, XmNoverlayZOrder, z_order, NULL);
    relayout_now((XmOverlayLayoutWidget)overlay, False);
    return True;
}

int XmOverlayLayoutGetChildZOrder(Widget overlay, Widget child)
{
    if (!overlay || !XmIsOverlayLayout(overlay) || overlay->core.being_destroyed ||
        !child || child->core.being_destroyed || XtParent(child) != overlay ||
        !child->core.constraints)
        return 0;
    return OL_CONSTR(child)->z_order;
}

Boolean XmOverlayLayoutSetChildVisible(Widget overlay, Widget child,
                                       Boolean visible)
{
    if (!overlay || !XmIsOverlayLayout(overlay) || overlay->core.being_destroyed ||
        !child || child->core.being_destroyed || XtParent(child) != overlay ||
        !child->core.constraints)
        return False;
    XtVaSetValues(child, XmNoverlayVisible, visible ? True : False, NULL);
    relayout_now((XmOverlayLayoutWidget)overlay, True);
    return True;
}

Widget XmOverlayLayoutHitTest(Widget overlay, Position x, Position y)
{
    XmOverlayLayoutWidget ol;
    Cardinal total;
    OverlayRect *order;
    Widget hit = NULL;

    if (!overlay || !XmIsOverlayLayout(overlay) || overlay->core.being_destroyed)
        return NULL;
    ol = (XmOverlayLayoutWidget)overlay;
    total = ol->composite.num_children;
    if (total == 0)
        return NULL;

    order = (OverlayRect *)XtCalloc(total, sizeof(*order));
    if (!order)
        return NULL;
    for (Cardinal i = 0; i < total; ++i) {
        Widget ch = ol->composite.children[i];
        order[i].child = ch;
        order[i].composite_index = i;
        order[i].z_order = (ch && ch->core.constraints) ? OL_CONSTR(ch)->z_order : 0;
        order[i].visible = is_layout_child(ch) && OL_CONSTR(ch)->visible;
    }
    sort_z_order(order, total);

    /* Walk top-to-bottom (highest z_order first), skipping pass-through layers. */
    for (Cardinal i = total; i > 0; --i) {
        Widget ch = order[i - 1].child;
        long cx, cy, cw, ch_h;
        if (!order[i - 1].visible || OL_CONSTR(ch)->pass_through)
            continue;
        cx = (long)ch->core.x;
        cy = (long)ch->core.y;
        cw = (long)ch->core.width + 2L * (long)ch->core.border_width;
        ch_h = (long)ch->core.height + 2L * (long)ch->core.border_width;
        if ((long)x >= cx && (long)x < cx + cw &&
            (long)y >= cy && (long)y < cy + ch_h) {
            hit = ch;
            break;
        }
    }
    XtFree((char *)order);
    return hit;
}

static Widget ObjectAtPoint(Widget wid, Position x, Position y)
{
    Widget hit = XmOverlayLayoutHitTest(wid, x, y);
    return (hit && XmIsGadget(hit)) ? hit : NULL;
}

void XmOverlayLayoutRelayout(Widget overlay)
{
    if (overlay && XmIsOverlayLayout(overlay) && !overlay->core.being_destroyed)
        relayout_now((XmOverlayLayoutWidget)overlay, True);
}

Widget XmCreateOverlayLayout(Widget parent, char *name, ArgList args,
                             Cardinal arg_count)
{
    return XtCreateWidget(name, xmOverlayLayoutWidgetClass, parent, args, arg_count);
}

Widget XmVaCreateOverlayLayout(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmOverlayLayoutWidgetClass, parent, False,
                               var, count);
    va_end(var);
    return widget;
}

Widget XmVaCreateManagedOverlayLayout(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmOverlayLayoutWidgetClass, parent, True,
                               var, count);
    va_end(var);
    return widget;
}
