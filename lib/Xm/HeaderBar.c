/* Additive client-area XmHeaderBar composite; never modifies WM decorations. */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <limits.h>
#include <stdint.h>
#include <string.h>
#include <X11/IntrinsicP.h>
#include <Xm/Appearance.h>
#include <Xm/HeaderBarP.h>
#include <Xm/Label.h>
#include <Xm/LabelG.h>
#include <Xm/PushB.h>
#include <Xm/PushBG.h>
#include <Xm/RowColumn.h>
#include <Xm/ToggleB.h>
#include <Xm/ToggleBG.h>
#include <Xm/VaSimpleP.h>
#include <Xm/XmP.h>
#include "CallbackI.h"
#include "XmI.h"

#define HB_CONSTR(w) (&((XmHeaderBarConstraintPtr)((w)->core.constraints))->header_bar)

static void Initialize(Widget, Widget, ArgList, Cardinal *);
static void Destroy(Widget);
static void Resize(Widget);
static void Redisplay(Widget, XEvent *, Region);
static void ChangeManaged(Widget);
static Boolean SetValues(Widget, Widget, Widget, ArgList, Cardinal *);
static void SetValuesAlmost(Widget, Widget, XtWidgetGeometry *,
                            XtWidgetGeometry *);
static XtGeometryResult GeometryManager(Widget, XtWidgetGeometry *,
                                        XtWidgetGeometry *);
static XtGeometryResult QueryGeometry(Widget, XtWidgetGeometry *,
                                      XtWidgetGeometry *);
static void ConstraintInitialize(Widget, Widget, ArgList, Cardinal *);
static void ConstraintDestroy(Widget);
static Boolean ConstraintSetValues(Widget, Widget, Widget, ArgList, Cardinal *);
static void schedule_layout(XmHeaderBarWidget);
static void overflow_item_activated(Widget, XtPointer, XtPointer);
static void overflow_item_destroyed(Widget, XtPointer, XtPointer);
static void overflow_button_activated(Widget, XtPointer, XtPointer);
static void overflow_button_destroyed(Widget, XtPointer, XtPointer);
static void overflow_menu_map(Widget, XtPointer, XtPointer);
static void overflow_menu_destroyed(Widget, XtPointer, XtPointer);
static void child_change_hook(Widget, XtPointer, XtPointer);

static Boolean is_live_widget(Widget w)
{
    return w != NULL && !w->core.being_destroyed;
}

static void dismiss_overflow_menu(XmHeaderBarWidget hb)
{
    if (hb != NULL &&
        is_live_widget(hb->header_bar.overflow_menu) &&
        XtIsManaged(hb->header_bar.overflow_menu))
        XtUnmanageChild(hb->header_bar.overflow_menu);
}

static void CheckSetRenderTable(Widget widget, int offset, XrmValue *value)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)widget;
    (void)offset;
    if (hb->header_bar.check_set_render_table)
        value->addr = NULL;
    else {
        hb->header_bar.check_set_render_table = True;
        value->addr = (char *)&hb->header_bar.render_table;
    }
}

static void GetTitleString(Widget widget, int offset, XtArgVal *value)
{
    XmHeaderBarWidget hb;
    (void)offset;
    if (!widget || !value || !XmIsHeaderBar(widget)) {
        if (value)
            *value = (XtArgVal)NULL;
        return;
    }
    hb = (XmHeaderBarWidget)widget;
    *value = (XtArgVal)(hb->header_bar.title ? XmStringCopy(hb->header_bar.title) : NULL);
}

static void GetSubtitleString(Widget widget, int offset, XtArgVal *value)
{
    XmHeaderBarWidget hb;
    (void)offset;
    if (!widget || !value || !XmIsHeaderBar(widget)) {
        if (value)
            *value = (XtArgVal)NULL;
        return;
    }
    hb = (XmHeaderBarWidget)widget;
    *value = (XtArgVal)(hb->header_bar.subtitle ? XmStringCopy(hb->header_bar.subtitle) : NULL);
}

#define Offset(field) XtOffsetOf(XmHeaderBarRec, field)
static XtResource resources[] = {
    {XmNheaderBarTitle, XmCHeaderBarTitle, XmRXmString, sizeof(XmString),
     Offset(header_bar.title), XmRImmediate, (XtPointer)NULL},
    {XmNheaderBarSubtitle, XmCHeaderBarSubtitle, XmRXmString, sizeof(XmString),
     Offset(header_bar.subtitle), XmRImmediate, (XtPointer)NULL},
    {XmNheaderBarTitleAlignment, XmCHeaderBarTitleAlignment, XmRUnsignedChar,
     sizeof(unsigned char), Offset(header_bar.title_alignment), XmRImmediate,
     (XtPointer)XmHEADER_BAR_TITLE_CENTER},
    {XmNheaderBarShowDivider, XmCHeaderBarShowDivider, XmRBoolean,
     sizeof(Boolean), Offset(header_bar.show_divider), XmRImmediate,
     (XtPointer)True},
    {XmNheaderBarOverflowLabel, XmCHeaderBarOverflowLabel, XmRString,
     sizeof(String), Offset(header_bar.overflow_label), XmRImmediate,
     (XtPointer)"More"},
    {XmNheaderBarOverflowCallback, XmCHeaderBarOverflowCallback, XmRCallback,
     sizeof(XtCallbackList), Offset(header_bar.overflow_callback), XmRPointer,
     (XtPointer)NULL},
    {XmNmarginWidth, XmCMarginWidth, XmRHorizontalDimension, sizeof(Dimension),
     Offset(header_bar.margin_width), XmRImmediate, (XtPointer)8},
    {XmNmarginHeight, XmCMarginHeight, XmRVerticalDimension, sizeof(Dimension),
     Offset(header_bar.margin_height), XmRImmediate, (XtPointer)6},
    {XmNspacing, XmCSpacing, XmRHorizontalDimension, sizeof(Dimension),
     Offset(header_bar.spacing), XmRImmediate, (XtPointer)6},
    {XmNfontList, XmCFontList, XmRFontList, sizeof(XmRenderTable),
     Offset(header_bar.render_table), XmRCallProc,
     (XtPointer)CheckSetRenderTable},
    {XmNrenderTable, XmCRenderTable, XmRRenderTable, sizeof(XmRenderTable),
     Offset(header_bar.render_table), XmRCallProc,
     (XtPointer)CheckSetRenderTable},
    {XmNtraversalOn, XmCTraversalOn, XmRBoolean, sizeof(Boolean),
     Offset(manager.traversal_on), XmRImmediate, (XtPointer)True},
    {XmNshadowThickness, XmCShadowThickness, XmRHorizontalDimension,
     sizeof(Dimension), Offset(manager.shadow_thickness), XmRImmediate,
     (XtPointer)0}
};

static XmSyntheticResource synthetic_resources[] = {
    {XmNheaderBarTitle, sizeof(XmString), Offset(header_bar.title),
     GetTitleString, NULL},
    {XmNheaderBarSubtitle, sizeof(XmString), Offset(header_bar.subtitle),
     GetSubtitleString, NULL},
    {XmNmarginWidth, sizeof(Dimension), Offset(header_bar.margin_width),
     XmeFromHorizontalPixels, XmeToHorizontalPixels},
    {XmNmarginHeight, sizeof(Dimension), Offset(header_bar.margin_height),
     XmeFromVerticalPixels, XmeToVerticalPixels},
    {XmNspacing, sizeof(Dimension), Offset(header_bar.spacing),
     XmeFromHorizontalPixels, XmeToHorizontalPixels}
};

#define COffset(field) XtOffsetOf(XmHeaderBarConstraintRec, header_bar.field)
static XtResource constraint_resources[] = {
    {XmNheaderBarSlot, XmCHeaderBarSlot, XmRUnsignedChar,
     sizeof(unsigned char), COffset(slot), XmRImmediate,
     (XtPointer)XmHEADER_BAR_SLOT_LEADING},
    {XmNheaderBarOverflowable, XmCHeaderBarOverflowable, XmRBoolean,
     sizeof(Boolean), COffset(overflowable), XmRImmediate, (XtPointer)True},
    {XmNheaderBarPriority, XmCHeaderBarPriority, XmRUnsignedChar,
     sizeof(unsigned char), COffset(priority), XmRImmediate, (XtPointer)0}
};

