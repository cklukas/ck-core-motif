/* Additive labelled-Scale companion composed over public XmScale APIs. */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <limits.h>
#include <locale.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <X11/IntrinsicP.h>
#include <X11/keysym.h>
#include <Xm/Appearance.h>
#include <Xm/Label.h>
#include <Xm/LabeledScaleP.h>
#include <Xm/Scale.h>
#include <Xm/VaSimpleP.h>
#include <Xm/XmP.h>
#include "CallbackI.h"
#include "XmI.h"

#define LABELED_SCALE_MAX_DECIMALS 6
#define LABELED_SCALE_MAX_SPAN (INT_MAX / 2)

static void Initialize(Widget, Widget, ArgList, Cardinal *);
static void Destroy(Widget);
static void Resize(Widget);
static void ChangeManaged(Widget);
static void DeleteChild(Widget);
static Boolean SetValues(Widget, Widget, Widget, ArgList, Cardinal *);
static XtGeometryResult GeometryManager(Widget, XtWidgetGeometry *,
                                        XtWidgetGeometry *);
static XtGeometryResult QueryGeometry(Widget, XtWidgetGeometry *,
                                      XtWidgetGeometry *);
static void Events(Widget, XtPointer, XEvent *, Boolean *);
static void scale_value_changed(Widget, XtPointer, XtPointer);
static void scale_drag(Widget, XtPointer, XtPointer);
static void scale_change_hook(Widget, XtPointer, XtPointer);
static void schedule_layout(XmLabeledScaleWidget);

static void CheckSetRenderTable(Widget widget, int offset, XrmValue *value)
{
    XmLabeledScaleWidget ls = (XmLabeledScaleWidget)widget;
    (void)offset;
    if (ls->labeled_scale.check_set_render_table)
        value->addr = NULL;
    else {
        ls->labeled_scale.check_set_render_table = True;
        value->addr = (char *)&ls->labeled_scale.render_table;
    }
}

#define Offset(field) XtOffsetOf(XmLabeledScaleRec, field)
static XtResource resources[] = {
    {XmNlabelString, XmCLabelString, XmRXmString, sizeof(XmString),
     Offset(labeled_scale.title), XmRImmediate, (XtPointer)NULL},
    {XmNminimum, XmCMinimum, XmRInt, sizeof(int),
     Offset(labeled_scale.minimum), XmRImmediate, (XtPointer)0},
    {XmNmaximum, XmCMaximum, XmRInt, sizeof(int),
     Offset(labeled_scale.maximum), XmRImmediate, (XtPointer)100},
    {XmNvalue, XmCValue, XmRInt, sizeof(int),
     Offset(labeled_scale.value), XmRImmediate, (XtPointer)0},
    {XmNdecimalPoints, XmCDecimalPoints, XmRShort, sizeof(short),
     Offset(labeled_scale.decimal_points), XmRImmediate, (XtPointer)0},
    {XmNscaleMultiple, XmCScaleMultiple, XmRInt, sizeof(int),
     Offset(labeled_scale.scale_multiple), XmRImmediate, (XtPointer)0},
    {XmNorientation, XmCOrientation, XmROrientation, sizeof(unsigned char),
     Offset(labeled_scale.orientation), XmRImmediate, (XtPointer)XmHORIZONTAL},
    {XmNprocessingDirection, XmCProcessingDirection, XmRProcessingDirection,
     sizeof(unsigned char), Offset(labeled_scale.processing_direction),
     XmRImmediate, (XtPointer)0},
    {XmNlabeledScaleUnit, XmCLabeledScaleUnit, XmRString, sizeof(String),
     Offset(labeled_scale.unit), XmRImmediate, (XtPointer)NULL},
    {XmNlabeledScaleShowEndpoints, XmCLabeledScaleShowEndpoints, XmRBoolean,
     sizeof(Boolean), Offset(labeled_scale.show_endpoints), XmRImmediate,
     (XtPointer)True},
    {XmNlabeledScaleShowValue, XmCLabeledScaleShowValue, XmRBoolean,
     sizeof(Boolean), Offset(labeled_scale.show_value), XmRImmediate,
     (XtPointer)True},
    {XmNlabeledScaleValueChangedCallback, XmCLabeledScaleValueChangedCallback,
     XmRCallback, sizeof(XtCallbackList),
     Offset(labeled_scale.value_changed_callback), XmRPointer, (XtPointer)NULL},
    {XmNlabeledScaleDragCallback, XmCLabeledScaleDragCallback, XmRCallback,
     sizeof(XtCallbackList), Offset(labeled_scale.drag_callback), XmRPointer,
     (XtPointer)NULL},
    {XmNspacing, XmCSpacing, XmRHorizontalDimension, sizeof(Dimension),
     Offset(labeled_scale.spacing), XmRImmediate, (XtPointer)6},
    {XmNfontList, XmCFontList, XmRFontList, sizeof(XmRenderTable),
     Offset(labeled_scale.render_table), XmRCallProc,
     (XtPointer)CheckSetRenderTable},
    {XmNrenderTable, XmCRenderTable, XmRRenderTable, sizeof(XmRenderTable),
     Offset(labeled_scale.render_table), XmRCallProc,
     (XtPointer)CheckSetRenderTable},
    {XmNtraversalOn, XmCTraversalOn, XmRBoolean, sizeof(Boolean),
     Offset(manager.traversal_on), XmRImmediate, (XtPointer)True},
    {XmNshadowThickness, XmCShadowThickness, XmRHorizontalDimension,
     sizeof(Dimension), Offset(manager.shadow_thickness), XmRImmediate,
     (XtPointer)0}
};

static void GetLabelString(Widget widget, int offset, XtArgVal *value)
{
    XmLabeledScaleWidget ls;
    (void)offset;
    if (!widget || !value || !XmIsLabeledScale(widget)) {
        if (value)
            *value = (XtArgVal)NULL;
        return;
    }
    ls = (XmLabeledScaleWidget)widget;
    *value = (XtArgVal)(ls->labeled_scale.title
                            ? XmStringCopy(ls->labeled_scale.title)
                            : NULL);
}

static XmSyntheticResource synthetic_resources[] = {
    {XmNlabelString, sizeof(XmString), Offset(labeled_scale.title),
     GetLabelString, NULL},
    {XmNspacing, sizeof(Dimension), Offset(labeled_scale.spacing),
     XmeFromHorizontalPixels, XmeToHorizontalPixels}
};

externaldef(xmlabeledscaleclassrec) XmLabeledScaleClassRec xmLabeledScaleClassRec = {
    {.superclass = (WidgetClass)&xmManagerClassRec,
     .class_name = "XmLabeledScale",
     .widget_size = sizeof(XmLabeledScaleRec),
     .initialize = Initialize,
     .realize = XtInheritRealize,
     .resources = resources,
     .num_resources = XtNumber(resources),
     .compress_motion = True,
     .compress_exposure = XtExposeCompressMultiple,
     .compress_enterleave = True,
     .destroy = Destroy,
     .resize = Resize,
     .set_values = SetValues,
     .set_values_almost = XtInheritSetValuesAlmost,
     .version = XtVersion,
     .tm_table = XtInheritTranslations,
     .query_geometry = QueryGeometry},
    {.geometry_manager = GeometryManager,
     .change_managed = ChangeManaged,
     .insert_child = XtInheritInsertChild,
     .delete_child = DeleteChild},
    {.constraint_size = sizeof(XmManagerConstraintRec)},
    {.translations = XtInheritTranslations,
     .syn_resources = synthetic_resources,
     .num_syn_resources = XtNumber(synthetic_resources),
     .parent_process = XmInheritParentProcess},
    {NULL}
};

