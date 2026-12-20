/* Private record for the additive WP-30 XmStackLayout manager. */
#ifndef _XmStackLayoutP_h
#define _XmStackLayoutP_h

#include <Xm/StackLayout.h>
#include <Xm/ManagerP.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _XmStackLayoutClassPart {
    XtPointer extension;
} XmStackLayoutClassPart;

typedef struct _XmStackLayoutClassRec {
    CoreClassPart core_class;
    CompositeClassPart composite_class;
    ConstraintClassPart constraint_class;
    XmManagerClassPart manager_class;
    XmStackLayoutClassPart stack_layout_class;
} XmStackLayoutClassRec;

typedef struct _XmStackLayoutConstraintPart {
    Boolean visible;
    Boolean expand;
    int weight;
    unsigned char cross_alignment;
    Dimension min_width;
    Dimension min_height;
    Dimension max_width;
    Dimension max_height;
    Dimension explicit_width;
    Dimension explicit_height;
} XmStackLayoutConstraintPart;

typedef struct _XmStackLayoutConstraintRec {
    XmManagerConstraintPart manager;
    XmStackLayoutConstraintPart stack;
} XmStackLayoutConstraintRec, *XmStackLayoutConstraintPtr;

typedef struct _XmStackLayoutPart {
    unsigned char orientation;
    Dimension spacing;
    Dimension margin_width;
    Dimension margin_height;
    unsigned char main_alignment;
    unsigned char cross_alignment;
    Boolean homogeneous;
    unsigned char overflow_policy;
    Boolean initializing;
    Boolean laying_out;
    Boolean processing_constraints;
    Boolean automatic_width;
    Boolean automatic_height;
    Cardinal visible_count;
    XtWorkProcId layout_work;
} XmStackLayoutPart;

typedef struct _XmStackLayoutRec {
    CorePart core;
    CompositePart composite;
    ConstraintPart constraint;
    XmManagerPart manager;
    XmStackLayoutPart stack;
} XmStackLayoutRec;

externalref XmStackLayoutClassRec xmStackLayoutClassRec;

extern void _XmStackLayoutRefreshGeometry(Widget widget);

#ifdef __cplusplus
}
#endif

#endif /* _XmStackLayoutP_h */