externaldef(xmheaderbarclassrec) XmHeaderBarClassRec xmHeaderBarClassRec = {
    {.superclass = (WidgetClass)&xmManagerClassRec,
     .class_name = "XmHeaderBar",
     .widget_size = sizeof(XmHeaderBarRec),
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
     .set_values_almost = SetValuesAlmost,
     .version = XtVersion,
     .tm_table = XtInheritTranslations,
     .query_geometry = QueryGeometry},
    {.geometry_manager = GeometryManager,
     .change_managed = ChangeManaged,
     .insert_child = XtInheritInsertChild,
     .delete_child = XtInheritDeleteChild},
    {.resources = constraint_resources,
     .num_resources = XtNumber(constraint_resources),
     .constraint_size = sizeof(XmHeaderBarConstraintRec),
     .initialize = ConstraintInitialize,
     .destroy = ConstraintDestroy,
     .set_values = ConstraintSetValues},
    {.translations = XtInheritTranslations,
     .syn_resources = synthetic_resources,
     .num_syn_resources = XtNumber(synthetic_resources),
     .parent_process = XmInheritParentProcess},
    {NULL}
};

externaldef(xmheaderbarwidgetclass) WidgetClass xmHeaderBarWidgetClass =
    (WidgetClass)&xmHeaderBarClassRec;

static Boolean is_rtl(XmHeaderBarWidget hb)
{
    return XmDirectionMatch(_XmGetLayoutDirection((Widget)hb), XmRIGHT_TO_LEFT);
}

static Dimension clamp_dim(unsigned long value)
{
    return (Dimension)MAX(1UL, MIN(value, (unsigned long)SHRT_MAX));
}

static unsigned char normalize_alignment(unsigned char align)
{
    if (align > XmHEADER_BAR_TITLE_END)
        return XmHEADER_BAR_TITLE_CENTER;
    return align;
}

static unsigned char normalize_slot(unsigned char slot)
{
    if (slot > XmHEADER_BAR_SLOT_TITLE)
        return XmHEADER_BAR_SLOT_LEADING;
    return slot;
}

static void preferred(Widget child, Dimension *width, Dimension *height)
{
    XtWidgetGeometry reply = {0};
    if (!child || child->core.being_destroyed) {
        *width = 0;
        *height = 0;
        return;
    }
    XtQueryGeometry(child, NULL, &reply);
    *width = (reply.request_mode & CWWidth) ? reply.width : child->core.width;
    *height = (reply.request_mode & CWHeight) ? reply.height : child->core.height;
    if (*width == 0) *width = 1;
    if (*height == 0) *height = 1;
}

static Boolean has_custom_title(XmHeaderBarWidget hb)
{
    Widget ct = hb->header_bar.custom_title;
    return ct != NULL && !ct->core.being_destroyed && XtIsManaged(ct) &&
           XtParent(ct) == (Widget)hb;
}

static Boolean has_title_text(XmHeaderBarWidget hb)
{
    return hb->header_bar.title != NULL && !XmStringEmpty(hb->header_bar.title);
}

static Boolean has_subtitle_text(XmHeaderBarWidget hb)
{
    return hb->header_bar.subtitle != NULL && !XmStringEmpty(hb->header_bar.subtitle);
}

static Boolean is_user_control(Widget child)
{
    XmHeaderBarConstraintPart *c;
    if (!child || child->core.being_destroyed || !XtIsManaged(child) ||
        !child->core.constraints)
        return False;
    c = HB_CONSTR(child);
    return !c->is_internal && c->slot != XmHEADER_BAR_SLOT_TITLE;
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
        int off_x = -(int)w - 32;
        int off_y = -(int)h - 32;
        if (off_x < SHRT_MIN) off_x = SHRT_MIN;
        if (off_y < SHRT_MIN) off_y = SHRT_MIN;
        XmeConfigureObject(child, (Position)off_x, (Position)off_y, w, h, 0);
    }
}

static void demote_custom_title(XmHeaderBarWidget hb, Widget replacement)
{
    Widget prev = hb->header_bar.custom_title;
    if (prev && prev != replacement && !prev->core.being_destroyed &&
        prev->core.constraints && !HB_CONSTR(prev)->is_internal) {
        HB_CONSTR(prev)->slot = XmHEADER_BAR_SLOT_LEADING;
    }
}

static void sync_title_labels(XmHeaderBarWidget hb)
{
    Boolean custom = has_custom_title(hb);
    Boolean show_t = !custom && has_title_text(hb);
    Boolean show_s = !custom && has_subtitle_text(hb);
    unsigned char xm_align = XmALIGNMENT_CENTER;

    if (hb->core.being_destroyed)
        return;

    if (hb->header_bar.title_alignment == XmHEADER_BAR_TITLE_BEGINNING)
        xm_align = XmALIGNMENT_BEGINNING;
    else if (hb->header_bar.title_alignment == XmHEADER_BAR_TITLE_END)
        xm_align = XmALIGNMENT_END;

    hb->header_bar.updating = True;
    if (is_live_widget(hb->header_bar.title_label)) {
        if (show_t) {
            XtVaSetValues(hb->header_bar.title_label,
                          XmNlabelString, hb->header_bar.title,
                          XmNalignment, xm_align,
                          NULL);
            if (!XtIsManaged(hb->header_bar.title_label))
                XtManageChild(hb->header_bar.title_label);
        } else if (XtIsManaged(hb->header_bar.title_label)) {
            XtUnmanageChild(hb->header_bar.title_label);
        }
    }
    if (is_live_widget(hb->header_bar.subtitle_label)) {
        if (show_s) {
            XtVaSetValues(hb->header_bar.subtitle_label,
                          XmNlabelString, hb->header_bar.subtitle,
                          XmNalignment, xm_align,
                          NULL);
            if (!XtIsManaged(hb->header_bar.subtitle_label))
                XtManageChild(hb->header_bar.subtitle_label);
        } else if (XtIsManaged(hb->header_bar.subtitle_label)) {
            XtUnmanageChild(hb->header_bar.subtitle_label);
        }
    }
    hb->header_bar.updating = False;
}

static XmString label_for_control(Widget child)
{
    XmString label = NULL;
    if (XmIsLabel(child) || XmIsLabelGadget(child)) {
        XtVaGetValues(child, XmNlabelString, &label, NULL);
        if (label && !XmStringEmpty(label))
            return label;
        if (label)
            XmStringFree(label);
    }
    return XmStringCreateLocalized((char *)(XtName(child) ? XtName(child) : "Action"));
}

static void sync_overflow_item(XmHeaderBarWidget hb, Widget child, Boolean visible)
{
    XmHeaderBarConstraintPart *c = HB_CONSTR(child);
    if (!visible) {
        if (is_live_widget(c->overflow_item) && XtIsManaged(c->overflow_item))
            XtUnmanageChild(c->overflow_item);
        return;
    }
    if (!is_live_widget(hb->header_bar.overflow_menu))
        return;
    {
        XmString label = label_for_control(child);
        if (!is_live_widget(c->overflow_item)) {
            c->overflow_item = XtVaCreateManagedWidget(
                "overflowItem", xmPushButtonWidgetClass,
                hb->header_bar.overflow_menu,
                XmNlabelString, label,
                XmNuserData, (XtPointer)child,
                XmNsensitive, XtIsSensitive(child),
                XmNrenderTable, hb->header_bar.render_table,
                NULL);
            if (c->overflow_item) {
                _XmAppearanceInheritFont(c->overflow_item, (Widget)hb);
                XtAddCallback(c->overflow_item, XmNactivateCallback,
                              overflow_item_activated, hb);
                XtAddCallback(c->overflow_item, XmNdestroyCallback,
                              overflow_item_destroyed, hb);
            }
        } else {
            XtVaSetValues(c->overflow_item,
                          XmNlabelString, label,
                          XmNuserData, (XtPointer)child,
                          XmNsensitive, XtIsSensitive(child),
                          NULL);
            if (!XtIsManaged(c->overflow_item))
                XtManageChild(c->overflow_item);
        }
        if (label)
            XmStringFree(label);
    }
}

static void refresh_overflow_items(XmHeaderBarWidget hb)
{
    Boolean prev_updating;
    if (!hb || hb->core.being_destroyed)
        return;
    prev_updating = hb->header_bar.updating;
    hb->header_bar.updating = True;
    for (Cardinal i = 0; i < hb->composite.num_children; ++i) {
        Widget child = hb->composite.children[i];
        if (!is_user_control(child))
            continue;
        if (HB_CONSTR(child)->overflowed)
            sync_overflow_item(hb, child, True);
    }
    hb->header_bar.updating = prev_updating;
}

