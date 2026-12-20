/* Installed-prefix regression suite for WP-25 lazy XmTreeView provider. */
#include <Xm/Accessible.h>
#include <Xm/BulletinB.h>
#include <Xm/PushB.h>
#include <Xm/ScrolledW.h>
#include <Xm/TreeView.h>
#include <X11/keysym.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return EXIT_FAILURE;                                             \
        }                                                                    \
        ++checks;                                                            \
    } while (0)

#define ID_PTR(v) ((XtPointer)(uintptr_t)(v))

/* Synthetic stable IDs */
enum {
    ID_ROOT_A = 100,
    ID_ROOT_B = 200,
    ID_ROOT_PRE = 300,
    ID_ROOT_EMPTY = 400,
    ID_ROOT_FAIL = 500,
    ID_ROOT_DUP = 600,
    ID_ROOT_CYCLE = 700,
    ID_ROOT_BIG = 800,
    ID_A_1 = 1001,
    ID_A_2 = 1002,
    ID_A_V2_1 = 1011,
    ID_A_V3_1 = 1021,
    ID_A_V3_PRE = 1022,
    ID_A_V3_GRAND = 1023,
    ID_B_1 = 2001,
    ID_B_1_LEAF = 2002,
    ID_PRE_CHILD = 3001,
    ID_PRE_GRAND = 3002,
    ID_BIG_BASE = 100000
};

typedef struct {
    unsigned root_fetches;
    unsigned a_fetches;
    unsigned b_fetches;
    unsigned b1_fetches;
    unsigned pre_fetches;
    unsigned pre_child_fetches;
    unsigned empty_fetches;
    unsigned big_fetches;
    unsigned destroyed_count;
    int a_version;
    Boolean fail_root;
    Boolean bad_null_id;
    Boolean bad_dup_root;
    Boolean bad_leaf_expanded;
    Boolean fail_a;
    Boolean test_reentrancy;
    Boolean reentrant_rejected;
    Cardinal big_count;
} LazyCtx;

static unsigned expansion_events = 0;
static unsigned selection_events = 0;

static void on_selection(Widget w, XtPointer client, XtPointer call) {
    XmTreeViewCallbackStruct *cb = (XmTreeViewCallbackStruct *)call;
    (void)w;
    (void)client;
    if (cb && cb->id)
        ++selection_events;
}

static void on_expansion(Widget w, XtPointer client, XtPointer call) {
    XmTreeViewCallbackStruct *cb = (XmTreeViewCallbackStruct *)call;
    (void)w;
    (void)client;
    if (cb && cb->id)
        ++expansion_events;
}

static void on_destroy_ctx(XtPointer client_data) {
    LazyCtx *ctx = (LazyCtx *)client_data;
    if (ctx)
        ++ctx->destroyed_count;
}

