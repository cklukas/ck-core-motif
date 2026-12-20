#ifdef HAVE_CONFIG_H
#include <config.h>
#endif
#include "PaintI.h"
#include <X11/IntrinsicP.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <Xm/DataGridP.h>
#include <Xm/XmP.h>
#include "PrimitiveI.h"
#include "XmI.h"

static void Initialize(Widget, Widget, ArgList, Cardinal *);
static void BufferedRedisplay(Widget, XEvent *, Region);
static Boolean BufferedSetValues(Widget, Widget, Widget, ArgList, Cardinal *);
static void Destroy(Widget);
static void Resize(Widget);
static XtGeometryResult QueryGeometry(Widget, XtWidgetGeometry *,
                                      XtWidgetGeometry *);
static void Events(Widget, XtPointer, XEvent *, Boolean *);

static Position bounded_position(long long value) {
    if (value < SHRT_MIN) return (Position)SHRT_MIN;
    if (value > SHRT_MAX) return (Position)SHRT_MAX;
    return (Position)value;
}

typedef struct DataGridScrollState {
    Widget widget;
    int pixel_y;
    int pixel_x;
    Boolean virtual_active;
    Boolean in_provider;
    XmDataGridVirtualProvider provider;
    struct DataGridScrollState *next;
} DataGridScrollState;

static DataGridScrollState *g_dg_scroll_states = NULL;

static DataGridScrollState *dg_scroll_state(Widget w, Boolean create) {
    DataGridScrollState *st;
    for (st = g_dg_scroll_states; st; st = st->next) {
        if (st->widget == w) return st;
    }
    if (!create || !w) return NULL;
    st = (DataGridScrollState *)XtCalloc(1, sizeof(*st));
    if (!st) return NULL;
    st->widget = w;
    st->next = g_dg_scroll_states;
    g_dg_scroll_states = st;
    return st;
}

static void dg_mark_destroyed(Widget w, XtPointer client, XtPointer call) {
    (void)w;
    (void)call;
    *(Boolean *)client = True;
}

static Boolean dg_is_virtual(XmDataGridWidget grid) {
    DataGridScrollState *st;
    Boolean active;
    _XmProcessLock();
    st = dg_scroll_state((Widget)grid, False);
    active = st != NULL && st->virtual_active;
    _XmProcessUnlock();
    return active;
}

static Cardinal dg_effective_max_rows(XmDataGridWidget grid) {
    return dg_is_virtual(grid) ? XmDATA_GRID_MAX_VIRTUAL_ROWS : XmDATA_GRID_MAX_ROWS;
}

static void dg_detach_virtual(Widget w, void (**destroy_out)(XtPointer),
                              XtPointer *client_out) {
    DataGridScrollState *st;
    if (destroy_out) *destroy_out = NULL;
    if (client_out) *client_out = NULL;
    _XmProcessLock();
    st = dg_scroll_state(w, False);
    if (st) {
        if (st->virtual_active) {
            if (destroy_out) *destroy_out = st->provider.destroy_client_data;
            if (client_out) *client_out = st->provider.client_data;
            st->virtual_active = False;
            st->in_provider = False;
            memset(&st->provider, 0, sizeof(st->provider));
        }
        st->pixel_x = 0;
        st->pixel_y = 0;
    }
    _XmProcessUnlock();
}

static XtPointer dg_row_id_at(XmDataGridWidget grid, Cardinal row_index,
                              Boolean *destroyed_out) {
    DataGridScrollState *st;
    XmDataGridVirtualProvider prov;
    Boolean active = False;
    Boolean destroyed = False;
    XtPointer id = NULL;

    if (destroyed_out) *destroyed_out = False;
    if (!grid || grid->core.being_destroyed ||
        row_index >= grid->data_grid.row_count)
        return NULL;
    _XmProcessLock();
    st = dg_scroll_state((Widget)grid, False);
    if (st && st->virtual_active) {
        if (st->in_provider) {
            _XmProcessUnlock();
            return NULL;
        }
        active = True;
        st->in_provider = True;
        prov = st->provider;
    }
    _XmProcessUnlock();

    if (!active)
        return grid->data_grid.rows ? grid->data_grid.rows[row_index].id : NULL;

    if (!prov.get_row_id) {
        _XmProcessLock();
        st = dg_scroll_state((Widget)grid, False);
        if (st) st->in_provider = False;
        _XmProcessUnlock();
        return NULL;
    }
    XtAddCallback((Widget)grid, XmNdestroyCallback, dg_mark_destroyed, &destroyed);
    id = prov.get_row_id((Widget)grid, row_index, prov.client_data);
    if (destroyed) {
        if (destroyed_out) *destroyed_out = True;
        return NULL;
    }
    XtRemoveCallback((Widget)grid, XmNdestroyCallback, dg_mark_destroyed, &destroyed);
    _XmProcessLock();
    st = dg_scroll_state((Widget)grid, False);
    if (st) st->in_provider = False;
    _XmProcessUnlock();
    return grid->core.being_destroyed ? NULL : id;
}

static Boolean dg_cell_text_at(XmDataGridWidget grid, Cardinal row_index,
                               Cardinal col_index, char *buf, size_t buf_size,
                               Boolean *destroyed_out) {
    DataGridScrollState *st;
    XmDataGridVirtualProvider prov;
    Boolean active = False;
    Boolean destroyed = False;
    Boolean ok = False;

    if (destroyed_out) *destroyed_out = False;
    if (!buf || buf_size == 0)
        return False;
    buf[0] = '\0';
    if (!grid || grid->core.being_destroyed ||
        row_index >= grid->data_grid.row_count ||
        col_index >= grid->data_grid.column_count)
        return False;
    _XmProcessLock();
    st = dg_scroll_state((Widget)grid, False);
    if (st && st->virtual_active) {
        if (st->in_provider) {
            _XmProcessUnlock();
            return False;
        }
        active = True;
        st->in_provider = True;
        prov = st->provider;
    }
    _XmProcessUnlock();

    if (!active) {
        const char *val = (grid->data_grid.rows &&
                           grid->data_grid.rows[row_index].values)
                              ? grid->data_grid.rows[row_index].values[col_index]
                              : "";
        snprintf(buf, buf_size, "%s", val ? val : "");
        return True;
    }
    if (!prov.get_cell_text) {
        _XmProcessLock();
        st = dg_scroll_state((Widget)grid, False);
        if (st) st->in_provider = False;
        _XmProcessUnlock();
        return False;
    }
    XtAddCallback((Widget)grid, XmNdestroyCallback, dg_mark_destroyed, &destroyed);
    ok = prov.get_cell_text((Widget)grid, row_index, col_index, buf, buf_size,
                            prov.client_data);
    buf[buf_size - 1] = '\0';
    if (destroyed) {
        if (destroyed_out) *destroyed_out = True;
        return False;
    }
    XtRemoveCallback((Widget)grid, XmNdestroyCallback, dg_mark_destroyed, &destroyed);
    _XmProcessLock();
    st = dg_scroll_state((Widget)grid, False);
    if (st) st->in_provider = False;
    _XmProcessUnlock();
    return !grid->core.being_destroyed && ok;
}

static void dg_get_subpixel_offsets(XmDataGridWidget grid, int *out_x, int *out_y) {
    DataGridScrollState *st;
    _XmProcessLock();
    st = dg_scroll_state((Widget)grid, False);
    *out_x = st ? st->pixel_x : 0;
    *out_y = st ? st->pixel_y : 0;
    _XmProcessUnlock();
}

static void dg_reset_subpixel_y(XmDataGridWidget grid) {
    DataGridScrollState *st;
    _XmProcessLock();
    st = dg_scroll_state((Widget)grid, False);
    if (st) st->pixel_y = 0;
    _XmProcessUnlock();
}

static void dg_free_scroll_state(Widget w) {
    DataGridScrollState **pp;
    DataGridScrollState *dead = NULL;
    void (*destroy_cb)(XtPointer) = NULL;
    XtPointer client_data = NULL;
    _XmProcessLock();
    for (pp = &g_dg_scroll_states; *pp; pp = &(*pp)->next) {
        if ((*pp)->widget == w) {
            dead = *pp;
            *pp = dead->next;
            break;
        }
    }
    _XmProcessUnlock();
    if (dead) {
        if (dead->virtual_active) {
            destroy_cb = dead->provider.destroy_client_data;
            client_data = dead->provider.client_data;
        }
        XtFree((char *)dead);
        if (destroy_cb)
            destroy_cb(client_data);
    }
}