static void title_metrics(XmHeaderBarWidget hb, Dimension *out_w,
                          Dimension *out_h, Dimension *out_th,
                          Dimension *out_sh, Dimension *out_gap)
{
    Dimension tw = 0, th = 0, sw = 0, sh = 0;
    Dimension vgap = (Dimension)MIN((int)hb->header_bar.spacing, 2);

    if (has_custom_title(hb)) {
        preferred(hb->header_bar.custom_title, &tw, &th);
        *out_w = tw;
        *out_h = th;
        *out_th = th;
        *out_sh = 0;
        *out_gap = 0;
        return;
    }
    if (has_title_text(hb) && is_live_widget(hb->header_bar.title_label))
        preferred(hb->header_bar.title_label, &tw, &th);
    if (has_subtitle_text(hb) && is_live_widget(hb->header_bar.subtitle_label))
        preferred(hb->header_bar.subtitle_label, &sw, &sh);
    *out_w = MAX(tw, sw);
    *out_th = th;
    *out_sh = sh;
    *out_gap = (th > 0 && sh > 0) ? vgap : 0;
    *out_h = (Dimension)MIN((unsigned long)th + sh + *out_gap,
                            (unsigned long)SHRT_MAX);
}

static void natural_size(XmHeaderBarWidget hb, Dimension *width, Dimension *height)
{
    unsigned long lead_w = 0, trail_w = 0, total_w = 0;
    Dimension lead_count = 0, trail_count = 0;
    Dimension max_h = 0, title_w = 0, title_h = 0, th = 0, sh = 0, vgap = 0;
    Dimension gap = hb->header_bar.spacing;
    Dimension mw = hb->header_bar.margin_width;
    Dimension mh = hb->header_bar.margin_height;
    Dimension div_h = hb->header_bar.show_divider ? 1 : 0;

    for (Cardinal i = 0; i < hb->composite.num_children; ++i) {
        Widget child = hb->composite.children[i];
        Dimension cw = 0, ch = 0;
        if (!is_user_control(child))
            continue;
        preferred(child, &cw, &ch);
        if (ch > max_h) max_h = ch;
        if (HB_CONSTR(child)->slot == XmHEADER_BAR_SLOT_TRAILING) {
            if (trail_count > 0) trail_w += gap;
            trail_w += cw;
            ++trail_count;
        } else {
            if (lead_count > 0) lead_w += gap;
            lead_w += cw;
            ++lead_count;
        }
    }

    title_metrics(hb, &title_w, &title_h, &th, &sh, &vgap);
    if (title_h > max_h) max_h = title_h;

    if (hb->header_bar.title_alignment == XmHEADER_BAR_TITLE_CENTER && title_w > 0) {
        unsigned long side = MAX(lead_w, trail_w);
        total_w = (unsigned long)title_w +
                  (side > 0 ? 2UL * (side + gap) : 0UL);
    } else {
        total_w = lead_w + trail_w + (unsigned long)title_w;
        if (lead_w > 0 && (title_w > 0 || trail_w > 0))
            total_w += gap;
        if (title_w > 0 && trail_w > 0)
            total_w += gap;
    }

    total_w += 2UL * mw;
    if (max_h == 0)
        max_h = _XmDpiDefaultDimension((Widget)hb, 32);

    *width = clamp_dim(MAX(total_w, (unsigned long)_XmDpiDefaultDimension((Widget)hb, 120)));
    *height = clamp_dim((unsigned long)max_h + 2UL * mh + div_h);
}

static unsigned long controls_width(Widget *list, Dimension *widths,
                                    Boolean *overflowed, Cardinal count,
                                    Dimension gap, Cardinal *visible_out)
{
    unsigned long total = 0;
    Cardinal vis = 0;
    for (Cardinal i = 0; i < count; ++i) {
        (void)list;
        if (overflowed[i])
            continue;
        if (vis > 0)
            total += gap;
        total += widths[i];
        ++vis;
    }
    if (visible_out)
        *visible_out = vis;
    return total;
}

