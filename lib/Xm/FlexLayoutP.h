/* Private record for the additive WP-31 XmFlexLayout manager. */
#ifndef _XmFlexLayoutP_h
#define _XmFlexLayoutP_h

#include <Xm/FlexLayout.h>
#include <Xm/ManagerP.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _XmFlexLayoutClassPart {
    XtPointer extension;
} XmFlexLayoutClassPart;

typedef struct _XmFlexLayoutClassRec {
    CoreClassPart core_class;
    CompositeClassPart composite_class;
    ConstraintClassPart constraint_class;
    XmManagerClassPart manager_class;
    XmFlexLayoutClassPart flex_layout_class;
} XmFlexLayoutClassRec;

typedef struct _XmFlexLayoutConstraintPart {
    int grow;
    int shrink;
    Dimension basis;
    unsigned char align_self;
    Dimension min_width;
    Dimension min_height;
    Dimension max_width;
    Dimension max_height;
    Boolean visible;
    Dimension explicit_width;
    Dimension explicit_height;
} XmFlexLayoutConstraintPart;

typedef struct _XmFlexLayoutConstraintRec {
    XmManagerConstraintPart manager;
    XmFlexLayoutConstraintPart flex;
} XmFlexLayoutConstraintRec, *XmFlexLayoutConstraintPtr;

typedef struct _XmFlexLayoutPart {
    unsigned char direction;
    unsigned char wrap;
    unsigned char justify_content;
    unsigned char align_items;
    unsigned char align_content;
    Dimension main_gap;
    Dimension cross_gap;
    Dimension margin_width;
    Dimension margin_height;
    Boolean initializing;
    Boolean laying_out;
    Boolean processing_constraints;
    Boolean automatic_width;
    Boolean automatic_height;
    Cardinal line_count;
    Cardinal visible_count;
    XtWorkProcId layout_work;
} XmFlexLayoutPart;

typedef struct _XmFlexLayoutRec {
    CorePart core;
    CompositePart composite;
    ConstraintPart constraint;
    XmManagerPart manager;
    XmFlexLayoutPart flex;
} XmFlexLayoutRec;

externalref XmFlexLayoutClassRec xmFlexLayoutClassRec;

extern void _XmFlexLayoutRefreshGeometry(Widget widget);

#ifdef __cplusplus
}
#endif

#endif /* _XmFlexLayoutP_h */