#define Offset(field) XtOffsetOf(XmDataGridRec, field)
static void CheckSetRenderTable(Widget widget, int offset, XrmValue *value)
{
    XmDataGridWidget grid = (XmDataGridWidget)widget;
    (void)offset;
    if (grid->data_grid.check_set_render_table)
        value->addr = NULL;
    else {
        grid->data_grid.check_set_render_table = True;
        value->addr = (char *)&grid->data_grid.render_table;
    }
}
static XtResource resources[] = {
    {XmNdataGridHeaderHeight, XmCDataGridHeaderHeight, XmRVerticalDimension,
     sizeof(Dimension), Offset(data_grid.header_height), XmRImmediate,
     (XtPointer)24},
    {XmNdataGridRowHeight, XmCDataGridRowHeight, XmRVerticalDimension,
     sizeof(Dimension), Offset(data_grid.row_height), XmRImmediate,
     (XtPointer)22},
    {XmNdataGridVisibleRows, XmCDataGridVisibleRows, XmRCardinal,
     sizeof(Cardinal), Offset(data_grid.visible_rows), XmRImmediate,
     (XtPointer)0},
    {XmNdataGridTopRow, XmCDataGridTopRow, XmRCardinal, sizeof(Cardinal),
     Offset(data_grid.top_row), XmRImmediate, (XtPointer)0},
    {XmNdataGridRtl, XmCDataGridRtl, XmRBoolean, sizeof(Boolean),
     Offset(data_grid.rtl), XmRImmediate, (XtPointer)False},
    {XmNdataGridSelectionCallback, XmCDataGridSelectionCallback, XmRCallback,
     sizeof(XtCallbackList), Offset(data_grid.selection_callback), XmRPointer,
     (XtPointer)NULL},
    {XmNdataGridSortCallback, XmCDataGridSortCallback, XmRCallback,
     sizeof(XtCallbackList), Offset(data_grid.sort_callback), XmRPointer,
     (XtPointer)NULL},
    {XmNdataGridEditCommittedCallback, XmCDataGridEditCommittedCallback,
     XmRCallback, sizeof(XtCallbackList),
     Offset(data_grid.edit_committed_callback), XmRPointer, (XtPointer)NULL},
    {XmNdataGridEditFailedCallback, XmCDataGridEditFailedCallback,
     XmRCallback, sizeof(XtCallbackList),
     Offset(data_grid.edit_failed_callback), XmRPointer, (XtPointer)NULL},
    {XmNfontList, XmCFontList, XmRFontList, sizeof(XmFontList),
     Offset(data_grid.render_table), XmRCallProc, (XtPointer)CheckSetRenderTable},
    {XmNrenderTable, XmCRenderTable, XmRRenderTable, sizeof(XmFontList),
     Offset(data_grid.render_table), XmRCallProc, (XtPointer)CheckSetRenderTable},
    {XmNtraversalOn, XmCTraversalOn, XmRBoolean, sizeof(Boolean),
     Offset(primitive.traversal_on), XmRImmediate, (XtPointer)True},
    {XmNhighlightThickness, XmCHighlightThickness, XmRHorizontalDimension,
     sizeof(Dimension), Offset(primitive.highlight_thickness), XmRCallProc,
     (XtPointer)_XmSetThickness}
};

externaldef(xmdatagridclassrec) XmDataGridClassRec xmDataGridClassRec =
    {{(WidgetClass)&xmPrimitiveClassRec, "XmDataGrid", sizeof(XmDataGridRec),
      NULL, NULL, False, Initialize, NULL, XtInheritRealize, NULL, 0,
      resources, XtNumber(resources), NULLQUARK, True,
      XtExposeCompressMaximal, True, False, Destroy, Resize, BufferedRedisplay,
      BufferedSetValues, NULL, XtInheritSetValuesAlmost, NULL, NULL, XtVersion, NULL,
      (String)_XmPrimitiveTabFocusTranslations, QueryGeometry, NULL, NULL},
     {XmInheritBorderHighlight, XmInheritBorderUnhighlight,
      XtInheritTranslations, NULL, NULL, 0, NULL},
     {NULL}};

externaldef(xmdatagridwidgetclass) WidgetClass xmDataGridWidgetClass =
    (WidgetClass)&xmDataGridClassRec;

static int find_column(XmDataGridWidget grid, XtPointer id) {
    Cardinal k;
    for (k = 0; k < grid->data_grid.column_count; ++k)
        if (grid->data_grid.columns[k].id == id) return (int)k;
    return -1;
}

static int find_row(XmDataGridWidget grid, XtPointer id) {
    Cardinal k;
    if (!id) return -1;
    if (dg_is_virtual(grid)) {
        DataGridScrollState *st;
        XmDataGridVirtualProvider prov;
        Boolean destroyed = False;
        Cardinal found = 0;
        Boolean has_finder = False;

        _XmProcessLock();
        st = dg_scroll_state((Widget)grid, False);
        if (st && st->virtual_active && !st->in_provider && st->provider.find_row_index) {
            has_finder = True;
            st->in_provider = True;
            prov = st->provider;
        }
        _XmProcessUnlock();

        if (has_finder) {
            Boolean ok;
            XtAddCallback((Widget)grid, XmNdestroyCallback, dg_mark_destroyed, &destroyed);
            ok = prov.find_row_index((Widget)grid, id, &found, prov.client_data);
            if (destroyed) return -1;
            XtRemoveCallback((Widget)grid, XmNdestroyCallback, dg_mark_destroyed, &destroyed);
            _XmProcessLock();
            st = dg_scroll_state((Widget)grid, False);
            if (st) st->in_provider = False;
            _XmProcessUnlock();
            if (!grid->core.being_destroyed && ok &&
                found < grid->data_grid.row_count && found <= (Cardinal)INT_MAX)
                return (int)found;
            return -1;
        }

        /* Fallback without find_row_index: check current selection and active viewport. */
        if (grid->data_grid.selected_row >= 0 &&
            (Cardinal)grid->data_grid.selected_row < grid->data_grid.row_count) {
            XtPointer sel_id = dg_row_id_at(grid, (Cardinal)grid->data_grid.selected_row, &destroyed);
            if (destroyed) return -1;
            if (sel_id == id) return grid->data_grid.selected_row;
        }
        {
            Cardinal limit = grid->data_grid.visible_rows + 2;
            for (k = 0; k < limit && grid->data_grid.top_row + k < grid->data_grid.row_count; ++k) {
                Cardinal r = grid->data_grid.top_row + k;
                XtPointer rid = dg_row_id_at(grid, r, &destroyed);
                if (destroyed) return -1;
                if (rid == id && r <= (Cardinal)INT_MAX) return (int)r;
            }
        }
        return -1;
    }
    if (!grid->data_grid.rows) return -1;
    for (k = 0; k < grid->data_grid.row_count; ++k)
        if (grid->data_grid.rows[k].id == id) return (int)k;
    return -1;
}

static void free_model(XmDataGridWidget grid) {
    Cardinal row, column;
    if (grid->data_grid.rows) {
        for (row = 0; row < grid->data_grid.row_count; ++row) {
            if (grid->data_grid.rows[row].values) {
                for (column = 0; column < grid->data_grid.column_count; ++column)
                    XtFree(grid->data_grid.rows[row].values[column]);
                XtFree((char *)grid->data_grid.rows[row].values);
            }
        }
    }
    if (grid->data_grid.columns) {
        for (column = 0; column < grid->data_grid.column_count; ++column)
            XtFree(grid->data_grid.columns[column].title);
    }
    XtFree((char *)grid->data_grid.rows);
    XtFree((char *)grid->data_grid.columns);
    grid->data_grid.rows = NULL;
    grid->data_grid.columns = NULL;
    grid->data_grid.row_count = grid->data_grid.column_count = 0;
}

static Boolean duplicate_columns(const XmDataGridColumn *columns,
                                 Cardinal count, Cardinal index) {
    Cardinal k;
    (void)count;
    for (k = 0; k < index; ++k)
        if (columns[k].id == columns[index].id) return True;
    return False;
}

static Boolean duplicate_rows(const XmDataGridRow *rows, Cardinal count,
                              Cardinal index) {
    Cardinal k;
    (void)count;
    for (k = 0; k < index; ++k)
        if (rows[k].id == rows[index].id) return True;
    return False;
}

static Boolean copy_model(XmDataGridWidget grid,
                          const XmDataGridColumn *columns, Cardinal column_count,
                          const XmDataGridRow *rows, Cardinal row_count) {
    Cardinal row, column;
    XmDataGridColumnItem *new_columns = NULL;
    XmDataGridRowItem *new_rows = NULL;
    if (column_count > XmDATA_GRID_MAX_COLUMNS || row_count > XmDATA_GRID_MAX_ROWS)
        return False;
    if ((column_count && !columns) || (row_count && !rows)) return False;
    if (column_count) {
        new_columns = (XmDataGridColumnItem *)XtCalloc(column_count,
                                                       sizeof(*new_columns));
        if (!new_columns) return False;
    }
    for (column = 0; column < column_count; ++column) {
        if (!columns[column].id || !columns[column].title ||
            duplicate_columns(columns, column_count, column)) goto fail;
        new_columns[column].id = columns[column].id;
        new_columns[column].editable = columns[column].editable;
        new_columns[column].width = columns[column].width ? columns[column].width : 96;
        new_columns[column].title = XtNewString(columns[column].title);
        if (!new_columns[column].title) goto fail;
    }
    if (row_count) {
        new_rows = (XmDataGridRowItem *)XtCalloc(row_count,
                                                 sizeof(*new_rows));
        if (!new_rows) goto fail;
    }
    for (row = 0; row < row_count; ++row) {
        if (!rows[row].id || duplicate_rows(rows, row_count, row) ||
            (column_count && !rows[row].values)) goto fail;
        new_rows[row].id = rows[row].id;
        if (column_count) {
            new_rows[row].values = (char **)XtCalloc(
                column_count, sizeof(*new_rows[row].values));
            if (!new_rows[row].values) goto fail;
        }
        for (column = 0; column < column_count; ++column) {
            if (!rows[row].values[column]) goto fail;
            new_rows[row].values[column] = XtNewString(rows[row].values[column]);
            if (!new_rows[row].values[column]) goto fail;
        }
    }
    free_model(grid);
    grid->data_grid.columns = new_columns;
    grid->data_grid.rows = new_rows;
    grid->data_grid.column_count = column_count;
    grid->data_grid.row_count = row_count;
    grid->data_grid.selected_row = grid->data_grid.selected_column = -1;
    grid->data_grid.hovered_row = -1;
    grid->data_grid.top_row = 0;
    XtFree(grid->data_grid.edit_text);
    XtFree(grid->data_grid.edit_error);
    grid->data_grid.edit_text = NULL;
    grid->data_grid.edit_error = NULL;
    grid->data_grid.editing = False;
    return True;
fail:
    for (row = 0; row < row_count; ++row) {
        if (new_rows && new_rows[row].values) {
            for (column = 0; column < column_count; ++column)
                XtFree(new_rows[row].values[column]);
            XtFree((char *)new_rows[row].values);
        }
    }
    for (column = 0; column < column_count; ++column)
        XtFree(new_columns ? new_columns[column].title : NULL);
    XtFree((char *)new_rows);
    XtFree((char *)new_columns);
    return False;
}