static void Resize(Widget widget)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)widget;
    int width, height, mw, mh, gap, div_h, inner_w, avail_h;
    Boolean rtl;
    Dimension title_w = 0, title_h = 0, th = 0, sh = 0, vgap = 0;
    Dimension ov_w = 0, ov_h = 0;
    Cardinal total_ctrl = 0, lead_n = 0, trail_n = 0;
    Widget *ctrls = NULL;
    Dimension *cw = NULL, *ch = NULL;
    Boolean *is_trail = NULL, *ov = NULL;
    unsigned long min_title_w = 0;
    Cardinal ov_count = 0, vis_count = 0;
    Cardinal lead_vis = 0, trail_vis = 0;
    int zone_left, zone_right;

    if (hb->header_bar.initializing || hb->header_bar.updating ||
        hb->core.being_destroyed)
        return;
    hb->header_bar.updating = True;

    width = MAX(1, MIN((int)hb->core.width, SHRT_MAX));
    height = MAX(1, MIN((int)hb->core.height, SHRT_MAX));
    mw = MIN((int)hb->header_bar.margin_width, MAX(0, (width - 2) / 2));
    div_h = (hb->header_bar.show_divider && height > 1) ? 1 : 0;
    mh = MIN((int)hb->header_bar.margin_height, MAX(0, (height - div_h - 1) / 2));
    gap = (int)hb->header_bar.spacing;
    inner_w = MAX(1, width - 2 * mw);
    avail_h = MAX(1, height - 2 * mh - div_h);
    rtl = is_rtl(hb);

    title_metrics(hb, &title_w, &title_h, &th, &sh, &vgap);
    if (title_w > 0) {
        Dimension min_cap = _XmDpiDefaultDimension(widget, 64);
        min_title_w = MIN((unsigned long)title_w, (unsigned long)min_cap);
    }

    for (Cardinal i = 0; i < hb->composite.num_children; ++i) {
        Widget child = hb->composite.children[i];
        if (!child || !child->core.constraints)
            continue;
        if (child->core.being_destroyed) {
            HB_CONSTR(child)->overflowed = False;
            sync_overflow_item(hb, child, False);
            continue;
        }
        if (HB_CONSTR(child)->is_internal)
            continue;
        if (is_user_control(child)) {
            ++total_ctrl;
        } else {
            HB_CONSTR(child)->overflowed = False;
            sync_overflow_item(hb, child, False);
        }
    }

    if (total_ctrl > 0) {
        ctrls = (Widget *)XtCalloc(total_ctrl, sizeof(*ctrls));
        cw = (Dimension *)XtCalloc(total_ctrl, sizeof(*cw));
        ch = (Dimension *)XtCalloc(total_ctrl, sizeof(*ch));
        is_trail = (Boolean *)XtCalloc(total_ctrl, sizeof(*is_trail));
        ov = (Boolean *)XtCalloc(total_ctrl, sizeof(*ov));
        if (!ctrls || !cw || !ch || !is_trail || !ov) {
            dismiss_overflow_menu(hb);
            XtFree((char *)ctrls);
            XtFree((char *)cw);
            XtFree((char *)ch);
            XtFree((char *)is_trail);
            XtFree((char *)ov);
            hb->header_bar.updating = False;
            return;
        }
        /* Pack leading controls first, then trailing controls, preserving order. */
        for (Cardinal pass = 0; pass < 2; ++pass) {
            for (Cardinal i = 0; i < hb->composite.num_children; ++i) {
                Widget child = hb->composite.children[i];
                Boolean tr;
                if (!is_user_control(child))
                    continue;
                tr = HB_CONSTR(child)->slot == XmHEADER_BAR_SLOT_TRAILING;
                if ((pass == 0 && !tr) || (pass == 1 && tr)) {
                    Cardinal idx = (pass == 0) ? lead_n++ : (lead_n + trail_n++);
                    ctrls[idx] = child;
                    is_trail[idx] = tr;
                    preferred(child, &cw[idx], &ch[idx]);
                }
            }
        }
    }

    {
        Boolean has_ov_btn = is_live_widget(hb->header_bar.overflow_button);
        if (has_ov_btn)
            preferred(hb->header_bar.overflow_button, &ov_w, &ov_h);

        /* Evict lowest-priority overflowable controls until controls + min_title fit. */
        for (;;) {
            unsigned long lw = controls_width(ctrls, cw, ov, lead_n, (Dimension)gap, &lead_vis);
            unsigned long tw = controls_width(ctrls + lead_n, cw + lead_n,
                                              ov + lead_n, trail_n, (Dimension)gap, &trail_vis);
            unsigned long needed = lw + tw + min_title_w;
            unsigned long right_w = tw;
            if (ov_count > 0 && has_ov_btn)
                right_w += (trail_vis > 0 ? (unsigned long)gap : 0UL) + ov_w;
            needed = lw + right_w + min_title_w;
            if (lw > 0 && (min_title_w > 0 || right_w > 0))
                needed += (unsigned long)gap;
            if (min_title_w > 0 && right_w > 0)
                needed += (unsigned long)gap;

            if (needed <= (unsigned long)inner_w)
                break;

            /* Pick lowest-priority visible overflowable control (prefer trailing
             * outermost on priority ties so leading navigation stays accessible). */
            Cardinal victim = total_ctrl;
            unsigned char best_prio = UCHAR_MAX;
            for (Cardinal i = total_ctrl; i > 0; --i) {
                Cardinal idx = i - 1;
                XmHeaderBarConstraintPart *c;
                if (ov[idx])
                    continue;
                c = HB_CONSTR(ctrls[idx]);
                if (!c->overflowable)
                    continue;
                if (victim == total_ctrl || c->priority < best_prio) {
                    victim = idx;
                    best_prio = c->priority;
                }
            }
            if (victim == total_ctrl)
                break;
            ov[victim] = True;
            ++ov_count;
        }

        vis_count = total_ctrl - ov_count;
        hb->header_bar.visible_control_count = vis_count;
        hb->header_bar.overflow_count = ov_count;

        /* Sync overflow menu button, auto-dismiss menu when overflow clears,
         * and synchronize individual overflow items. */
        if (ov_count == 0)
            dismiss_overflow_menu(hb);
        if (has_ov_btn) {
            if (ov_count > 0) {
                if (!XtIsManaged(hb->header_bar.overflow_button))
                    XtManageChild(hb->header_bar.overflow_button);
                XtSetMappedWhenManaged(hb->header_bar.overflow_button, True);
            } else {
                if (XtIsManaged(hb->header_bar.overflow_button))
                    XtUnmanageChild(hb->header_bar.overflow_button);
            }
        }

        for (Cardinal i = 0; i < total_ctrl; ++i) {
            XmHeaderBarConstraintPart *c = HB_CONSTR(ctrls[i]);
            c->overflowed = ov[i];
            set_child_visible(ctrls[i], !ov[i]);
            sync_overflow_item(hb, ctrls[i], ov[i]);
        }

        /* Lay out visible leading controls, trailing controls, and overflow button. */
        if (!rtl) {
            int lx = mw;
            int rx = width - mw;
            for (Cardinal i = 0; i < lead_n; ++i) {
                int w_i, h_i, y_i;
                if (ov[i])
                    continue;
                w_i = MIN((int)cw[i], MAX(1, rx - lx));
                h_i = MIN((int)ch[i], avail_h);
                y_i = mh + (avail_h - h_i) / 2;
                XmeConfigureObject(ctrls[i], (Position)lx, (Position)y_i,
                                   (Dimension)w_i, (Dimension)h_i, 0);
                lx += w_i + gap;
            }
            if (ov_count > 0 && has_ov_btn) {
                int w_o = MIN((int)ov_w, MAX(1, rx - mw));
                int h_o = MIN((int)ov_h, avail_h);
                int y_o = mh + (avail_h - h_o) / 2;
                rx = MAX(mw, rx - w_o);
                XtConfigureWidget(hb->header_bar.overflow_button, (Position)rx,
                                  (Position)y_o, (Dimension)w_o, (Dimension)h_o, 0);
                rx -= gap;
            }
            for (Cardinal i = trail_n; i > 0; --i) {
                Cardinal idx = lead_n + i - 1;
                int w_i, h_i, y_i;
                if (ov[idx])
                    continue;
                w_i = MIN((int)cw[idx], MAX(1, rx - mw));
                h_i = MIN((int)ch[idx], avail_h);
                y_i = mh + (avail_h - h_i) / 2;
                rx = MAX(mw, rx - w_i);
                XmeConfigureObject(ctrls[idx], (Position)rx, (Position)y_i,
                                   (Dimension)w_i, (Dimension)h_i, 0);
                rx -= gap;
            }
            zone_left = (lead_vis > 0) ? lx : mw;
            zone_right = (trail_vis > 0 || (ov_count > 0 && has_ov_btn))
                             ? rx : (width - mw);
        } else {
            int rx = width - mw;
            int lx = mw;
            for (Cardinal i = 0; i < lead_n; ++i) {
                int w_i, h_i, y_i;
                if (ov[i])
                    continue;
                w_i = MIN((int)cw[i], MAX(1, rx - mw));
                h_i = MIN((int)ch[i], avail_h);
                y_i = mh + (avail_h - h_i) / 2;
                rx = MAX(mw, rx - w_i);
                XmeConfigureObject(ctrls[i], (Position)rx, (Position)y_i,
                                   (Dimension)w_i, (Dimension)h_i, 0);
                rx -= gap;
            }
            if (ov_count > 0 && has_ov_btn) {
                int w_o = MIN((int)ov_w, MAX(1, width - mw - lx));
                int h_o = MIN((int)ov_h, avail_h);
                int y_o = mh + (avail_h - h_o) / 2;
                XtConfigureWidget(hb->header_bar.overflow_button, (Position)lx,
                                  (Position)y_o, (Dimension)w_o, (Dimension)h_o, 0);
                lx += w_o + gap;
            }
            for (Cardinal i = trail_n; i > 0; --i) {
                Cardinal idx = lead_n + i - 1;
                int w_i, h_i, y_i;
                if (ov[idx])
                    continue;
                w_i = MIN((int)cw[idx], MAX(1, width - mw - lx));
                h_i = MIN((int)ch[idx], avail_h);
                y_i = mh + (avail_h - h_i) / 2;
                XmeConfigureObject(ctrls[idx], (Position)lx, (Position)y_i,
                                   (Dimension)w_i, (Dimension)h_i, 0);
                lx += w_i + gap;
            }
            zone_left = (trail_vis > 0 || (ov_count > 0 && has_ov_btn))
                            ? lx : mw;
            zone_right = (lead_vis > 0) ? rx : (width - mw);
        }
    }

    /* Lay out title/subtitle or custom title widget inside [zone_left, zone_right]. */
    {
        int zone_w = zone_right - zone_left;
        if (has_custom_title(hb)) {
            if (zone_w >= 2) {
                int eff_w = MIN((int)title_w, zone_w);
                int eff_h = MIN((int)title_h, avail_h);
                int tx;
                if (hb->header_bar.title_alignment == XmHEADER_BAR_TITLE_BEGINNING)
                    tx = rtl ? (zone_right - eff_w) : zone_left;
                else if (hb->header_bar.title_alignment == XmHEADER_BAR_TITLE_END)
                    tx = rtl ? zone_left : (zone_right - eff_w);
                else {
                    tx = (width - eff_w) / 2;
                    if (tx < zone_left) tx = zone_left;
                    if (tx + eff_w > zone_right) tx = zone_right - eff_w;
                }
                set_child_visible(hb->header_bar.custom_title, True);
                XmeConfigureObject(hb->header_bar.custom_title, (Position)tx,
                                   (Position)(mh + (avail_h - eff_h) / 2),
                                   (Dimension)eff_w, (Dimension)eff_h, 0);
            } else {
                set_child_visible(hb->header_bar.custom_title, False);
            }
        } else {
            Boolean show_t = has_title_text(hb) && is_live_widget(hb->header_bar.title_label);
            Boolean show_s = has_subtitle_text(hb) && is_live_widget(hb->header_bar.subtitle_label);
            if (zone_w >= 2 && (show_t || show_s)) {
                int eff_w = MIN((int)title_w, zone_w);
                int tx;
                if (hb->header_bar.title_alignment == XmHEADER_BAR_TITLE_BEGINNING)
                    tx = rtl ? (zone_right - eff_w) : zone_left;
                else if (hb->header_bar.title_alignment == XmHEADER_BAR_TITLE_END)
                    tx = rtl ? zone_left : (zone_right - eff_w);
                else {
                    tx = (width - eff_w) / 2;
                    if (tx < zone_left) tx = zone_left;
                    if (tx + eff_w > zone_right) tx = zone_right - eff_w;
                }
                if (show_t && show_s && avail_h >= (int)th + (int)sh + (int)vgap) {
                    int block_h = (int)th + (int)sh + (int)vgap;
                    int y0 = mh + (avail_h - block_h) / 2;
                    XtSetMappedWhenManaged(hb->header_bar.title_label, True);
                    XtSetMappedWhenManaged(hb->header_bar.subtitle_label, True);
                    XtConfigureWidget(hb->header_bar.title_label, (Position)tx,
                                      (Position)y0, (Dimension)eff_w, th, 0);
                    XtConfigureWidget(hb->header_bar.subtitle_label, (Position)tx,
                                      (Position)(y0 + (int)th + (int)vgap),
                                      (Dimension)eff_w, sh, 0);
                } else if (show_t) {
                    int h_t = MIN((int)th, avail_h);
                    XtSetMappedWhenManaged(hb->header_bar.title_label, True);
                    XtConfigureWidget(hb->header_bar.title_label, (Position)tx,
                                      (Position)(mh + (avail_h - h_t) / 2),
                                      (Dimension)eff_w, (Dimension)h_t, 0);
                    if (is_live_widget(hb->header_bar.subtitle_label))
                        XtSetMappedWhenManaged(hb->header_bar.subtitle_label, False);
                } else {
                    int h_s = MIN((int)sh, avail_h);
                    XtSetMappedWhenManaged(hb->header_bar.subtitle_label, True);
                    XtConfigureWidget(hb->header_bar.subtitle_label, (Position)tx,
                                      (Position)(mh + (avail_h - h_s) / 2),
                                      (Dimension)eff_w, (Dimension)h_s, 0);
                    if (is_live_widget(hb->header_bar.title_label))
                        XtSetMappedWhenManaged(hb->header_bar.title_label, False);
                }
            } else {
                if (is_live_widget(hb->header_bar.title_label))
                    XtSetMappedWhenManaged(hb->header_bar.title_label, False);
                if (is_live_widget(hb->header_bar.subtitle_label))
                    XtSetMappedWhenManaged(hb->header_bar.subtitle_label, False);
            }
        }
    }

    XtFree((char *)ctrls);
    XtFree((char *)cw);
    XtFree((char *)ch);
    XtFree((char *)is_trail);
    XtFree((char *)ov);
    hb->header_bar.updating = False;
}

