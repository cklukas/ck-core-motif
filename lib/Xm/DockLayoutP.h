/* Private record for the additive WP-33 XmDockLayout manager. */
#ifndef _XmDockLayoutP_h
#define _XmDockLayoutP_h

#include <Xm/DockLayout.h>
#include <Xm/ManagerP.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _XmDockLayoutClassPart {
    XtPointer extension;
} XmDockLayoutClassPart;

typedef struct _XmDockLayoutClassRec {
    CoreClassPart core_class;
    CompositeClassPart composite_class;
    ConstraintClassPart constraint_class;
    XmManagerClassPart manager_class;
    XmDockLayoutClassPart dock_layout_class;
} XmDockLayoutClassRec;

typedef struct _XmDockLayoutConstraintPart {
    unsigned char area;
    Boolean visible;
    Dimension min_width;
    Dimension min_height;
    Dimension max_width;
    Dimension max_height;
    Dimension explicit_width;
    Dimension explicit_height;
} XmDockLayoutConstraintPart;

typedef struct _XmDockLayoutConstraintRec {
    XmManagerConstraintPart manager;
    XmDockLayoutConstraintPart dock;
} XmDockLayoutConstraintRec, *XmDockLayoutConstraintPtr;

typedef struct _XmDockLayoutPart {
    Dimension spacing;
    Dimension margin_width;
    Dimension margin_height;
    unsigned char corner_policy;
    unsigned char center_policy;
    Dimension min_center_width;
    Dimension min_center_height;
    Widget active_center;
    Boolean initializing;
    Boolean laying_out;
    Boolean processing_constraints;
    Boolean automatic_width;
    Boolean automatic_height;
    XtWorkProcId layout_work;
} XmDockLayoutPart;

typedef struct _XmDockLayoutRec {
    CorePart core;
    CompositePart composite;
    ConstraintPart constraint;
    XmManagerPart manager;
    XmDockLayoutPart dock;
} XmDockLayoutRec;

externalref XmDockLayoutClassRec xmDockLayoutClassRec;

extern void _XmDockLayoutRefreshGeometry(Widget widget);

#ifdef __cplusplus
}
#endif

#endif /* _XmDockLayoutP_h */
