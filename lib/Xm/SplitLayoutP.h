/* Private record for the additive WP-33 XmSplitLayout manager. */
#ifndef _XmSplitLayoutP_h
#define _XmSplitLayoutP_h

#include <Xm/SplitLayout.h>
#include <Xm/ManagerP.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _XmSplitLayoutClassPart {
    XtPointer extension;
} XmSplitLayoutClassPart;

typedef struct _XmSplitLayoutClassRec {
    CoreClassPart core_class;
    CompositeClassPart composite_class;
    ConstraintClassPart constraint_class;
    XmManagerClassPart manager_class;
    XmSplitLayoutClassPart split_layout_class;
} XmSplitLayoutClassRec;

typedef struct _XmSplitLayoutConstraintPart {
    Dimension min_size;
    Dimension max_size;
    Boolean collapsible;
    Boolean collapsed;
    Boolean is_internal;
    Dimension explicit_width;
    Dimension explicit_height;
} XmSplitLayoutConstraintPart;

typedef struct _XmSplitLayoutConstraintRec {
    XmManagerConstraintPart manager;
    XmSplitLayoutConstraintPart split;
} XmSplitLayoutConstraintRec, *XmSplitLayoutConstraintPtr;

typedef struct _XmSplitLayoutPart {
    unsigned char orientation;
    Dimension divider_thickness;
    Dimension split_position;
    int split_ratio; /* 0..1000 permille */
    unsigned char resize_policy;
    Dimension keyboard_step;
    Boolean live_resize;
    Dimension margin_width;
    Dimension margin_height;
    XtCallbackList position_changed_callback;
    XtCallbackList drag_callback;
    Widget divider;
    Dimension last_usable_span;
    Boolean position_explicit;
    Boolean creating_internal;
    Boolean initializing;
    Boolean laying_out;
    Boolean processing_constraints;
    Boolean automatic_width;
    Boolean automatic_height;
    XtWorkProcId layout_work;
} XmSplitLayoutPart;

typedef struct _XmSplitLayoutRec {
    CorePart core;
    CompositePart composite;
    ConstraintPart constraint;
    XmManagerPart manager;
    XmSplitLayoutPart split;
} XmSplitLayoutRec;

externalref XmSplitLayoutClassRec xmSplitLayoutClassRec;

extern void _XmSplitLayoutRefreshGeometry(Widget widget);

#ifdef __cplusplus
}
#endif

#endif /* _XmSplitLayoutP_h */