static void Redisplay(Widget widget, XEvent *event, Region region)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)widget;
    XmeRedisplayGadgets(widget, event, region);
    if (!XtIsRealized(widget) || hb->core.being_destroyed ||
        !hb->header_bar.show_divider || !hb->header_bar.divider_gc ||
        hb->core.width == 0 || hb->core.height < 2)
        return;
    XSetForeground(XtDisplay(widget), hb->header_bar.divider_gc,
                   hb->manager.bottom_shadow_color);
    XDrawLine(XtDisplay(widget), XtWindow(widget), hb->header_bar.divider_gc,
              0, (int)hb->core.height - 1,
              (int)hb->core.width - 1, (int)hb->core.height - 1);
}

static Boolean layout_work(XtPointer closure)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)closure;
    Dimension width, height;

    hb->header_bar.layout_work = 0;
    if (hb->core.being_destroyed)
        return True;

    natural_size(hb, &width, &height);
    if (!hb->header_bar.automatic_width)
        width = hb->core.width;
    if (!hb->header_bar.automatic_height)
        height = hb->core.height;
    if (width != hb->core.width || height != hb->core.height) {
        XtWidgetGeometry request = {0}, reply = {0};
        request.request_mode = CWWidth | CWHeight;
        request.width = width;
        request.height = height;
        if (XtMakeGeometryRequest((Widget)hb, &request, &reply) == XtGeometryAlmost) {
            if (reply.request_mode & CWWidth)
                request.width = reply.width;
            if (reply.request_mode & CWHeight)
                request.height = reply.height;
            XtMakeGeometryRequest((Widget)hb, &request, NULL);
        }
    }
    Resize((Widget)hb);
    return True;
}

static void schedule_layout(XmHeaderBarWidget hb)
{
    if (!hb->header_bar.initializing && !hb->core.being_destroyed &&
        !hb->header_bar.layout_work)
        hb->header_bar.layout_work = XtAppAddWorkProc(
            XtWidgetToApplicationContext((Widget)hb), layout_work, hb);
}

static void ChangeManaged(Widget widget)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)widget;
    if (!hb->header_bar.initializing && !hb->header_bar.updating) {
        sync_title_labels(hb);
        Resize(widget);
        schedule_layout(hb);
    }
}

static XtGeometryResult GeometryManager(Widget child, XtWidgetGeometry *request,
                                        XtWidgetGeometry *reply)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)XtParent(child);
    (void)reply;
    if (!hb->header_bar.updating && !(request->request_mode & XtCWQueryOnly))
        schedule_layout(hb);
    return XtGeometryNo;
}

static void ConstraintInitialize(Widget request, Widget new_w, ArgList args,
                                 Cardinal *num_args)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)XtParent(new_w);
    XmHeaderBarConstraintPart *c = HB_CONSTR(new_w);
    (void)request;
    (void)args;
    (void)num_args;
    c->slot = normalize_slot(c->slot);
    c->is_internal = hb->header_bar.creating_internal;
    c->overflowed = False;
    c->overflow_item = NULL;
    if (!c->is_internal && c->slot == XmHEADER_BAR_SLOT_TITLE) {
        demote_custom_title(hb, new_w);
        hb->header_bar.custom_title = new_w;
    }
}

static void ConstraintDestroy(Widget child)
{
    Widget parent = XtParent(child);
    XmHeaderBarConstraintPart *c;
    if (!parent || !XmIsHeaderBar(parent) || !child->core.constraints)
        return;
    {
        XmHeaderBarWidget hb = (XmHeaderBarWidget)parent;
        c = HB_CONSTR(child);
        if (hb->header_bar.title_label == child)
            hb->header_bar.title_label = NULL;
        if (hb->header_bar.subtitle_label == child)
            hb->header_bar.subtitle_label = NULL;
        if (hb->header_bar.overflow_button == child) {
            hb->header_bar.overflow_button = NULL;
            if (!hb->core.being_destroyed)
                dismiss_overflow_menu(hb);
        }
        if (hb->header_bar.custom_title == child)
            hb->header_bar.custom_title = NULL;
        if (c->overflow_item) {
            Widget item = c->overflow_item;
            c->overflow_item = NULL;
            if (!hb->core.being_destroyed && is_live_widget(item)) {
                XtRemoveCallback(item, XmNactivateCallback,
                                 overflow_item_activated, hb);
                XtRemoveCallback(item, XmNdestroyCallback,
                                 overflow_item_destroyed, hb);
                if (XtIsManaged(item))
                    XtUnmanageChild(item);
                XtDestroyWidget(item);
            }
        }
        if (!hb->core.being_destroyed)
            schedule_layout(hb);
    }
}

static Boolean ConstraintSetValues(Widget old_w, Widget req_w, Widget new_w,
                                   ArgList args, Cardinal *num_args)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)XtParent(new_w);
    XmHeaderBarConstraintPart *old_c = HB_CONSTR(old_w);
    XmHeaderBarConstraintPart *new_c = HB_CONSTR(new_w);
    (void)req_w;
    (void)args;
    (void)num_args;
    new_c->slot = normalize_slot(new_c->slot);
    if (!new_c->is_internal) {
        if (new_c->slot == XmHEADER_BAR_SLOT_TITLE) {
            new_c->overflowed = False;
            sync_overflow_item(hb, new_w, False);
            demote_custom_title(hb, new_w);
            hb->header_bar.custom_title = new_w;
        } else if (old_c->slot == XmHEADER_BAR_SLOT_TITLE &&
                   hb->header_bar.custom_title == new_w) {
            hb->header_bar.custom_title = NULL;
        }
    }
    if (old_c->slot != new_c->slot ||
        old_c->overflowable != new_c->overflowable ||
        old_c->priority != new_c->priority) {
        sync_title_labels(hb);
        schedule_layout(hb);
    }
    return False;
}

static void mark_destroyed(Widget widget, XtPointer client, XtPointer call)
{
    (void)widget;
    (void)call;
    *(Boolean *)client = True;
}

