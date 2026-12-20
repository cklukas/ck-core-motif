/* Private record for the additive WP-33 XmOverlayLayout manager. */
#ifndef _XmOverlayLayoutP_h
#define _XmOverlayLayoutP_h

#include <Xm/OverlayLayout.h>
#include <Xm/ManagerP.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _XmOverlayLayoutClassPart {
    XtPointer extension;
} XmOverlayLayoutClassPart;

typedef struct _XmOverlayLayoutClassRec {
    CoreClassPart core_class;
    CompositeClassPart composite_class;
    ConstraintClassPart constraint_class;
    XmManagerClassPart manager_class;
    XmOverlayLayoutClassPart overlay_layout_class;
} XmOverlayLayoutClassRec;

typedef struct _XmOverlayLayoutConstraintPart {
    int z_order;
    unsigned char horizontal_alignment;
    unsigned char vertical_alignment;
    Dimension margin_left;
    Dimension margin_right;
    Dimension margin_top;
    Dimension margin_bottom;
    Boolean visible;
    Boolean pass_through;
    Boolean include_in_size;
    Dimension explicit_width;
    Dimension explicit_height;
} XmOverlayLayoutConstraintPart;

typedef struct _XmOverlayLayoutConstraintRec {
    XmManagerConstraintPart manager;
    XmOverlayLayoutConstraintPart overlay;
} XmOverlayLayoutConstraintRec, *XmOverlayLayoutConstraintPtr;

typedef struct _XmOverlayLayoutPart {
    Dimension margin_width;
    Dimension margin_height;
    Boolean initializing;
    Boolean laying_out;
    Boolean processing_constraints;
    Boolean automatic_width;
    Boolean automatic_height;
    XtWorkProcId layout_work;
} XmOverlayLayoutPart;

typedef struct _XmOverlayLayoutRec {
    CorePart core;
    CompositePart composite;
    ConstraintPart constraint;
    XmManagerPart manager;
    XmOverlayLayoutPart overlay;
} XmOverlayLayoutRec;

externalref XmOverlayLayoutClassRec xmOverlayLayoutClassRec;

extern void _XmOverlayLayoutRefreshGeometry(Widget widget);

#ifdef __cplusplus
}
#endif

#endif /* _XmOverlayLayoutP_h */