externaldef(xmlabeledscalewidgetclass) WidgetClass xmLabeledScaleWidgetClass =
    (WidgetClass)&xmLabeledScaleClassRec;

static Boolean is_rtl(XmLabeledScaleWidget ls)
{
    return XmDirectionMatch(_XmGetLayoutDirection((Widget)ls), XmRIGHT_TO_LEFT);
}

static unsigned char effective_processing_direction(XmLabeledScaleWidget ls)
{
    unsigned char dir = ls->labeled_scale.processing_direction;
    if (ls->labeled_scale.orientation == XmVERTICAL) {
        if (dir == XmMAX_ON_TOP || dir == XmMAX_ON_BOTTOM)
            return dir;
        return XmMAX_ON_TOP;
    }
    if (ls->labeled_scale.explicit_processing_direction &&
        (dir == XmMAX_ON_LEFT || dir == XmMAX_ON_RIGHT))
        return dir;
    return is_rtl(ls) ? XmMAX_ON_LEFT : XmMAX_ON_RIGHT;
}

static int effective_scale_multiple(XmLabeledScaleWidget ls)
{
    int64_t span = (int64_t)ls->labeled_scale.maximum -
                   (int64_t)ls->labeled_scale.minimum;
    int step = ls->labeled_scale.scale_multiple;
    if (step > 0) {
        if ((int64_t)step > span)
            step = (int)span;
        return step > 0 ? step : 1;
    }
    step = (int)(span / 10);
    return step > 0 ? step : 1;
}

static void normalize(XmLabeledScaleWidget ls)
{
    int64_t span;
    if (ls->labeled_scale.orientation != XmHORIZONTAL &&
        ls->labeled_scale.orientation != XmVERTICAL)
        ls->labeled_scale.orientation = XmHORIZONTAL;
    if (ls->labeled_scale.maximum <= ls->labeled_scale.minimum) {
        if (ls->labeled_scale.minimum < INT_MAX)
            ls->labeled_scale.maximum = ls->labeled_scale.minimum + 1;
        else {
            ls->labeled_scale.maximum = INT_MAX;
            ls->labeled_scale.minimum = INT_MAX - 1;
        }
    }
    span = (int64_t)ls->labeled_scale.maximum - (int64_t)ls->labeled_scale.minimum;
    if (span > LABELED_SCALE_MAX_SPAN) {
        int64_t clamped = (int64_t)ls->labeled_scale.minimum + LABELED_SCALE_MAX_SPAN;
        if (clamped > INT_MAX) {
            ls->labeled_scale.maximum = INT_MAX;
            ls->labeled_scale.minimum = INT_MAX - LABELED_SCALE_MAX_SPAN;
        } else {
            ls->labeled_scale.maximum = (int)clamped;
        }
    }
    if (ls->labeled_scale.value < ls->labeled_scale.minimum)
        ls->labeled_scale.value = ls->labeled_scale.minimum;
    if (ls->labeled_scale.value > ls->labeled_scale.maximum)
        ls->labeled_scale.value = ls->labeled_scale.maximum;
    if (ls->labeled_scale.decimal_points < 0)
        ls->labeled_scale.decimal_points = 0;
    if (ls->labeled_scale.decimal_points > LABELED_SCALE_MAX_DECIMALS)
        ls->labeled_scale.decimal_points = LABELED_SCALE_MAX_DECIMALS;
    if (ls->labeled_scale.scale_multiple < 0)
        ls->labeled_scale.scale_multiple = 0;
    ls->labeled_scale.processing_direction = effective_processing_direction(ls);
}

static void format_numeric_value(int value, short decimal_points,
                                 const char *unit, char *buffer,
                                 size_t buffer_size)
{
    const char *suffix = unit ? unit : "";
    int64_t raw = (int64_t)value;
    Boolean negative = raw < 0;
    uint64_t mag = negative ? (uint64_t)(-(raw + 1)) + 1ULL : (uint64_t)raw;

    if (!buffer || buffer_size == 0)
        return;
    if (decimal_points < 0)
        decimal_points = 0;
    if (decimal_points > LABELED_SCALE_MAX_DECIMALS)
        decimal_points = LABELED_SCALE_MAX_DECIMALS;

    if (decimal_points == 0) {
        snprintf(buffer, buffer_size, "%s%llu%s",
                 negative ? "-" : "", (unsigned long long)mag, suffix);
        return;
    }

    uint64_t divisor = 1;
    for (short i = 0; i < decimal_points; ++i)
        divisor *= 10ULL;
    uint64_t whole = mag / divisor;
    uint64_t frac = mag % divisor;
    const struct lconv *lc = localeconv();
    const char *dp = (lc && lc->decimal_point && lc->decimal_point[0] != '\0')
                         ? lc->decimal_point
                         : ".";
    snprintf(buffer, buffer_size, "%s%llu%s%0*llu%s",
             negative ? "-" : "",
             (unsigned long long)whole,
             dp,
             (int)decimal_points,
             (unsigned long long)frac,
             suffix);
}

static Dimension clamp_dim(unsigned long value)
{
    return (Dimension)MAX(1UL, MIN(value, (unsigned long)SHRT_MAX));
}

static void preferred(Widget child, Dimension *width, Dimension *height)
{
    XtWidgetGeometry reply = {0};
    if (!child) {
        *width = 0;
        *height = 0;
        return;
    }
    XtQueryGeometry(child, NULL, &reply);
    *width = (reply.request_mode & CWWidth) ? reply.width : child->core.width;
    *height = (reply.request_mode & CWHeight) ? reply.height : child->core.height;
}

static Boolean has_title(XmLabeledScaleWidget ls)
{
    return ls->labeled_scale.title != NULL && !XmStringEmpty(ls->labeled_scale.title);
}

/* Reserve width for the widest formatted value in [minimum, maximum] so
 * dragging the scale never shifts header or value labels horizontally. */
static Dimension stable_value_width(XmLabeledScaleWidget ls)
{
    Dimension vw = 0, vh = 0, mw = 0, ml = 0, mr = 0, max_tw = 0, tw = 0, th = 0;
    XmRenderTable font = NULL;
    char text[96];
    int samples[3];
    unsigned sample_count = 0;
    int64_t lo = ls->labeled_scale.minimum;
    int64_t hi = ls->labeled_scale.maximum;

    if (!ls->labeled_scale.value_label ||
        ls->labeled_scale.value_label->core.being_destroyed)
        return 0;

    preferred(ls->labeled_scale.value_label, &vw, &vh);
    XtVaGetValues(ls->labeled_scale.value_label,
                  XmNrenderTable, &font,
                  XmNmarginWidth, &mw,
                  XmNmarginLeft, &ml,
                  XmNmarginRight, &mr,
                  NULL);
    if (!font)
        return vw;

    samples[sample_count++] = ls->labeled_scale.minimum;
    samples[sample_count++] = ls->labeled_scale.maximum;
    /* Sample an all-'8' value inside the range for widest proportional digits. */
    {
        uint64_t abs_lo = lo < 0 ? (uint64_t)(-(lo + 1)) + 1ULL : (uint64_t)lo;
        uint64_t abs_hi = hi < 0 ? (uint64_t)(-(hi + 1)) + 1ULL : (uint64_t)hi;
        uint64_t max_mag = MAX(abs_lo, abs_hi);
        uint64_t digits8 = 0;
        uint64_t tmp = max_mag;
        while (tmp >= 10ULL) {
            digits8 = digits8 * 10ULL + 8ULL;
            tmp /= 10ULL;
        }
        digits8 = digits8 * 10ULL + 8ULL;
        if (digits8 > (uint64_t)INT_MAX)
            digits8 = (uint64_t)INT_MAX;
        samples[sample_count++] = lo < 0 ? -(int)MIN(digits8, (uint64_t)INT_MAX)
                                         : (int)digits8;
    }

    for (unsigned i = 0; i < sample_count; ++i) {
        XmString s;
        format_numeric_value(samples[i], ls->labeled_scale.decimal_points,
                             ls->labeled_scale.unit, text, sizeof(text));
        s = XmStringCreateLocalized(text);
        if (s) {
            XmStringExtent(font, s, &tw, &th);
            XmStringFree(s);
            if (tw > max_tw)
                max_tw = tw;
        }
    }
    return clamp_dim(MAX((unsigned long)vw,
                         (unsigned long)max_tw + 2UL * mw + ml + mr + 4UL));
}