static Cardinal max_top_row(XmDataGridWidget grid) {
    Cardinal limit = dg_effective_max_rows(grid);
    Cardinal bounded = grid->data_grid.row_count;
    Cardinal visible = grid->data_grid.visible_rows;
    if (bounded > limit) bounded = limit;
    return bounded > visible ? bounded - visible : 0;
}

static void clamp_top(XmDataGridWidget grid) {
    Cardinal limit = max_top_row(grid);
    if (grid->data_grid.top_row >= limit) {
        grid->data_grid.top_row = limit;
        dg_reset_subpixel_y(grid);
    }
}
static Cardinal add_top_row(XmDataGridWidget grid, Cardinal delta) {
    Cardinal maximum = (Cardinal)~0;
    return delta > maximum - grid->data_grid.top_row ? maximum :
        grid->data_grid.top_row + delta;
}

static void recompute_visible(XmDataGridWidget grid) {
    if (grid->data_grid.row_height == 0) grid->data_grid.row_height = 22;
    if (grid->data_grid.header_height >= grid->core.height)
        grid->data_grid.visible_rows = 0;
    else
        grid->data_grid.visible_rows =
            (grid->core.height - grid->data_grid.header_height) /
            grid->data_grid.row_height;
    if (grid->data_grid.visible_rows > XmDATA_GRID_MAX_ROWS)
        grid->data_grid.visible_rows = XmDATA_GRID_MAX_ROWS;
    clamp_top(grid);
}

static void redraw(XmDataGridWidget grid) {
    if (XtIsRealized((Widget)grid))
        _XmPaintInvalidate((Widget)grid);
}

static void notify_selection(XmDataGridWidget grid, XEvent *event) {
    XmDataGridSelectionCallbackStruct callback;
    Boolean destroyed = False;
    XtPointer row_id;
    if (grid == NULL || grid->core.being_destroyed ||
        !grid->data_grid.selection_callback ||
        grid->data_grid.selected_row < 0 || grid->data_grid.selected_column < 0 ||
        (Cardinal)grid->data_grid.selected_row >= grid->data_grid.row_count ||
        (Cardinal)grid->data_grid.selected_column >= grid->data_grid.column_count)
        return;
    callback.reason = 1;
    callback.event = event;
    callback.row_index = (Cardinal)grid->data_grid.selected_row;
    callback.column_index = (Cardinal)grid->data_grid.selected_column;
    row_id = dg_row_id_at(grid, callback.row_index, &destroyed);
    if (destroyed || grid->core.being_destroyed || !row_id)
        return;
    callback.row_id = row_id;
    callback.column_id = grid->data_grid.columns[callback.column_index].id;
    XtCallCallbacks((Widget)grid, XmNdataGridSelectionCallback, &callback);
}

static void notify_sort(XmDataGridWidget grid, XEvent *event,
                        XtPointer column_id, Boolean ascending) {
    XmDataGridSortCallbackStruct callback;
    if (grid == NULL || grid->core.being_destroyed ||
        !grid->data_grid.sort_callback) return;
    callback.reason = 2;
    callback.event = event;
    callback.column_id = column_id;
    callback.ascending = ascending;
    XtCallCallbacks((Widget)grid, XmNdataGridSortCallback, &callback);
}

static void notify_edit_with_text(XmDataGridWidget grid, XEvent *event,
                                  XtPointer row_id, XtPointer column_id,
                                  String text) {
    XmDataGridEditCallbackStruct callback;
    if (grid == NULL || grid->core.being_destroyed ||
        !grid->data_grid.edit_committed_callback || !row_id || !column_id)
        return;
    callback.reason = 3;
    callback.event = event;
    callback.row_id = row_id;
    callback.column_id = column_id;
    callback.text = text;
    XtCallCallbacks((Widget)grid, XmNdataGridEditCommittedCallback, &callback);
}

static void notify_edit(XmDataGridWidget grid, XEvent *event) {
    if (grid == NULL || grid->core.being_destroyed ||
        !grid->data_grid.edit_committed_callback ||
        !grid->data_grid.rows ||
        grid->data_grid.edit_row < 0 || grid->data_grid.edit_column < 0 ||
        (Cardinal)grid->data_grid.edit_row >= grid->data_grid.row_count ||
        (Cardinal)grid->data_grid.edit_column >= grid->data_grid.column_count)
        return;
    notify_edit_with_text(grid, event,
                          grid->data_grid.rows[grid->data_grid.edit_row].id,
                          grid->data_grid.columns[grid->data_grid.edit_column].id,
                          grid->data_grid.rows[grid->data_grid.edit_row]
                              .values[grid->data_grid.edit_column]);
}

static void notify_edit_failed(XmDataGridWidget grid, XEvent *event) {
    XmDataGridEditFailedCallbackStruct callback;
    Boolean destroyed = False;
    XtPointer row_id;
    if (grid == NULL || grid->core.being_destroyed ||
        !grid->data_grid.edit_failed_callback ||
        grid->data_grid.edit_row < 0 || grid->data_grid.edit_column < 0 ||
        (Cardinal)grid->data_grid.edit_row >= grid->data_grid.row_count ||
        (Cardinal)grid->data_grid.edit_column >= grid->data_grid.column_count)
        return;
    row_id = dg_row_id_at(grid, (Cardinal)grid->data_grid.edit_row, &destroyed);
    if (destroyed || grid->core.being_destroyed || !row_id)
        return;
    callback.reason = 4;
    callback.event = event;
    callback.row_id = row_id;
    callback.column_id = grid->data_grid.columns[grid->data_grid.edit_column].id;
    callback.error = grid->data_grid.edit_error;
    XtCallCallbacks((Widget)grid, XmNdataGridEditFailedCallback, &callback);
}

static void datagrid_natural_size(XmDataGridWidget grid,
                                  Dimension *width_out, Dimension *height_out,
                                  Boolean *destroyed_out) {
    unsigned long cols = grid->data_grid.column_count ? grid->data_grid.column_count : 3;
    unsigned long rows = grid->data_grid.row_count ? MIN((unsigned long)grid->data_grid.row_count, 6ul) : 3;
    unsigned long col_w = 112;
    unsigned long row_h = grid->data_grid.row_height ? grid->data_grid.row_height : 22;
    unsigned long hdr_h = grid->data_grid.header_height ? grid->data_grid.header_height : 24;
    if (destroyed_out) *destroyed_out = False;
    if (grid->data_grid.render_table) {
        XmString sample = XmStringCreateLocalized("Mg");
        Dimension sw = 0, sh = 0;
        if (sample) {
            XmStringExtent(grid->data_grid.render_table, sample, &sw, &sh);
            XmStringFree(sample);
            if ((unsigned long)sh + 8 > row_h) row_h = (unsigned long)sh + 8;
            if ((unsigned long)sh + 10 > hdr_h) hdr_h = (unsigned long)sh + 10;
        }
        for (Cardinal c = 0; c < grid->data_grid.column_count; ++c) {
            const char *title = grid->data_grid.columns[c].title;
            if (title) {
                XmString s = XmStringCreateLocalized((char *)title);
                Dimension tw = 0, th = 0;
                if (s) {
                    XmStringExtent(grid->data_grid.render_table, s, &tw, &th);
                    XmStringFree(s);
                    if ((unsigned long)tw + 24 > col_w)
                        col_w = (unsigned long)tw + 24;
                }
            }
            {
                Boolean virt = dg_is_virtual(grid);
                Cardinal sample_rows = virt ? MIN(grid->data_grid.row_count, 16u)
                                            : grid->data_grid.row_count;
                for (Cardinal r = 0; r < sample_rows; ++r) {
                    char cell_buf[256];
                    const char *v = NULL;
                    if (virt) {
                        Boolean destroyed = False;
                        if (dg_cell_text_at(grid, r, c, cell_buf, sizeof(cell_buf), &destroyed))
                            v = cell_buf;
                        if (destroyed) {
                            if (destroyed_out) *destroyed_out = True;
                            *width_out = (Dimension)MIN(MAX(280ul, cols * col_w), (unsigned long)USHRT_MAX);
                            *height_out = (Dimension)MIN(MAX(96ul, hdr_h + rows * row_h + 4), (unsigned long)USHRT_MAX);
                            return;
                        }
                    } else if (grid->data_grid.rows && grid->data_grid.rows[r].values) {
                        v = grid->data_grid.rows[r].values[c];
                    }
                    if (v) {
                        XmString s = XmStringCreateLocalized((char *)v);
                        Dimension tw = 0, th = 0;
                        if (s) {
                            XmStringExtent(grid->data_grid.render_table, s, &tw, &th);
                            XmStringFree(s);
                            if ((unsigned long)tw + 20 > col_w)
                                col_w = (unsigned long)tw + 20;
                        }
                    }
                }
            }
        }
    }
    unsigned long total_w = MAX(280ul, cols * col_w);
    unsigned long total_h = MAX(96ul, hdr_h + rows * row_h + 4);
    *width_out = (Dimension)MIN(total_w, (unsigned long)USHRT_MAX);
    *height_out = (Dimension)MIN(total_h, (unsigned long)USHRT_MAX);
}