static Boolean fetch_tree(Widget w, XtPointer parent_id,
                          XmTreeViewAppendNodeProc append_node,
                          XtPointer append_ctx, XtPointer client_data) {
    LazyCtx *ctx = (LazyCtx *)client_data;
    XmTreeViewNode node;

    if (ctx->test_reentrancy) {
        XmTreeViewNode dummy = {ID_PTR(9999), NULL, "Dummy", False, False};
        XmTreeViewLazyProvider dummy_prov = {fetch_tree, ctx, NULL};
        Boolean r1 = XmTreeViewSetExpanded(w, ID_ROOT_A ? ID_PTR(ID_ROOT_A) : NULL, True, False);
        Boolean r2 = XmTreeViewInvalidateNode(w, ID_PTR(ID_ROOT_A));
        Boolean r3 = XmTreeViewReloadNode(w, ID_PTR(ID_ROOT_A));
        Boolean r4 = XmTreeViewSetLazyProvider(w, &dummy_prov);
        Cardinal before = XmTreeViewGetNodeCount(w);
        XmTreeViewSetNodes(w, &dummy, 1);
        Cardinal after = XmTreeViewGetNodeCount(w);
        ctx->reentrant_rejected = (!r1 && !r2 && !r3 && !r4 && before == after);
        ctx->test_reentrancy = False;
    }

    if (parent_id == NULL) {
        ++ctx->root_fetches;
        if (ctx->fail_root)
            return False;
        if (ctx->bad_null_id) {
            memset(&node, 0, sizeof(node));
            node.id = NULL;
            node.label = "Null";
            return append_node(append_ctx, &node);
        }
        if (ctx->bad_dup_root) {
            node = (XmTreeViewNode){ID_PTR(ID_ROOT_A), NULL, "A1", False, False};
            if (!append_node(append_ctx, &node)) return False;
            node = (XmTreeViewNode){ID_PTR(ID_ROOT_A), NULL, "A2", False, False};
            return append_node(append_ctx, &node);
        }
        if (ctx->bad_leaf_expanded) {
            node = (XmTreeViewNode){ID_PTR(ID_ROOT_A), NULL, "Bad", False, True};
            return append_node(append_ctx, &node);
        }
        XmTreeViewNode roots[] = {
            {ID_PTR(ID_ROOT_A), NULL, "Branch A", True, False},
            {ID_PTR(ID_ROOT_B), NULL, "Branch B", True, False},
            {ID_PTR(ID_ROOT_PRE), NULL, "Pre-expanded", True, True},
            {ID_PTR(ID_ROOT_EMPTY), NULL, "Empty Branch", True, False},
            {ID_PTR(ID_ROOT_FAIL), NULL, "Fail Branch", True, False},
            {ID_PTR(ID_ROOT_DUP), NULL, "Dup Branch", True, False},
            {ID_PTR(ID_ROOT_CYCLE), NULL, "Cycle Branch", True, False},
            {ID_PTR(ID_ROOT_BIG), NULL, "Big Branch", True, False},
        };
        for (size_t i = 0; i < sizeof(roots) / sizeof(roots[0]); ++i) {
            if (!append_node(append_ctx, &roots[i]))
                return False;
        }
        return True;
    }

    if (parent_id == ID_PTR(ID_ROOT_A)) {
        ++ctx->a_fetches;
        if (ctx->fail_a)
            return False;
        if (ctx->a_version == 1) {
            XmTreeViewNode n1 = {ID_PTR(ID_A_1), parent_id, "A-Child-1", False, False};
            XmTreeViewNode n2 = {ID_PTR(ID_A_2), parent_id, "A-Child-2", False, False};
            return append_node(append_ctx, &n1) && append_node(append_ctx, &n2);
        } else if (ctx->a_version == 2) {
            XmTreeViewNode n1 = {ID_PTR(ID_A_V2_1), parent_id, "A-V2-Child", False, False};
            return append_node(append_ctx, &n1);
        } else {
            /* Reuse ID_A_V2_1 inside replaced subtree + pre-expanded child */
            XmTreeViewNode n1 = {ID_PTR(ID_A_V2_1), parent_id, "A-V3-Reused", False, False};
            XmTreeViewNode n2 = {ID_PTR(ID_A_V3_1), parent_id, "A-V3-New", False, False};
            XmTreeViewNode n3 = {ID_PTR(ID_A_V3_PRE), parent_id, "A-V3-Pre", True, True};
            return append_node(append_ctx, &n1) &&
                   append_node(append_ctx, &n2) &&
                   append_node(append_ctx, &n3);
        }
    }
    if (parent_id == ID_PTR(ID_A_V3_PRE)) {
        XmTreeViewNode n1 = {ID_PTR(ID_A_V3_GRAND), parent_id, "A-V3-Grand", False, False};
        return append_node(append_ctx, &n1);
    }
    if (parent_id == ID_PTR(ID_ROOT_B)) {
        ++ctx->b_fetches;
        XmTreeViewNode n1 = {ID_PTR(ID_B_1), parent_id, "B-Sub", True, False};
        return append_node(append_ctx, &n1);
    }
    if (parent_id == ID_PTR(ID_B_1)) {
        ++ctx->b1_fetches;
        XmTreeViewNode n1 = {ID_PTR(ID_B_1_LEAF), parent_id, "B-Leaf", False, False};
        return append_node(append_ctx, &n1);
    }
    if (parent_id == ID_PTR(ID_ROOT_PRE)) {
        ++ctx->pre_fetches;
        XmTreeViewNode n1 = {ID_PTR(ID_PRE_CHILD), parent_id, "Pre-Child", True, True};
        return append_node(append_ctx, &n1);
    }
    if (parent_id == ID_PTR(ID_PRE_CHILD)) {
        ++ctx->pre_child_fetches;
        XmTreeViewNode n1 = {ID_PTR(ID_PRE_GRAND), parent_id, "Pre-Grandchild", False, False};
        return append_node(append_ctx, &n1);
    }
    if (parent_id == ID_PTR(ID_ROOT_EMPTY)) {
        ++ctx->empty_fetches;
        return True; /* 0 children */
    }
    if (parent_id == ID_PTR(ID_ROOT_FAIL)) {
        return False;
    }
    if (parent_id == ID_PTR(ID_ROOT_DUP)) {
        /* Collides with existing root ID_ROOT_A */
        XmTreeViewNode bad = {ID_PTR(ID_ROOT_A), parent_id, "Dup", False, False};
        return append_node(append_ctx, &bad);
    }
    if (parent_id == ID_PTR(ID_ROOT_CYCLE)) {
        /* Self-cycle */
        XmTreeViewNode bad = {ID_PTR(ID_ROOT_CYCLE), parent_id, "Cycle", False, False};
        return append_node(append_ctx, &bad);
    }
    if (parent_id == ID_PTR(ID_ROOT_BIG)) {
        char buf[64];
        ++ctx->big_fetches;
        for (Cardinal i = 0; i < ctx->big_count; ++i) {
            snprintf(buf, sizeof(buf), "BigItem-%u", i);
            XmTreeViewNode item = {ID_PTR(ID_BIG_BASE + i), parent_id, buf, False, False};
            if (!append_node(append_ctx, &item))
                return False;
        }
        return True;
    }
    return True;
}