static void natural_size(XmLabeledScaleWidget ls, Dimension *width, Dimension *height)
{
    Dimension tw = 0, th = 0, vw = 0, vh = 0;
    Dimension sw = 0, sh = 0, minw = 0, minh = 0, maxw = 0, maxh = 0;
    Dimension gap = ls->labeled_scale.spacing;
    Boolean show_title = has_title(ls) && ls->labeled_scale.title_label != NULL;
    Boolean show_val = ls->labeled_scale.show_value && ls->labeled_scale.value_label != NULL;
    Boolean show_ends = ls->labeled_scale.show_endpoints &&
                        ls->labeled_scale.min_label != NULL &&
                        ls->labeled_scale.max_label != NULL;

    if (show_title)
        preferred(ls->labeled_scale.title_label, &tw, &th);
    if (show_val) {
        preferred(ls->labeled_scale.value_label, &vw, &vh);
        vw = stable_value_width(ls);
    }
    preferred(ls->labeled_scale.scale, &sw, &sh);
    if (show_ends) {
        preferred(ls->labeled_scale.min_label, &minw, &minh);
        preferred(ls->labeled_scale.max_label, &maxw, &maxh);
    }

    if (ls->labeled_scale.orientation == XmVERTICAL) {
        Dimension min_track = _XmDpiDefaultDimension((Widget)ls, 160);
        Dimension scale_h = MAX(sh, min_track);
        Dimension end_w = show_ends ? MAX(minw, maxw) : 0;
        Dimension end_h = show_ends ? (Dimension)MIN((unsigned long)minh + maxh + gap,
                                                     (unsigned long)SHRT_MAX) : 0;
        Dimension body_h = MAX(scale_h, end_h);
        unsigned long body_w = (unsigned long)sw + (show_ends ? (unsigned long)gap + end_w : 0UL);
        unsigned long total_w = body_w;
        unsigned long total_h = body_h;
        if (show_title) {
            total_w = MAX(total_w, (unsigned long)tw);
            total_h += (unsigned long)th + gap;
        }
        if (show_val) {
            total_w = MAX(total_w, (unsigned long)vw);
            total_h += (unsigned long)vh + gap;
        }
        *width = clamp_dim(total_w);
        *height = clamp_dim(total_h);
        return;
    }

    {
        Dimension min_track = _XmDpiDefaultDimension((Widget)ls, 180);
        unsigned long top_w = 0;
        unsigned long top_h = 0;
        unsigned long ends_w = 0;
        unsigned long ends_h = 0;
        unsigned long total_w = MAX((unsigned long)sw, (unsigned long)min_track);
        unsigned long total_h = sh;

        if (show_title && show_val) {
            top_w = (unsigned long)tw + gap + vw;
            top_h = MAX(th, vh);
        } else if (show_title) {
            top_w = tw;
            top_h = th;
        } else if (show_val) {
            top_w = vw;
            top_h = vh;
        }
        if (show_ends) {
            ends_w = (unsigned long)minw + gap + maxw;
            ends_h = MAX(minh, maxh);
        }

        total_w = MAX(total_w, MAX(top_w, ends_w));
        if (top_h)
            total_h += top_h + gap;
        if (ends_h)
            total_h += ends_h + gap;
        *width = clamp_dim(total_w);
        *height = clamp_dim(total_h);
    }
}

