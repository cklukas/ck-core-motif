/* Additive labelled-Scale companion using public XmScale APIs. */
#ifndef _XmLabeledScale_h
#define _XmLabeledScale_h

#include <stddef.h>
#include <Xm/Xm.h>

#ifdef __cplusplus
extern "C" {
#endif

externalref WidgetClass xmLabeledScaleWidgetClass;
typedef struct _XmLabeledScaleClassRec *XmLabeledScaleWidgetClass;
typedef struct _XmLabeledScaleRec *XmLabeledScaleWidget;

#ifndef XmIsLabeledScale
#define XmIsLabeledScale(w) XtIsSubclass((w), xmLabeledScaleWidgetClass)
#endif

typedef struct {
    int reason; /* XmCR_VALUE_CHANGED or XmCR_DRAG */
    XEvent *event;
    int minimum;
    int maximum;
    int value;
    short decimal_points;
    const char *formatted_value; /* valid for callback duration */
} XmLabeledScaleCallbackStruct;

Widget XmCreateLabeledScale(Widget parent, char *name, ArgList args,
                            Cardinal arg_count);
Widget XmVaCreateLabeledScale(Widget parent, char *name, ...);
Widget XmVaCreateManagedLabeledScale(Widget parent, char *name, ...);
void XmLabeledScaleGetRange(Widget widget, int *minimum, int *maximum);
int XmLabeledScaleGetValue(Widget widget);
void XmLabeledScaleSetRange(Widget widget, int minimum, int maximum,
                            Boolean notify);
void XmLabeledScaleSetValue(Widget widget, int value, Boolean notify);
void XmLabeledScaleSyncFromScale(Widget widget, Boolean notify);
void XmLabeledScaleFormatValue(Widget widget, int value,
                               char *buffer, size_t buffer_size);
/* Borrowed public children; owned and destroyed by the LabeledScale. */
Widget XmLabeledScaleGetScale(Widget widget);
Widget XmLabeledScaleGetTitleLabel(Widget widget);
Widget XmLabeledScaleGetValueLabel(Widget widget);
Widget XmLabeledScaleGetMinimumLabel(Widget widget);
Widget XmLabeledScaleGetMaximumLabel(Widget widget);

#ifdef __cplusplus
}
#endif

#endif /* _XmLabeledScale_h */
