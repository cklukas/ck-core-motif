/* Installed-prefix regression suite for WP-28 virtualized XmDataGrid provider. */
#include <Xm/Accessible.h>
#include <Xm/BulletinB.h>
#include <Xm/DataGrid.h>
#include <Xm/PushB.h>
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

#define ROW_ID(r) ((XtPointer)(uintptr_t)((r) + 1000u))
#define COL_ID(c) ((XtPointer)(uintptr_t)((c) + 1u))

typedef struct {
    Cardinal row_count;
    Boolean reversed;
    unsigned cell_text_calls;
    unsigned row_id_calls;
    unsigned find_index_calls;
    unsigned commit_calls;
    unsigned destroy_calls;
    Boolean reject_commit;
    const char *reject_custom_error;
    Boolean test_reentrancy;
    Boolean reentrant_rejected;
    Cardinal edited_row;
    Cardinal edited_col;
    char edited_value[128];
    Boolean has_override;
} VirtualCtx;

static unsigned sel_events = 0;
static Cardinal last_sel_row = 0;
static Cardinal last_sel_col = 0;
static XtPointer last_sel_row_id = NULL;
static unsigned sort_events = 0;
static XtPointer last_sort_col = NULL;
static unsigned commit_events = 0;
static char last_commit_text[128];
static unsigned fail_events = 0;
static char last_fail_error[128];

static void on_select(Widget w, XtPointer client, XtPointer call) {
    XmDataGridSelectionCallbackStruct *cb =
        (XmDataGridSelectionCallbackStruct *)call;
    (void)w;
    (void)client;
    if (cb && cb->row_id && cb->column_id) {
        ++sel_events;
        last_sel_row = cb->row_index;
        last_sel_col = cb->column_index;
        last_sel_row_id = cb->row_id;
    }
}

static void on_sort(Widget w, XtPointer client, XtPointer call) {
    XmDataGridSortCallbackStruct *cb = (XmDataGridSortCallbackStruct *)call;
    (void)w;
    (void)client;
    if (cb && cb->column_id) {
        ++sort_events;
        last_sort_col = cb->column_id;
    }
}

static void on_commit(Widget w, XtPointer client, XtPointer call) {
    XmDataGridEditCallbackStruct *cb = (XmDataGridEditCallbackStruct *)call;
    (void)w;
    (void)client;
    if (cb && cb->text) {
        ++commit_events;
        snprintf(last_commit_text, sizeof(last_commit_text), "%s", cb->text);
    }
}

static void on_fail(Widget w, XtPointer client, XtPointer call) {
    XmDataGridEditFailedCallbackStruct *cb =
        (XmDataGridEditFailedCallbackStruct *)call;
    (void)w;
    (void)client;
    if (cb && cb->error) {
        ++fail_events;
        snprintf(last_fail_error, sizeof(last_fail_error), "%s", cb->error);
    }
}

static XtPointer virt_row_id(Widget w, Cardinal row_index, XtPointer client_data) {
    VirtualCtx *ctx = (VirtualCtx *)client_data;
    Cardinal logical;
    (void)w;
    ++ctx->row_id_calls;
    if (row_index >= ctx->row_count)
        return NULL;
    logical = ctx->reversed ? (ctx->row_count - 1u - row_index) : row_index;
    return ROW_ID(logical);
}

static Boolean virt_find_index(Widget w, XtPointer row_id,
                               Cardinal *row_index_return,
                               XtPointer client_data) {
    VirtualCtx *ctx = (VirtualCtx *)client_data;
    uintptr_t raw = (uintptr_t)row_id;
    Cardinal logical;
    (void)w;
    ++ctx->find_index_calls;
    if (raw < 1000u)
        return False;
    logical = (Cardinal)(raw - 1000u);
    if (logical >= ctx->row_count)
        return False;
    *row_index_return = ctx->reversed ? (ctx->row_count - 1u - logical) : logical;
    return True;
}