static void Resize(Widget widget)
{
    XmLabeledScaleWidget ls = (XmLabeledScaleWidget)widget;
    Dimension tw = 0, th = 0, vw = 0, vh = 0;
    Dimension sw = 0, sh = 0, minw = 0, minh = 0, maxw = 0, maxh = 0;
    int width, height, gap;
    Boolean show_title, show_val, show_ends, rtl;
    unsigned char proc_dir;

    if (ls->labeled_scale.initializing || ls->labeled_scale.updating ||
        ls->core.being_destroyed)
        return;
    ls->labeled_scale.updating = True;

    width = MAX(1, MIN((int)ls->core.width, SHRT_MAX));
    height = MAX(1, MIN((int)ls->core.height, SHRT_MAX));
    gap = (int)ls->labeled_scale.spacing;
    rtl = is_rtl(ls);
    proc_dir = effective_processing_direction(ls);
    show_title = has_title(ls) && ls->labeled_scale.title_label != NULL;
    show_val = ls->labeled_scale.show_value && ls->labeled_scale.value_label != NULL;
    show_ends = ls->labeled_scale.show_endpoints &&
                ls->labeled_scale.min_label != NULL &&
                ls->labeled_scale.max_label != NULL;

    if (show_title)
        preferred(ls->labeled_scale.title_label, &tw, &th);
    if (show_val) {
        preferred(ls->labeled_scale.value_label, &vw, &vh);
        vw = stable_value_width(ls);
    }
    preferred(ls->labeled_scale.scale, &sw, &sh);
    if (show_ends) {
        preferred(ls->labeled_scale.min_label, &minw, &minh);
        preferred(ls->labeled_scale.max_label, &maxw, &maxh);
    }

    if (ls->labeled_scale.orientation == XmVERTICAL) {
        int y = 0;
        int bottom_reserved = 0;
        int body_h;
        int scale_w, end_w, end_x, scale_x;

        if (show_title && height > 2) {
            int title_h = MIN((int)th, MAX(1, height / 4));
            XtSetMappedWhenManaged(ls->labeled_scale.title_label, True);
            XtConfigureWidget(ls->labeled_scale.title_label, 0, 0,
                              (Dimension)width, (Dimension)title_h, 0);
            y = title_h + MIN(gap, MAX(0, height - title_h - 1));
        } else if (ls->labeled_scale.title_label) {
            XtSetMappedWhenManaged(ls->labeled_scale.title_label, False);
        }

        if (show_val && height - y > 2) {
            int val_h = MIN((int)vh, MAX(1, (height - y) / 4));
            int val_gap = MIN(gap, MAX(0, height - y - val_h - 1));
            bottom_reserved = val_h + val_gap;
            XtSetMappedWhenManaged(ls->labeled_scale.value_label, True);
            XtConfigureWidget(ls->labeled_scale.value_label, 0,
                              (Position)(height - val_h),
                              (Dimension)width, (Dimension)val_h, 0);
        } else if (ls->labeled_scale.value_label) {
            XtSetMappedWhenManaged(ls->labeled_scale.value_label, False);
        }

        body_h = MAX(1, height - y - bottom_reserved);
        scale_w = MIN(MAX(1, (int)sw), width);
        end_w = show_ends ? MIN((int)MAX(minw, maxw),
                                MAX(0, width - scale_w - gap)) : 0;
        if (show_ends && end_w > 0 && body_h >= 2) {
            Widget top_end = (proc_dir == XmMAX_ON_TOP)
                                 ? ls->labeled_scale.max_label
                                 : ls->labeled_scale.min_label;
            Widget bot_end = (proc_dir == XmMAX_ON_TOP)
                                 ? ls->labeled_scale.min_label
                                 : ls->labeled_scale.max_label;
            int top_h = MIN((int)(proc_dir == XmMAX_ON_TOP ? maxh : minh),
                            MAX(1, body_h / 2));
            int bot_h = MIN((int)(proc_dir == XmMAX_ON_TOP ? minh : maxh),
                            MAX(1, body_h - top_h));
            int total_body_w = scale_w + gap + end_w;
            int origin_x = MAX(0, (width - total_body_w) / 2);
            if (rtl) {
                end_x = origin_x;
                scale_x = origin_x + end_w + gap;
            } else {
                scale_x = origin_x;
                end_x = origin_x + scale_w + gap;
            }
            if (ls->labeled_scale.scale)
                XtConfigureWidget(ls->labeled_scale.scale, (Position)scale_x,
                                  (Position)y, (Dimension)scale_w,
                                  (Dimension)body_h, 0);
            XtSetMappedWhenManaged(top_end, True);
            XtSetMappedWhenManaged(bot_end, True);
            XtConfigureWidget(top_end, (Position)end_x, (Position)y,
                              (Dimension)end_w, (Dimension)top_h, 0);
            XtConfigureWidget(bot_end, (Position)end_x,
                              (Position)(y + body_h - bot_h),
                              (Dimension)end_w, (Dimension)bot_h, 0);
        } else {
            scale_x = MAX(0, (width - scale_w) / 2);
            if (ls->labeled_scale.scale)
                XtConfigureWidget(ls->labeled_scale.scale, (Position)scale_x,
                                  (Position)y, (Dimension)scale_w,
                                  (Dimension)body_h, 0);
            if (ls->labeled_scale.min_label)
                XtSetMappedWhenManaged(ls->labeled_scale.min_label, False);
            if (ls->labeled_scale.max_label)
                XtSetMappedWhenManaged(ls->labeled_scale.max_label, False);
        }
    } else {
        int y = 0;
        int top_h = 0;
        int ends_h = 0;
        int scale_h;
        int top_gap = 0, ends_gap = 0;

        if (show_title || show_val)
            top_h = (int)MAX(show_title ? th : 0, show_val ? vh : 0);
        if (show_ends)
            ends_h = (int)MAX(minh, maxh);

        /* Shrink/reserve vertical rows gracefully on constrained heights. */
        if (top_h > 0 && height > 2) {
            top_h = MIN(top_h, MAX(1, height / 3));
            top_gap = MIN(gap, MAX(0, height - top_h - 1));
        } else {
            top_h = 0;
        }
        if (ends_h > 0 && height - top_h - top_gap > 2) {
            ends_h = MIN(ends_h, MAX(1, (height - top_h - top_gap) / 3));
            ends_gap = MIN(gap, MAX(0, height - top_h - top_gap - ends_h - 1));
        } else {
            ends_h = 0;
        }

        if (top_h > 0) {
            if (show_title && show_val) {
                int eff_gap = MIN(gap, MAX(0, width - 2));
                int val_w = MIN((int)vw, MAX(1, width - eff_gap - 1));
                int title_w = MAX(1, width - val_w - eff_gap);
                int title_x = rtl ? (width - title_w) : 0;
                int val_x = rtl ? 0 : (width - val_w);
                XtSetMappedWhenManaged(ls->labeled_scale.title_label, True);
                XtSetMappedWhenManaged(ls->labeled_scale.value_label, True);
                XtConfigureWidget(ls->labeled_scale.title_label, (Position)title_x,
                                  0, (Dimension)title_w, (Dimension)top_h, 0);
                XtConfigureWidget(ls->labeled_scale.value_label, (Position)val_x,
                                  0, (Dimension)val_w, (Dimension)top_h, 0);
            } else if (show_title) {
                XtSetMappedWhenManaged(ls->labeled_scale.title_label, True);
                XtConfigureWidget(ls->labeled_scale.title_label, 0, 0,
                                  (Dimension)width, (Dimension)top_h, 0);
                if (ls->labeled_scale.value_label)
                    XtSetMappedWhenManaged(ls->labeled_scale.value_label, False);
            } else {
                int val_w = MIN((int)vw, width);
                int val_x = rtl ? 0 : (width - val_w);
                XtSetMappedWhenManaged(ls->labeled_scale.value_label, True);
                XtConfigureWidget(ls->labeled_scale.value_label, (Position)val_x,
                                  0, (Dimension)val_w, (Dimension)top_h, 0);
                if (ls->labeled_scale.title_label)
                    XtSetMappedWhenManaged(ls->labeled_scale.title_label, False);
            }
            y = top_h + top_gap;
        } else {
            if (ls->labeled_scale.title_label)
                XtSetMappedWhenManaged(ls->labeled_scale.title_label, False);
            if (ls->labeled_scale.value_label)
                XtSetMappedWhenManaged(ls->labeled_scale.value_label, False);
        }

        scale_h = MAX(1, height - y - ends_h - ends_gap);
        if (ls->labeled_scale.scale)
            XtConfigureWidget(ls->labeled_scale.scale, 0, (Position)y,
                              (Dimension)width, (Dimension)scale_h, 0);

        if (show_ends && ends_h > 0 && width >= 2) {
            Widget left_end = (proc_dir == XmMAX_ON_LEFT)
                                  ? ls->labeled_scale.max_label
                                  : ls->labeled_scale.min_label;
            Widget right_end = (proc_dir == XmMAX_ON_LEFT)
                                   ? ls->labeled_scale.min_label
                                   : ls->labeled_scale.max_label;
            int left_pref = (int)(proc_dir == XmMAX_ON_LEFT ? maxw : minw);
            int right_pref = (int)(proc_dir == XmMAX_ON_LEFT ? minw : maxw);
            int eff_gap = MIN(gap, MAX(0, width - 2));
            int avail = MAX(2, width - eff_gap);
            int left_w, right_w;
            if (left_pref + right_pref <= avail) {
                left_w = MAX(1, left_pref);
                right_w = MAX(1, right_pref);
            } else {
                left_w = MAX(1, (avail * left_pref) / MAX(1, left_pref + right_pref));
                if (left_w >= avail)
                    left_w = avail - 1;
                right_w = MAX(1, avail - left_w);
            }
            XtSetMappedWhenManaged(left_end, True);
            XtSetMappedWhenManaged(right_end, True);
            XtConfigureWidget(left_end, 0, (Position)(height - ends_h),
                              (Dimension)left_w, (Dimension)ends_h, 0);
            XtConfigureWidget(right_end, (Position)(width - right_w),
                              (Position)(height - ends_h),
                              (Dimension)right_w, (Dimension)ends_h, 0);
        } else {
            if (ls->labeled_scale.min_label)
                XtSetMappedWhenManaged(ls->labeled_scale.min_label, False);
            if (ls->labeled_scale.max_label)
                XtSetMappedWhenManaged(ls->labeled_scale.max_label, False);
        }
    }

    ls->labeled_scale.updating = False;
}

static Boolean layout_work(XtPointer closure)
{
    XmLabeledScaleWidget ls = (XmLabeledScaleWidget)closure;
    Dimension width, height;

    ls->labeled_scale.layout_work = 0;
    if (ls->core.being_destroyed)
        return True;

    natural_size(ls, &width, &height);
    if (!ls->labeled_scale.automatic_width)
        width = ls->core.width;
    if (!ls->labeled_scale.automatic_height)
        height = ls->core.height;
    if (width != ls->core.width || height != ls->core.height) {
        XtWidgetGeometry request = {0}, reply = {0};
        request.request_mode = CWWidth | CWHeight;
        request.width = width;
        request.height = height;
        if (XtMakeGeometryRequest((Widget)ls, &request, &reply) == XtGeometryAlmost) {
            if (reply.request_mode & CWWidth)
                request.width = reply.width;
            if (reply.request_mode & CWHeight)
                request.height = reply.height;
            XtMakeGeometryRequest((Widget)ls, &request, NULL);
        }
    }
    Resize((Widget)ls);
    return True;
}