static Boolean invoke_control(XmHeaderBarWidget hb, Widget target, XEvent *event)
{
    Boolean destroyed = False;
    if (!hb || !XmIsHeaderBar((Widget)hb) || hb->core.being_destroyed ||
        !XtIsSensitive((Widget)hb) || !target || target->core.being_destroyed ||
        XtParent(target) != (Widget)hb || !XtIsSensitive(target))
        return False;

    XtAddCallback((Widget)hb, XmNdestroyCallback, mark_destroyed, &destroyed);
    if (XmIsToggleButton(target)) {
        XmToggleButtonSetState(target, !XmToggleButtonGetState(target), True);
    } else if (XmIsToggleButtonGadget(target)) {
        XmToggleButtonGadgetSetState(target, !XmToggleButtonGadgetGetState(target),
                                     True);
    } else if (XtHasCallbacks(target, XmNactivateCallback) == XtCallbackHasSome) {
        XmPushButtonCallbackStruct pb = {0};
        pb.reason = XmCR_ACTIVATE;
        pb.event = event;
        pb.click_count = 1;
        XtCallCallbacks(target, XmNactivateCallback, &pb);
    }
    if (destroyed)
        return True;
    XtRemoveCallback((Widget)hb, XmNdestroyCallback, mark_destroyed, &destroyed);
    if (hb->core.being_destroyed)
        return True;

    {
        XmHeaderBarCallbackStruct cb;
        cb.reason = XmHEADER_BAR_REASON_OVERFLOW_ACTIVATED;
        cb.event = event;
        cb.child = target;
        cb.overflow_count = hb->header_bar.overflow_count;
        (void)_XmCallCallbacksUntilDestroyed((Widget)hb,
                                             XmNheaderBarOverflowCallback, &cb);
    }
    return True;
}

static void overflow_item_activated(Widget item, XtPointer client, XtPointer call)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)client;
    XmPushButtonCallbackStruct *pb = (XmPushButtonCallbackStruct *)call;
    XtPointer ud = NULL;
    Widget target;
    if (!hb || !XmIsHeaderBar((Widget)hb) || hb->core.being_destroyed || !item)
        return;
    XtVaGetValues(item, XmNuserData, &ud, NULL);
    target = (Widget)ud;
    (void)invoke_control(hb, target, pb ? pb->event : NULL);
}

static void overflow_item_destroyed(Widget item, XtPointer client, XtPointer call)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)client;
    (void)call;
    if (!hb || !XmIsHeaderBar((Widget)hb) || hb->core.being_destroyed)
        return;
    for (Cardinal i = 0; i < hb->composite.num_children; ++i) {
        Widget child = hb->composite.children[i];
        if (child && !child->core.being_destroyed && child->core.constraints &&
            HB_CONSTR(child)->overflow_item == item) {
            HB_CONSTR(child)->overflow_item = NULL;
            break;
        }
    }
}

static void overflow_menu_map(Widget menu, XtPointer client, XtPointer call)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)client;
    (void)menu;
    (void)call;
    if (!hb || !XmIsHeaderBar((Widget)hb) || hb->core.being_destroyed)
        return;
    refresh_overflow_items(hb);
}

static void overflow_menu_destroyed(Widget menu, XtPointer client, XtPointer call)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)client;
    (void)call;
    if (!hb || !XmIsHeaderBar((Widget)hb) ||
        hb->header_bar.overflow_menu != menu)
        return;
    hb->header_bar.overflow_menu = NULL;
    if (hb->core.being_destroyed)
        return;
    for (Cardinal i = 0; i < hb->composite.num_children; ++i) {
        Widget child = hb->composite.children[i];
        if (child && !child->core.being_destroyed && child->core.constraints)
            HB_CONSTR(child)->overflow_item = NULL;
    }
}

static void overflow_button_destroyed(Widget btn, XtPointer client, XtPointer call)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)client;
    (void)call;
    if (hb && XmIsHeaderBar((Widget)hb) &&
        hb->header_bar.overflow_button == btn) {
        hb->header_bar.overflow_button = NULL;
        if (!hb->core.being_destroyed)
            dismiss_overflow_menu(hb);
    }
}

static void overflow_button_activated(Widget btn, XtPointer client, XtPointer call)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)client;
    XmAnyCallbackStruct *cb = (XmAnyCallbackStruct *)call;
    Position rx = 0, ry = 0;
    XButtonPressedEvent bev;
    Boolean has_live_item = False;

    if (!hb || !XmIsHeaderBar((Widget)hb) || hb->core.being_destroyed ||
        !XtIsSensitive((Widget)hb) || !is_live_widget(btn) ||
        !XtIsRealized(btn) || !XtIsSensitive(btn) ||
        !is_live_widget(hb->header_bar.overflow_menu) ||
        hb->header_bar.overflow_count == 0)
        return;

    if (XtIsManaged(hb->header_bar.overflow_menu)) {
        dismiss_overflow_menu(hb);
        return;
    }

    refresh_overflow_items(hb);
    for (Cardinal i = 0; i < hb->composite.num_children; ++i) {
        Widget child = hb->composite.children[i];
        Widget item;
        if (!is_user_control(child) || !HB_CONSTR(child)->overflowed)
            continue;
        item = HB_CONSTR(child)->overflow_item;
        if (is_live_widget(item) && XtIsManaged(item)) {
            has_live_item = True;
            break;
        }
    }
    if (!has_live_item)
        return;

    XtTranslateCoords(btn, 0, (Position)btn->core.height, &rx, &ry);
    memset(&bev, 0, sizeof(bev));
    bev.type = ButtonPress;
    bev.display = XtDisplay(btn);
    bev.window = XtWindow(btn);
    bev.root = RootWindowOfScreen(XtScreen(btn));
    bev.x_root = rx;
    bev.y_root = ry;
    bev.button = Button1;
    if (cb && cb->event) {
        if (cb->event->type == ButtonRelease || cb->event->type == ButtonPress)
            bev.time = cb->event->xbutton.time;
        else if (cb->event->type == KeyPress || cb->event->type == KeyRelease)
            bev.time = cb->event->xkey.time;
        else
            bev.time = CurrentTime;
    } else {
        bev.time = CurrentTime;
    }
    XmMenuPosition(hb->header_bar.overflow_menu, &bev);
    XtManageChild(hb->header_bar.overflow_menu);
}

/* Keep synchronized overflow menu items up to date when an application mutates
 * an overflowed control's label or sensitivity without resizing the bar. */
static void child_change_hook(Widget hooks, XtPointer closure, XtPointer data)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)closure;
    XtChangeHookData change = (XtChangeHookData)data;
    Widget child;
    (void)hooks;
    if (!hb || !XmIsHeaderBar((Widget)hb) || hb->core.being_destroyed ||
        hb->header_bar.initializing || hb->header_bar.updating ||
        !change || !change->widget || !change->type ||
        strcmp(change->type, XtHsetValues) != 0)
        return;
    child = change->widget;
    if (child->core.being_destroyed || XtParent(child) != (Widget)hb ||
        !child->core.constraints)
        return;
    if (!HB_CONSTR(child)->is_internal && HB_CONSTR(child)->overflowed) {
        hb->header_bar.updating = True;
        sync_overflow_item(hb, child, True);
        hb->header_bar.updating = False;
    }
}

