/* Additive WP-30 horizontal/vertical stack layout manager. */
#ifndef _XmStackLayout_h
#define _XmStackLayout_h

#include <Xm/Xm.h>

#ifdef __cplusplus
extern "C" {
#endif

externalref WidgetClass xmStackLayoutWidgetClass;
typedef struct _XmStackLayoutClassRec *XmStackLayoutWidgetClass;
typedef struct _XmStackLayoutRec *XmStackLayoutWidget;

#ifndef XmIsStackLayout
#define XmIsStackLayout(w) XtIsSubclass((w), xmStackLayoutWidgetClass)
#endif

enum {
    XmSTACK_ALIGN_START = 0,
    XmSTACK_ALIGN_CENTER = 1,
    XmSTACK_ALIGN_END = 2,
    XmSTACK_ALIGN_SPACE_BETWEEN = 3,
    XmSTACK_ALIGN_SPACE_AROUND = 4,
    XmSTACK_ALIGN_SPACE_EVENLY = 5
};

enum {
    XmSTACK_CROSS_START = 0,
    XmSTACK_CROSS_CENTER = 1,
    XmSTACK_CROSS_END = 2,
    XmSTACK_CROSS_STRETCH = 3,
    XmSTACK_CROSS_INHERIT = 255
};

enum {
    XmSTACK_OVERFLOW_SHRINK = 0,
    XmSTACK_OVERFLOW_CLIP = 1
};

Widget XmCreateStackLayout(Widget parent, char *name, ArgList args,
                           Cardinal arg_count);
Widget XmVaCreateStackLayout(Widget parent, char *name, ...);
Widget XmVaCreateManagedStackLayout(Widget parent, char *name, ...);

Cardinal XmStackLayoutGetVisibleChildCount(Widget stack);
Boolean XmStackLayoutSetChildVisible(Widget stack, Widget child,
                                     Boolean visible);
Boolean XmStackLayoutIsChildVisible(Widget stack, Widget child);
void XmStackLayoutRelayout(Widget stack);

#ifdef __cplusplus
}
#endif

#endif /* _XmStackLayout_h */