static void schedule_layout(XmLabeledScaleWidget ls)
{
    if (!ls->labeled_scale.initializing && !ls->core.being_destroyed &&
        !ls->labeled_scale.layout_work)
        ls->labeled_scale.layout_work = XtAppAddWorkProc(
            XtWidgetToApplicationContext((Widget)ls), layout_work, ls);
}

static void ChangeManaged(Widget widget)
{
    schedule_layout((XmLabeledScaleWidget)widget);
}

static void DeleteChild(Widget child)
{
    Widget parent = child ? XtParent(child) : NULL;
    if (parent && XmIsLabeledScale(parent)) {
        XmLabeledScaleWidget ls = (XmLabeledScaleWidget)parent;
        if (ls->labeled_scale.title_label == child)
            ls->labeled_scale.title_label = NULL;
        else if (ls->labeled_scale.value_label == child)
            ls->labeled_scale.value_label = NULL;
        else if (ls->labeled_scale.scale == child)
            ls->labeled_scale.scale = NULL;
        else if (ls->labeled_scale.min_label == child)
            ls->labeled_scale.min_label = NULL;
        else if (ls->labeled_scale.max_label == child)
            ls->labeled_scale.max_label = NULL;
        if (!ls->core.being_destroyed && !ls->labeled_scale.initializing)
            schedule_layout(ls);
    }
    if (xmManagerClassRec.composite_class.delete_child)
        (*xmManagerClassRec.composite_class.delete_child)(child);
}

static XtGeometryResult GeometryManager(Widget child, XtWidgetGeometry *request,
                                        XtWidgetGeometry *reply)
{
    (void)reply;
    if (!(request->request_mode & XtCWQueryOnly))
        schedule_layout((XmLabeledScaleWidget)XtParent(child));
    return XtGeometryNo;
}

static void update_label_text(Widget label, const char *text)
{
    XmString str;
    if (!label || label->core.being_destroyed)
        return;
    str = XmStringCreateLocalized((char *)(text ? text : ""));
    if (!str)
        return;
    XtVaSetValues(label, XmNlabelString, str, NULL);
    XmStringFree(str);
}

static void sync_children(XmLabeledScaleWidget ls, Boolean push_scale)
{
    char min_buf[96], max_buf[96], val_buf[96];
    Boolean rtl = is_rtl(ls);
    unsigned char proc_dir = effective_processing_direction(ls);
    Boolean show_title = has_title(ls);

    if (ls->core.being_destroyed)
        return;

    ls->labeled_scale.updating = True;

    format_numeric_value(ls->labeled_scale.minimum, ls->labeled_scale.decimal_points,
                         ls->labeled_scale.unit, min_buf, sizeof(min_buf));
    format_numeric_value(ls->labeled_scale.maximum, ls->labeled_scale.decimal_points,
                         ls->labeled_scale.unit, max_buf, sizeof(max_buf));
    format_numeric_value(ls->labeled_scale.value, ls->labeled_scale.decimal_points,
                         ls->labeled_scale.unit, val_buf, sizeof(val_buf));

    if (ls->labeled_scale.title_label &&
        !ls->labeled_scale.title_label->core.being_destroyed) {
        if (show_title) {
            XtVaSetValues(ls->labeled_scale.title_label,
                          XmNlabelString, ls->labeled_scale.title,
                          XmNalignment, XmALIGNMENT_BEGINNING,
                          NULL);
            if (!XtIsManaged(ls->labeled_scale.title_label))
                XtManageChild(ls->labeled_scale.title_label);
        } else if (XtIsManaged(ls->labeled_scale.title_label)) {
            XtUnmanageChild(ls->labeled_scale.title_label);
        }
    }

    if (ls->labeled_scale.value_label &&
        !ls->labeled_scale.value_label->core.being_destroyed) {
        unsigned char align = (ls->labeled_scale.orientation == XmVERTICAL)
                                  ? XmALIGNMENT_CENTER
                                  : XmALIGNMENT_END;
        update_label_text(ls->labeled_scale.value_label, val_buf);
        XtVaSetValues(ls->labeled_scale.value_label, XmNalignment, align, NULL);
        if (ls->labeled_scale.show_value) {
            if (!XtIsManaged(ls->labeled_scale.value_label))
                XtManageChild(ls->labeled_scale.value_label);
        } else if (XtIsManaged(ls->labeled_scale.value_label)) {
            XtUnmanageChild(ls->labeled_scale.value_label);
        }
    }

    if (ls->labeled_scale.min_label && ls->labeled_scale.max_label &&
        !ls->labeled_scale.min_label->core.being_destroyed &&
        !ls->labeled_scale.max_label->core.being_destroyed) {
        unsigned char min_align, max_align;
        update_label_text(ls->labeled_scale.min_label, min_buf);
        update_label_text(ls->labeled_scale.max_label, max_buf);
        if (ls->labeled_scale.orientation == XmVERTICAL) {
            /* XmLabel mirrors XmALIGNMENT_BEGINNING under RTL, keeping both
             * endpoint labels flush against the adjacent vertical track. */
            min_align = XmALIGNMENT_BEGINNING;
            max_align = XmALIGNMENT_BEGINNING;
        } else {
            unsigned char physical_left =
                rtl ? XmALIGNMENT_END : XmALIGNMENT_BEGINNING;
            unsigned char physical_right =
                rtl ? XmALIGNMENT_BEGINNING : XmALIGNMENT_END;
            if (proc_dir == XmMAX_ON_LEFT) {
                max_align = physical_left;
                min_align = physical_right;
            } else {
                min_align = physical_left;
                max_align = physical_right;
            }
        }
        XtVaSetValues(ls->labeled_scale.min_label, XmNalignment, min_align, NULL);
        XtVaSetValues(ls->labeled_scale.max_label, XmNalignment, max_align, NULL);
        if (ls->labeled_scale.show_endpoints) {
            if (!XtIsManaged(ls->labeled_scale.min_label))
                XtManageChild(ls->labeled_scale.min_label);
            if (!XtIsManaged(ls->labeled_scale.max_label))
                XtManageChild(ls->labeled_scale.max_label);
        } else {
            if (XtIsManaged(ls->labeled_scale.min_label))
                XtUnmanageChild(ls->labeled_scale.min_label);
            if (XtIsManaged(ls->labeled_scale.max_label))
                XtUnmanageChild(ls->labeled_scale.max_label);
        }
    }

    if (push_scale && ls->labeled_scale.scale &&
        !ls->labeled_scale.scale->core.being_destroyed) {
        Arg args[8];
        Cardinal n = 0;
        XtSetArg(args[n], XmNorientation, ls->labeled_scale.orientation); ++n;
        XtSetArg(args[n], XmNprocessingDirection, proc_dir); ++n;
        XtSetArg(args[n], XmNminimum, ls->labeled_scale.minimum); ++n;
        XtSetArg(args[n], XmNmaximum, ls->labeled_scale.maximum); ++n;
        XtSetArg(args[n], XmNvalue, ls->labeled_scale.value); ++n;
        XtSetArg(args[n], XmNdecimalPoints, ls->labeled_scale.decimal_points); ++n;
        XtSetArg(args[n], XmNscaleMultiple, effective_scale_multiple(ls)); ++n;
        XtSetArg(args[n], XmNshowValue, XmNONE); ++n;
        XtSetValues(ls->labeled_scale.scale, args, n);
    }

    ls->labeled_scale.updating = False;
    schedule_layout(ls);
}