static void Initialize(Widget request, Widget widget, ArgList args,
                       Cardinal *count) {
    XmDataGridWidget grid = (XmDataGridWidget)widget;
    XGCValues values;
    Dimension nat_w, nat_h;
    (void)request; (void)args; (void)count;
    grid->data_grid.selected_row = grid->data_grid.selected_column = -1;
    grid->data_grid.hovered_row = -1;
    grid->data_grid.row_height = grid->data_grid.row_height ?
        grid->data_grid.row_height : 22;
    grid->data_grid.header_height = grid->data_grid.header_height ?
        grid->data_grid.header_height : 24;
    if (!grid->data_grid.render_table)
        grid->data_grid.render_table = XmFontListCopy(
            XmeGetDefaultRenderTable(widget, XmLABEL_FONTLIST));
    else
        grid->data_grid.render_table = XmFontListCopy(grid->data_grid.render_table);
    values.foreground = grid->primitive.foreground;
    values.background = grid->core.background_pixel;
    grid->data_grid.gc = XCreateGC(XtDisplay(widget),
                                   DefaultRootWindow(XtDisplay(widget)),
                                   GCForeground | GCBackground, &values);
    datagrid_natural_size(grid, &nat_w, &nat_h, NULL);
    if (!request->core.width) grid->core.width = nat_w;
    if (!request->core.height) grid->core.height = nat_h;
    recompute_visible(grid);
    XtAddEventHandler(widget,
                      KeyPressMask | ButtonPressMask | EnterWindowMask |
                      LeaveWindowMask | PointerMotionMask | StructureNotifyMask,
                      False, Events, NULL);
}

static void Destroy(Widget widget) {
    XmDataGridWidget grid = (XmDataGridWidget)widget;
    XtRemoveEventHandler(widget,
                         KeyPressMask | ButtonPressMask | EnterWindowMask |
                         LeaveWindowMask | PointerMotionMask |
                         StructureNotifyMask,
                         False, Events, NULL);
    free_model(grid);
    dg_free_scroll_state(widget);
    XtFree(grid->data_grid.edit_text);
    XtFree(grid->data_grid.edit_error);
    if (grid->data_grid.gc) XFreeGC(XtDisplay(widget), grid->data_grid.gc);
    if (grid->data_grid.render_table)
        XmRenderTableFree(grid->data_grid.render_table);
}

static void Resize(Widget widget) {
    recompute_visible((XmDataGridWidget)widget);
}

static Boolean SetValues(Widget old_widget, Widget request, Widget new_widget,
                         ArgList args, Cardinal *count) {
    XmDataGridWidget old = (XmDataGridWidget)old_widget;
    XmDataGridWidget grid = (XmDataGridWidget)new_widget;
    Boolean render_changed = old->data_grid.render_table != grid->data_grid.render_table;
    Boolean colors_changed =
        old->primitive.foreground != grid->primitive.foreground ||
        old->core.background_pixel != grid->core.background_pixel;
    Boolean geometry_changed = old->core.width != grid->core.width ||
                               old->core.height != grid->core.height;
    Boolean redraw_needed;
    (void)request; (void)args; (void)count;
    if (colors_changed && grid->data_grid.gc) {
        XSetForeground(XtDisplay(new_widget), grid->data_grid.gc,
                       grid->primitive.foreground);
        XSetBackground(XtDisplay(new_widget), grid->data_grid.gc,
                       grid->core.background_pixel);
    }
    if (!grid->data_grid.row_height) grid->data_grid.row_height = old->data_grid.row_height;
    if (!grid->data_grid.header_height) grid->data_grid.header_height = old->data_grid.header_height;
    if (render_changed) {
        XmFontList replacement = grid->data_grid.render_table
            ? XmFontListCopy(grid->data_grid.render_table)
            : XmFontListCopy(XmeGetDefaultRenderTable(new_widget, XmLABEL_FONTLIST));
        if (replacement) {
            if (old->data_grid.render_table)
                XmRenderTableFree(old->data_grid.render_table);
            grid->data_grid.render_table = replacement;
        } else {
            grid->data_grid.render_table = old->data_grid.render_table;
            render_changed = False;
        }
    }
    if (render_changed ||
        old->data_grid.row_height != grid->data_grid.row_height ||
        old->data_grid.header_height != grid->data_grid.header_height) {
        Dimension nat_w, nat_h;
        Boolean destroyed = False;
        datagrid_natural_size(grid, &nat_w, &nat_h, &destroyed);
        if (destroyed) return False;
        if (request->core.width == old->core.width &&
            !_XmAppearanceDimensionConstrained(new_widget, 0u))
            grid->core.width = nat_w;
        if (request->core.height == old->core.height &&
            !_XmAppearanceDimensionConstrained(new_widget, 1u))
            grid->core.height = nat_h;
    }
    recompute_visible(grid);
    redraw_needed = old->data_grid.row_height != grid->data_grid.row_height ||
                    old->data_grid.header_height != grid->data_grid.header_height ||
                    old->data_grid.top_row != grid->data_grid.top_row ||
                    old->data_grid.rtl != grid->data_grid.rtl ||
                    render_changed || colors_changed || geometry_changed;
    return redraw_needed;
}

static void draw_text(XmDataGridWidget grid, int x, int top, Dimension height,
                      const char *text, XRectangle *clip_rect) {
    XmString value;
    Dimension width = 0, text_height = 0;
    if (!grid->data_grid.gc || !grid->data_grid.render_table) return;
    if (!text) text = "";
    value = XmStringCreateLocalized((char *)text);
    if (!value) return;
    XmStringExtent(grid->data_grid.render_table, value, &width, &text_height);
    XmStringDraw(XtDisplay((Widget)grid), _XmPaintDrawable((Widget)grid),
                 grid->data_grid.render_table, value, grid->data_grid.gc,
                 bounded_position((long long)x),
                 bounded_position((long long)top +
                                  ((long long)height - text_height) / 2), width,
                 XmALIGNMENT_BEGINNING, XmPrim_layout_direction(grid), clip_rect);
    XmStringFree(value);
}

static int column_width(XmDataGridWidget grid) {
    int width = grid->data_grid.column_count ?
        (int)grid->core.width / (int)grid->data_grid.column_count : 1;
    if (grid->data_grid.column_count > 0 && grid->data_grid.columns) {
        int max_explicit = 0;
        for (Cardinal c = 0; c < grid->data_grid.column_count; ++c) {
            if ((int)grid->data_grid.columns[c].width > max_explicit)
                max_explicit = (int)grid->data_grid.columns[c].width;
        }
        if (max_explicit > width)
            width = max_explicit;
    }
    return width > 0 ? width : 1;
}

static void Redisplay(Widget widget, XEvent *event, Region region) {
    XmDataGridWidget grid = (XmDataGridWidget)widget;
    Cardinal row, column, row_limit;
    int cell_width, sub_x = 0, sub_y = 0;
    XRectangle body_clip;
    Boolean has_body_clip = False;
    (void)event; (void)region;
    if (!XtIsRealized(widget) || !grid->data_grid.gc) return;

    dg_get_subpixel_offsets(grid, &sub_x, &sub_y);
    cell_width = column_width(grid);
    if (cell_width < 1) cell_width = 1;

    if (grid->core.height > grid->data_grid.header_height && grid->core.width > 0) {
        body_clip.x = 0;
        body_clip.y = (short)grid->data_grid.header_height;
        body_clip.width = grid->core.width;
        body_clip.height = (unsigned short)(grid->core.height - grid->data_grid.header_height);
        has_body_clip = True;
        XSetClipRectangles(XtDisplay(widget), grid->data_grid.gc, 0, 0,
                           &body_clip, 1, Unsorted);
    }

    row_limit = grid->data_grid.visible_rows + (sub_y > 0 ? 2u : 1u);
    for (row = 0; row < row_limit &&
                  grid->data_grid.top_row + row < grid->data_grid.row_count; ++row) {
        Cardinal model_row = grid->data_grid.top_row + row;
        int top = (int)grid->data_grid.header_height - sub_y +
                  (int)row * (int)grid->data_grid.row_height;
        XmAppearanceProfile profile = XmAPPEARANCE_CLASSIC;
        if (top >= (int)grid->core.height)
            break;
        if ((int)model_row == grid->data_grid.hovered_row &&
            (int)model_row != grid->data_grid.selected_row &&
            XmGetAppearanceProfile(XtDisplay(widget), &profile) &&
            (profile == XmAPPEARANCE_MODERN_LIGHT ||
             profile == XmAPPEARANCE_MODERN_DARK) &&
            grid->core.width > 2 && grid->data_grid.row_height > 2) {
            Pixel hover_px = _XmAppearanceHoverSurfacePixel(
                widget, grid->core.background_pixel);
            if (has_body_clip)
                XSetClipRectangles(XtDisplay(widget), grid->data_grid.gc, 0, 0,
                                   &body_clip, 1, Unsorted);
            XSetForeground(XtDisplay(widget), grid->data_grid.gc, hover_px);
            XFillRectangle(XtDisplay(widget), _XmPaintDrawable(widget),
                           grid->data_grid.gc, 1, top,
                           (unsigned int)grid->core.width - 2U,
                           (unsigned int)grid->data_grid.row_height);
            XSetForeground(XtDisplay(widget), grid->data_grid.gc,
                           grid->primitive.foreground);
        }
        for (column = 0; column < grid->data_grid.column_count; ++column) {
            Cardinal visual = grid->data_grid.rtl ?
                grid->data_grid.column_count - column - 1 : column;
            int x = (int)visual * cell_width + 4 - sub_x;
            char cell_buf[512];
            const char *cell_text = "";
            if ((int)model_row == grid->data_grid.selected_row &&
                (int)column == grid->data_grid.selected_column) {
                if (has_body_clip)
                    XSetClipRectangles(XtDisplay(widget), grid->data_grid.gc, 0, 0,
                                       &body_clip, 1, Unsorted);
                XDrawRectangle(XtDisplay(widget), _XmPaintDrawable(widget),
                               grid->data_grid.gc, x - 2,
                               top + 2,
                               (unsigned)(cell_width > 5 ? cell_width - 5 : 1),
                               (unsigned)(grid->data_grid.row_height > 3 ?
                                          grid->data_grid.row_height - 3 : 1));
            }
            if (dg_is_virtual(grid)) {
                Boolean destroyed = False;
                if (dg_cell_text_at(grid, model_row, column, cell_buf,
                                    sizeof(cell_buf), &destroyed))
                    cell_text = cell_buf;
                if (destroyed || widget->core.being_destroyed)
                    return;
            } else if (grid->data_grid.rows &&
                       grid->data_grid.rows[model_row].values) {
                cell_text = grid->data_grid.rows[model_row].values[column];
            }
            draw_text(grid, x, top, grid->data_grid.row_height,
                      cell_text,
                      has_body_clip ? &body_clip : NULL);
        }
    }

    if (has_body_clip)
        XSetClipMask(XtDisplay(widget), grid->data_grid.gc, None);

    if (sub_y > 0 && grid->data_grid.header_height > 0 && grid->core.width > 0) {
        Widget owner = widget;
        while (owner->core.background_pixmap == ParentRelative && XtParent(owner))
            owner = XtParent(owner);
        XSetForeground(XtDisplay(widget), grid->data_grid.gc,
                       owner->core.background_pixel);
        XFillRectangle(XtDisplay(widget), _XmPaintDrawable(widget),
                       grid->data_grid.gc, 0, 0,
                       grid->core.width, grid->data_grid.header_height);
        XSetForeground(XtDisplay(widget), grid->data_grid.gc,
                       grid->primitive.foreground);
    }

    for (column = 0; column < grid->data_grid.column_count; ++column) {
        Cardinal visual = grid->data_grid.rtl ?
            grid->data_grid.column_count - column - 1 : column;
        draw_text(grid, (int)visual * cell_width + 4 - sub_x, 0,
                  grid->data_grid.header_height,
                  grid->data_grid.columns[column].title, NULL);
    }
}