static void pump_events(XtAppContext app, Display *dpy) {
    XSync(dpy, False);
    for (int i = 0; i < 64 && (XtAppPending(app) & XtIMAll); ++i)
        XtAppProcessEvent(app, XtIMAll);
    XSync(dpy, False);
}

static void send_key(Widget widget, KeySym keysym) {
    XEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.xkey.type = KeyPress;
    ev.xkey.display = XtDisplay(widget);
    ev.xkey.window = XtWindow(widget);
    ev.xkey.keycode = XKeysymToKeycode(XtDisplay(widget), keysym);
    XtDispatchEvent(&ev);
}

/* Teardown-safety fixtures */
typedef struct {
    int mode; /* 1=destroy on child fetch, 2=destroy on pre-expanded child, 3=destroy on root reload */
    unsigned destroyed_client_calls;
    unsigned fetches;
} DestroyCtx;

static void destroy_ctx_cleanup(XtPointer client_data) {
    DestroyCtx *dc = (DestroyCtx *)client_data;
    ++dc->destroyed_client_calls;
}

static Boolean fetch_that_destroys(Widget w, XtPointer parent_id,
                                   XmTreeViewAppendNodeProc append_node,
                                   XtPointer append_ctx, XtPointer client_data) {
    DestroyCtx *dc = (DestroyCtx *)client_data;
    ++dc->fetches;
    if (dc->mode == 1) {
        if (parent_id == NULL) {
            XmTreeViewNode r = {ID_PTR(1), NULL, "R", True, False};
            return append_node(append_ctx, &r);
        }
        XtDestroyWidget(w);
        return True;
    }
    if (dc->mode == 2) {
        if (parent_id == NULL) {
            XmTreeViewNode r = {ID_PTR(1), NULL, "R", True, True};
            return append_node(append_ctx, &r);
        }
        XtDestroyWidget(w);
        return True;
    }
    if (dc->mode == 3) {
        if (dc->fetches == 1 && parent_id == NULL) {
            XmTreeViewNode r = {ID_PTR(1), NULL, "R", True, False};
            return append_node(append_ctx, &r);
        }
        /* Second root fetch (via InvalidateNode(w, NULL)) destroys widget */
        XtDestroyWidget(w);
        return True;
    }
    return True;
}

static void destroy_on_expand(Widget w, XtPointer client, XtPointer call) {
    (void)client;
    (void)call;
    XtDestroyWidget(w);
}

/* Deep pre-expanded chain & exact total/children cap fixtures */
typedef struct {
    Cardinal max_depth;
} DeepChainCtx;

static Boolean fetch_deep_chain(Widget w, XtPointer parent_id,
                                XmTreeViewAppendNodeProc append_node,
                                XtPointer append_ctx, XtPointer client_data) {
    DeepChainCtx *dc = (DeepChainCtx *)client_data;
    uintptr_t depth = (uintptr_t)parent_id;
    char label[32];
    (void)w;
    if (depth > dc->max_depth)
        return True;
    snprintf(label, sizeof(label), "Depth-%lu", (unsigned long)(depth + 1));
    XmTreeViewNode node = {
        ID_PTR(depth + 1), parent_id, label,
        (depth + 1 <= dc->max_depth) ? True : False,
        (depth + 1 <= dc->max_depth) ? True : False
    };
    return append_node(append_ctx, &node);
}