static void notify_value(XmLabeledScaleWidget ls, int reason, XEvent *event)
{
    char formatted[96];
    XmLabeledScaleCallbackStruct cb;
    String cb_name;

    if (!ls || ls->core.being_destroyed)
        return;

    format_numeric_value(ls->labeled_scale.value, ls->labeled_scale.decimal_points,
                         ls->labeled_scale.unit, formatted, sizeof(formatted));
    cb.reason = reason;
    cb.event = event;
    cb.minimum = ls->labeled_scale.minimum;
    cb.maximum = ls->labeled_scale.maximum;
    cb.value = ls->labeled_scale.value;
    cb.decimal_points = ls->labeled_scale.decimal_points;
    cb.formatted_value = formatted;

    cb_name = (reason == XmCR_DRAG) ? XmNlabeledScaleDragCallback
                                    : XmNlabeledScaleValueChangedCallback;
    (void)_XmCallCallbacksUntilDestroyed((Widget)ls, cb_name, &cb);
}

static void handle_scale_callback(XmLabeledScaleWidget ls,
                                  XmScaleCallbackStruct *cbs,
                                  int reason)
{
    int value;
    char val_buf[96];

    if (!ls || !XmIsLabeledScale((Widget)ls) || ls->core.being_destroyed ||
        ls->labeled_scale.updating || !ls->labeled_scale.scale)
        return;

    if (cbs)
        value = cbs->value;
    else
        XmScaleGetValue(ls->labeled_scale.scale, &value);

    if (value < ls->labeled_scale.minimum)
        value = ls->labeled_scale.minimum;
    if (value > ls->labeled_scale.maximum)
        value = ls->labeled_scale.maximum;

    ls->labeled_scale.value = value;
    ls->labeled_scale.updating = True;
    format_numeric_value(value, ls->labeled_scale.decimal_points,
                         ls->labeled_scale.unit, val_buf, sizeof(val_buf));
    update_label_text(ls->labeled_scale.value_label, val_buf);
    ls->labeled_scale.updating = False;
    schedule_layout(ls);
    notify_value(ls, reason, cbs ? cbs->event : NULL);
}

static void scale_value_changed(Widget child, XtPointer closure, XtPointer data)
{
    (void)child;
    handle_scale_callback((XmLabeledScaleWidget)closure,
                          (XmScaleCallbackStruct *)data,
                          XmCR_VALUE_CHANGED);
}

static void scale_drag(Widget child, XtPointer closure, XtPointer data)
{
    (void)child;
    handle_scale_callback((XmLabeledScaleWidget)closure,
                          (XmScaleCallbackStruct *)data,
                          XmCR_DRAG);
}

/* Keep companion labels synchronized if an application mutates the owned
 * XmScale directly via XtSetValues(scale, ...). */
static void scale_change_hook(Widget hooks, XtPointer closure, XtPointer data)
{
    XmLabeledScaleWidget ls = (XmLabeledScaleWidget)closure;
    XtChangeHookData change = (XtChangeHookData)data;
    (void)hooks;
    if (!ls || !XmIsLabeledScale((Widget)ls) || ls->core.being_destroyed ||
        ls->labeled_scale.initializing || ls->labeled_scale.updating ||
        !change || change->widget != ls->labeled_scale.scale ||
        !change->type || strcmp(change->type, XtHsetValues) != 0)
        return;
    XmLabeledScaleSyncFromScale((Widget)ls, False);
}

static void step_value(XmLabeledScaleWidget ls, int delta, Boolean jump_min,
                       Boolean jump_max, Boolean notify, XEvent *event)
{
    int64_t next;
    int old;

    if (!ls || ls->core.being_destroyed || !XtIsSensitive((Widget)ls))
        return;

    old = ls->labeled_scale.value;
    if (jump_min)
        next = ls->labeled_scale.minimum;
    else if (jump_max)
        next = ls->labeled_scale.maximum;
    else
        next = (int64_t)old + (int64_t)delta;

    if (next < ls->labeled_scale.minimum)
        next = ls->labeled_scale.minimum;
    if (next > ls->labeled_scale.maximum)
        next = ls->labeled_scale.maximum;

    if ((int)next != old) {
        ls->labeled_scale.value = (int)next;
        sync_children(ls, True);
        if (notify)
            notify_value(ls, XmCR_VALUE_CHANGED, event);
    }
}

static void Events(Widget widget, XtPointer closure, XEvent *event,
                   Boolean *dispatch)
{
    XmLabeledScaleWidget ls = (XmLabeledScaleWidget)closure;
    KeySym key;
    unsigned char proc_dir;
    int page_step;
    (void)widget;

    if (!ls || !XmIsLabeledScale((Widget)ls) || ls->core.being_destroyed ||
        !event || event->type != KeyPress || !XtIsSensitive((Widget)ls))
        return;
    if (event->xkey.state & (ControlMask | Mod1Mask))
        return;

    key = XLookupKeysym(&event->xkey, 0);
    proc_dir = effective_processing_direction(ls);
    page_step = effective_scale_multiple(ls);

    switch (key) {
    case XK_Home:
        *dispatch = False;
        step_value(ls, 0, True, False, True, event);
        return;
    case XK_End:
        *dispatch = False;
        step_value(ls, 0, False, True, True, event);
        return;
    case XK_Page_Up:
        *dispatch = False;
        step_value(ls,
                   (ls->labeled_scale.orientation == XmVERTICAL &&
                    proc_dir == XmMAX_ON_BOTTOM) ? -page_step : page_step,
                   False, False, True, event);
        return;
    case XK_Page_Down:
        *dispatch = False;
        step_value(ls,
                   (ls->labeled_scale.orientation == XmVERTICAL &&
                    proc_dir == XmMAX_ON_BOTTOM) ? page_step : -page_step,
                   False, False, True, event);
        return;
    case XK_Up:
        *dispatch = False;
        step_value(ls,
                   (ls->labeled_scale.orientation == XmVERTICAL &&
                    proc_dir == XmMAX_ON_BOTTOM) ? -1 : 1,
                   False, False, True, event);
        return;
    case XK_Down:
        *dispatch = False;
        step_value(ls,
                   (ls->labeled_scale.orientation == XmVERTICAL &&
                    proc_dir == XmMAX_ON_BOTTOM) ? 1 : -1,
                   False, False, True, event);
        return;
    case XK_Right:
        *dispatch = False;
        step_value(ls, proc_dir == XmMAX_ON_LEFT ? -1 : 1,
                   False, False, True, event);
        return;
    case XK_Left:
        *dispatch = False;
        step_value(ls, proc_dir == XmMAX_ON_LEFT ? 1 : -1,
                   False, False, True, event);
        return;
    default:
        return;
    }
}