static void BufferedRedisplay(Widget widget, XEvent *event, Region region)
{
    XmDataGridWidget grid = (XmDataGridWidget)widget;
    Boolean destroyed = False;
    if (!widget || widget->core.being_destroyed)
        return;
    XtAddCallback(widget, XmNdestroyCallback, dg_mark_destroyed, &destroyed);
    _XmBufferedPaint(widget, Redisplay, event, region);
    if (destroyed)
        return;
    XtRemoveCallback(widget, XmNdestroyCallback, dg_mark_destroyed, &destroyed);
    if (XtIsRealized(widget) && !widget->core.being_destroyed &&
        grid->primitive.highlighted &&
        xmPrimitiveClassRec.primitive_class.border_highlight) {
        xmPrimitiveClassRec.primitive_class.border_highlight(widget);
    }
}

static void move_selection(XmDataGridWidget grid, int row_delta,
                           int column_delta, XEvent *event) {
    int64_t row = grid->data_grid.selected_row;
    int64_t column = grid->data_grid.selected_column;
    Cardinal limit = dg_effective_max_rows(grid);
    Cardinal bounded = grid->data_grid.row_count > limit ?
        limit : grid->data_grid.row_count;
    if (!bounded || !grid->data_grid.column_count) return;
    if (row < 0) row = 0;
    if (column < 0) column = 0;
    row += row_delta; column += column_delta;
    if (row < 0) row = 0;
    if (column < 0) column = 0;
    if (row >= (int64_t)bounded) row = (int64_t)bounded - 1;
    if (column >= (int64_t)grid->data_grid.column_count)
        column = (int64_t)grid->data_grid.column_count - 1;
    grid->data_grid.selected_row = (int)row;
    grid->data_grid.selected_column = (int)column;
    if ((Cardinal)row < grid->data_grid.top_row)
        grid->data_grid.top_row = (Cardinal)row;
    if (grid->data_grid.visible_rows &&
        (Cardinal)row >= grid->data_grid.top_row &&
        (Cardinal)row - grid->data_grid.top_row >= grid->data_grid.visible_rows)
        grid->data_grid.top_row = (Cardinal)row - grid->data_grid.visible_rows + 1;
    dg_reset_subpixel_y(grid);
    clamp_top(grid);
    redraw(grid);
    notify_selection(grid, event);
}

static void Events(Widget widget, XtPointer closure, XEvent *event,
                   Boolean *continue_dispatch) {
    XmDataGridWidget grid = (XmDataGridWidget)widget;
    KeySym key;
    char input[2];
    int x, y, column, row;
    (void)closure; (void)continue_dispatch;
    if (widget == NULL || event == NULL || !XmIsDataGrid(widget) ||
        widget->core.being_destroyed || !XtIsSensitive(widget)) return;
    if (event->type == EnterNotify || event->type == MotionNotify ||
        event->type == LeaveNotify || event->type == UnmapNotify) {
        int next_hover = -1;
        if (event->type == EnterNotify || event->type == MotionNotify) {
            int sub_x = 0, sub_y = 0;
            int ey = (event->type == MotionNotify) ? event->xmotion.y : event->xcrossing.y;
            dg_get_subpixel_offsets(grid, &sub_x, &sub_y);
            (void)sub_x;
            if (ey >= (int)grid->data_grid.header_height &&
                grid->data_grid.row_height > 0) {
                int r = (ey - (int)grid->data_grid.header_height + sub_y) /
                        (int)grid->data_grid.row_height;
                if (r >= 0 &&
                    grid->data_grid.top_row + (Cardinal)r < grid->data_grid.row_count)
                    next_hover = (int)(grid->data_grid.top_row + (Cardinal)r);
            }
        }
        if (grid->data_grid.hovered_row != next_hover) {
            XmAppearanceProfile profile = XmAPPEARANCE_CLASSIC;
            grid->data_grid.hovered_row = next_hover;
            if (XmGetAppearanceProfile(XtDisplay(widget), &profile) &&
                (profile == XmAPPEARANCE_MODERN_LIGHT ||
                 profile == XmAPPEARANCE_MODERN_DARK))
                redraw(grid);
        }
        return;
    }
    if (!_XmPrimitiveFocusOnPrimaryClick(widget, event)) return;
    if (event->type == KeyPress) {
        XLookupString(&event->xkey, input, sizeof(input), &key, NULL);
        if (continue_dispatch && (key == XK_Left || key == XK_Right || key == XK_Up ||
            key == XK_Down || key == XK_Home || key == XK_End || key == XK_Return ||
            key == XK_KP_Enter || key == XK_Page_Up || key == XK_Page_Down ||
            (key == XK_Escape && grid->data_grid.editing)))
            *continue_dispatch = False;
        if ((key == XK_Left || key == XK_Right || key == XK_Up ||
             key == XK_Down) &&
            (grid->data_grid.selected_row < 0 ||
             grid->data_grid.selected_column < 0)) {
            move_selection(grid, 0, 0, event);
            return;
        }
        if (key == XK_Left) { move_selection(grid, 0, grid->data_grid.rtl ? 1 : -1, event); return; }
        if (key == XK_Right) { move_selection(grid, 0, grid->data_grid.rtl ? -1 : 1, event); return; }
        if (key == XK_Up) { move_selection(grid, -1, 0, event); return; }
        if (key == XK_Down) { move_selection(grid, 1, 0, event); return; }
        if (key == XK_Home) {
            int selected = grid->data_grid.selected_row;
            grid->data_grid.top_row = 0;
            move_selection(grid, selected > 0 ? -selected : 0, 0, event);
            return;
        }
        if (key == XK_End) {
            Cardinal limit = dg_effective_max_rows(grid);
            Cardinal bounded = grid->data_grid.row_count > limit ?
                limit : grid->data_grid.row_count;
            int selected = grid->data_grid.selected_row;
            int last = bounded ? (int)bounded - 1 : 0;
            move_selection(grid, last - (selected >= 0 ? selected : 0), 0,
                           event);
            return;
        }
        if (key == XK_Return || key == XK_KP_Enter) {
            if (grid->data_grid.editing) XmDataGridCommitEdit(widget, True);
            else XmDataGridBeginEdit(widget);
            return;
        }
        if (key == XK_Escape && grid->data_grid.editing) {
            XmDataGridCancelEdit(widget); return;
        }
        if (key == XK_Page_Up) { XmDataGridSetTopRow(widget, grid->data_grid.top_row > grid->data_grid.visible_rows ? grid->data_grid.top_row - grid->data_grid.visible_rows : 0); return; }
        if (key == XK_Page_Down) { XmDataGridSetTopRow(widget, add_top_row(grid, grid->data_grid.visible_rows)); return; }
        return;
    }
    if (event->type != ButtonPress) return;
    if (event->xbutton.button == Button4) {
        Cardinal old_top = grid->data_grid.top_row;
        Cardinal next_top = (old_top > 3) ? (old_top - 3) : 0;
        if (next_top != old_top)
            XmDataGridSetTopRow(widget, next_top);
        else
            (void)_XmForwardWheelEvent(widget, event);
        return;
    }
    if (event->xbutton.button == Button5) {
        Cardinal old_top = grid->data_grid.top_row;
        int step;
        for (step = 0; step < 3; ++step)
            XmDataGridSetTopRow(widget, add_top_row(grid, 1));
        if (grid->data_grid.top_row == old_top)
            (void)_XmForwardWheelEvent(widget, event);
        return;
    }
    x = event->xbutton.x; y = event->xbutton.y;
    {
        int sub_x = 0, sub_y = 0;
        dg_get_subpixel_offsets(grid, &sub_x, &sub_y);
        if (!grid->data_grid.column_count || y < (int)grid->data_grid.header_height) {
            if (grid->data_grid.column_count && x >= 0 && x + sub_x >= 0) {
                column = (x + sub_x) / column_width(grid);
                if (grid->data_grid.rtl) column = (int)grid->data_grid.column_count - column - 1;
                if (column >= 0 && (Cardinal)column < grid->data_grid.column_count)
                    XmDataGridRequestSort(widget, grid->data_grid.columns[column].id,
                                          True, True);
            }
            return;
        }
        row = (y - (int)grid->data_grid.header_height + sub_y) /
              (int)grid->data_grid.row_height;
        column = (x >= 0 && x + sub_x >= 0) ? ((x + sub_x) / column_width(grid)) : -1;
    }
    if (column >= 0 && grid->data_grid.rtl)
        column = (int)grid->data_grid.column_count - column - 1;
    if (row >= 0 &&
        grid->data_grid.top_row + (Cardinal)row < grid->data_grid.row_count &&
        column >= 0 && (Cardinal)column < grid->data_grid.column_count) {
        Cardinal model_row = grid->data_grid.top_row + (Cardinal)row;
        if (dg_is_virtual(grid)) {
            XmDataGridSetSelectedIndices(widget, model_row, (Cardinal)column, True);
        } else if (grid->data_grid.rows) {
            XmDataGridSetSelectedCell(widget,
                grid->data_grid.rows[model_row].id,
                grid->data_grid.columns[column].id, True);
        }
    }
}

