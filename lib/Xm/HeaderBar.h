/* Additive client-area header-bar composite; never modifies WM decorations. */
#ifndef _XmHeaderBar_h
#define _XmHeaderBar_h

#include <Xm/Xm.h>

#ifdef __cplusplus
extern "C" {
#endif

externalref WidgetClass xmHeaderBarWidgetClass;
typedef struct _XmHeaderBarClassRec *XmHeaderBarWidgetClass;
typedef struct _XmHeaderBarRec *XmHeaderBarWidget;

#ifndef XmIsHeaderBar
#define XmIsHeaderBar(w) XtIsSubclass((w), xmHeaderBarWidgetClass)
#endif

enum {
    XmHEADER_BAR_SLOT_LEADING = 0,
    XmHEADER_BAR_SLOT_TRAILING = 1,
    XmHEADER_BAR_SLOT_TITLE = 2
};

enum {
    XmHEADER_BAR_TITLE_CENTER = 0,
    XmHEADER_BAR_TITLE_BEGINNING = 1,
    XmHEADER_BAR_TITLE_END = 2
};

enum {
    XmHEADER_BAR_REASON_OVERFLOW_ACTIVATED = 1
};

typedef struct {
    int reason;
    XEvent *event;
    Widget child;
    Cardinal overflow_count;
} XmHeaderBarCallbackStruct;

Widget XmCreateHeaderBar(Widget parent, char *name, ArgList args,
                         Cardinal arg_count);
Widget XmVaCreateHeaderBar(Widget parent, char *name, ...);
Widget XmVaCreateManagedHeaderBar(Widget parent, char *name, ...);

Boolean XmHeaderBarPackStart(Widget header_bar, Widget child);
Boolean XmHeaderBarPackEnd(Widget header_bar, Widget child);
Boolean XmHeaderBarSetTitleWidget(Widget header_bar, Widget title_widget);
Widget XmHeaderBarGetTitleWidget(Widget header_bar);

/* Borrowed internal children owned and destroyed by the HeaderBar. */
Widget XmHeaderBarGetTitleLabel(Widget header_bar);
Widget XmHeaderBarGetSubtitleLabel(Widget header_bar);
Widget XmHeaderBarGetOverflowButton(Widget header_bar);
Widget XmHeaderBarGetOverflowMenu(Widget header_bar);

Cardinal XmHeaderBarGetVisibleControlCount(Widget header_bar);
Cardinal XmHeaderBarGetOverflowCount(Widget header_bar);
Boolean XmHeaderBarIsChildOverflowed(Widget header_bar, Widget child);
Boolean XmHeaderBarInvokeOverflowChild(Widget header_bar, Widget child,
                                       XEvent *event);

#ifdef __cplusplus
}
#endif

#endif /* _XmHeaderBar_h */
