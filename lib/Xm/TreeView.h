#ifndef _XmTreeView_h
#define _XmTreeView_h

#include <Xm/Xm.h>

#ifdef __cplusplus
extern "C" {
#endif

externalref WidgetClass xmTreeViewWidgetClass;
typedef struct _XmTreeViewClassRec *XmTreeViewWidgetClass;
typedef struct _XmTreeViewRec *XmTreeViewWidget;

#ifndef XmIsTreeView
#define XmIsTreeView(w) XtIsSubclass((w), xmTreeViewWidgetClass)
#endif

typedef struct {
    XtPointer id;
    XtPointer parent_id;
    const char *label;
    Boolean has_children;
    Boolean expanded;
} XmTreeViewNode;

typedef struct {
    int reason;
    XEvent *event;
    XtPointer id;
    XtPointer parent_id;
    Cardinal index;
    Boolean expanded;
} XmTreeViewCallbackStruct;

enum {
    XmTREE_VIEW_MAX_NODES = 4096,
    XmTREE_VIEW_MAX_LAZY_CHILDREN = 65536,
    XmTREE_VIEW_MAX_LAZY_TOTAL_NODES = 262144
};

/* Synchronous on-demand child provider invoked on the Xt application thread.
 * parent_id == NULL requests root nodes; otherwise requests direct children of
 * parent_id.  The provider calls append_node(append_context, &node) for each
 * child; labels are copied immediately and node.parent_id is normalized to
 * parent_id.  Return False on failure to keep the current tree unchanged. */
typedef Boolean (*XmTreeViewAppendNodeProc)(XtPointer context,
                                            const XmTreeViewNode *node);

typedef Boolean (*XmTreeViewChildrenProviderProc)(
    Widget widget,
    XtPointer parent_id,
    XmTreeViewAppendNodeProc append_node,
    XtPointer append_context,
    XtPointer client_data);

typedef struct {
    XmTreeViewChildrenProviderProc fetch_children;
    XtPointer client_data;
    void (*destroy_client_data)(XtPointer client_data);
} XmTreeViewLazyProvider;

/* XmNactivateCallback supplies XmTreeViewCallbackStruct with XmCR_ACTIVATE.
 * Enter activates a leaf; primary-button release activates the pressed leaf.
 * Selection changes alone do not activate. */
Widget XmCreateTreeView(Widget parent, char *name, ArgList args,
                        Cardinal count);
void XmTreeViewSetNodes(Widget widget, const XmTreeViewNode *nodes,
                        Cardinal count);
Cardinal XmTreeViewGetNodeCount(Widget widget);
XtPointer XmTreeViewGetSelectedId(Widget widget);
void XmTreeViewSetSelectedId(Widget widget, XtPointer id,
                             Boolean notify_change);
Boolean XmTreeViewSetExpanded(Widget widget, XtPointer id, Boolean expanded,
                               Boolean notify_change);
Boolean XmTreeViewGetExpanded(Widget widget, XtPointer id);
void XmTreeViewSetTopRow(Widget widget, Cardinal top_row);
Cardinal XmTreeViewGetTopRow(Widget widget);

/* Additive WP-25 lazy child-retrieval API (ABI 9 compatible). */
Boolean XmTreeViewSetLazyProvider(Widget widget,
                                  const XmTreeViewLazyProvider *provider);
Boolean XmTreeViewIsLazy(Widget widget);
Boolean XmTreeViewInvalidateNode(Widget widget, XtPointer parent_id);
Boolean XmTreeViewReloadNode(Widget widget, XtPointer parent_id);
Boolean XmTreeViewIsNodeLoaded(Widget widget, XtPointer parent_id);
Cardinal XmTreeViewGetVisibleRowCount(Widget widget);

#ifdef __cplusplus
}
#endif

#endif /* _XmTreeView_h */