static Boolean virt_cell_text(Widget w, Cardinal row_index,
                              Cardinal col_index, char *buf, size_t buf_size,
                              XtPointer client_data) {
    VirtualCtx *ctx = (VirtualCtx *)client_data;
    Cardinal logical;
    ++ctx->cell_text_calls;
    if (ctx->test_reentrancy) {
        XmDataGridColumn dummy_col = {COL_ID(0), "X", False, 80};
        XmDataGridVirtualProvider dummy_p = {virt_row_id, NULL, virt_cell_text, NULL, ctx, NULL};
        Boolean r1 = XmDataGridSetVirtualModel(w, &dummy_col, 1, 1, &dummy_p);
        Boolean r2 = XmDataGridSetModel(w, &dummy_col, 1, NULL, 0);
        Boolean r3 = XmDataGridSetVirtualRowCount(w, 5);
        ctx->reentrant_rejected = (!r1 && !r2 && !r3);
        ctx->test_reentrancy = False;
    }
    if (row_index >= ctx->row_count)
        return False;
    logical = ctx->reversed ? (ctx->row_count - 1u - row_index) : row_index;
    if (ctx->has_override && logical == ctx->edited_row && col_index == ctx->edited_col) {
        snprintf(buf, buf_size, "%s", ctx->edited_value);
        return True;
    }
    snprintf(buf, buf_size, "R%uC%u", logical, col_index);
    return True;
}

static Boolean virt_commit(Widget w, Cardinal row_index, Cardinal col_index,
                           XtPointer row_id, XtPointer col_id,
                           const char *new_text, XtPointer client_data) {
    VirtualCtx *ctx = (VirtualCtx *)client_data;
    Cardinal logical;
    (void)row_id;
    (void)col_id;
    ++ctx->commit_calls;
    if (ctx->reject_commit) {
        if (ctx->reject_custom_error)
            XmDataGridSetEditError(w, ctx->reject_custom_error);
        return False;
    }
    logical = ctx->reversed ? (ctx->row_count - 1u - row_index) : row_index;
    ctx->edited_row = logical;
    ctx->edited_col = col_index;
    snprintf(ctx->edited_value, sizeof(ctx->edited_value), "%s", new_text ? new_text : "");
    ctx->has_override = True;
    return True;
}

