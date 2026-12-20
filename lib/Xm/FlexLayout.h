/* Additive WP-31 bounded flex/flow layout manager. */
#ifndef _XmFlexLayout_h
#define _XmFlexLayout_h

#include <Xm/Xm.h>

#ifdef __cplusplus
extern "C" {
#endif

externalref WidgetClass xmFlexLayoutWidgetClass;
typedef struct _XmFlexLayoutClassRec *XmFlexLayoutWidgetClass;
typedef struct _XmFlexLayoutRec *XmFlexLayoutWidget;

#ifndef XmIsFlexLayout
#define XmIsFlexLayout(w) XtIsSubclass((w), xmFlexLayoutWidgetClass)
#endif

enum {
    XmFLEX_DIRECTION_ROW = 0,
    XmFLEX_DIRECTION_ROW_REVERSE = 1,
    XmFLEX_DIRECTION_COLUMN = 2,
    XmFLEX_DIRECTION_COLUMN_REVERSE = 3
};

enum {
    XmFLEX_WRAP_NONE = 0,
    XmFLEX_WRAP_WRAP = 1,
    XmFLEX_WRAP_WRAP_REVERSE = 2
};

enum {
    XmFLEX_JUSTIFY_START = 0,
    XmFLEX_JUSTIFY_CENTER = 1,
    XmFLEX_JUSTIFY_END = 2,
    XmFLEX_JUSTIFY_SPACE_BETWEEN = 3,
    XmFLEX_JUSTIFY_SPACE_AROUND = 4,
    XmFLEX_JUSTIFY_SPACE_EVENLY = 5
};

enum {
    XmFLEX_ALIGN_START = 0,
    XmFLEX_ALIGN_CENTER = 1,
    XmFLEX_ALIGN_END = 2,
    XmFLEX_ALIGN_STRETCH = 3,
    XmFLEX_ALIGN_AUTO = 255
};

enum {
    XmFLEX_CONTENT_START = 0,
    XmFLEX_CONTENT_CENTER = 1,
    XmFLEX_CONTENT_END = 2,
    XmFLEX_CONTENT_SPACE_BETWEEN = 3,
    XmFLEX_CONTENT_SPACE_AROUND = 4,
    XmFLEX_CONTENT_STRETCH = 5
};

Widget XmCreateFlexLayout(Widget parent, char *name, ArgList args,
                          Cardinal arg_count);
Widget XmVaCreateFlexLayout(Widget parent, char *name, ...);
Widget XmVaCreateManagedFlexLayout(Widget parent, char *name, ...);

/* Convenience constructor configuring XmFlexLayout in FlowLayout wrapping mode
 * (XmFLEX_DIRECTION_ROW, XmFLEX_WRAP_WRAP, XmFLEX_ALIGN_CENTER). */
Widget XmCreateFlowLayout(Widget parent, char *name, ArgList args,
                          Cardinal arg_count);

Cardinal XmFlexLayoutGetLineCount(Widget flex);
Cardinal XmFlexLayoutGetVisibleChildCount(Widget flex);
Boolean XmFlexLayoutSetChildVisible(Widget flex, Widget child, Boolean visible);
void XmFlexLayoutRelayout(Widget flex);

#ifdef __cplusplus
}
#endif

#endif /* _XmFlexLayout_h */