static Boolean fetch_cap_tree(Widget w, XtPointer parent_id,
                              XmTreeViewAppendNodeProc append_node,
                              XtPointer append_ctx, XtPointer client_data) {
    uintptr_t pid = (uintptr_t)parent_id;
    (void)w;
    (void)client_data;
    if (pid == 0) {
        /* 4 branches reaching exact 262,144 cap + 1 empty branch + 1 overflow branch */
        for (uintptr_t i = 1; i <= 6; ++i) {
            XmTreeViewNode n = {ID_PTR(i), NULL, "CapRoot", True, False};
            if (!append_node(append_ctx, &n)) return False;
        }
        return True;
    }
    if (pid >= 1 && pid <= 4) {
        Cardinal cnt = (pid < 4)
                           ? (Cardinal)XmTREE_VIEW_MAX_LAZY_CHILDREN
                           : ((Cardinal)XmTREE_VIEW_MAX_LAZY_TOTAL_NODES - 6u -
                              3u * (Cardinal)XmTREE_VIEW_MAX_LAZY_CHILDREN);
        uintptr_t base = pid * 100000u;
        for (Cardinal i = 0; i < cnt; ++i) {
            XmTreeViewNode n = {ID_PTR(base + i), parent_id, "C", False, False};
            if (!append_node(append_ctx, &n)) return False;
        }
        return True;
    }
    if (pid == 5)
        return True; /* empty branch at exact cap */
    if (pid == 6) {
        /* 1 child over the 262,144 total cap must be rejected */
        XmTreeViewNode n = {ID_PTR(999999u), parent_id, "Over", False, False};
        return append_node(append_ctx, &n);
    }
    return True;
}