static void Initialize(Widget request, Widget widget, ArgList args,
                       Cardinal *count)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)widget;
    XmString ov_str;
    XGCValues gc_vals;
    Dimension width, height;
    (void)args;
    (void)count;

    hb->header_bar.initializing = True;
    hb->header_bar.updating = False;
    hb->header_bar.creating_internal = False;
    hb->header_bar.layout_work = 0;
    hb->header_bar.custom_title = NULL;
    hb->header_bar.visible_control_count = 0;
    hb->header_bar.overflow_count = 0;
    hb->header_bar.automatic_width = request->core.width == 0;
    hb->header_bar.automatic_height = request->core.height == 0;
    if (!XtIsSensitive(widget))
        dismiss_overflow_menu(hb);

    hb->header_bar.title_alignment = normalize_alignment(hb->header_bar.title_alignment);

    hb->header_bar.title = hb->header_bar.title
                               ? XmStringCopy(hb->header_bar.title)
                               : NULL;
    hb->header_bar.subtitle = hb->header_bar.subtitle
                                  ? XmStringCopy(hb->header_bar.subtitle)
                                  : NULL;
    hb->header_bar.overflow_label = XtNewString(
        hb->header_bar.overflow_label ? hb->header_bar.overflow_label : "More");
    hb->header_bar.render_table = XmFontListCopy(
        hb->header_bar.render_table
            ? hb->header_bar.render_table
            : XmeGetDefaultRenderTable(widget, XmLABEL_FONTLIST));

    gc_vals.foreground = hb->manager.bottom_shadow_color;
    hb->header_bar.divider_gc = XtAllocateGC(widget, 0, GCForeground,
                                             &gc_vals, GCForeground, 0);

    hb->header_bar.creating_internal = True;
    hb->header_bar.title_label = XtVaCreateWidget(
        "title", xmLabelWidgetClass, widget,
        XmNalignment, XmALIGNMENT_CENTER,
        XmNrenderTable, hb->header_bar.render_table,
        XmNmarginHeight, 0,
        NULL);
    hb->header_bar.subtitle_label = XtVaCreateWidget(
        "subtitle", xmLabelWidgetClass, widget,
        XmNalignment, XmALIGNMENT_CENTER,
        XmNappearanceRole, XmAPPEARANCE_ROLE_SECONDARY,
        XmNrenderTable, hb->header_bar.render_table,
        XmNmarginHeight, 0,
        NULL);
    {
        Arg margs[2];
        XtSetArg(margs[0], XmNpopupEnabled, XmPOPUP_DISABLED);
        XtSetArg(margs[1], XmNmenuPost, (XtArgVal)"<Btn1Down>");
        hb->header_bar.overflow_menu = XmCreatePopupMenu(
            widget, (char *)"overflowMenu", margs, 2);
    }
    if (hb->header_bar.overflow_menu) {
        XtAddCallback(hb->header_bar.overflow_menu, XmNmapCallback,
                      overflow_menu_map, hb);
        XtAddCallback(hb->header_bar.overflow_menu, XmNdestroyCallback,
                      overflow_menu_destroyed, hb);
    }
    ov_str = XmStringCreateLocalized(hb->header_bar.overflow_label
                                         ? hb->header_bar.overflow_label
                                         : "More");
    hb->header_bar.overflow_button = XtVaCreateWidget(
        "overflow", xmPushButtonWidgetClass, widget,
        XmNlabelString, ov_str,
        XmNrenderTable, hb->header_bar.render_table,
        NULL);
    if (hb->header_bar.overflow_button) {
        XtAddCallback(hb->header_bar.overflow_button, XmNactivateCallback,
                      overflow_button_activated, hb);
        XtAddCallback(hb->header_bar.overflow_button, XmNdestroyCallback,
                      overflow_button_destroyed, hb);
    }
    if (ov_str)
        XmStringFree(ov_str);
    hb->header_bar.creating_internal = False;

    XtAddCallback(XtHooksOfDisplay(XtDisplay(widget)), XtNchangeHook,
                  child_change_hook, hb);

    if (hb->header_bar.title_label) {
        _XmAppearanceInheritFont(hb->header_bar.title_label, widget);
        _XmAppearanceInheritForeground(hb->header_bar.title_label, widget);
    }
    if (hb->header_bar.subtitle_label) {
        _XmAppearanceInheritFont(hb->header_bar.subtitle_label, widget);
    }
    if (hb->header_bar.overflow_button) {
        _XmAppearanceInheritFont(hb->header_bar.overflow_button, widget);
        _XmAppearanceInheritForeground(hb->header_bar.overflow_button, widget);
    }

    sync_title_labels(hb);
    hb->header_bar.initializing = False;

    natural_size(hb, &width, &height);
    if (hb->header_bar.automatic_width)
        hb->core.width = width;
    if (hb->header_bar.automatic_height)
        hb->core.height = height;
    Resize(widget);
}

static void Destroy(Widget widget)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)widget;
    if (hb->header_bar.layout_work) {
        XtRemoveWorkProc(hb->header_bar.layout_work);
        hb->header_bar.layout_work = 0;
    }
    XtRemoveCallback(XtHooksOfDisplay(XtDisplay(widget)), XtNchangeHook,
                     child_change_hook, hb);
    dismiss_overflow_menu(hb);
    if (is_live_widget(hb->header_bar.overflow_menu)) {
        XtRemoveCallback(hb->header_bar.overflow_menu, XmNmapCallback,
                         overflow_menu_map, hb);
        XtRemoveCallback(hb->header_bar.overflow_menu, XmNdestroyCallback,
                         overflow_menu_destroyed, hb);
    }
    if (is_live_widget(hb->header_bar.overflow_button)) {
        XtRemoveCallback(hb->header_bar.overflow_button, XmNactivateCallback,
                         overflow_button_activated, hb);
        XtRemoveCallback(hb->header_bar.overflow_button, XmNdestroyCallback,
                         overflow_button_destroyed, hb);
    }
    if (hb->header_bar.divider_gc) {
        XtReleaseGC(widget, hb->header_bar.divider_gc);
        hb->header_bar.divider_gc = NULL;
    }
    if (hb->header_bar.title) {
        XmStringFree(hb->header_bar.title);
        hb->header_bar.title = NULL;
    }
    if (hb->header_bar.subtitle) {
        XmStringFree(hb->header_bar.subtitle);
        hb->header_bar.subtitle = NULL;
    }
    if (hb->header_bar.overflow_label) {
        XtFree(hb->header_bar.overflow_label);
        hb->header_bar.overflow_label = NULL;
    }
    if (hb->header_bar.render_table) {
        XmRenderTableFree(hb->header_bar.render_table);
        hb->header_bar.render_table = NULL;
    }
}

static Boolean SetValues(Widget old_widget, Widget request, Widget widget,
                         ArgList args, Cardinal *count)
{
    XmHeaderBarWidget old = (XmHeaderBarWidget)old_widget;
    XmHeaderBarWidget hb = (XmHeaderBarWidget)widget;
    Boolean redraw = False;
    Dimension width, height;
    (void)request;

    if (args && count) {
        for (Cardinal i = 0; i < *count; ++i) {
            if (!args[i].name)
                continue;
            if (!strcmp(args[i].name, XmNwidth))
                hb->header_bar.automatic_width = (Dimension)args[i].value == 0;
            else if (!strcmp(args[i].name, XmNheight))
                hb->header_bar.automatic_height = (Dimension)args[i].value == 0;
        }
    }

    if (!XtIsSensitive(widget))
        dismiss_overflow_menu(hb);

    hb->header_bar.title_alignment = normalize_alignment(hb->header_bar.title_alignment);

    if (old->header_bar.title != hb->header_bar.title) {
        XmString copy = hb->header_bar.title ? XmStringCopy(hb->header_bar.title) : NULL;
        if (hb->header_bar.title && !copy)
            hb->header_bar.title = old->header_bar.title;
        else {
            if (old->header_bar.title)
                XmStringFree(old->header_bar.title);
            hb->header_bar.title = copy;
        }
    }

    if (old->header_bar.subtitle != hb->header_bar.subtitle) {
        XmString copy = hb->header_bar.subtitle ? XmStringCopy(hb->header_bar.subtitle) : NULL;
        if (hb->header_bar.subtitle && !copy)
            hb->header_bar.subtitle = old->header_bar.subtitle;
        else {
            if (old->header_bar.subtitle)
                XmStringFree(old->header_bar.subtitle);
            hb->header_bar.subtitle = copy;
        }
    }

    if (old->header_bar.overflow_label != hb->header_bar.overflow_label) {
        char *copy = XtNewString(hb->header_bar.overflow_label
                                     ? hb->header_bar.overflow_label
                                     : "More");
        if (!copy) {
            hb->header_bar.overflow_label = old->header_bar.overflow_label;
        } else {
            XtFree(old->header_bar.overflow_label);
            hb->header_bar.overflow_label = copy;
            if (hb->header_bar.overflow_button &&
                !hb->header_bar.overflow_button->core.being_destroyed) {
                XmString str = XmStringCreateLocalized(copy);
                if (str) {
                    XtVaSetValues(hb->header_bar.overflow_button,
                                  XmNlabelString, str, NULL);
                    XmStringFree(str);
                }
            }
        }
    }

    if (old->header_bar.render_table != hb->header_bar.render_table) {
        XmRenderTable table = XmFontListCopy(
            hb->header_bar.render_table
                ? hb->header_bar.render_table
                : XmeGetDefaultRenderTable(widget, XmLABEL_FONTLIST));
        if (table) {
            Widget internal_children[] = {
                hb->header_bar.title_label,
                hb->header_bar.subtitle_label,
                hb->header_bar.overflow_button
            };
            if (old->header_bar.render_table)
                XmRenderTableFree(old->header_bar.render_table);
            hb->header_bar.render_table = table;
            hb->header_bar.updating = True;
            for (unsigned i = 0; i < XtNumber(internal_children); ++i) {
                if (internal_children[i] &&
                    !internal_children[i]->core.being_destroyed &&
                    _XmAppearanceOwnsResource(internal_children[i], XmNrenderTable)) {
                    XtVaSetValues(internal_children[i], XmNrenderTable, table, NULL);
                    _XmAppearanceInheritFont(internal_children[i], widget);
                }
            }
            for (Cardinal i = 0; i < hb->composite.num_children; ++i) {
                Widget child = hb->composite.children[i];
                Widget item;
                if (!child || child->core.being_destroyed || !child->core.constraints)
                    continue;
                item = HB_CONSTR(child)->overflow_item;
                if (item && !item->core.being_destroyed &&
                    _XmAppearanceOwnsResource(item, XmNrenderTable)) {
                    XtVaSetValues(item, XmNrenderTable, table, NULL);
                    _XmAppearanceInheritFont(item, widget);
                }
            }
            hb->header_bar.updating = False;
        } else {
            hb->header_bar.render_table = old->header_bar.render_table;
        }
    }

    if (old->header_bar.show_divider != hb->header_bar.show_divider ||
        old->manager.bottom_shadow_color != hb->manager.bottom_shadow_color)
        redraw = True;

    sync_title_labels(hb);
    natural_size(hb, &width, &height);
    if (hb->header_bar.automatic_width)
        hb->core.width = width;
    if (hb->header_bar.automatic_height)
        hb->core.height = height;
    if (hb->core.width == old->core.width &&
        hb->core.height == old->core.height)
        Resize(widget);
    return redraw;
}