static void Initialize(Widget request, Widget widget, ArgList args,
                       Cardinal *count)
{
    XmLabeledScaleWidget ls = (XmLabeledScaleWidget)widget;
    Dimension width, height;

    ls->labeled_scale.initializing = True;
    ls->labeled_scale.updating = False;
    ls->labeled_scale.layout_work = 0;
    ls->labeled_scale.automatic_width = request->core.width == 0;
    ls->labeled_scale.automatic_height = request->core.height == 0;
    ls->labeled_scale.explicit_processing_direction = False;

    if (args && count) {
        for (Cardinal i = 0; i < *count; ++i) {
            if (args[i].name && !strcmp(args[i].name, XmNprocessingDirection))
                ls->labeled_scale.explicit_processing_direction = True;
        }
    }

    ls->labeled_scale.title = ls->labeled_scale.title
                                  ? XmStringCopy(ls->labeled_scale.title)
                                  : NULL;
    ls->labeled_scale.unit = ls->labeled_scale.unit
                                 ? XtNewString(ls->labeled_scale.unit)
                                 : NULL;
    normalize(ls);

    ls->labeled_scale.render_table = XmFontListCopy(
        ls->labeled_scale.render_table
            ? ls->labeled_scale.render_table
            : XmeGetDefaultRenderTable(widget, XmLABEL_FONTLIST));

    ls->labeled_scale.title_label = XtVaCreateWidget(
        "title", xmLabelWidgetClass, widget,
        XmNalignment, XmALIGNMENT_BEGINNING,
        XmNrenderTable, ls->labeled_scale.render_table,
        NULL);
    ls->labeled_scale.value_label = XtVaCreateManagedWidget(
        "value", xmLabelWidgetClass, widget,
        XmNalignment, XmALIGNMENT_END,
        XmNrenderTable, ls->labeled_scale.render_table,
        NULL);
    ls->labeled_scale.scale = XtVaCreateManagedWidget(
        "scale", xmScaleWidgetClass, widget,
        XmNorientation, ls->labeled_scale.orientation,
        XmNprocessingDirection, effective_processing_direction(ls),
        XmNminimum, ls->labeled_scale.minimum,
        XmNmaximum, ls->labeled_scale.maximum,
        XmNvalue, ls->labeled_scale.value,
        XmNdecimalPoints, ls->labeled_scale.decimal_points,
        XmNscaleMultiple, effective_scale_multiple(ls),
        XmNshowValue, XmNONE,
        XmNrenderTable, ls->labeled_scale.render_table,
        NULL);
    ls->labeled_scale.min_label = XtVaCreateManagedWidget(
        "minimum", xmLabelWidgetClass, widget,
        XmNalignment, XmALIGNMENT_BEGINNING,
        XmNappearanceRole, XmAPPEARANCE_ROLE_SECONDARY,
        XmNrenderTable, ls->labeled_scale.render_table,
        NULL);
    ls->labeled_scale.max_label = XtVaCreateManagedWidget(
        "maximum", xmLabelWidgetClass, widget,
        XmNalignment, XmALIGNMENT_END,
        XmNappearanceRole, XmAPPEARANCE_ROLE_SECONDARY,
        XmNrenderTable, ls->labeled_scale.render_table,
        NULL);

    {
        Widget font_children[] = {
            ls->labeled_scale.title_label,
            ls->labeled_scale.value_label,
            ls->labeled_scale.scale,
            ls->labeled_scale.min_label,
            ls->labeled_scale.max_label
        };
        for (unsigned i = 0; i < XtNumber(font_children); ++i) {
            if (!font_children[i])
                continue;
            _XmAppearanceInheritFont(font_children[i], widget);
            if (font_children[i] != ls->labeled_scale.min_label &&
                font_children[i] != ls->labeled_scale.max_label)
                _XmAppearanceInheritForeground(font_children[i], widget);
        }
    }

    XtAddCallback(ls->labeled_scale.scale, XmNvalueChangedCallback,
                  scale_value_changed, ls);
    XtAddCallback(ls->labeled_scale.scale, XmNdragCallback,
                  scale_drag, ls);
    XtAddCallback(XtHooksOfDisplay(XtDisplay(widget)), XtNchangeHook,
                  scale_change_hook, ls);
    XtAddEventHandler(widget, KeyPressMask, False, Events, ls);

    sync_children(ls, True);
    ls->labeled_scale.initializing = False;

    natural_size(ls, &width, &height);
    if (ls->labeled_scale.automatic_width)
        ls->core.width = width;
    if (ls->labeled_scale.automatic_height)
        ls->core.height = height;
    Resize(widget);
}

static void Destroy(Widget widget)
{
    XmLabeledScaleWidget ls = (XmLabeledScaleWidget)widget;
    if (ls->labeled_scale.layout_work) {
        XtRemoveWorkProc(ls->labeled_scale.layout_work);
        ls->labeled_scale.layout_work = 0;
    }
    XtRemoveCallback(XtHooksOfDisplay(XtDisplay(widget)), XtNchangeHook,
                     scale_change_hook, ls);
    XtRemoveEventHandler(widget, KeyPressMask, False, Events, ls);
    if (ls->labeled_scale.title) {
        XmStringFree(ls->labeled_scale.title);
        ls->labeled_scale.title = NULL;
    }
    if (ls->labeled_scale.unit) {
        XtFree(ls->labeled_scale.unit);
        ls->labeled_scale.unit = NULL;
    }
    if (ls->labeled_scale.render_table) {
        XmRenderTableFree(ls->labeled_scale.render_table);
        ls->labeled_scale.render_table = NULL;
    }
}

static Boolean SetValues(Widget old_widget, Widget request, Widget widget,
                         ArgList args, Cardinal *count)
{
    XmLabeledScaleWidget old = (XmLabeledScaleWidget)old_widget;
    XmLabeledScaleWidget ls = (XmLabeledScaleWidget)widget;
    Dimension width, height;
    (void)request;

    if (args && count) {
        for (Cardinal i = 0; i < *count; ++i) {
            if (!args[i].name)
                continue;
            if (!strcmp(args[i].name, XmNwidth))
                ls->labeled_scale.automatic_width = (Dimension)args[i].value == 0;
            else if (!strcmp(args[i].name, XmNheight))
                ls->labeled_scale.automatic_height = (Dimension)args[i].value == 0;
            else if (!strcmp(args[i].name, XmNprocessingDirection))
                ls->labeled_scale.explicit_processing_direction =
                    (unsigned char)args[i].value != 0;
        }
    }

    if (old->labeled_scale.title != ls->labeled_scale.title) {
        XmString replacement = ls->labeled_scale.title
                                   ? XmStringCopy(ls->labeled_scale.title)
                                   : NULL;
        if (ls->labeled_scale.title && !replacement) {
            ls->labeled_scale.title = old->labeled_scale.title;
        } else {
            if (old->labeled_scale.title)
                XmStringFree(old->labeled_scale.title);
            ls->labeled_scale.title = replacement;
        }
    }

    if (old->labeled_scale.unit != ls->labeled_scale.unit) {
        char *replacement = ls->labeled_scale.unit
                                ? XtNewString(ls->labeled_scale.unit)
                                : NULL;
        if (ls->labeled_scale.unit && !replacement) {
            ls->labeled_scale.unit = old->labeled_scale.unit;
        } else {
            XtFree(old->labeled_scale.unit);
            ls->labeled_scale.unit = replacement;
        }
    }

    if (old->labeled_scale.render_table != ls->labeled_scale.render_table) {
        XmRenderTable table = XmFontListCopy(
            ls->labeled_scale.render_table
                ? ls->labeled_scale.render_table
                : XmeGetDefaultRenderTable(widget, XmLABEL_FONTLIST));
        if (table) {
            Widget children[] = {
                ls->labeled_scale.title_label,
                ls->labeled_scale.value_label,
                ls->labeled_scale.scale,
                ls->labeled_scale.min_label,
                ls->labeled_scale.max_label
            };
            if (old->labeled_scale.render_table)
                XmRenderTableFree(old->labeled_scale.render_table);
            ls->labeled_scale.render_table = table;
            ls->labeled_scale.updating = True;
            for (unsigned i = 0; i < XtNumber(children); ++i) {
                if (children[i] && !children[i]->core.being_destroyed &&
                    _XmAppearanceOwnsResource(children[i], XmNrenderTable)) {
                    XtVaSetValues(children[i], XmNrenderTable, table, NULL);
                    _XmAppearanceInheritFont(children[i], widget);
                }
            }
            ls->labeled_scale.updating = False;
        } else {
            ls->labeled_scale.render_table = old->labeled_scale.render_table;
        }
    }

    normalize(ls);
    sync_children(ls, True);

    natural_size(ls, &width, &height);
    if (ls->labeled_scale.automatic_width)
        ls->core.width = width;
    if (ls->labeled_scale.automatic_height)
        ls->core.height = height;
    Resize(widget);
    return False;
}