static void virt_destroy(XtPointer client_data) {
    VirtualCtx *ctx = (VirtualCtx *)client_data;
    if (ctx)
        ++ctx->destroy_calls;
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

static void send_click(Widget widget, int x, int y, unsigned int button) {
    XEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.xbutton.type = ButtonPress;
    ev.xbutton.display = XtDisplay(widget);
    ev.xbutton.window = XtWindow(widget);
    ev.xbutton.x = x;
    ev.xbutton.y = y;
    ev.xbutton.button = button;
    XtDispatchEvent(&ev);
}

/* Synchronous destroy-inside-provider fixtures */
typedef struct {
    int mode; /* 1=destroy in get_cell_text, 2=destroy in find_row_index, 3=destroy in commit_cell */
    unsigned destroy_calls;
    Boolean armed;
} TeardownCtx;

static void td_destroy(XtPointer client_data) {
    TeardownCtx *tc = (TeardownCtx *)client_data;
    ++tc->destroy_calls;
}

static XtPointer td_row_id(Widget w, Cardinal row_index, XtPointer client_data) {
    (void)w;
    (void)client_data;
    return ROW_ID(row_index);
}

static Boolean td_find_index(Widget w, XtPointer row_id,
                             Cardinal *row_index_return,
                             XtPointer client_data) {
    TeardownCtx *tc = (TeardownCtx *)client_data;
    (void)row_id;
    (void)row_index_return;
    if (tc->mode == 2 && tc->armed) {
        tc->armed = False;
        XtDestroyWidget(w);
        return False;
    }
    return False;
}

static Boolean td_cell_text(Widget w, Cardinal row_index, Cardinal col_index,
                            char *buf, size_t buf_size, XtPointer client_data) {
    TeardownCtx *tc = (TeardownCtx *)client_data;
    (void)row_index;
    (void)col_index;
    if (tc->mode == 1 && tc->armed) {
        tc->armed = False;
        XtDestroyWidget(w);
        return False;
    }
    snprintf(buf, buf_size, "ok");
    return True;
}

static Boolean td_commit(Widget w, Cardinal row_index, Cardinal col_index,
                         XtPointer row_id, XtPointer col_id,
                         const char *new_text, XtPointer client_data) {
    TeardownCtx *tc = (TeardownCtx *)client_data;
    (void)row_index;
    (void)col_index;
    (void)row_id;
    (void)col_id;
    (void)new_text;
    if (tc->mode == 3 && tc->armed) {
        tc->armed = False;
        XtDestroyWidget(w);
        return True;
    }
    return True;
}

static void destroy_on_commit_cb(Widget w, XtPointer client, XtPointer call) {
    (void)client;
    (void)call;
    XtDestroyWidget(w);
}

static Boolean cancel_in_commit(Widget w, Cardinal row_index, Cardinal col_index,
                                XtPointer row_id, XtPointer col_id,
                                const char *new_text, XtPointer client_data) {
    (void)row_index; (void)col_index; (void)row_id; (void)col_id; (void)new_text;
    (void)client_data;
    XmDataGridCancelEdit(w);
    return False;
}

int main(int argc, char **argv) {
    XtAppContext app;
    Widget shell, board, grid, btn;
    XmDataGridColumn cols[8];
    const char *col_titles[8] = {"ID", "Name", "Type", "State",
                                 "Owner", "Size", "Stamp", "Notes"};
    XmDataGridColumn dup_cols[2] = {
        {COL_ID(0), "A", True, 80},
        {COL_ID(0), "B", True, 80},
    };
    const char *static_vals[] = {"s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7"};
    XmDataGridRow static_rows[1] = {{ROW_ID(0), static_vals}};
    VirtualCtx ctx = {0};
    VirtualCtx ctx2 = {0};
    XmDataGridVirtualProvider prov, prov_no_finder, prov_no_commit, bad_prov;
    Cardinal sr = 0, sc = 0;
    XtPointer rid = NULL, cid = NULL;
    XmAccessibility *acc;
    XmAccessibleId aid;
    XmAccessibleInfo info;

    for (Cardinal c = 0; c < 8; ++c) {
        cols[c].id = COL_ID(c);
        cols[c].title = col_titles[c];
        cols[c].editable = (c == 1 || c == 7) ? True : False;
        cols[c].width = 80;
    }

    shell = XtVaAppInitialize(&app, "DataGridVirtualTest", NULL, 0, &argc, argv,
                              NULL, XmNwidth, 700, XmNheight, 260, NULL);
    board = XmCreateBulletinBoard(shell, (char *)"board", NULL, 0);
    XtManageChild(board);
    btn = XmCreatePushButton(board, (char *)"btn", NULL, 0);
    XtManageChild(btn);

    grid = XmCreateDataGrid(board, (char *)"grid", NULL, 0);
    XtVaSetValues(grid, XmNwidth, 640, XmNheight, 156,
                  XmNdataGridHeaderHeight, 24, XmNdataGridRowHeight, 22, NULL);
    XtAddCallback(grid, XmNdataGridSelectionCallback, on_select, NULL);
    XtAddCallback(grid, XmNdataGridSortCallback, on_sort, NULL);
    XtAddCallback(grid, XmNdataGridEditCommittedCallback, on_commit, NULL);
    XtAddCallback(grid, XmNdataGridEditFailedCallback, on_fail, NULL);
    XtManageChild(grid);

    /* 1. Null and wrong-class guards */
    CHECK(!XmDataGridSetVirtualModel(NULL, cols, 8, 10, NULL));
    CHECK(!XmDataGridSetVirtualModel(btn, cols, 8, 10, NULL));
    CHECK(!XmDataGridIsVirtual(NULL));
    CHECK(!XmDataGridIsVirtual(btn));
    CHECK(!XmDataGridSetVirtualRowCount(NULL, 10));
    CHECK(!XmDataGridSetVirtualRowCount(btn, 10));
    XmDataGridInvalidateRows(NULL, 0, 10);
    XmDataGridInvalidateRows(btn, 0, 10);
    CHECK(!XmDataGridSetSelectedIndices(NULL, 0, 0, False));
    CHECK(!XmDataGridSetSelectedIndices(btn, 0, 0, False));
    CHECK(!XmDataGridGetSelectedIndices(NULL, &sr, &sc));
    CHECK(!XmDataGridGetSelectedIndices(btn, &sr, &sc));

    /* 2. Static copied model stays non-virtual and SetVirtualRowCount refuses it */
    CHECK(XmDataGridSetModel(grid, cols, 8, static_rows, 1));
    CHECK(!XmDataGridIsVirtual(grid));
    CHECK(!XmDataGridSetVirtualRowCount(grid, 5));
    CHECK(XmDataGridGetRowCount(grid) == 1);

    /* 3. Validation rejections keep existing static model intact */
    prov = (XmDataGridVirtualProvider){
        virt_row_id, virt_find_index, virt_cell_text, virt_commit, &ctx, virt_destroy
    };
    memset(&bad_prov, 0, sizeof(bad_prov));
    CHECK(!XmDataGridSetVirtualModel(grid, cols, 8, 10, NULL));
    CHECK(!XmDataGridSetVirtualModel(grid, cols, 8, 10, &bad_prov));
    bad_prov.get_row_id = virt_row_id;
    CHECK(!XmDataGridSetVirtualModel(grid, cols, 8, 10, &bad_prov));
    CHECK(!XmDataGridSetVirtualModel(grid, cols, 8,
                                     XmDATA_GRID_MAX_VIRTUAL_ROWS + 1u, &prov));
    CHECK(!XmDataGridSetVirtualModel(grid, dup_cols, 2, 10, &prov));
    CHECK(!XmDataGridIsVirtual(grid) && XmDataGridGetRowCount(grid) == 1);
    CHECK(ctx.destroy_calls == 0);

    /* 4. Empty virtual dataset (0 rows) */
    ctx.row_count = 0;
    CHECK(XmDataGridSetVirtualModel(grid, cols, 8, 0, &prov));
    CHECK(XmDataGridIsVirtual(grid));
    CHECK(XmDataGridGetRowCount(grid) == 0 && XmDataGridGetColumnCount(grid) == 8);
    CHECK(!XmDataGridSetSelectedIndices(grid, 0, 0, False));

    XtRealizeWidget(shell);
    pump_events(app, XtDisplay(shell));
    send_key(grid, XK_Home);
    send_key(grid, XK_End);
    CHECK(!XmDataGridGetSelectedIndices(grid, &sr, &sc));

    /* 5. One-million-row virtual dataset + viewport-only query bound */
    ctx.row_count = 1000000u;
    ctx.cell_text_calls = 0;
    CHECK(XmDataGridSetVirtualRowCount(grid, 1000000u));
    CHECK(XmDataGridGetRowCount(grid) == 1000000u);
    pump_events(app, XtDisplay(shell));
    /* Viewport is 6 rows x 8 cols = 48 cells per paint; must be orders of magnitude below 8,000,000 */
    CHECK(ctx.cell_text_calls > 0 && ctx.cell_text_calls < 600u);

    /* 6. Scrolling & keyboard navigation across 1,000,000 rows */
    CHECK(XmDataGridSetTopRow(grid, 999999u));
    CHECK(XmDataGridGetTopRow(grid) == 1000000u - 6u);
    send_key(grid, XK_Home);
    CHECK(XmDataGridGetSelectedIndices(grid, &sr, &sc) && sr == 0 && sc == 0);
    CHECK(XmDataGridGetTopRow(grid) == 0);
    send_key(grid, XK_End);
    CHECK(XmDataGridGetSelectedIndices(grid, &sr, &sc) && sr == 999999u && sc == 0);
    CHECK(XmDataGridGetTopRow(grid) == 1000000u - 6u);
    send_key(grid, XK_Up);
    CHECK(XmDataGridGetSelectedIndices(grid, &sr, &sc) && sr == 999998u);
    send_key(grid, XK_Page_Up);
    CHECK(XmDataGridGetTopRow(grid) == 1000000u - 12u);
    send_key(grid, XK_Page_Down);
    CHECK(XmDataGridGetTopRow(grid) == 1000000u - 6u);
    /* Wheel up and down */
    send_click(grid, 40, 50, Button4);
    CHECK(XmDataGridGetTopRow(grid) == 1000000u - 9u);
    send_click(grid, 40, 50, Button5);
    CHECK(XmDataGridGetTopRow(grid) == 1000000u - 6u);

    /* 7. Selection by index & by ID (with find_row_index) + duplicate suppression */
    sel_events = 0;
    CHECK(XmDataGridSetSelectedIndices(grid, 500000u, 1u, True));
    CHECK(sel_events == 1 && last_sel_row == 500000u && last_sel_col == 1u);
    CHECK(last_sel_row_id == ROW_ID(500000u));
    CHECK(XmDataGridSetSelectedIndices(grid, 500000u, 1u, True));
    CHECK(sel_events == 1); /* duplicate suppressed */
    CHECK(XmDataGridGetSelectedIndices(grid, &sr, &sc) && sr == 500000u && sc == 1u);
    CHECK(XmDataGridGetSelectedCell(grid, &rid, &cid) &&
          rid == ROW_ID(500000u) && cid == COL_ID(1u));
    /* Top row auto-scrolled so 500000 is visible */
    CHECK(XmDataGridGetTopRow(grid) <= 500000u &&
          500000u < XmDataGridGetTopRow(grid) + 6u);

    ctx.find_index_calls = 0;
    CHECK(XmDataGridSetSelectedCell(grid, ROW_ID(750000u), COL_ID(2u), True));
    CHECK(ctx.find_index_calls == 1);
    CHECK(XmDataGridGetSelectedIndices(grid, &sr, &sc) && sr == 750000u && sc == 2u);

    /* Pointer click on visible body cell + column header sort + RTL hit-testing */
    CHECK(XmDataGridSetTopRow(grid, 200u));
    sel_events = 0;
    send_click(grid, 100, 24 + 22 + 5, Button1); /* col 1, row top+1 = 201 */
    CHECK(sel_events == 1 && last_sel_row == 201u && last_sel_col == 1u);
    sort_events = 0;
    send_click(grid, 180, 10, Button1); /* header col 2 */
    CHECK(sort_events == 1 && last_sort_col == COL_ID(2u));
    ctx.reversed = True;
    XmDataGridInvalidateRows(grid, 200u, 10u);
    CHECK(XmDataGridGetSelectedCell(grid, &rid, &cid) &&
          rid == ROW_ID(1000000u - 1u - 201u));
    ctx.reversed = False;

    /* RTL mode: column 0 is on the far right (x in [560..640)) */
    XtVaSetValues(grid, XmNdataGridRtl, True, NULL);
    sel_events = 0;
    send_click(grid, 600, 24 + 5, Button1); /* visual rightmost = logical col 0, row 200 */
    CHECK(sel_events == 1 && last_sel_row == 200u && last_sel_col == 0u);
    XtVaSetValues(grid, XmNdataGridRtl, False, NULL);

    /* 8. Accessibility metadata on 1,000,000-row virtual grid */
    CHECK(XmDataGridSetSelectedIndices(grid, 500000u, 1u, False));
    acc = XmAccessibilityCreate(shell, "DataGridVirtualTest");
    CHECK(acc != NULL);
    aid = XmAccessibilityWidget(acc, grid);
    CHECK(aid != XmACCESSIBLE_NONE);
    CHECK(XmAccessibilityQuery(acc, aid, &info));
    CHECK(info.role == XmACCESSIBLE_TABLE && info.rows == 1000000u &&
          info.columns == 8u && info.has_selection && info.current_value == 500000u);
    XmAccessibleInfoClear(&info);
    XmAccessibilityDestroy(acc);

    /* 9. Reentrancy guard inside get_cell_text + off-screen vs on-screen InvalidateRows */
    pump_events(app, XtDisplay(shell));
    ctx.test_reentrancy = True;
    ctx.cell_text_calls = 0;
    /* Off-screen invalidation (row 0 while top_row near 500000) does not paint */
    XmDataGridInvalidateRows(grid, 0, 5);
    pump_events(app, XtDisplay(shell));
    CHECK(ctx.cell_text_calls == 0);
    /* On-screen invalidation triggers repaint and runs reentrancy check */
    XmDataGridInvalidateRows(grid, 500000u, 1u);
    pump_events(app, XtDisplay(shell));
    CHECK(ctx.cell_text_calls > 0 && ctx.cell_text_calls < 300u);
    CHECK(ctx.reentrant_rejected);

    /* 10. Virtual editing: non-editable rejection, accept, reject (custom + default), SetEditError */
    CHECK(XmDataGridSetSelectedIndices(grid, 500000u, 0u, False)); /* col 0 non-editable */
    CHECK(!XmDataGridBeginEdit(grid));
    CHECK(XmDataGridSetSelectedIndices(grid, 500000u, 1u, False)); /* col 1 editable */
    CHECK(XmDataGridBeginEdit(grid));
    CHECK(XmDataGridIsEditing(grid));
    CHECK(XmDataGridSetEditText(grid, "Updated500k"));
    commit_events = 0;
    CHECK(XmDataGridCommitEdit(grid, True));
    CHECK(!XmDataGridIsEditing(grid));
    CHECK(ctx.commit_calls == 1 && commit_events == 1);
    CHECK(strcmp(last_commit_text, "Updated500k") == 0);
    CHECK(ctx.has_override && ctx.edited_row == 500000u &&
          strcmp(ctx.edited_value, "Updated500k") == 0);

    /* Provider rejects edit with custom error */
    CHECK(XmDataGridBeginEdit(grid));
    CHECK(XmDataGridSetEditText(grid, "BadValue"));
    ctx.reject_commit = True;
    ctx.reject_custom_error = "Value must start with OK";
    fail_events = 0;
    CHECK(!XmDataGridCommitEdit(grid, True));
    CHECK(XmDataGridIsEditing(grid) && fail_events == 1);
    CHECK(strcmp(last_fail_error, "Value must start with OK") == 0);
    XmDataGridCancelEdit(grid);

    /* Provider rejects edit with default error */
    CHECK(XmDataGridBeginEdit(grid));
    CHECK(XmDataGridSetEditText(grid, "BadValue2"));
    ctx.reject_custom_error = NULL;
    fail_events = 0;
    CHECK(!XmDataGridCommitEdit(grid, True));
    CHECK(XmDataGridIsEditing(grid) && fail_events == 1);
    CHECK(strstr(last_fail_error, "rejected") != NULL);
    XmDataGridCancelEdit(grid);
    ctx.reject_commit = False;

    /* Explicit SetEditError fails before calling commit_cell */
    unsigned commits_before = ctx.commit_calls;
    CHECK(XmDataGridBeginEdit(grid));
    CHECK(XmDataGridSetEditError(grid, "Client validation error"));
    fail_events = 0;
    CHECK(!XmDataGridCommitEdit(grid, True));
    CHECK(ctx.commit_calls == commits_before && fail_events == 1);
    CHECK(strcmp(last_fail_error, "Client validation error") == 0);

    /* 11. Dynamic row-count shrinking cancels out-of-range edit & clears out-of-range selection */
    CHECK(XmDataGridIsEditing(grid));
    CHECK(XmDataGridSetVirtualRowCount(grid, 100u));
    ctx.row_count = 100u;
    CHECK(!XmDataGridIsEditing(grid));
    CHECK(!XmDataGridGetSelectedIndices(grid, &sr, &sc));
    CHECK(XmDataGridGetTopRow(grid) <= 100u - 6u);

    /* 12. Provider without find_row_index (viewport fallback) & without commit_cell (callback-only) */
    ctx2.row_count = 50000u;
    prov_no_finder = (XmDataGridVirtualProvider){
        virt_row_id, NULL, virt_cell_text, NULL, &ctx2, virt_destroy
    };
    CHECK(XmDataGridSetVirtualModel(grid, cols, 8, 50000u, &prov_no_finder));
    CHECK(ctx.destroy_calls == 1);
    CHECK(XmDataGridSetTopRow(grid, 1000u));
    /* Row 1002 is inside viewport -> SetSelectedCell finds it without scanning 50,000 rows */
    ctx2.row_id_calls = 0;
    CHECK(XmDataGridSetSelectedCell(grid, ROW_ID(1002u), COL_ID(1u), False));
    CHECK(ctx2.row_id_calls <= 16u);
    CHECK(XmDataGridGetSelectedIndices(grid, &sr, &sc) && sr == 1002u && sc == 1u);
    /* Row 49000 is off-screen -> rejected without scanning 50,000 rows */
    ctx2.row_id_calls = 0;
    CHECK(!XmDataGridSetSelectedCell(grid, ROW_ID(49000u), COL_ID(1u), False));
    CHECK(ctx2.row_id_calls <= 16u);
    /* Callback-only commit when commit_cell == NULL */
    commit_events = 0;
    CHECK(XmDataGridBeginEdit(grid));
    CHECK(XmDataGridSetEditText(grid, "CbOnly"));
    CHECK(XmDataGridCommitEdit(grid, True));
    CHECK(commit_events == 1 && strcmp(last_commit_text, "CbOnly") == 0);

    /* Switch back to static model -> invokes ctx2 destroy_client_data */
    CHECK(XmDataGridSetModel(grid, cols, 8, static_rows, 1));
    CHECK(!XmDataGridIsVirtual(grid));
    CHECK(ctx2.destroy_calls == 1);

    /* 13. Teardown-inside-provider & callback safety (ASan/UBSan) */
    {
        /* (a) Destroy inside get_cell_text during BeginEdit */
        TeardownCtx tc1 = {1, 0, False};
        XmDataGridVirtualProvider tp1 = {td_row_id, td_find_index, td_cell_text, td_commit, &tc1, td_destroy};
        Widget g1 = XmCreateDataGrid(board, (char *)"dg_d1", NULL, 0);
        XtVaSetValues(g1, XmNwidth, 320, XmNheight, 120, NULL);
        XtManageChild(g1);
        CHECK(XmDataGridSetVirtualModel(g1, cols, 2, 100, &tp1));
        CHECK(XmDataGridSetSelectedIndices(g1, 0, 1, False));
        tc1.armed = True;
        CHECK(!XmDataGridBeginEdit(g1));
        CHECK(tc1.destroy_calls == 1);

        /* (b) Destroy inside get_cell_text during BufferedRedisplay */
        TeardownCtx tc2 = {1, 0, False};
        XmDataGridVirtualProvider tp2 = {td_row_id, td_find_index, td_cell_text, td_commit, &tc2, td_destroy};
        Widget g2 = XmCreateDataGrid(board, (char *)"dg_d2", NULL, 0);
        XtVaSetValues(g2, XmNwidth, 320, XmNheight, 120, NULL);
        XtManageChild(g2);
        CHECK(XmDataGridSetVirtualModel(g2, cols, 2, 100, &tp2));
        pump_events(app, XtDisplay(shell));
        tc2.armed = True;
        XmDataGridInvalidateRows(g2, 0, 10);
        pump_events(app, XtDisplay(shell));
        CHECK(tc2.destroy_calls == 1);

        /* (c) Destroy inside find_row_index during SetSelectedCell */
        TeardownCtx tc3 = {2, 0, True};
        XmDataGridVirtualProvider tp3 = {td_row_id, td_find_index, td_cell_text, td_commit, &tc3, td_destroy};
        Widget g3 = XmCreateDataGrid(board, (char *)"dg_d3", NULL, 0);
        XtVaSetValues(g3, XmNwidth, 320, XmNheight, 120, NULL);
        XtManageChild(g3);
        CHECK(XmDataGridSetVirtualModel(g3, cols, 2, 100, &tp3));
        CHECK(!XmDataGridSetSelectedCell(g3, ROW_ID(5), COL_ID(0), False));
        CHECK(tc3.destroy_calls == 1);

        /* (d) Destroy inside commit_cell during CommitEdit */
        TeardownCtx tc4 = {3, 0, True};
        XmDataGridVirtualProvider tp4 = {td_row_id, td_find_index, td_cell_text, td_commit, &tc4, td_destroy};
        Widget g4 = XmCreateDataGrid(board, (char *)"dg_d4", NULL, 0);
        XtVaSetValues(g4, XmNwidth, 320, XmNheight, 120, NULL);
        XtManageChild(g4);
        CHECK(XmDataGridSetVirtualModel(g4, cols, 2, 100, &tp4));
        CHECK(XmDataGridSetSelectedIndices(g4, 0, 1, False));
        CHECK(XmDataGridBeginEdit(g4));
        CHECK(XmDataGridSetEditText(g4, "boom"));
        CHECK(!XmDataGridCommitEdit(g4, True));
        CHECK(tc4.destroy_calls == 1);

        /* (e) Destroy inside XmNdataGridEditCommittedCallback */
        TeardownCtx tc5 = {0, 0, False};
        prov_no_commit = (XmDataGridVirtualProvider){td_row_id, NULL, td_cell_text, NULL, &tc5, td_destroy};
        Widget g5 = XmCreateDataGrid(board, (char *)"dg_d5", NULL, 0);
        XtVaSetValues(g5, XmNwidth, 320, XmNheight, 120, NULL);
        XtAddCallback(g5, XmNdataGridEditCommittedCallback, destroy_on_commit_cb, NULL);
        XtManageChild(g5);
        CHECK(XmDataGridSetVirtualModel(g5, cols, 2, 100, &prov_no_commit));
        CHECK(XmDataGridSetSelectedIndices(g5, 0, 1, False));
        CHECK(XmDataGridBeginEdit(g5));
        CHECK(XmDataGridSetEditText(g5, "gone"));
        CHECK(XmDataGridCommitEdit(g5, True));
        CHECK(tc5.destroy_calls == 1);
    }

    /* 14. Exact 10,000,000-row virtual boundary with large row height,
     * negative-x pointer click guard, and CancelEdit inside commit_cell. */
    {
        XmDataGridVirtualProvider pmax = {
            virt_row_id, virt_find_index, virt_cell_text, cancel_in_commit, &ctx, NULL
        };
        ctx.row_count = XmDATA_GRID_MAX_VIRTUAL_ROWS;
        Cardinal vis_rows = 0;
        CHECK(XmDataGridSetVirtualModel(grid, cols, 8, XmDATA_GRID_MAX_VIRTUAL_ROWS, &pmax));
        XtVaSetValues(grid, XmNdataGridRowHeight, 250, XmNheight, 524, NULL);
        pump_events(app, XtDisplay(shell));
        XtVaGetValues(grid, XmNdataGridVisibleRows, &vis_rows, NULL);
        CHECK(vis_rows == 2u);
        CHECK(XmDataGridGetRowCount(grid) == (Cardinal)XmDATA_GRID_MAX_VIRTUAL_ROWS);
        CHECK(XmDataGridSetTopRow(grid, XmDATA_GRID_MAX_VIRTUAL_ROWS));
        CHECK(XmDataGridGetTopRow(grid) == (Cardinal)XmDATA_GRID_MAX_VIRTUAL_ROWS - vis_rows);
        send_key(grid, XK_End);
        CHECK(XmDataGridGetSelectedIndices(grid, &sr, &sc) &&
              sr == (Cardinal)XmDATA_GRID_MAX_VIRTUAL_ROWS - 1u);

        /* Negative x click must not select column 0 or emit spurious sort */
        sort_events = 0;
        send_click(grid, -10, 10, Button1);
        CHECK(sort_events == 0);
        sel_events = 0;
        CHECK(XmDataGridSetSelectedIndices(grid, 0, 1, False));
        send_click(grid, -10, 40, Button1);
        CHECK(sel_events == 0 && XmDataGridGetSelectedIndices(grid, &sr, &sc) &&
              sr == 0 && sc == 1);

        /* commit_cell calling XmDataGridCancelEdit must not emit EditFailed */
        fail_events = 0;
        commit_events = 0;
        CHECK(XmDataGridBeginEdit(grid));
        CHECK(XmDataGridSetEditText(grid, "canceled"));
        CHECK(!XmDataGridCommitEdit(grid, True));
        CHECK(!XmDataGridIsEditing(grid));
        CHECK(fail_events == 0 && commit_events == 0);
    }

    XtDestroyWidget(shell);
    printf("PASS data-grid-virtual: %u checks\n", checks);
    return EXIT_SUCCESS;
}