static XtGeometryResult QueryGeometry(Widget widget, XtWidgetGeometry *request,
                                      XtWidgetGeometry *reply) {
    reply->request_mode = CWWidth | CWHeight;
    reply->width = widget->core.width ? widget->core.width : 480;
    reply->height = widget->core.height ? widget->core.height : 240;
    return XmeReplyToQueryGeometry(widget, request, reply);
}

Widget XmCreateDataGrid(Widget parent, char *name, ArgList args,
                        Cardinal count) {
    return XtCreateWidget(name, xmDataGridWidgetClass, parent, args, count);
}

Boolean XmDataGridSetModel(Widget widget, const XmDataGridColumn *columns,
                           Cardinal column_count, const XmDataGridRow *rows,
                           Cardinal row_count) {
    Boolean result;
    void (*old_destroy)(XtPointer) = NULL;
    XtPointer old_client = NULL;
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed)
        return False;
    {
        DataGridScrollState *st;
        Boolean busy = False;
        _XmProcessLock();
        st = dg_scroll_state(widget, False);
        busy = st != NULL && st->in_provider;
        _XmProcessUnlock();
        if (busy) return False;
    }
    result = copy_model((XmDataGridWidget)widget, columns, column_count, rows,
                        row_count);
    if (result) {
        XmDataGridWidget grid = (XmDataGridWidget)widget;
        dg_detach_virtual(widget, &old_destroy, &old_client);
        if (old_destroy) {
            Boolean destroyed = False;
            XtAddCallback(widget, XmNdestroyCallback, dg_mark_destroyed, &destroyed);
            old_destroy(old_client);
            if (destroyed) return True;
            XtRemoveCallback(widget, XmNdestroyCallback, dg_mark_destroyed, &destroyed);
            if (widget->core.being_destroyed) return True;
        }
        Boolean w_unconstrained = !_XmAppearanceDimensionConstrained(widget, 0u);
        Boolean h_unconstrained = !_XmAppearanceDimensionConstrained(widget, 1u);
        if (w_unconstrained || h_unconstrained) {
            Dimension nat_w, nat_h, req_w, req_h, rep_w, rep_h;
            Boolean destroyed = False;
            datagrid_natural_size(grid, &nat_w, &nat_h, &destroyed);
            if (destroyed) return True;
            req_w = w_unconstrained ? nat_w : grid->core.width;
            req_h = h_unconstrained ? nat_h : grid->core.height;
            if (req_w != grid->core.width || req_h != grid->core.height) {
                XtGeometryResult res = XtMakeResizeRequest(widget, req_w, req_h,
                                                           &rep_w, &rep_h);
                if (res == XtGeometryAlmost)
                    XtMakeResizeRequest(widget, rep_w, rep_h, NULL, NULL);
                recompute_visible(grid);
            }
        }
        redraw(grid);
    }
    return result;
}

Cardinal XmDataGridGetColumnCount(Widget widget) {
    return widget && XmIsDataGrid(widget) && !widget->core.being_destroyed ?
        ((XmDataGridWidget)widget)->data_grid.column_count : 0;
}

Cardinal XmDataGridGetRowCount(Widget widget) {
    return widget && XmIsDataGrid(widget) && !widget->core.being_destroyed ?
        ((XmDataGridWidget)widget)->data_grid.row_count : 0;
}

Boolean XmDataGridSetSelectedCell(Widget widget, XtPointer row_id,
                                  XtPointer column_id, Boolean notify) {
    XmDataGridWidget grid;
    int row, column;
    Boolean changed;
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed)
        return False;
    grid = (XmDataGridWidget)widget;
    column = find_column(grid, column_id);
    if (column < 0)
        return False;
    row = find_row(grid, row_id);
    if (row < 0 || (Cardinal)row >= dg_effective_max_rows(grid))
        return False;
    changed = grid->data_grid.selected_row != row ||
              grid->data_grid.selected_column != column;
    grid->data_grid.selected_row = row;
    grid->data_grid.selected_column = column;
    clamp_top(grid);
    redraw(grid);
    if (notify && changed) notify_selection(grid, NULL);
    return True;
}

Boolean XmDataGridGetSelectedCell(Widget widget, XtPointer *row_id_return,
                                  XtPointer *column_id_return) {
    XmDataGridWidget grid;
    Boolean destroyed = False;
    XtPointer row_id;
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed ||
        !row_id_return ||
        !column_id_return) return False;
    grid = (XmDataGridWidget)widget;
    if (grid->data_grid.selected_row < 0 ||
        grid->data_grid.selected_column < 0 ||
        (Cardinal)grid->data_grid.selected_row >= grid->data_grid.row_count ||
        (Cardinal)grid->data_grid.selected_column >= grid->data_grid.column_count)
        return False;
    row_id = dg_row_id_at(grid, (Cardinal)grid->data_grid.selected_row, &destroyed);
    if (destroyed || widget->core.being_destroyed || !row_id)
        return False;
    *row_id_return = row_id;
    *column_id_return = grid->data_grid.columns[grid->data_grid.selected_column].id;
    return True;
}

Boolean XmDataGridSetTopRow(Widget widget, Cardinal top_row) {
    XmDataGridWidget grid;
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed)
        return False;
    grid = (XmDataGridWidget)widget;
    grid->data_grid.top_row = top_row;
    dg_reset_subpixel_y(grid);
    clamp_top(grid);
    redraw(grid);
    return True;
}