static void SetValuesAlmost(Widget old_widget, Widget widget,
                            XtWidgetGeometry *request,
                            XtWidgetGeometry *reply)
{
    (void)old_widget;
    if (reply->request_mode == 0) {
        request->request_mode = 0;
        Resize(widget);
        return;
    }
    *request = *reply;
    if (((request->request_mode & CWWidth) == 0 ||
         request->width == widget->core.width) &&
        ((request->request_mode & CWHeight) == 0 ||
         request->height == widget->core.height)) {
        request->request_mode = 0;
        Resize(widget);
    }
}

static XtGeometryResult QueryGeometry(Widget widget, XtWidgetGeometry *request,
                                      XtWidgetGeometry *reply)
{
    XmHeaderBarWidget hb = (XmHeaderBarWidget)widget;
    reply->request_mode = CWWidth | CWHeight;
    natural_size(hb, &reply->width, &reply->height);
    if (!hb->header_bar.automatic_width)
        reply->width = hb->core.width;
    if (!hb->header_bar.automatic_height)
        reply->height = hb->core.height;
    return XmeReplyToQueryGeometry(widget, request, reply);
}

static Boolean pack_child(Widget header_bar, Widget child, unsigned char slot)
{
    XmHeaderBarWidget hb;
    if (!header_bar || !XmIsHeaderBar(header_bar) ||
        header_bar->core.being_destroyed ||
        !child || child->core.being_destroyed ||
        XtParent(child) != header_bar || !child->core.constraints)
        return False;
    hb = (XmHeaderBarWidget)header_bar;
    if (HB_CONSTR(child)->is_internal)
        return False;
    XtVaSetValues(child, XmNheaderBarSlot, slot, NULL);
    if (!XtIsManaged(child))
        XtManageChild(child);
    sync_title_labels(hb);
    Resize(header_bar);
    schedule_layout(hb);
    return True;
}

Boolean XmHeaderBarPackStart(Widget header_bar, Widget child)
{
    return pack_child(header_bar, child, XmHEADER_BAR_SLOT_LEADING);
}

Boolean XmHeaderBarPackEnd(Widget header_bar, Widget child)
{
    return pack_child(header_bar, child, XmHEADER_BAR_SLOT_TRAILING);
}

Boolean XmHeaderBarSetTitleWidget(Widget header_bar, Widget title_widget)
{
    XmHeaderBarWidget hb;
    if (!header_bar || !XmIsHeaderBar(header_bar) ||
        header_bar->core.being_destroyed)
        return False;
    hb = (XmHeaderBarWidget)header_bar;
    if (title_widget == NULL) {
        if (hb->header_bar.custom_title &&
            !hb->header_bar.custom_title->core.being_destroyed &&
            hb->header_bar.custom_title->core.constraints) {
            HB_CONSTR(hb->header_bar.custom_title)->slot = XmHEADER_BAR_SLOT_LEADING;
        }
        hb->header_bar.custom_title = NULL;
        sync_title_labels(hb);
        Resize(header_bar);
        schedule_layout(hb);
        return True;
    }
    if (title_widget->core.being_destroyed ||
        XtParent(title_widget) != header_bar || !title_widget->core.constraints ||
        HB_CONSTR(title_widget)->is_internal)
        return False;
    if (hb->header_bar.custom_title &&
        hb->header_bar.custom_title != title_widget &&
        !hb->header_bar.custom_title->core.being_destroyed &&
        hb->header_bar.custom_title->core.constraints) {
        HB_CONSTR(hb->header_bar.custom_title)->slot = XmHEADER_BAR_SLOT_LEADING;
    }
    HB_CONSTR(title_widget)->slot = XmHEADER_BAR_SLOT_TITLE;
    HB_CONSTR(title_widget)->overflowed = False;
    sync_overflow_item(hb, title_widget, False);
    hb->header_bar.custom_title = title_widget;
    if (!XtIsManaged(title_widget))
        XtManageChild(title_widget);
    sync_title_labels(hb);
    Resize(header_bar);
    schedule_layout(hb);
    return True;
}

Widget XmHeaderBarGetTitleWidget(Widget header_bar)
{
    XmHeaderBarWidget hb;
    if (!header_bar || !XmIsHeaderBar(header_bar) ||
        header_bar->core.being_destroyed)
        return NULL;
    hb = (XmHeaderBarWidget)header_bar;
    return has_custom_title(hb) ? hb->header_bar.custom_title : NULL;
}

Widget XmHeaderBarGetTitleLabel(Widget header_bar)
{
    Widget result;
    if (!header_bar || !XmIsHeaderBar(header_bar) ||
        header_bar->core.being_destroyed)
        return NULL;
    result = ((XmHeaderBarWidget)header_bar)->header_bar.title_label;
    return is_live_widget(result) ? result : NULL;
}

Widget XmHeaderBarGetSubtitleLabel(Widget header_bar)
{
    Widget result;
    if (!header_bar || !XmIsHeaderBar(header_bar) ||
        header_bar->core.being_destroyed)
        return NULL;
    result = ((XmHeaderBarWidget)header_bar)->header_bar.subtitle_label;
    return is_live_widget(result) ? result : NULL;
}

Widget XmHeaderBarGetOverflowButton(Widget header_bar)
{
    Widget result;
    if (!header_bar || !XmIsHeaderBar(header_bar) ||
        header_bar->core.being_destroyed)
        return NULL;
    result = ((XmHeaderBarWidget)header_bar)->header_bar.overflow_button;
    return is_live_widget(result) ? result : NULL;
}

Widget XmHeaderBarGetOverflowMenu(Widget header_bar)
{
    Widget result;
    if (!header_bar || !XmIsHeaderBar(header_bar) ||
        header_bar->core.being_destroyed)
        return NULL;
    result = ((XmHeaderBarWidget)header_bar)->header_bar.overflow_menu;
    return is_live_widget(result) ? result : NULL;
}

Cardinal XmHeaderBarGetVisibleControlCount(Widget header_bar)
{
    return (header_bar && XmIsHeaderBar(header_bar) &&
            !header_bar->core.being_destroyed)
               ? ((XmHeaderBarWidget)header_bar)->header_bar.visible_control_count
               : 0;
}

Cardinal XmHeaderBarGetOverflowCount(Widget header_bar)
{
    return (header_bar && XmIsHeaderBar(header_bar) &&
            !header_bar->core.being_destroyed)
               ? ((XmHeaderBarWidget)header_bar)->header_bar.overflow_count
               : 0;
}

Boolean XmHeaderBarIsChildOverflowed(Widget header_bar, Widget child)
{
    if (!header_bar || !XmIsHeaderBar(header_bar) ||
        header_bar->core.being_destroyed ||
        !child || child->core.being_destroyed ||
        XtParent(child) != header_bar || !child->core.constraints)
        return False;
    return HB_CONSTR(child)->overflowed;
}

Boolean XmHeaderBarInvokeOverflowChild(Widget header_bar, Widget child,
                                       XEvent *event)
{
    if (!XmHeaderBarIsChildOverflowed(header_bar, child))
        return False;
    return invoke_control((XmHeaderBarWidget)header_bar, child, event);
}

Widget XmCreateHeaderBar(Widget parent, char *name, ArgList args,
                         Cardinal arg_count)
{
    return XtCreateWidget(name, xmHeaderBarWidgetClass, parent, args, arg_count);
}

Widget XmVaCreateHeaderBar(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmHeaderBarWidgetClass, parent, False,
                               var, count);
    va_end(var);
    return widget;
}

Widget XmVaCreateManagedHeaderBar(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmHeaderBarWidgetClass, parent, True,
                               var, count);
    va_end(var);
    return widget;
}
