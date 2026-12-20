/* Private record for the additive client-area XmHeaderBar composite. */
#ifndef _XmHeaderBarP_h
#define _XmHeaderBarP_h

#include <Xm/HeaderBar.h>
#include <Xm/ManagerP.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _XmHeaderBarClassPart {
    XtPointer extension;
} XmHeaderBarClassPart;

typedef struct _XmHeaderBarClassRec {
    CoreClassPart core_class;
    CompositeClassPart composite_class;
    ConstraintClassPart constraint_class;
    XmManagerClassPart manager_class;
    XmHeaderBarClassPart header_bar_class;
} XmHeaderBarClassRec;

typedef struct _XmHeaderBarConstraintPart {
    unsigned char slot;
    Boolean overflowable;
    unsigned char priority;
    Boolean is_internal;
    Boolean overflowed;
    Widget overflow_item;
} XmHeaderBarConstraintPart;

typedef struct _XmHeaderBarConstraintRec {
    XmManagerConstraintPart manager;
    XmHeaderBarConstraintPart header_bar;
} XmHeaderBarConstraintRec, *XmHeaderBarConstraintPtr;

typedef struct _XmHeaderBarPart {
    XmString title;
    XmString subtitle;
    unsigned char title_alignment;
    Boolean show_divider;
    String overflow_label;
    Dimension margin_width;
    Dimension margin_height;
    Dimension spacing;
    XmRenderTable render_table;
    Boolean check_set_render_table;
    XtCallbackList overflow_callback;
    Widget title_label;
    Widget subtitle_label;
    Widget custom_title;
    Widget overflow_menu;
    Widget overflow_button;
    GC divider_gc;
    Cardinal visible_control_count;
    Cardinal overflow_count;
    Boolean creating_internal;
    Boolean initializing;
    Boolean updating;
    Boolean automatic_width;
    Boolean automatic_height;
    XtWorkProcId layout_work;
} XmHeaderBarPart;

typedef struct _XmHeaderBarRec {
    CorePart core;
    CompositePart composite;
    ConstraintPart constraint;
    XmManagerPart manager;
    XmHeaderBarPart header_bar;
} XmHeaderBarRec;

externalref XmHeaderBarClassRec xmHeaderBarClassRec;

#ifdef __cplusplus
}
#endif

#endif /* _XmHeaderBarP_h */
