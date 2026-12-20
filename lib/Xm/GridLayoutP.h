/* Private record for the additive WP-32 XmGridLayout manager. */
#ifndef _XmGridLayoutP_h
#define _XmGridLayoutP_h

#include <Xm/GridLayout.h>
#include <Xm/ManagerP.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _XmGridLayoutClassPart {
    XtPointer extension;
} XmGridLayoutClassPart;

typedef struct _XmGridLayoutClassRec {
    CoreClassPart core_class;
    CompositeClassPart composite_class;
    ConstraintClassPart constraint_class;
    XmManagerClassPart manager_class;
    XmGridLayoutClassPart grid_layout_class;
} XmGridLayoutClassRec;

typedef struct _XmGridLayoutConstraintPart {
    int row;
    int column;
    int row_span;
    int column_span;
    unsigned char horizontal_alignment;
    unsigned char vertical_alignment;
    Boolean visible;
    Dimension min_width;
    Dimension min_height;
    Dimension max_width;
    Dimension max_height;
    Dimension explicit_width;
    Dimension explicit_height;
    int resolved_row;
    int resolved_column;
    int resolved_row_span;
    int resolved_column_span;
    Boolean resolved_valid;
} XmGridLayoutConstraintPart;

typedef struct _XmGridLayoutConstraintRec {
    XmManagerConstraintPart manager;
    XmGridLayoutConstraintPart grid;
} XmGridLayoutConstraintRec, *XmGridLayoutConstraintPtr;

typedef struct _XmGridLayoutPart {
    int columns;
    int rows;
    Dimension column_gap;
    Dimension row_gap;
    unsigned char auto_flow;
    Boolean homogeneous_columns;
    Boolean homogeneous_rows;
    Dimension margin_width;
    Dimension margin_height;
    XmGridTrackSpec *col_tracks;
    Cardinal num_col_tracks;
    XmGridTrackSpec *row_tracks;
    Cardinal num_row_tracks;
    Cardinal resolved_cols;
    Cardinal resolved_rows;
    Boolean initializing;
    Boolean laying_out;
    Boolean processing_constraints;
    Boolean automatic_width;
    Boolean automatic_height;
    XtWorkProcId layout_work;
} XmGridLayoutPart;

typedef struct _XmGridLayoutRec {
    CorePart core;
    CompositePart composite;
    ConstraintPart constraint;
    XmManagerPart manager;
    XmGridLayoutPart grid;
} XmGridLayoutRec;

externalref XmGridLayoutClassRec xmGridLayoutClassRec;

extern void _XmGridLayoutRefreshGeometry(Widget widget);

#ifdef __cplusplus
}
#endif

#endif /* _XmGridLayoutP_h */
