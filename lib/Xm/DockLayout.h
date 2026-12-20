/* Additive WP-33 edge-and-center dock layout manager. */
#ifndef _XmDockLayout_h
#define _XmDockLayout_h

#include <Xm/Xm.h>

#ifdef __cplusplus
extern "C" {
#endif

externalref WidgetClass xmDockLayoutWidgetClass;
typedef struct _XmDockLayoutClassRec *XmDockLayoutWidgetClass;
typedef struct _XmDockLayoutRec *XmDockLayoutWidget;

#ifndef XmIsDockLayout
#define XmIsDockLayout(w) XtIsSubclass((w), xmDockLayoutWidgetClass)
#endif

enum {
    XmDOCK_AREA_CENTER = 0,
    XmDOCK_AREA_TOP = 1,
    XmDOCK_AREA_BOTTOM = 2,
    XmDOCK_AREA_LEADING = 3,
    XmDOCK_AREA_TRAILING = 4
};

enum {
    XmDOCK_CORNER_HORIZONTAL_FIRST = 0,
    XmDOCK_CORNER_VERTICAL_FIRST = 1,
    XmDOCK_CORNER_CHILD_ORDER = 2
};

enum {
    XmDOCK_CENTER_LAST_WINS = 0,
    XmDOCK_CENTER_FIRST_WINS = 1,
    XmDOCK_CENTER_STACK = 2
};

Widget XmCreateDockLayout(Widget parent, char *name, ArgList args,
                          Cardinal arg_count);
Widget XmVaCreateDockLayout(Widget parent, char *name, ...);
Widget XmVaCreateManagedDockLayout(Widget parent, char *name, ...);

Boolean XmDockLayoutSetChildArea(Widget dock, Widget child, unsigned char area);
unsigned char XmDockLayoutGetChildArea(Widget dock, Widget child);
Widget XmDockLayoutGetActiveCenter(Widget dock);
Boolean XmDockLayoutSetChildVisible(Widget dock, Widget child, Boolean visible);
void XmDockLayoutRelayout(Widget dock);

#ifdef __cplusplus
}
#endif

#endif /* _XmDockLayout_h */
