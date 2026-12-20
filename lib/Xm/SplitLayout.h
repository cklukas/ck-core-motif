/* Additive WP-33 modern two-pane split layout manager. */
#ifndef _XmSplitLayout_h
#define _XmSplitLayout_h

#include <Xm/Xm.h>

#ifdef __cplusplus
extern "C" {
#endif

externalref WidgetClass xmSplitLayoutWidgetClass;
typedef struct _XmSplitLayoutClassRec *XmSplitLayoutWidgetClass;
typedef struct _XmSplitLayoutRec *XmSplitLayoutWidget;

#ifndef XmIsSplitLayout
#define XmIsSplitLayout(w) XtIsSubclass((w), xmSplitLayoutWidgetClass)
#endif

enum {
    XmSPLIT_RESIZE_PROPORTIONAL = 0,
    XmSPLIT_RESIZE_KEEP_FIRST = 1,
    XmSPLIT_RESIZE_KEEP_SECOND = 2
};

enum {
    XmSPLIT_REASON_POSITION_CHANGED = 1,
    XmSPLIT_REASON_DRAG = 2
};

typedef struct {
    int reason;
    XEvent *event;
    Dimension split_position;
    int split_ratio_mille; /* 0..1000 */
    Boolean interactive;
} XmSplitLayoutCallbackStruct;

Widget XmCreateSplitLayout(Widget parent, char *name, ArgList args,
                           Cardinal arg_count);
Widget XmVaCreateSplitLayout(Widget parent, char *name, ...);
Widget XmVaCreateManagedSplitLayout(Widget parent, char *name, ...);

Widget XmSplitLayoutGetFirstPane(Widget split);
Widget XmSplitLayoutGetSecondPane(Widget split);
/* Borrowed internal focusable divider owned and destroyed by XmSplitLayout. */
Widget XmSplitLayoutGetDivider(Widget split);

Boolean XmSplitLayoutSetPosition(Widget split, Dimension position,
                                 Boolean notify);
Dimension XmSplitLayoutGetPosition(Widget split);
Boolean XmSplitLayoutSetRatio(Widget split, double ratio, Boolean notify);
double XmSplitLayoutGetRatio(Widget split);
Boolean XmSplitLayoutMoveBy(Widget split, int delta, Boolean notify);
void XmSplitLayoutRelayout(Widget split);

#ifdef __cplusplus
}
#endif

#endif /* _XmSplitLayout_h */