Boolean
_XmDataGridSmoothScrollStep(Widget widget,
                            Boolean horizontal,
                            double delta_v120,
                            double *carry_inout,
                            Boolean *at_boundary_out)
{
    XmDataGridWidget grid;
    double local_carry = 0.0;
    Boolean local_bound = False;
    double lines = (double)_XmGetWheelScrollSpeed();

    if (!carry_inout) carry_inout = &local_carry;
    if (!at_boundary_out) at_boundary_out = &local_bound;
    *at_boundary_out = False;

    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed ||
        !XtIsSensitive(widget) || !isfinite(delta_v120) ||
        fabs(delta_v120) < 1e-6)
        return False;
    if (!isfinite(*carry_inout))
        *carry_inout = 0.0;
    grid = (XmDataGridWidget)widget;

    if (horizontal) {
        int cw = column_width(grid);
        int64_t total_w = (int64_t)grid->data_grid.column_count * (int64_t)cw;
        int64_t max_x = total_w - (int64_t)grid->core.width;
        if (max_x <= 0)
            return False;
        int cur_x = 0, cur_y = 0;
        dg_get_subpixel_offsets(grid, &cur_x, &cur_y);
        if ((delta_v120 < 0.0 && cur_x <= 0) ||
            (delta_v120 > 0.0 && (int64_t)cur_x >= max_x)) {
            *carry_inout = 0.0;
            *at_boundary_out = True;
            return False;
        }
        double total = (*carry_inout) + (delta_v120 / 120.0) * (lines * 24.0);
        double bound_x = (double)max_x + 1.0;
        if (!isfinite(total))
            return False;
        if (total > bound_x)
            total = bound_x;
        else if (total < -bound_x)
            total = -bound_x;
        int64_t step = (int64_t)trunc(total);
        *carry_inout = total - (double)step;
        if (step == 0)
            return True;
        int64_t next_x = (int64_t)cur_x + step;
        if (next_x <= 0) {
            next_x = 0;
            *carry_inout = 0.0;
            *at_boundary_out = True;
        } else if (next_x >= max_x) {
            next_x = max_x;
            *carry_inout = 0.0;
            *at_boundary_out = True;
        }
        if (next_x != cur_x) {
            _XmProcessLock();
            DataGridScrollState *st = dg_scroll_state(widget, True);
            if (st) st->pixel_x = (int)next_x;
            _XmProcessUnlock();
            redraw(grid);
        }
        return True;
    }

    int rh = grid->data_grid.row_height > 0 ? (int)grid->data_grid.row_height : 22;
    Cardinal limit_row = max_top_row(grid);
    int64_t max_py = (int64_t)limit_row * (int64_t)rh;
    if (max_py <= 0)
        return False;

    int cur_x = 0, cur_sub_y = 0;
    dg_get_subpixel_offsets(grid, &cur_x, &cur_sub_y);
    int64_t cur_py = (int64_t)grid->data_grid.top_row * (int64_t)rh + (int64_t)cur_sub_y;
    if ((delta_v120 < 0.0 && cur_py <= 0) ||
        (delta_v120 > 0.0 && cur_py >= max_py)) {
        *carry_inout = 0.0;
        *at_boundary_out = True;
        return False;
    }

    double total = (*carry_inout) + (delta_v120 / 120.0) * (lines * (double)rh);
    double bound_y = (double)max_py + 1.0;
    if (!isfinite(total))
        return False;
    if (total > bound_y)
        total = bound_y;
    else if (total < -bound_y)
        total = -bound_y;
    double nearest = round(total);
    if (fabs(total - nearest) < 1e-5)
        total = nearest;
    int64_t step = (int64_t)trunc(total);
    *carry_inout = total - (double)step;
    if (step == 0)
        return True;

    int64_t next_py = cur_py + step;
    if (next_py <= 0) {
        next_py = 0;
        *carry_inout = 0.0;
        *at_boundary_out = True;
    } else if (next_py >= max_py) {
        next_py = max_py;
        *carry_inout = 0.0;
        *at_boundary_out = True;
    }

    if (next_py != cur_py) {
        Cardinal new_top = (Cardinal)(next_py / (int64_t)rh);
        int new_sub = (int)(next_py % (int64_t)rh);
        if (new_top >= limit_row) {
            new_top = limit_row;
            new_sub = 0;
        }
        grid->data_grid.top_row = new_top;
        _XmProcessLock();
        DataGridScrollState *st = dg_scroll_state(widget, True);
        if (st) st->pixel_y = new_sub;
        _XmProcessUnlock();
        redraw(grid);
    }
    return True;
}

Cardinal XmDataGridGetTopRow(Widget widget) {
    return widget && XmIsDataGrid(widget) && !widget->core.being_destroyed ?
        ((XmDataGridWidget)widget)->data_grid.top_row : 0;
}

Boolean XmDataGridBeginEdit(Widget widget) {
    XmDataGridWidget grid;
    const char *value = "";
    char cell_buf[XmDATA_GRID_MAX_EDIT_TEXT + 1];
    char *copy;
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed)
        return False;
    grid = (XmDataGridWidget)widget;
    if (grid->data_grid.selected_row < 0 || grid->data_grid.selected_column < 0 ||
        (Cardinal)grid->data_grid.selected_row >= grid->data_grid.row_count ||
        (Cardinal)grid->data_grid.selected_column >= grid->data_grid.column_count ||
        !grid->data_grid.columns[grid->data_grid.selected_column].editable)
        return False;
    if (dg_is_virtual(grid)) {
        Boolean destroyed = False;
        if (!dg_cell_text_at(grid, (Cardinal)grid->data_grid.selected_row,
                             (Cardinal)grid->data_grid.selected_column,
                             cell_buf, sizeof(cell_buf), &destroyed) ||
            destroyed || widget->core.being_destroyed)
            return False;
        value = cell_buf;
    } else if (grid->data_grid.rows &&
               grid->data_grid.rows[grid->data_grid.selected_row].values) {
        value = grid->data_grid.rows[grid->data_grid.selected_row]
            .values[grid->data_grid.selected_column];
    }
    copy = XtNewString(value ? value : "");
    if (!copy) return False;
    XtFree(grid->data_grid.edit_text);
    XtFree(grid->data_grid.edit_error);
    grid->data_grid.edit_text = copy;
    grid->data_grid.edit_error = NULL;
    grid->data_grid.edit_row = grid->data_grid.selected_row;
    grid->data_grid.edit_column = grid->data_grid.selected_column;
    grid->data_grid.editing = True;
    return True;
}

Boolean XmDataGridSetEditText(Widget widget, const char *text) {
    XmDataGridWidget grid;
    char *copy;
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed ||
        !text || strlen(text) > XmDATA_GRID_MAX_EDIT_TEXT)
        return False;
    grid = (XmDataGridWidget)widget;
    if (!grid->data_grid.editing) return False;
    copy = XtNewString(text);
    if (!copy) return False;
    XtFree(grid->data_grid.edit_text);
    grid->data_grid.edit_text = copy;
    return True;
}

Boolean XmDataGridSetEditError(Widget widget, const char *error) {
    XmDataGridWidget grid;
    char *copy = NULL;
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed ||
        !error) return False;
    grid = (XmDataGridWidget)widget;
    if (!grid->data_grid.editing) return False;
    copy = XtNewString(error);
    if (!copy) return False;
    XtFree(grid->data_grid.edit_error);
    grid->data_grid.edit_error = copy;
    return True;
}

const char *XmDataGridGetEditError(Widget widget) {
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed)
        return NULL;
    return ((XmDataGridWidget)widget)->data_grid.edit_error;
}

Boolean XmDataGridCommitEdit(Widget widget, Boolean notify) {
    XmDataGridWidget grid;
    char *copy;
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed)
        return False;
    grid = (XmDataGridWidget)widget;
    if (!grid->data_grid.editing) return False;
    if (grid->data_grid.edit_error) {
        notify_edit_failed(grid, NULL);
        return False;
    }
    if (grid->data_grid.edit_row < 0 || grid->data_grid.edit_column < 0 ||
        (Cardinal)grid->data_grid.edit_row >= grid->data_grid.row_count ||
        (Cardinal)grid->data_grid.edit_column >= grid->data_grid.column_count)
        return False;
    copy = XtNewString(grid->data_grid.edit_text ? grid->data_grid.edit_text : "");
    if (!copy) return False;
    if (dg_is_virtual(grid)) {
        Boolean destroyed = False;
        XtPointer row_id = dg_row_id_at(grid, (Cardinal)grid->data_grid.edit_row, &destroyed);
        XtPointer col_id;
        DataGridScrollState *st;
        XmDataGridVirtualProvider prov;
        Boolean has_commit = False;

        if (destroyed || widget->core.being_destroyed || !row_id) {
            XtFree(copy);
            return False;
        }
        col_id = grid->data_grid.columns[grid->data_grid.edit_column].id;

        _XmProcessLock();
        st = dg_scroll_state(widget, False);
        if (st && st->virtual_active && !st->in_provider && st->provider.commit_cell) {
            has_commit = True;
            st->in_provider = True;
            prov = st->provider;
        }
        _XmProcessUnlock();

        if (has_commit) {
            Boolean accepted;
            XtAddCallback(widget, XmNdestroyCallback, dg_mark_destroyed, &destroyed);
            accepted = prov.commit_cell(widget, (Cardinal)grid->data_grid.edit_row,
                                        (Cardinal)grid->data_grid.edit_column,
                                        row_id, col_id, copy, prov.client_data);
            if (destroyed) {
                XtFree(copy);
                return False;
            }
            XtRemoveCallback(widget, XmNdestroyCallback, dg_mark_destroyed, &destroyed);
            _XmProcessLock();
            st = dg_scroll_state(widget, False);
            if (st) st->in_provider = False;
            _XmProcessUnlock();
            if (widget->core.being_destroyed || !grid->data_grid.editing) {
                XtFree(copy);
                return False;
            }
            if (!accepted) {
                if (!grid->data_grid.edit_error)
                    grid->data_grid.edit_error = XtNewString("Edit rejected by virtual provider");
                XtFree(copy);
                notify_edit_failed(grid, NULL);
                return False;
            }
        }
        grid->data_grid.editing = False;
        XtFree(grid->data_grid.edit_text); grid->data_grid.edit_text = NULL;
        redraw(grid);
        if (notify) notify_edit_with_text(grid, NULL, row_id, col_id, copy);
        XtFree(copy);
        return True;
    }
    XtFree(grid->data_grid.rows[grid->data_grid.edit_row]
           .values[grid->data_grid.edit_column]);
    grid->data_grid.rows[grid->data_grid.edit_row]
        .values[grid->data_grid.edit_column] = copy;
    grid->data_grid.editing = False;
    XtFree(grid->data_grid.edit_text); grid->data_grid.edit_text = NULL;
    redraw(grid);
    if (notify) notify_edit(grid, NULL);
    return True;
}

void XmDataGridCancelEdit(Widget widget) {
    XmDataGridWidget grid;
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed)
        return;
    grid = (XmDataGridWidget)widget;
    if (!grid->data_grid.editing) return;
    grid->data_grid.editing = False;
    XtFree(grid->data_grid.edit_text); grid->data_grid.edit_text = NULL;
    XtFree(grid->data_grid.edit_error); grid->data_grid.edit_error = NULL;
}

Boolean XmDataGridIsEditing(Widget widget) {
    return widget && XmIsDataGrid(widget) && !widget->core.being_destroyed &&
           ((XmDataGridWidget)widget)->data_grid.editing;
}

