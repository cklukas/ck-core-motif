/* Additive WP-33 z-ordered overlay layout manager. */
#ifndef _XmOverlayLayout_h
#define _XmOverlayLayout_h

#include <Xm/Xm.h>

#ifdef __cplusplus
extern "C" {
#endif

externalref WidgetClass xmOverlayLayoutWidgetClass;
typedef struct _XmOverlayLayoutClassRec *XmOverlayLayoutWidgetClass;
typedef struct _XmOverlayLayoutRec *XmOverlayLayoutWidget;

#ifndef XmIsOverlayLayout
#define XmIsOverlayLayout(w) XtIsSubclass((w), xmOverlayLayoutWidgetClass)
#endif

enum {
    XmOVERLAY_ALIGN_FILL = 0,
    XmOVERLAY_ALIGN_START = 1,
    XmOVERLAY_ALIGN_CENTER = 2,
    XmOVERLAY_ALIGN_END = 3
};

Widget XmCreateOverlayLayout(Widget parent, char *name, ArgList args,
                             Cardinal arg_count);
Widget XmVaCreateOverlayLayout(Widget parent, char *name, ...);
Widget XmVaCreateManagedOverlayLayout(Widget parent, char *name, ...);

Boolean XmOverlayLayoutSetChildZOrder(Widget overlay, Widget child, int z_order);
int XmOverlayLayoutGetChildZOrder(Widget overlay, Widget child);
Boolean XmOverlayLayoutSetChildVisible(Widget overlay, Widget child,
                                       Boolean visible);
Widget XmOverlayLayoutHitTest(Widget overlay, Position x, Position y);
void XmOverlayLayoutRelayout(Widget overlay);

#ifdef __cplusplus
}
#endif

#endif /* _XmOverlayLayout_h */
