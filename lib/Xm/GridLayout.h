/* Additive WP-32 explicit rows-and-columns grid layout manager. */
#ifndef _XmGridLayout_h
#define _XmGridLayout_h

#include <Xm/Xm.h>

#ifdef __cplusplus
extern "C" {
#endif

externalref WidgetClass xmGridLayoutWidgetClass;
typedef struct _XmGridLayoutClassRec *XmGridLayoutWidgetClass;
typedef struct _XmGridLayoutRec *XmGridLayoutWidget;

#ifndef XmIsGridLayout
#define XmIsGridLayout(w) XtIsSubclass((w), xmGridLayoutWidgetClass)
#endif

#define XmGRID_AUTO (-1)
#define XmGRID_MAX_TRACKS 256

enum {
    XmGRID_TRACK_AUTO = 0,
    XmGRID_TRACK_FIXED = 1,
    XmGRID_TRACK_FLEX = 2
};

typedef struct {
    unsigned char mode;    /* XmGRID_TRACK_AUTO / FIXED / FLEX */
    Dimension value;       /* pixels for FIXED; weight (>= 1) for FLEX */
    Dimension min_size;    /* minimum track size in pixels (0 = content/none) */
    Dimension max_size;    /* maximum track size in pixels (0 = unbounded) */
} XmGridTrackSpec;

enum {
    XmGRID_ALIGN_START = 0,
    XmGRID_ALIGN_CENTER = 1,
    XmGRID_ALIGN_END = 2,
    XmGRID_ALIGN_STRETCH = 3
};

enum {
    XmGRID_AUTO_FLOW_ROW = 0,
    XmGRID_AUTO_FLOW_COLUMN = 1
};

Widget XmCreateGridLayout(Widget parent, char *name, ArgList args,
                          Cardinal arg_count);
Widget XmVaCreateGridLayout(Widget parent, char *name, ...);
Widget XmVaCreateManagedGridLayout(Widget parent, char *name, ...);

Boolean XmGridLayoutSetColumnTracks(Widget grid, const XmGridTrackSpec *tracks,
                                    Cardinal count);
Boolean XmGridLayoutSetRowTracks(Widget grid, const XmGridTrackSpec *tracks,
                                 Cardinal count);
Cardinal XmGridLayoutGetColumnCount(Widget grid);
Cardinal XmGridLayoutGetRowCount(Widget grid);
Boolean XmGridLayoutGetChildPlacement(Widget grid, Widget child,
                                      int *row, int *column,
                                      int *row_span, int *column_span);
Boolean XmGridLayoutSetChildVisible(Widget grid, Widget child, Boolean visible);
void XmGridLayoutRelayout(Widget grid);

#ifdef __cplusplus
}
#endif

#endif /* _XmGridLayout_h */