static XtGeometryResult QueryGeometry(Widget widget, XtWidgetGeometry *request,
                                      XtWidgetGeometry *reply)
{
    XmLabeledScaleWidget ls = (XmLabeledScaleWidget)widget;
    reply->request_mode = CWWidth | CWHeight;
    natural_size(ls, &reply->width, &reply->height);
    if (!ls->labeled_scale.automatic_width)
        reply->width = ls->core.width;
    if (!ls->labeled_scale.automatic_height)
        reply->height = ls->core.height;
    return XmeReplyToQueryGeometry(widget, request, reply);
}

void XmLabeledScaleGetRange(Widget widget, int *minimum, int *maximum)
{
    XmLabeledScaleWidget ls;
    if (minimum) *minimum = 0;
    if (maximum) *maximum = 0;
    if (!widget || !XmIsLabeledScale(widget) || widget->core.being_destroyed)
        return;
    ls = (XmLabeledScaleWidget)widget;
    if (minimum) *minimum = ls->labeled_scale.minimum;
    if (maximum) *maximum = ls->labeled_scale.maximum;
}

int XmLabeledScaleGetValue(Widget widget)
{
    return (widget && XmIsLabeledScale(widget) && !widget->core.being_destroyed)
               ? ((XmLabeledScaleWidget)widget)->labeled_scale.value
               : 0;
}

void XmLabeledScaleSetRange(Widget widget, int minimum, int maximum,
                            Boolean notify)
{
    XmLabeledScaleWidget ls;
    int old;
    if (!widget || !XmIsLabeledScale(widget) || widget->core.being_destroyed)
        return;
    ls = (XmLabeledScaleWidget)widget;
    old = ls->labeled_scale.value;
    ls->labeled_scale.minimum = minimum;
    ls->labeled_scale.maximum = maximum;
    normalize(ls);
    sync_children(ls, True);
    if (notify && old != ls->labeled_scale.value)
        notify_value(ls, XmCR_VALUE_CHANGED, NULL);
}

void XmLabeledScaleSetValue(Widget widget, int value, Boolean notify)
{
    XmLabeledScaleWidget ls;
    int old;
    if (!widget || !XmIsLabeledScale(widget) || widget->core.being_destroyed)
        return;
    ls = (XmLabeledScaleWidget)widget;
    old = ls->labeled_scale.value;
    ls->labeled_scale.value = value;
    normalize(ls);
    sync_children(ls, True);
    if (notify && old != ls->labeled_scale.value)
        notify_value(ls, XmCR_VALUE_CHANGED, NULL);
}

void XmLabeledScaleSyncFromScale(Widget widget, Boolean notify)
{
    XmLabeledScaleWidget ls;
    int old, min_v = 0, max_v = 100, val = 0, mult = 0;
    int prev_effective_mult;
    short dp = 0;
    unsigned char orient = XmHORIZONTAL;
    unsigned char proc_dir = XmMAX_ON_RIGHT;
    unsigned char prev_orient, prev_effective_dir;

    if (!widget || !XmIsLabeledScale(widget) || widget->core.being_destroyed)
        return;
    ls = (XmLabeledScaleWidget)widget;
    if (!ls->labeled_scale.scale || ls->labeled_scale.scale->core.being_destroyed)
        return;

    old = ls->labeled_scale.value;
    prev_effective_mult = effective_scale_multiple(ls);
    prev_orient = ls->labeled_scale.orientation;
    prev_effective_dir = effective_processing_direction(ls);
    XtVaGetValues(ls->labeled_scale.scale,
                  XmNminimum, &min_v,
                  XmNmaximum, &max_v,
                  XmNdecimalPoints, &dp,
                  XmNscaleMultiple, &mult,
                  XmNorientation, &orient,
                  XmNprocessingDirection, &proc_dir,
                  NULL);
    XmScaleGetValue(ls->labeled_scale.scale, &val);

    ls->labeled_scale.minimum = min_v;
    ls->labeled_scale.maximum = max_v;
    ls->labeled_scale.value = val;
    ls->labeled_scale.decimal_points = dp;
    if (ls->labeled_scale.scale_multiple != 0 || mult != prev_effective_mult)
        ls->labeled_scale.scale_multiple = mult;
    ls->labeled_scale.orientation = orient;
    if (orient == prev_orient && proc_dir != prev_effective_dir) {
        ls->labeled_scale.processing_direction = proc_dir;
        ls->labeled_scale.explicit_processing_direction = True;
    } else if (orient != prev_orient) {
        ls->labeled_scale.processing_direction = proc_dir;
    }
    normalize(ls);
    sync_children(ls, False);
    if (notify && old != ls->labeled_scale.value)
        notify_value(ls, XmCR_VALUE_CHANGED, NULL);
}

void XmLabeledScaleFormatValue(Widget widget, int value,
                               char *buffer, size_t buffer_size)
{
    XmLabeledScaleWidget ls;
    if (!buffer || buffer_size == 0)
        return;
    buffer[0] = '\0';
    if (!widget || !XmIsLabeledScale(widget) || widget->core.being_destroyed)
        return;
    ls = (XmLabeledScaleWidget)widget;
    format_numeric_value(value, ls->labeled_scale.decimal_points,
                         ls->labeled_scale.unit, buffer, buffer_size);
}

Widget XmLabeledScaleGetScale(Widget widget)
{
    return (widget && XmIsLabeledScale(widget) && !widget->core.being_destroyed)
               ? ((XmLabeledScaleWidget)widget)->labeled_scale.scale
               : NULL;
}

Widget XmLabeledScaleGetTitleLabel(Widget widget)
{
    return (widget && XmIsLabeledScale(widget) && !widget->core.being_destroyed)
               ? ((XmLabeledScaleWidget)widget)->labeled_scale.title_label
               : NULL;
}

Widget XmLabeledScaleGetValueLabel(Widget widget)
{
    return (widget && XmIsLabeledScale(widget) && !widget->core.being_destroyed)
               ? ((XmLabeledScaleWidget)widget)->labeled_scale.value_label
               : NULL;
}

Widget XmLabeledScaleGetMinimumLabel(Widget widget)
{
    return (widget && XmIsLabeledScale(widget) && !widget->core.being_destroyed)
               ? ((XmLabeledScaleWidget)widget)->labeled_scale.min_label
               : NULL;
}

Widget XmLabeledScaleGetMaximumLabel(Widget widget)
{
    return (widget && XmIsLabeledScale(widget) && !widget->core.being_destroyed)
               ? ((XmLabeledScaleWidget)widget)->labeled_scale.max_label
               : NULL;
}

Widget XmCreateLabeledScale(Widget parent, char *name, ArgList args,
                            Cardinal arg_count)
{
    return XtCreateWidget(name, xmLabeledScaleWidgetClass, parent, args,
                          arg_count);
}

Widget XmVaCreateLabeledScale(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmLabeledScaleWidgetClass, parent, False,
                               var, count);
    va_end(var);
    return widget;
}

Widget XmVaCreateManagedLabeledScale(Widget parent, char *name, ...)
{
    Widget widget;
    va_list var;
    int count;
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    Va_start(var, name);
    widget = XmeVLCreateWidget(name, xmLabeledScaleWidgetClass, parent, True,
                               var, count);
    va_end(var);
    return widget;
}