Boolean XmDataGridRequestSort(Widget widget, XtPointer column_id,
                              Boolean ascending, Boolean notify) {
    XmDataGridWidget grid;
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed ||
        find_column((XmDataGridWidget)widget, column_id) < 0) return False;
    grid = (XmDataGridWidget)widget;
    if (notify) notify_sort(grid, NULL, column_id, ascending);
    return True;
}

Boolean XmDataGridSetVirtualModel(Widget widget,
                                  const XmDataGridColumn *columns,
                                  Cardinal column_count,
                                  Cardinal row_count,
                                  const XmDataGridVirtualProvider *provider) {
    XmDataGridWidget grid;
    XmDataGridColumnItem *new_columns = NULL;
    DataGridScrollState *st;
    void (*old_destroy)(XtPointer) = NULL;
    XtPointer old_client = NULL;
    Cardinal column;

    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed)
        return False;
    if (column_count > XmDATA_GRID_MAX_COLUMNS ||
        row_count > XmDATA_GRID_MAX_VIRTUAL_ROWS ||
        (column_count && !columns) ||
        !provider || !provider->get_row_id || !provider->get_cell_text)
        return False;
    {
        Boolean busy = False;
        _XmProcessLock();
        st = dg_scroll_state(widget, False);
        busy = st != NULL && st->in_provider;
        _XmProcessUnlock();
        if (busy) return False;
    }

    if (column_count) {
        new_columns = (XmDataGridColumnItem *)XtCalloc(column_count,
                                                       sizeof(*new_columns));
        if (!new_columns) return False;
    }
    for (column = 0; column < column_count; ++column) {
        if (!columns[column].id || !columns[column].title ||
            duplicate_columns(columns, column_count, column)) {
            for (Cardinal k = 0; k < column; ++k)
                XtFree(new_columns[k].title);
            XtFree((char *)new_columns);
            return False;
        }
        new_columns[column].id = columns[column].id;
        new_columns[column].editable = columns[column].editable;
        new_columns[column].width = columns[column].width ? columns[column].width : 96;
        new_columns[column].title = XtNewString(columns[column].title);
        if (!new_columns[column].title) {
            for (Cardinal k = 0; k < column; ++k)
                XtFree(new_columns[k].title);
            XtFree((char *)new_columns);
            return False;
        }
    }

    _XmProcessLock();
    st = dg_scroll_state(widget, True);
    if (!st) {
        _XmProcessUnlock();
        for (column = 0; column < column_count; ++column)
            XtFree(new_columns[column].title);
        XtFree((char *)new_columns);
        return False;
    }
    if (st->virtual_active) {
        old_destroy = st->provider.destroy_client_data;
        old_client = st->provider.client_data;
    }
    st->virtual_active = True;
    st->in_provider = False;
    st->provider = *provider;
    st->pixel_x = 0;
    st->pixel_y = 0;
    _XmProcessUnlock();

    grid = (XmDataGridWidget)widget;
    free_model(grid);
    grid->data_grid.columns = new_columns;
    grid->data_grid.rows = NULL;
    grid->data_grid.column_count = column_count;
    grid->data_grid.row_count = row_count;
    grid->data_grid.selected_row = grid->data_grid.selected_column = -1;
    grid->data_grid.hovered_row = -1;
    grid->data_grid.top_row = 0;
    XtFree(grid->data_grid.edit_text);
    XtFree(grid->data_grid.edit_error);
    grid->data_grid.edit_text = NULL;
    grid->data_grid.edit_error = NULL;
    grid->data_grid.editing = False;

    if (old_destroy) {
        Boolean destroyed = False;
        XtAddCallback(widget, XmNdestroyCallback, dg_mark_destroyed, &destroyed);
        old_destroy(old_client);
        if (destroyed) return True;
        XtRemoveCallback(widget, XmNdestroyCallback, dg_mark_destroyed, &destroyed);
        if (widget->core.being_destroyed) return True;
    }

    recompute_visible(grid);
    {
        Boolean w_unconstrained = !_XmAppearanceDimensionConstrained(widget, 0u);
        Boolean h_unconstrained = !_XmAppearanceDimensionConstrained(widget, 1u);
        if (w_unconstrained || h_unconstrained) {
            Dimension nat_w, nat_h, req_w, req_h, rep_w, rep_h;
            Boolean destroyed = False;
            datagrid_natural_size(grid, &nat_w, &nat_h, &destroyed);
            if (destroyed) return True;
            req_w = w_unconstrained ? nat_w : grid->core.width;
            req_h = h_unconstrained ? nat_h : grid->core.height;
            if (req_w != grid->core.width || req_h != grid->core.height) {
                XtGeometryResult res = XtMakeResizeRequest(widget, req_w, req_h,
                                                           &rep_w, &rep_h);
                if (res == XtGeometryAlmost)
                    XtMakeResizeRequest(widget, rep_w, rep_h, NULL, NULL);
                recompute_visible(grid);
            }
        }
    }
    redraw(grid);
    return True;
}

Boolean XmDataGridIsVirtual(Widget widget) {
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed)
        return False;
    return dg_is_virtual((XmDataGridWidget)widget);
}

Boolean XmDataGridSetVirtualRowCount(Widget widget, Cardinal row_count) {
    XmDataGridWidget grid;
    DataGridScrollState *st;
    Boolean active = False, busy = False;
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed ||
        row_count > XmDATA_GRID_MAX_VIRTUAL_ROWS)
        return False;
    grid = (XmDataGridWidget)widget;
    _XmProcessLock();
    st = dg_scroll_state(widget, False);
    active = st != NULL && st->virtual_active;
    busy = st != NULL && st->in_provider;
    _XmProcessUnlock();
    if (!active || busy)
        return False;
    grid->data_grid.row_count = row_count;
    if (grid->data_grid.selected_row >= 0 &&
        (Cardinal)grid->data_grid.selected_row >= row_count) {
        grid->data_grid.selected_row = -1;
        grid->data_grid.selected_column = -1;
    }
    if (grid->data_grid.hovered_row >= 0 &&
        (Cardinal)grid->data_grid.hovered_row >= row_count)
        grid->data_grid.hovered_row = -1;
    if (grid->data_grid.editing &&
        (grid->data_grid.edit_row < 0 ||
         (Cardinal)grid->data_grid.edit_row >= row_count))
        XmDataGridCancelEdit(widget);
    dg_reset_subpixel_y(grid);
    clamp_top(grid);
    redraw(grid);
    return True;
}

void XmDataGridInvalidateRows(Widget widget, Cardinal first_row,
                              Cardinal row_count) {
    XmDataGridWidget grid;
    Cardinal vis_start, vis_end, inv_end;
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed ||
        row_count == 0)
        return;
    grid = (XmDataGridWidget)widget;
    vis_start = grid->data_grid.top_row;
    vis_end = (grid->data_grid.visible_rows + 2 > UINT_MAX - vis_start)
                  ? UINT_MAX
                  : vis_start + grid->data_grid.visible_rows + 2;
    inv_end = (row_count > UINT_MAX - first_row) ? UINT_MAX : first_row + row_count;
    if (inv_end > vis_start && first_row < vis_end)
        redraw(grid);
}

Boolean XmDataGridSetSelectedIndices(Widget widget, Cardinal row_index,
                                     Cardinal column_index, Boolean notify) {
    XmDataGridWidget grid;
    Boolean changed, scrolled = False;
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed)
        return False;
    grid = (XmDataGridWidget)widget;
    if (row_index >= grid->data_grid.row_count ||
        row_index >= dg_effective_max_rows(grid) ||
        row_index > (Cardinal)INT_MAX ||
        column_index >= grid->data_grid.column_count ||
        column_index > (Cardinal)INT_MAX)
        return False;
    changed = grid->data_grid.selected_row != (int)row_index ||
              grid->data_grid.selected_column != (int)column_index;
    grid->data_grid.selected_row = (int)row_index;
    grid->data_grid.selected_column = (int)column_index;
    if (row_index < grid->data_grid.top_row) {
        grid->data_grid.top_row = row_index;
        scrolled = True;
    } else if (grid->data_grid.visible_rows &&
               row_index - grid->data_grid.top_row >= grid->data_grid.visible_rows) {
        grid->data_grid.top_row = row_index - grid->data_grid.visible_rows + 1;
        scrolled = True;
    }
    if (scrolled)
        dg_reset_subpixel_y(grid);
    clamp_top(grid);
    redraw(grid);
    if (notify && changed) notify_selection(grid, NULL);
    return True;
}

Boolean XmDataGridGetSelectedIndices(Widget widget,
                                     Cardinal *row_index_return,
                                     Cardinal *column_index_return) {
    XmDataGridWidget grid;
    if (!widget || !XmIsDataGrid(widget) || widget->core.being_destroyed)
        return False;
    grid = (XmDataGridWidget)widget;
    if (grid->data_grid.selected_row < 0 ||
        grid->data_grid.selected_column < 0 ||
        (Cardinal)grid->data_grid.selected_row >= grid->data_grid.row_count ||
        (Cardinal)grid->data_grid.selected_column >= grid->data_grid.column_count)
        return False;
    if (row_index_return)
        *row_index_return = (Cardinal)grid->data_grid.selected_row;
    if (column_index_return)
        *column_index_return = (Cardinal)grid->data_grid.selected_column;
    return True;
}

/* Xt's default redisplay request clears the front window. Queue our complete
 * frame instead, after resource and geometry negotiation has finished. */
static Boolean BufferedSetValues(Widget old, Widget request, Widget widget,
                                ArgList args, Cardinal *count)
{
    if (SetValues(old, request, widget, args, count))
        _XmPaintInvalidate(widget);
    return False;
}
