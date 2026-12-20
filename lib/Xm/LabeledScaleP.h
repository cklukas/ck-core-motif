/* Private record for the additive LabeledScale companion widget. */
#ifndef _XmLabeledScaleP_h
#define _XmLabeledScaleP_h

#include <Xm/LabeledScale.h>
#include <Xm/ManagerP.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _XmLabeledScaleClassPart {
    XtPointer extension;
} XmLabeledScaleClassPart;

typedef struct _XmLabeledScaleClassRec {
    CoreClassPart core_class;
    CompositeClassPart composite_class;
    ConstraintClassPart constraint_class;
    XmManagerClassPart manager_class;
    XmLabeledScaleClassPart labeled_scale_class;
} XmLabeledScaleClassRec;

typedef struct _XmLabeledScalePart {
    XmString title;
    int minimum;
    int maximum;
    int value;
    short decimal_points;
    int scale_multiple;
    unsigned char orientation;
    unsigned char processing_direction;
    Boolean explicit_processing_direction;
    char *unit;
    Boolean show_endpoints;
    Boolean show_value;
    Dimension spacing;
    XmRenderTable render_table;
    Boolean check_set_render_table;
    XtCallbackList value_changed_callback;
    XtCallbackList drag_callback;
    Widget title_label;
    Widget value_label;
    Widget scale;
    Widget min_label;
    Widget max_label;
    Boolean initializing;
    Boolean updating;
    Boolean automatic_width;
    Boolean automatic_height;
    XtWorkProcId layout_work;
} XmLabeledScalePart;

typedef struct _XmLabeledScaleRec {
    CorePart core;
    CompositePart composite;
    ConstraintPart constraint;
    XmManagerPart manager;
    XmLabeledScalePart labeled_scale;
} XmLabeledScaleRec;

externalref XmLabeledScaleClassRec xmLabeledScaleClassRec;

#ifdef __cplusplus
}
#endif

#endif /* _XmLabeledScaleP_h */