int main(int argc, char **argv) {
    XtAppContext app;
    Widget shell, board, view, btn;
    LazyCtx ctx = {0};
    LazyCtx ctx2 = {0};
    XmTreeViewLazyProvider prov, prov2, bad_prov;
    XmTreeViewNode static_nodes[2] = {
        {ID_PTR(10), NULL, "StaticRoot", True, False},
        {ID_PTR(11), ID_PTR(10), "StaticLeaf", False, False},
    };
    XmAccessibility *acc;
    XmAccessibleId aid;
    XmAccessibleInfo info;

    shell = XtVaAppInitialize(&app, "TreeViewLazyTest", NULL, 0, &argc, argv,
                              NULL, XmNwidth, 420, XmNheight, 260, NULL);
    board = XmCreateBulletinBoard(shell, (char *)"board", NULL, 0);
    XtManageChild(board);
    btn = XmCreatePushButton(board, (char *)"btn", NULL, 0);
    XtManageChild(btn);

    view = XmCreateTreeView(board, (char *)"tree", NULL, 0);
    XtVaSetValues(view, XmNtreeViewVisibleRows, 6, XmNtreeViewRowHeight, 22,
                  XmNtreeViewIndent, 16, XmNwidth, 360, XmNheight, 132, NULL);
    XtAddCallback(view, XmNtreeViewSelectionCallback, on_selection, NULL);
    XtAddCallback(view, XmNtreeViewExpansionCallback, on_expansion, NULL);
    XtManageChild(view);

    /* 1. Null and wrong-class guards */
    CHECK(!XmTreeViewSetLazyProvider(NULL, NULL));
    CHECK(!XmTreeViewSetLazyProvider(btn, NULL));
    CHECK(!XmTreeViewIsLazy(NULL));
    CHECK(!XmTreeViewIsLazy(btn));
    CHECK(!XmTreeViewInvalidateNode(NULL, NULL));
    CHECK(!XmTreeViewInvalidateNode(btn, NULL));
    CHECK(!XmTreeViewReloadNode(NULL, NULL));
    CHECK(!XmTreeViewReloadNode(btn, NULL));
    CHECK(!XmTreeViewIsNodeLoaded(NULL, NULL));
    CHECK(!XmTreeViewIsNodeLoaded(btn, NULL));
    CHECK(XmTreeViewGetVisibleRowCount(NULL) == 0);
    CHECK(XmTreeViewGetVisibleRowCount(btn) == 0);

    /* 2. Static copied model remains unaffected and non-lazy */
    XmTreeViewSetNodes(view, static_nodes, 2);
    CHECK(!XmTreeViewIsLazy(view));
    CHECK(XmTreeViewGetNodeCount(view) == 2);
    CHECK(XmTreeViewGetVisibleRowCount(view) == 1);
    CHECK(XmTreeViewIsNodeLoaded(view, NULL));
    CHECK(XmTreeViewIsNodeLoaded(view, ID_PTR(10)));
    CHECK(!XmTreeViewInvalidateNode(view, ID_PTR(10)));
    CHECK(!XmTreeViewReloadNode(view, ID_PTR(10)));

    /* 3. Invalid lazy provider & transactional root-fetch rejections */
    memset(&bad_prov, 0, sizeof(bad_prov));
    CHECK(!XmTreeViewSetLazyProvider(view, &bad_prov));
    CHECK(!XmTreeViewIsLazy(view));
    CHECK(XmTreeViewGetNodeCount(view) == 2);

    ctx.a_version = 1;
    ctx.big_count = 12000;
    prov = (XmTreeViewLazyProvider){fetch_tree, &ctx, on_destroy_ctx};

    ctx.fail_root = True;
    CHECK(!XmTreeViewSetLazyProvider(view, &prov));
    CHECK(!XmTreeViewIsLazy(view) && XmTreeViewGetNodeCount(view) == 2);
    CHECK(ctx.destroyed_count == 0);
    ctx.fail_root = False;

    ctx.bad_null_id = True;
    CHECK(!XmTreeViewSetLazyProvider(view, &prov));
    CHECK(!XmTreeViewIsLazy(view) && XmTreeViewGetNodeCount(view) == 2);
    ctx.bad_null_id = False;

    ctx.bad_dup_root = True;
    CHECK(!XmTreeViewSetLazyProvider(view, &prov));
    CHECK(!XmTreeViewIsLazy(view) && XmTreeViewGetNodeCount(view) == 2);
    ctx.bad_dup_root = False;

    ctx.bad_leaf_expanded = True;
    CHECK(!XmTreeViewSetLazyProvider(view, &prov));
    CHECK(!XmTreeViewIsLazy(view) && XmTreeViewGetNodeCount(view) == 2);
    ctx.bad_leaf_expanded = False;

    /* 4. Valid lazy provider installation + iterative pre-expanded loading */
    ctx.root_fetches = 0;
    CHECK(XmTreeViewSetLazyProvider(view, &prov));
    CHECK(XmTreeViewIsLazy(view));
    CHECK(ctx.root_fetches == 1);
    /* Only ID_ROOT_PRE (pre-expanded) and ID_PRE_CHILD (pre-expanded) fetched! */
    CHECK(ctx.pre_fetches == 1);
    CHECK(ctx.pre_child_fetches == 1);
    CHECK(ctx.a_fetches == 0 && ctx.b_fetches == 0 && ctx.big_fetches == 0);
    /* 8 roots + ID_PRE_CHILD + ID_PRE_GRAND = 10 loaded and all 10 visible */
    CHECK(XmTreeViewGetNodeCount(view) == 10);
    CHECK(XmTreeViewGetVisibleRowCount(view) == 10);
    CHECK(XmTreeViewIsNodeLoaded(view, NULL));
    CHECK(XmTreeViewIsNodeLoaded(view, ID_PTR(ID_ROOT_PRE)));
    CHECK(XmTreeViewIsNodeLoaded(view, ID_PTR(ID_PRE_CHILD)));
    CHECK(!XmTreeViewIsNodeLoaded(view, ID_PTR(ID_ROOT_A)));
    CHECK(!XmTreeViewIsNodeLoaded(view, ID_PTR(ID_ROOT_BIG)));

    XtRealizeWidget(shell);
    pump_events(app, XtDisplay(shell));

    /* 5. On-demand expand via API, caching on collapse/re-expand, and reentrancy guard */
    ctx.test_reentrancy = True;
    expansion_events = 0;
    CHECK(XmTreeViewSetExpanded(view, ID_PTR(ID_ROOT_A), True, True));
    CHECK(ctx.reentrant_rejected);
    CHECK(ctx.a_fetches == 1);
    CHECK(expansion_events == 1);
    CHECK(XmTreeViewGetExpanded(view, ID_PTR(ID_ROOT_A)));
    CHECK(XmTreeViewIsNodeLoaded(view, ID_PTR(ID_ROOT_A)));
    CHECK(XmTreeViewGetNodeCount(view) == 12);
    CHECK(XmTreeViewGetVisibleRowCount(view) == 12);

    /* Collapse and re-expand must NOT refetch */
    CHECK(XmTreeViewSetExpanded(view, ID_PTR(ID_ROOT_A), False, True));
    CHECK(XmTreeViewGetVisibleRowCount(view) == 10);
    CHECK(XmTreeViewSetExpanded(view, ID_PTR(ID_ROOT_A), True, True));
    CHECK(ctx.a_fetches == 1);
    CHECK(XmTreeViewGetVisibleRowCount(view) == 12);

    /* 6. On-demand expand via keyboard (XK_Right) */
    XmTreeViewSetSelectedId(view, ID_PTR(ID_ROOT_B), True);
    CHECK(XmTreeViewGetSelectedId(view) == ID_PTR(ID_ROOT_B));
    CHECK(ctx.b_fetches == 0);
    send_key(view, XK_Right);
    CHECK(ctx.b_fetches == 1);
    CHECK(XmTreeViewGetExpanded(view, ID_PTR(ID_ROOT_B)));
    CHECK(XmTreeViewIsNodeLoaded(view, ID_PTR(ID_ROOT_B)));
    CHECK(XmTreeViewGetNodeCount(view) == 13);

    /* 7. On-demand expand via Accessibility action on nested branch */
    XmTreeViewSetSelectedId(view, ID_PTR(ID_B_1), False);
    acc = XmAccessibilityCreate(shell, "TreeViewLazyTest");
    CHECK(acc != NULL);
    aid = XmAccessibilityWidget(acc, view);
    CHECK(aid != XmACCESSIBLE_NONE);
    CHECK(XmAccessibilityQuery(acc, aid, &info));
    CHECK(info.role == XmACCESSIBLE_TREE && info.has_selection && info.action_count >= 1);
    CHECK(info.maximum_value == 13);
    XmAccessibleInfoClear(&info);
    CHECK(ctx.b1_fetches == 0);
    CHECK(XmAccessibilityAction(acc, aid, 0));
    CHECK(ctx.b1_fetches == 1);
    CHECK(XmTreeViewGetExpanded(view, ID_PTR(ID_B_1)));
    CHECK(XmTreeViewGetNodeCount(view) == 14);
    CHECK(XmAccessibilityQuery(acc, aid, &info));
    CHECK(info.maximum_value == 14);
    XmAccessibleInfoClear(&info);
    XmAccessibilityDestroy(acc);

    /* 8. Empty lazy branch + transactional error branches (fail, dup, cycle) */
    CHECK(XmTreeViewSetExpanded(view, ID_PTR(ID_ROOT_EMPTY), True, True));
    CHECK(ctx.empty_fetches == 1 && XmTreeViewIsNodeLoaded(view, ID_PTR(ID_ROOT_EMPTY)));
    CHECK(XmTreeViewGetNodeCount(view) == 14);

    CHECK(!XmTreeViewSetExpanded(view, ID_PTR(ID_ROOT_FAIL), True, True));
    CHECK(!XmTreeViewGetExpanded(view, ID_PTR(ID_ROOT_FAIL)));
    CHECK(!XmTreeViewIsNodeLoaded(view, ID_PTR(ID_ROOT_FAIL)));
    CHECK(XmTreeViewGetNodeCount(view) == 14);

    CHECK(!XmTreeViewSetExpanded(view, ID_PTR(ID_ROOT_DUP), True, True));
    CHECK(!XmTreeViewGetExpanded(view, ID_PTR(ID_ROOT_DUP)));
    CHECK(XmTreeViewGetNodeCount(view) == 14);

    CHECK(!XmTreeViewSetExpanded(view, ID_PTR(ID_ROOT_CYCLE), True, True));
    CHECK(!XmTreeViewGetExpanded(view, ID_PTR(ID_ROOT_CYCLE)));
    CHECK(XmTreeViewGetNodeCount(view) == 14);

    /* 9. Large lazy branch: 12,000 children (> legacy 4096 cap), scroll, select, collapse */
    CHECK(XmTreeViewSetExpanded(view, ID_PTR(ID_ROOT_BIG), True, True));
    CHECK(ctx.big_fetches == 1);
    CHECK(XmTreeViewGetNodeCount(view) == 12014);
    CHECK(XmTreeViewGetVisibleRowCount(view) == 12014);
    XmTreeViewSetTopRow(view, 999999);
    CHECK(XmTreeViewGetTopRow(view) == 12014 - 6);
    XmTreeViewSetSelectedId(view, ID_PTR(ID_BIG_BASE + 11999), True);
    CHECK(XmTreeViewGetSelectedId(view) == ID_PTR(ID_BIG_BASE + 11999));
    pump_events(app, XtDisplay(shell));

    CHECK(XmTreeViewSetExpanded(view, ID_PTR(ID_ROOT_BIG), False, True));
    CHECK(XmTreeViewGetNodeCount(view) == 12014);
    CHECK(XmTreeViewGetVisibleRowCount(view) == 14);
    XmTreeViewSetTopRow(view, 999);
    CHECK(XmTreeViewGetTopRow(view) == 14 - 6);
    /* Invalidate big branch -> frees all 12,000 descendants and moves selection to parent */
    CHECK(XmTreeViewInvalidateNode(view, ID_PTR(ID_ROOT_BIG)));
    CHECK(XmTreeViewGetNodeCount(view) == 14);
    CHECK(!XmTreeViewIsNodeLoaded(view, ID_PTR(ID_ROOT_BIG)));
    CHECK(XmTreeViewGetSelectedId(view) == ID_PTR(ID_ROOT_BIG));

    /* 10. InvalidateNode & ReloadNode (transactional failure + v3 pre-expanded reload) */
    XmTreeViewSetSelectedId(view, ID_PTR(ID_A_2), False);
    CHECK(XmTreeViewInvalidateNode(view, ID_PTR(ID_ROOT_A)));
    CHECK(!XmTreeViewGetExpanded(view, ID_PTR(ID_ROOT_A)));
    CHECK(!XmTreeViewIsNodeLoaded(view, ID_PTR(ID_ROOT_A)));
    CHECK(XmTreeViewGetSelectedId(view) == ID_PTR(ID_ROOT_A));
    CHECK(XmTreeViewGetNodeCount(view) == 12);

    ctx.a_version = 2;
    CHECK(XmTreeViewSetExpanded(view, ID_PTR(ID_ROOT_A), True, True));
    CHECK(ctx.a_fetches == 2);
    CHECK(XmTreeViewGetNodeCount(view) == 13);

    /* Failed ReloadNode keeps v2 intact */
    ctx.fail_a = True;
    CHECK(!XmTreeViewReloadNode(view, ID_PTR(ID_ROOT_A)));
    CHECK(XmTreeViewGetExpanded(view, ID_PTR(ID_ROOT_A)));
    CHECK(XmTreeViewGetNodeCount(view) == 13);
    ctx.fail_a = False;

    /* Successful ReloadNode to v3 reuses ID_A_V2_1 and loads pre-expanded ID_A_V3_PRE -> ID_A_V3_GRAND */
    ctx.a_version = 3;
    XmTreeViewSetSelectedId(view, ID_PTR(ID_A_V2_1), False);
    CHECK(XmTreeViewReloadNode(view, ID_PTR(ID_ROOT_A)));
    CHECK(XmTreeViewGetExpanded(view, ID_PTR(ID_ROOT_A)));
    CHECK(XmTreeViewGetExpanded(view, ID_PTR(ID_A_V3_PRE)));
    CHECK(XmTreeViewIsNodeLoaded(view, ID_PTR(ID_A_V3_PRE)));
    CHECK(XmTreeViewGetSelectedId(view) == ID_PTR(ID_A_V2_1));
    /* Replaced 1 child with 3 children + 1 grandchild = +3 => 16 */
    CHECK(XmTreeViewGetNodeCount(view) == 16);

    /* Root invalidation reloads roots without invoking destroy_client_data */
    unsigned root_before = ctx.root_fetches;
    CHECK(XmTreeViewInvalidateNode(view, NULL));
    CHECK(ctx.root_fetches == root_before + 1);
    CHECK(ctx.destroyed_count == 0);
    CHECK(XmTreeViewGetNodeCount(view) == 10);

    /* 11. Mode switches & destroy_client_data lifecycle */
    ctx2.a_version = 1;
    ctx2.big_count = 10;
    prov2 = (XmTreeViewLazyProvider){fetch_tree, &ctx2, on_destroy_ctx};
    CHECK(XmTreeViewSetLazyProvider(view, &prov2));
    CHECK(ctx.destroyed_count == 1);
    CHECK(ctx2.destroyed_count == 0);

    XmTreeViewSetNodes(view, static_nodes, 2);
    CHECK(!XmTreeViewIsLazy(view));
    CHECK(ctx2.destroyed_count == 1);
    CHECK(XmTreeViewGetNodeCount(view) == 2);

    ctx2.destroyed_count = 0;
    CHECK(XmTreeViewSetLazyProvider(view, &prov2));
    CHECK(XmTreeViewIsLazy(view));
    CHECK(XmTreeViewSetLazyProvider(view, NULL));
    CHECK(!XmTreeViewIsLazy(view));
    CHECK(ctx2.destroyed_count == 1);
    CHECK(XmTreeViewGetNodeCount(view) == 0);

    /* 12. Synchronous teardown-inside-provider & callback safety (ASan/UBSan) */
    {
        DestroyCtx dc1 = {1, 0, 0};
        Widget w1 = XmCreateTreeView(board, (char *)"tv_d1", NULL, 0);
        XmTreeViewLazyProvider dp1 = {fetch_that_destroys, &dc1, destroy_ctx_cleanup};
        XtManageChild(w1);
        CHECK(XmTreeViewSetLazyProvider(w1, &dp1));
        CHECK(!XmTreeViewSetExpanded(w1, ID_PTR(1), True, True));
        CHECK(dc1.destroyed_client_calls == 1);

        DestroyCtx dc2 = {2, 0, 0};
        Widget w2 = XmCreateTreeView(board, (char *)"tv_d2", NULL, 0);
        XmTreeViewLazyProvider dp2 = {fetch_that_destroys, &dc2, destroy_ctx_cleanup};
        XtManageChild(w2);
        CHECK(XmTreeViewSetLazyProvider(w2, &dp2));
        CHECK(dc2.destroyed_client_calls == 1);

        DestroyCtx dc3 = {3, 0, 0};
        Widget w3 = XmCreateTreeView(board, (char *)"tv_d3", NULL, 0);
        XmTreeViewLazyProvider dp3 = {fetch_that_destroys, &dc3, destroy_ctx_cleanup};
        XtManageChild(w3);
        CHECK(XmTreeViewSetLazyProvider(w3, &dp3));
        CHECK(!XmTreeViewInvalidateNode(w3, NULL));
        CHECK(dc3.destroyed_client_calls == 1);

        LazyCtx dc4 = {0};
        dc4.a_version = 1;
        Widget w4 = XmCreateTreeView(board, (char *)"tv_d4", NULL, 0);
        XmTreeViewLazyProvider dp4 = {fetch_tree, &dc4, on_destroy_ctx};
        XtAddCallback(w4, XmNtreeViewExpansionCallback, destroy_on_expand, NULL);
        XtManageChild(w4);
        CHECK(XmTreeViewSetLazyProvider(w4, &dp4));
        CHECK(XmTreeViewSetExpanded(w4, ID_PTR(ID_ROOT_A), True, True));
        CHECK(dc4.destroyed_count == 1);
    }

    /* 13. Deep pre-expanded chain > 64 never leaves unloaded nodes expanded,
     * and exact cap boundary accepts empty branches while rejecting overflow. */
    {
        DeepChainCtx dc = {70u};
        XmTreeViewLazyProvider dprov = {fetch_deep_chain, &dc, NULL};
        Widget wdeep = XmCreateTreeView(board, (char *)"tv_deep", NULL, 0);
        XtManageChild(wdeep);
        CHECK(XmTreeViewSetLazyProvider(wdeep, &dprov));
        Cardinal loaded_cnt = XmTreeViewGetNodeCount(wdeep);
        CHECK(loaded_cnt == 65u); /* depths 0..64 loaded; depth-64 node collapsed */
        XtPointer cap_node = ID_PTR(loaded_cnt);
        CHECK(!XmTreeViewGetExpanded(wdeep, cap_node));
        CHECK(!XmTreeViewIsNodeLoaded(wdeep, cap_node));
        /* Manual expand at depth 64 loads depth 65 cleanly */
        CHECK(XmTreeViewSetExpanded(wdeep, cap_node, True, False));
        CHECK(XmTreeViewGetExpanded(wdeep, cap_node));
        CHECK(XmTreeViewIsNodeLoaded(wdeep, cap_node));
        CHECK(XmTreeViewGetNodeCount(wdeep) == 66u);
        CHECK(!XmTreeViewGetExpanded(wdeep, ID_PTR(66)));
        CHECK(!XmTreeViewIsNodeLoaded(wdeep, ID_PTR(66)));
        XtDestroyWidget(wdeep);

        XmTreeViewLazyProvider cprov = {fetch_cap_tree, NULL, NULL};
        Widget wcap = XmCreateTreeView(board, (char *)"tv_cap", NULL, 0);
        XtManageChild(wcap);
        CHECK(XmTreeViewSetLazyProvider(wcap, &cprov));
        for (uintptr_t i = 1; i <= 4; ++i)
            CHECK(XmTreeViewSetExpanded(wcap, ID_PTR(i), True, False));
        CHECK(XmTreeViewGetNodeCount(wcap) == (Cardinal)XmTREE_VIEW_MAX_LAZY_TOTAL_NODES);
        /* Empty branch succeeds at exact cap */
        CHECK(XmTreeViewSetExpanded(wcap, ID_PTR(5), True, False));
        CHECK(XmTreeViewIsNodeLoaded(wcap, ID_PTR(5)));
        CHECK(XmTreeViewGetNodeCount(wcap) == (Cardinal)XmTREE_VIEW_MAX_LAZY_TOTAL_NODES);
        /* Non-empty branch exceeding total cap is rejected cleanly */
        CHECK(!XmTreeViewSetExpanded(wcap, ID_PTR(6), True, False));
        CHECK(!XmTreeViewGetExpanded(wcap, ID_PTR(6)));
        CHECK(!XmTreeViewIsNodeLoaded(wcap, ID_PTR(6)));
        XtDestroyWidget(wcap);
    }

    XtDestroyWidget(shell);
    printf("PASS tree-view-lazy: %u checks\n", checks);
    return EXIT_SUCCESS;
}
