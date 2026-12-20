/* Generic widget semantics and custom semantic providers. LGPL-2.0-or-later. */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif
#include <strings.h>
#include "AccessibleI.h"
#include "VendorSI.h"
#include <X11/IntrinsicP.h>
#include <X11/Shell.h>
#include <X11/StringDefs.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <Xm/ArrowB.h>
#include <Xm/BulletinB.h>
#include <Xm/CascadeB.h>
#include <Xm/CascadeBG.h>
#include <Xm/DialogS.h>
#include <Xm/GadgetP.h>
#include <Xm/MenuShell.h>
#include <Xm/PrimitiveP.h>
#include <Xm/RowColumnP.h>
#include <Xm/DisclosureP.h>
#include <Xm/Label.h>
#include <Xm/LabelG.h>
#include <Xm/ListP.h>
#include <Xm/InfoBar.h>
#include <Xm/BreadcrumbBar.h>
#include <Xm/TreeViewP.h>
#include <Xm/Calendar.h>
#include <Xm/DatePicker.h>
#include <Xm/TimePicker.h>
#include <Xm/DataGrid.h>
#include <Xm/SegmentedControl.h>
#include <Xm/ColorPickerP.h>
#include <Xm/DrawnB.h>
#include <Xm/Scale.h>
#include "CallbackI.h"
#include <Xm/Chip.h>
#include <Xm/Badge.h>
#include <Xm/IconLabel.h>
#include <Xm/Divider.h>
#include <Xm/Avatar.h>
#include <Xm/Link.h>
#include <Xm/SearchBox.h>
#include <Xm/Prompt.h>
#include <Xm/FormSection.h>
#include <Xm/EmptyState.h>
#include <Xm/Toast.h>
#include <Xm/TeachingTip.h>
#include <Xm/CommandPalette.h>
#include <Xm/Skeleton.h>
#include <Xm/RowActions.h>
#include <Xm/DropHighlight.h>
#include <Xm/StatusBar.h>
#include <Xm/Toolbar.h>
#include <Xm/SidebarP.h>
#include <Xm/HeaderBarP.h>
#include <Xm/StackLayoutP.h>
#include <Xm/FlexLayoutP.h>
#include <Xm/GridLayoutP.h>
#include <Xm/OverlayLayoutP.h>
#include <Xm/SplitLayoutP.h>
#include <Xm/DockLayoutP.h>
#include <Xm/AutoSuggestBox.h>
#include <Xm/NumberBoxP.h>
#include <Xm/PushB.h>
#include <Xm/PushBG.h>
#include <Xm/ProgressBar.h>
#include <Xm/ProgressRing.h>
#include <Xm/RatingControl.h>
#include <Xm/ScrollBar.h>
#include <Xm/Spinner.h>
#include <Xm/StepperP.h>
#include <Xm/LabeledScaleP.h>
#include <Xm/Text.h>
#include <Xm/TextP.h>
#include <Xm/TextF.h>
#include <Xm/ToggleB.h>
#include <Xm/ToggleBG.h>
#include <Xm/DisplayP.h>
#include <Xm/ToggleSwitch.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

typedef struct _XmAutoBridgeEntry {
  XtAppContext app;
  XmAccessibility *bridge;
  Boolean auto_owned;
  struct _XmAutoBridgeEntry *next;
} XmAutoBridgeEntry;

static XmAutoBridgeEntry *auto_bridges = NULL;

static XmAutoBridgeEntry *find_app_bridge(XtAppContext app) {
  XmAutoBridgeEntry *e;
  for (e = auto_bridges; e; e = e->next)
    if (e->app == app) return e;
  return NULL;
}

static void register_app_bridge(XmAccessibility *a, Boolean auto_owned) {
  XmAutoBridgeEntry *e;
  if (!a || !a->app) return;
  e = find_app_bridge(a->app);
  if (!e) {
    e = (XmAutoBridgeEntry *)calloc(1, sizeof(*e));
    if (!e) return;
    e->app = a->app;
    e->bridge = a;
    e->auto_owned = auto_owned;
    e->next = auto_bridges;
    auto_bridges = e;
  } else if (!e->bridge) {
    e->bridge = a;
    e->auto_owned = auto_owned;
  }
}

static void unregister_app_bridge(XmAccessibility *a) {
  XmAutoBridgeEntry **pp = &auto_bridges;
  while (*pp) {
    if ((*pp)->bridge == a) {
      XmAutoBridgeEntry *victim = *pp;
      *pp = victim->next;
      free(victim);
      return;
    }
    pp = &(*pp)->next;
  }
}

static Boolean parse_truthy(const char *s, Boolean *matched) {
  if (!s || !s[0]) { *matched = False; return False; }
  if (!strcmp(s, "1") || !strcasecmp(s, "true") ||
      !strcasecmp(s, "on") || !strcasecmp(s, "yes")) {
    *matched = True;
    return True;
  }
  if (!strcmp(s, "0") || !strcasecmp(s, "false") ||
      !strcasecmp(s, "off") || !strcasecmp(s, "no")) {
    *matched = True;
    return False;
  }
  *matched = False;
  return False;
}

static Boolean auto_accessibility_enabled(Widget widget) {
  const char *no_at = getenv("NO_AT_BRIDGE");
  const char *env = getenv("XM_ACCESSIBILITY");
  Boolean matched = False;
  Display *dpy;
  XrmDatabase db;
  if (no_at && parse_truthy(no_at, &matched) && matched)
    return False;
  if (env && env[0]) {
    Boolean val = parse_truthy(env, &matched);
    if (matched) return val;
  }
  if (!widget || !XtIsObject(widget)) return False;
  dpy = XtDisplayOfObject(widget);
  if (!dpy) return False;
  db = XtDatabase(dpy);
  if (db) {
    String app_name = NULL, app_class = NULL;
    char res_name[256], res_class[256];
    char *rep_type = NULL;
    XrmValue rm_val = {0, NULL};
    XtGetApplicationNameAndClass(dpy, &app_name, &app_class);
    snprintf(res_name, sizeof(res_name), "%s.enableAccessibility",
             (app_name && app_name[0]) ? app_name : "xm");
    snprintf(res_class, sizeof(res_class), "%s.EnableAccessibility",
             (app_class && app_class[0]) ? app_class : "Xm");
    if (XrmGetResource(db, res_name, res_class, &rep_type, &rm_val) &&
        rm_val.addr) {
      Boolean val = parse_truthy((const char *)rm_val.addr, &matched);
      if (matched) return val;
    }
    if (XrmGetResource(db, "xm.enableAccessibility", "Xm.EnableAccessibility",
                       &rep_type, &rm_val) && rm_val.addr) {
      Boolean val = parse_truthy((const char *)rm_val.addr, &matched);
      if (matched) return val;
    }
  }
  return False;
}

static int color_channel(Widget widget) {
  Widget owner = widget ? XtParent(widget) : NULL;
  if (owner && XmIsColorPicker(owner)) {
    XmColorPickerWidget picker = (XmColorPickerWidget)owner;
    for (unsigned i = 0; i < 4; ++i)
      if (picker->color_picker.channels[i] == widget) return (int)i;
    for (unsigned i = 0; i < 3; ++i)
      if (picker->color_picker.mode_channels[i] == widget) return (int)i+4;
  }
  return -1;
}

static int color_pencil(Widget widget) {
  Widget owner=widget?XtParent(widget):NULL;
  if(owner && XmIsColorPicker(owner)){
    XmColorPickerWidget p=(XmColorPickerWidget)owner;
    for(int i=0;i<24;++i)if(p->color_picker.pencils[i]==widget)return i;
  }
  return -1;
}

static void deferred_destroy(XtPointer, XtIntervalId *);
static Boolean sync_native_list(XmAccessibility *, XmAccessibleNode *);
static void list_changed(Widget, XtPointer, XtPointer);
static XmAccessibleId focused_identity(XmAccessibility *);
static Boolean search_clear_available(Widget);
static int bounded_text_length(const char *text) {
  const unsigned char *p = (const unsigned char *)text;
  size_t remaining = text ? strlen(text) : 0;
  size_t count = 0;
  while (p && remaining) {
    uint32_t scalar;
    size_t width;
    if (*p < 0x80) {
      scalar = *p; width = 1;
    } else if (remaining >= 2 && *p >= 0xc2 && *p <= 0xdf &&
               p[1] >= 0x80 && p[1] <= 0xbf) {
      scalar = ((uint32_t)(*p & 0x1f) << 6) | (uint32_t)(p[1] & 0x3f);
      width = 2;
    } else if (remaining >= 3 && *p >= 0xe0 && *p <= 0xef &&
               p[1] >= 0x80 && p[1] <= 0xbf &&
               p[2] >= 0x80 && p[2] <= 0xbf &&
               !(*p == 0xe0 && p[1] < 0xa0) &&
               !(*p == 0xed && p[1] >= 0xa0)) {
      scalar = ((uint32_t)(*p & 0x0f) << 12) |
               ((uint32_t)(p[1] & 0x3f) << 6) | (uint32_t)(p[2] & 0x3f);
      width = 3;
    } else if (remaining >= 4 && *p >= 0xf0 && *p <= 0xf4 &&
               p[1] >= 0x80 && p[1] <= 0xbf &&
               p[2] >= 0x80 && p[2] <= 0xbf && p[3] >= 0x80 && p[3] <= 0xbf &&
               !(*p == 0xf0 && p[1] < 0x90) &&
               !(*p == 0xf4 && p[1] >= 0x90)) {
      scalar = ((uint32_t)(*p & 0x07) << 18) |
               ((uint32_t)(p[1] & 0x3f) << 12) |
               ((uint32_t)(p[2] & 0x3f) << 6) | (uint32_t)(p[3] & 0x3f);
      width = 4;
    } else {
      scalar = 0xfffd; width = 1;
    }
    (void)scalar;
    if (count == (size_t)INT_MAX) return INT_MAX;
    ++count;
    p += width;
    remaining -= width;
  }
  return (int)count;
}

static int bounded_cardinal(Cardinal value) {
  return value > (Cardinal)INT_MAX ? INT_MAX : (int)value;
}

static int bounded_index_max(Cardinal count, int empty_value) {
  if (count == 0)
    return empty_value;
  return count > (Cardinal)INT_MAX ? INT_MAX : (int)count - 1;
}

static int bounded_text_position(XmTextPosition value) {
  if (value < (XmTextPosition)INT_MIN) return INT_MIN;
  return value > (XmTextPosition)INT_MAX ? INT_MAX : (int)value;
}

static int bounded_child_index(size_t value) {
  return value > (size_t)INT_MAX ? INT_MAX : (int)value;
}

/* Live-object indexes never allocate in proportion to historical IDs. */
static size_t id_hash(XmAccessibleId id, size_t capacity) {
  return ((size_t)id * UINT32_C(2654435761)) & (capacity - 1);
}
static size_t widget_hash(Widget widget, size_t capacity) {
  uintptr_t value = (uintptr_t)widget;
  value = (value >> 4) ^ (value >> 17);
  return (size_t)value & (capacity - 1);
}
static Boolean resize_index(XmAccessibility *a, size_t capacity, Boolean widgets) {
  XmAccessibleNode **buckets, *n;
  if (capacity > SIZE_MAX / sizeof(*buckets)) return False;
  buckets = (XmAccessibleNode **)calloc(capacity, sizeof(*buckets));
  if (!buckets) return False;
  for (n = a->nodes; n; n = n->next) {
    size_t index;
    if (widgets) {
      if (!n->widget) continue;
      index = widget_hash(n->widget, capacity);
      n->widget_next = buckets[index];
    } else {
      index = id_hash(n->id, capacity);
      n->id_next = buckets[index];
    }
    buckets[index] = n;
  }
  if (widgets) {
    free(a->widget_buckets); a->widget_buckets = buckets;
    a->widget_capacity = capacity;
  } else {
    free(a->id_buckets); a->id_buckets = buckets; a->id_capacity = capacity;
  }
  return True;
}
static Boolean reserve_index(XmAccessibility *a, Boolean widgets) {
  size_t capacity = widgets ? a->widget_capacity : a->id_capacity;
  size_t count = widgets ? a->widget_count : a->node_count;
  if (capacity && count < capacity) return True;
  if (capacity > SIZE_MAX / 2) return False;
  return resize_index(a, capacity ? capacity * 2 : 64, widgets);
}
static void shrink_indexes(XmAccessibility *a) {
  size_t capacity = a->id_capacity;
  while (capacity > 64 && a->node_count < capacity / 4) capacity /= 2;
  if (capacity && capacity != a->id_capacity) (void)resize_index(a, capacity, False);
  capacity = a->widget_capacity;
  while (capacity > 64 && a->widget_count < capacity / 4) capacity /= 2;
  if (capacity && capacity != a->widget_capacity) (void)resize_index(a, capacity, True);
}
XmAccessibleNode *_XmAccessibilityNode(XmAccessibility *a, XmAccessibleId id) {
  XmAccessibleNode *n;
  if (!a || !id || !a->id_capacity) return NULL;
  for (n = a->id_buckets[id_hash(id, a->id_capacity)]; n; n = n->id_next)
    if (n->id == id) return n;
  return NULL;
}
size_t _XmAccessibilityChildCount(XmAccessibility *a, XmAccessibleId id) {
  XmAccessibleNode *n = _XmAccessibilityNode(a, id);
  if (n && n->widget && XmIsList(n->widget)) (void)sync_native_list(a, n);
  return n ? n->child_count : 0;
}
XmAccessibleId _XmAccessibilityChildAt(XmAccessibility *a, XmAccessibleId id, size_t index) {
  XmAccessibleNode *n = _XmAccessibilityNode(a, id);
  if (n && n->widget && XmIsList(n->widget)) (void)sync_native_list(a, n);
  return n && index < n->child_count ? n->children[index]->id : 0;
}
int _XmAccessibilityIndexInParent(XmAccessibility *a, XmAccessibleId id) {
  XmAccessibleNode *n = _XmAccessibilityNode(a, id);
  return n && n->parent ? bounded_child_index(n->child_index) : -1;
}
static Boolean bind_widget(XmAccessibility *a, XmAccessibleNode *n, Widget widget) {
  size_t index;
  if (!reserve_index(a, True)) return False;
  index = widget_hash(widget, a->widget_capacity);
  n->widget = widget; n->widget_next = a->widget_buckets[index];
  a->widget_buckets[index] = n; ++a->widget_count;
  return True;
}
static void unbind_widget(XmAccessibility *a, XmAccessibleNode *n) {
  XmAccessibleNode **link;
  if (!n->widget) return;
  link = &a->widget_buckets[widget_hash(n->widget, a->widget_capacity)];
  while (*link && *link != n) link = &(*link)->widget_next;
  if (*link) { *link = n->widget_next; --a->widget_count; }
  n->widget_next = NULL;
}
void _XmAccessibilityDispatchDone(XmAccessibility *a) {
  if (!a || a->dispatch_depth) return;
  while (a->retired_nodes) {
    XmAccessibleNode *n = a->retired_nodes;
    a->retired_nodes = n->retired_next;
    free(n->list_selected); free(n);
  }
  if (a->destroy_requested && !a->deferred_destroy)
    a->deferred_destroy = XtAppAddTimeOut(a->app, 0, deferred_destroy, (XtPointer)a);
}
static Widget shell_for(Widget widget) {
  while (widget && !XtIsShell(widget))
    widget = XtParent(widget);
  return widget;
}
/* MenuShell has its own logical focus record. Keep its leaf focus distinct
 * from the owning WM frame, whose activation the override shell borrows. */
static Widget input_shell(XmAccessibility *a) {
  Window focus;
  int revert;
  Display *display;
  if (!a->root) return NULL;
  display = XtDisplayOfObject(a->root);
  XGetInputFocus(display, &focus, &revert);
  if (focus == None || focus == PointerRoot) return NULL;
  return shell_for(XtWindowToWidget(display, focus));
}
static Widget active_shell(XmAccessibility *a) {
  Widget shell = input_shell(a);
  while (shell && !XtIsWMShell(shell)) shell = shell_for(XtParent(shell));
  return shell;
}
static Widget focused_widget(XmAccessibility *a) {
  Widget shell = input_shell(a);
  return shell ? XmGetFocusWidget(shell) : NULL;
}
static Boolean menu_pane(Widget w) {
  unsigned char type;
  if (!w || !XmIsRowColumn(w)) return False;
  XtVaGetValues(w, XmNrowColumnType, &type, NULL);
  return type == XmMENU_PULLDOWN || type == XmMENU_POPUP || type == XmMENU_BAR;
}
static Boolean submenu_posted(Widget cascade, Widget submenu) {
  Widget parent;
  XWindowAttributes attributes;
  if (!submenu || !XtIsRealized(submenu) || !XmIsRowColumn(submenu) ||
      RC_CascadeBtn(submenu) != cascade) return False;
  parent = XtParent(submenu);
  if (!parent || !XmIsMenuShell(parent)) return False;
  return XGetWindowAttributes(XtDisplay(submenu), XtWindow(submenu), &attributes) &&
         attributes.map_state == IsViewable;
}
/* Mapping a MenuShell does not remap its already-managed menu children. Notify
 * the actual posting cascade as well so expanded follows native posting. */
static void menu_changed(XmAccessibility *a, Widget w) {
  WidgetList children;
  Cardinal count, k;
  if (menu_pane(w)) {
    Widget cascade = RC_CascadeBtn(w);
    if (cascade) XmAccessibilityChanged(a, XmAccessibilityWidget(a, cascade));
  } else if (XmIsMenuShell(w)) {
    XtVaGetValues(w, XtNchildren, &children, XtNnumChildren, &count, NULL);
    /* Snapshot IDs: notification can run client/provider code and retire nodes. */
    if (
#if SIZE_MAX <= UINT_MAX
        (size_t)count > SIZE_MAX / sizeof(XmAccessibleId) ||
#endif
        count > UINT_MAX / sizeof(XmAccessibleId))
      return;
    XmAccessibleId *ids = (XmAccessibleId *)XtMalloc(
	(Cardinal)(count * sizeof(*ids)));
    if (count != 0 && !ids)
      return;
    for (k = 0; k < count; ++k)
      ids[k] = menu_pane(children[k])
                   ? XmAccessibilityWidget(a, RC_CascadeBtn(children[k])) : 0;
    for (k = 0; k < count; ++k) if (ids[k]) XmAccessibilityChanged(a, ids[k]);
    XtFree((char *)ids);
  }
}
static void node_destroyed(Widget w, XtPointer data, XtPointer call) {
  XmAccessibility *a = (XmAccessibility *)data;
  XmAccessibleNode *n;
  (void)call;
  ++a->dispatch_depth;
  if (w == a->root) {
    a->root = NULL;
    for (n = a->nodes; n; n = n->next)
      if (n->parent == 1 && n->widget && n->widget != w) {
        a->root = n->widget;
        break;
      }
  }
  {
    XmAccessibleId id = XmAccessibilityWidget(a, w);
    n = _XmAccessibilityNode(a, id);
    if (n) {
      unbind_widget(a, n);
      n->widget = NULL;
      XmAccessibilityRemove(a, id);
      XmAccessibilityChanged(a, 1);
    }
  }
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
}
static void notify_focus(XmAccessibility *a) {
  Widget shell;
  XmAccessibleId active, next;
  if (a->destroy_requested) return;
  shell = active_shell(a);
  active = shell ? XmAccessibilityWidget(a, shell) : 0;
  next = focused_identity(a);
  if (active != a->active_shell_node) {
    XmAccessibleId previous = a->active_shell_node;
    a->active_shell_node = active;
    if (previous) XmAccessibilityChanged(a, previous);
    if (a->destroy_requested) return;
    if (active) XmAccessibilityChanged(a, active);
  }
  if (a->destroy_requested) return;
  if (next != a->focused_node) {
    XmAccessibleId previous = a->focused_node;
    a->focused_node = next;
    if (previous)
      XmAccessibilityChanged(a, previous);
    if (a->destroy_requested) return;
    if (next)
      XmAccessibilityChanged(a, next);
  }
}
/* Ancestor geometry can change descendants' SHOWING without generating an
 * event on those descendants. Snapshot live native IDs before notifying: a
 * provider/transport callback may retire widgets or the bridge reentrantly.
 * Custom provider geometry remains explicitly owned by that provider.
 */
static void native_descendants_changed(XmAccessibility *a, XmAccessibleId id) {
  XmAccessibleNode *ancestor = _XmAccessibilityNode(a, id), *node;
  XmAccessibleId *ids;
  size_t count = 0, k;
  Widget root;
  if (!ancestor || !(root = ancestor->widget) || a->destroy_requested ||
      a->node_count > SIZE_MAX / sizeof(*ids)) return;
  ids = calloc(a->node_count ? a->node_count : 1, sizeof(*ids));
  if (!ids) return;
  for (node = a->nodes; node; node = node->next) {
    Widget current = node->list_owner ? node->list_owner : node->widget;
    if (!current || node->id == id) continue;
    for (; current; current = XtParent(current)) {
      if (current == root) { ids[count++] = node->id; break; }
      if (XtIsShell(current)) break;
    }
  }
  for (k = 0; k < count && !a->destroy_requested; ++k)
    if (_XmAccessibilityNode(a, ids[k])) XmAccessibilityChanged(a, ids[k]);
  free(ids);
}
static void widget_event(Widget w, XtPointer data, XEvent *event,
                         Boolean *cont) {
  XmAccessibility *a = (XmAccessibility *)data;
  (void)event;
  (void)cont;
  if (a == NULL || w == NULL || event == NULL) return;
  ++a->dispatch_depth;
  notify_focus(a);
  if (event->type == MapNotify || event->type == UnmapNotify) menu_changed(a, w);
  if (XmIsList(w)) list_changed(w, a, NULL);
  {
    XmAccessibleId id = XmAccessibilityWidget(a, w);
    XmAccessibilityChanged(a, id);
    if (event->type == MapNotify || event->type == UnmapNotify ||
        event->type == ConfigureNotify)
      native_descendants_changed(a, id);
  }
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
}
/* Raw handlers preserve native event selection. Xt invokes these before its
 * translation manager; consumption stops both later handlers and actions. The
 * independent key lookup must not advance the widget's XIM/compose context. */
static void native_key_event(Widget w, XtPointer data, XEvent *event,
                             Boolean *cont) {
  XmAccessibility *a = (XmAccessibility *)data;
  XKeyEvent key;
  KeySym symbol = NoSymbol;
  char local[64], encoded[5];
  const char *label;
  uint32_t scalar = 0;
  Boolean is_text = False, consumed;
  if (a == NULL || w == NULL || event == NULL) return;
  if (event->type != KeyPress && event->type != KeyRelease) return;
  if (a->destroy_requested || a->status != XmACCESSIBILITY_CONNECTED) return;
  ++a->dispatch_depth;
  key = event->xkey;
  (void)XLookupString(&key, local, sizeof(local), &symbol, NULL);
  if ((symbol >= 0x20 && symbol <= 0x7e) || (symbol >= 0xa0 && symbol <= 0xff))
    scalar = (uint32_t)symbol;
  else if ((symbol & 0xff000000UL) == 0x01000000UL)
    scalar = (uint32_t)(symbol & 0x00ffffffUL);
  if (scalar && scalar <= 0x10ffff && !(scalar >= 0xd800 && scalar <= 0xdfff) &&
      iswprint((wint_t)scalar)) {
    if (scalar < 0x80) { encoded[0] = (char)scalar; encoded[1] = 0; }
    else if (scalar < 0x800) {
      encoded[0] = (char)(0xc0 | (scalar >> 6));
      encoded[1] = (char)(0x80 | (scalar & 63)); encoded[2] = 0;
    } else if (scalar < 0x10000) {
      encoded[0] = (char)(0xe0 | (scalar >> 12));
      encoded[1] = (char)(0x80 | ((scalar >> 6) & 63));
      encoded[2] = (char)(0x80 | (scalar & 63)); encoded[3] = 0;
    } else {
      encoded[0] = (char)(0xf0 | (scalar >> 18));
      encoded[1] = (char)(0x80 | ((scalar >> 12) & 63));
      encoded[2] = (char)(0x80 | ((scalar >> 6) & 63));
      encoded[3] = (char)(0x80 | (scalar & 63)); encoded[4] = 0;
    }
    label = encoded; is_text = True;
  } else {
    /* Legacy keysyms have stable X11 names. Do not mistake an XIM commit or a
     * guessed character for the physical event's string. */
    label = XKeysymToString(symbol);
    if (!label) label = "";
  }
  consumed = _XmAccessibilityTransportKey(a, &key, symbol, label, is_text);
  if ((consumed || w->core.being_destroyed) && cont != NULL) *cont = False;
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
}
static void text_value_changed(Widget w, XtPointer data, XtPointer call) {
  (void)call;
  XmAccessibilityChanged((XmAccessibility *)data,
                         XmAccessibilityWidget((XmAccessibility *)data, w));
}
static void color_value_changed(Widget w, XtPointer data, XtPointer call) {
  XmAccessibility *a = data;XmColorPickerWidget picker = (XmColorPickerWidget)w;
  XmAccessibleId ids[32];(void)call;
  if (a->destroy_requested) return;
  ++a->dispatch_depth;
  ids[0] = XmAccessibilityWidget(a, w);
  for (unsigned i = 0; i < 4; ++i)
    ids[i+1] = XmAccessibilityWidget(a, picker->color_picker.channels[i]);
  for (unsigned i = 0; i < 3; ++i)
    ids[i+5] = XmAccessibilityWidget(a, picker->color_picker.mode_channels[i]);
  for(unsigned i=0;i<24;++i)ids[i+8]=XmAccessibilityWidget(a,picker->color_picker.pencils[i]);
  for (unsigned i = 0; i < 32 && !a->destroy_requested; ++i)
    if (ids[i] && _XmAccessibilityNode(a, ids[i])) XmAccessibilityChanged(a, ids[i]);
  --a->dispatch_depth;_XmAccessibilityDispatchDone(a);
}
static void split_value_changed(Widget w, XtPointer data, XtPointer call) {
  XmAccessibility *a = (XmAccessibility *)data;
  XmAccessibleId ids[2];
  Widget div;
  (void)call;
  if (!a || a->destroy_requested) return;
  ++a->dispatch_depth;
  ids[0] = XmAccessibilityWidget(a, w);
  div = XmSplitLayoutGetDivider(w);
  ids[1] = div ? XmAccessibilityWidget(a, div) : XmACCESSIBLE_NONE;
  for (unsigned i = 0; i < 2 && !a->destroy_requested; ++i)
    if (ids[i] && _XmAccessibilityNode(a, ids[i]))
      XmAccessibilityChanged(a, ids[i]);
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
}
static const char *scroll_callbacks[] = {
    XmNvalueChangedCallback, XmNdragCallback,          XmNincrementCallback,
    XmNdecrementCallback,    XmNpageIncrementCallback, XmNpageDecrementCallback,
    XmNtoTopCallback,        XmNtoBottomCallback};
static void add_widgets(XmAccessibility *, Widget, XmAccessibleId);
static void resource_changed(Widget hooks, XtPointer data, XtPointer call) {
  XmAccessibility *a = (XmAccessibility *)data;
  XtChangeHookData change = (XtChangeHookData)call;
  XmAccessibleId id;
  (void)hooks;
  if (a->auto_owned && !a->destroy_requested && change && change->type &&
      change->widget &&
      (!strcmp(change->type, XtHmanageChildren) ||
       !strcmp(change->type, XtHrealizeWidget))) {
    Widget sh = shell_for(change->widget);
    if (sh && !XmIsDisplay(sh) && !XmIsMenuShell(sh) &&
        XmAccessibilityWidget(a, sh)) {
      add_widgets(a, sh, 1);
    }
  }
  if (!strcmp(change->type, XtHsetValues) && XmIsColorPicker(change->widget) &&
      XmAccessibilityWidget(a, change->widget)) color_value_changed(change->widget, a, NULL);
  if (!strcmp(change->type, XtHsetValues) && XmIsSplitLayout(change->widget) &&
      XmAccessibilityWidget(a, change->widget)) split_value_changed(change->widget, a, NULL);
  if (!strcmp(change->type, XtHsetValues) && (XmIsScrollBar(change->widget) || XmIsList(change->widget)) &&
      (id = XmAccessibilityWidget(a, change->widget)))
    { if (XmIsList(change->widget)) list_changed(change->widget, a, NULL);
      else XmAccessibilityChanged(a, id); }
}
static void watch_display(XmAccessibility *a, Widget widget) {
  XmAccessibleDisplayHook *hook;
  if (a == NULL || widget == NULL || !XtIsObject(widget))
    return;
  Widget hooks = XtHooksOfDisplay(XtDisplayOfObject(widget));
  for (hook = a->display_hooks; hook; hook = hook->next)
    if (hook->hooks == hooks)
      return;
  hook = (XmAccessibleDisplayHook *)XtMalloc(sizeof(*hook));
  if (!hook)
    return;
  hook->hooks = hooks;
  hook->next = a->display_hooks;
  a->display_hooks = hook;
  XtAddCallback(hooks, XtNchangeHook, resource_changed, (XtPointer)a);
}
static void disclosure_changed(Widget w, XtPointer data, XtPointer call) {
  XmAccessibility *a = (XmAccessibility *)data;
  XmAccessibleId parent = XmAccessibilityWidget(a, w);
  XmAccessibleNode *n;
  (void)call;
  ++a->dispatch_depth;
  XmAccessibilityChanged(a, parent);
  for (n = a->nodes; n; n = n->next)
    if (n->parent == parent && n->widget != XmDisclosureGetContent(w))
      XmAccessibilityChanged(a, n->id);
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
}
static void children_changed(XmAccessibleNode *node) {
  if (node->children_serial != UINT64_MAX) ++node->children_serial;
}
static XmAccessibleNode *add_node(XmAccessibility *a, XmAccessibleId parent) {
  XmAccessibleNode *n, *p = parent ? _XmAccessibilityNode(a, parent) : NULL;
  size_t index;
  if (a->next_id == UINT32_MAX || (parent && (!p || p->child_count >= INT_MAX)) ||
      !reserve_index(a, False)) return NULL;
  if (p && p->child_count == p->child_capacity) {
    size_t capacity = p->child_capacity ? p->child_capacity * 2 : 4;
    XmAccessibleNode **children;
    if (capacity < p->child_capacity || capacity > SIZE_MAX / sizeof(*children)) return NULL;
    children = (XmAccessibleNode **)realloc(p->children, capacity * sizeof(*children));
    if (!children) return NULL;
    p->children = children; p->child_capacity = capacity;
  }
  n = (XmAccessibleNode *)calloc(1, sizeof(*n));
  if (!n) return NULL;
  n->id = ++a->next_id; n->parent = parent;
  if (p) { n->child_index = p->child_count; p->children[p->child_count++] = n; children_changed(p); }
  n->next = a->nodes;
  if (n->next) n->next->previous = n;
  a->nodes = n;
  index = id_hash(n->id, a->id_capacity);
  n->id_next = a->id_buckets[index]; a->id_buckets[index] = n; ++a->node_count;
  return n;
}
XmAccessibleId XmAccessibilityWidget(XmAccessibility *a, Widget w) {
  XmAccessibleNode *n;
  if (!a || !w || !a->widget_capacity) return 0;
  for (n = a->widget_buckets[widget_hash(w, a->widget_capacity)]; n; n = n->widget_next)
    if (n->widget == w) return n->id;
  return 0;
}
static int native_item_position(XmAccessibility *a, XmAccessibleNode *n) {
  XmAccessibleNode *parent = n ? _XmAccessibilityNode(a, n->parent) : NULL;
  XmListWidget list;
  int k;
  if (!n || !n->list_owner || !parent || parent->widget != n->list_owner ||
      !XmIsList(parent->widget) || parent->widget->core.being_destroyed) return -1;
  list = (XmListWidget)parent->widget;
  k = n->list_position;
  if (k >= 0 && k < list->list.itemCount && list->list.InternalList[k]->accessible_identity == n->list_token) return k;
  for (k = 0; k < list->list.itemCount; ++k)
    if (list->list.InternalList[k]->accessible_identity == n->list_token) return k;
  return -1;
}
static Boolean sync_native_list(XmAccessibility *a, XmAccessibleNode *parent) {
  XmListWidget list = (XmListWidget)parent->widget;
  XmAccessibleNode **old = NULL, **next = NULL, **buckets = NULL;
  size_t old_count = parent->child_count, count, capacity = 4, k, j, custom = 0;
  XmAccessibleId first_new = a->next_id;
  Boolean complete = False;
  XmAccessibleId *selected = NULL;
  size_t selected_count = 0;
  Boolean selection_changed = False;
  if (parent->list_sync_busy) return parent->list_sync_valid;
  if (!parent->widget || !XmIsList(parent->widget) || parent->widget->core.being_destroyed) return False;
  if (parent->list_sync_valid && list->list.accessibility_revision != UINT64_MAX &&
      parent->list_revision == list->list.accessibility_revision) return True;
  parent->list_sync_busy = True;
  count = (size_t)list->list.itemCount;
  for (k = 0; k < old_count; ++k) if (!parent->children[k]->list_owner) ++custom;
  if (count > INT_MAX || custom > SIZE_MAX / sizeof(*next) ||
      count > SIZE_MAX / sizeof(*next) - custom) goto done;
  if (old_count > SIZE_MAX / 2) goto done;
  while (capacity < old_count * 2) {
    if (capacity > SIZE_MAX / 2) goto done;
    capacity *= 2;
  }
  old = calloc(old_count ? old_count : 1, sizeof(*old));
  next = calloc(count + custom ? count + custom : 1, sizeof(*next));
  buckets = calloc(capacity, sizeof(*buckets));
  selected = calloc(count ? count : 1, sizeof(*selected));
  if (!old || !next || !buckets || !selected) goto done;
  if (old_count) memcpy(old, parent->children, old_count * sizeof(*old));
  for (k = 0; k < old_count; ++k) if (old[k]->list_owner) {
    j = (size_t)(old[k]->list_token ^ (old[k]->list_token >> 32)) & (capacity - 1);
    old[k]->list_hash_next = buckets[j]; buckets[j] = old[k];
  }
  for (k = 0; k < count; ++k) {
    uint64_t token = list->list.InternalList[k]->accessible_identity;
    XmAccessibleNode *n;
    if (!token) goto done;
    j = (size_t)(token ^ (token >> 32)) & (capacity - 1);
    for (n = buckets[j]; n && n->list_token != token; n = n->list_hash_next) {}
    if (!n) {
      n = add_node(a, parent->id);
      if (!n) goto done;
      n->list_owner = (Widget)list; n->list_token = token;
    }
    n->list_position = (int)k;
    next[k] = n;
    if (list->list.InternalList[k]->selected)
      selected[selected_count++] = n->id;
  }
  j = count;
  for (k = 0; k < old_count; ++k) if (!old[k]->list_owner) next[j++] = old[k];
  /* Remove retired tokens before publishing new children in their real order. */
  for (k = 0; k < old_count; ++k)
    if (old[k]->list_owner && native_item_position(a, old[k]) < 0)
      XmAccessibilityRemove(a, old[k]->id);
  if (count + custom) memcpy(parent->children, next, (count + custom) * sizeof(*next));
  parent->child_count = count + custom;
  children_changed(parent);
  for (k = 0; k < parent->child_count; ++k) parent->children[k]->child_index = k;
  selection_changed = parent->list_selected_count != selected_count ||
      (selected_count && memcmp(parent->list_selected, selected, selected_count * sizeof(*selected)));
  free(parent->list_selected); parent->list_selected = selected;
  parent->list_selected_count = selected_count; selected = NULL;
  complete = True;
done:
  if (!complete) {
    /* Roll back unpublished admissions. Old IDs remain fail-closed because all
     * queries/actions validate their token against the current native model. */
    for (k = parent->child_count; k > 0; --k)
      if (parent->children[k-1]->id > first_new) XmAccessibilityRemove(a, parent->children[k-1]->id);
  }
  free(selected); free(buckets); free(old); free(next);
  parent->list_sync_valid = complete;
  if (complete) parent->list_revision = list->list.accessibility_revision;
  parent->list_sync_busy = False;
  if (complete) for (k = 0; k < parent->child_count && !a->destroy_requested; ++k)
    if (parent->children[k]->id > first_new) XmAccessibilityChanged(a, parent->children[k]->id);
  if (complete && selection_changed) {
    _XmAccessibilityTransportSelectionChanged(a, parent->id);
  }
  return complete;
}
static XmAccessibleId focused_identity(XmAccessibility *a) {
  Widget w = focused_widget(a);
  XmAccessibleNode *parent = _XmAccessibilityNode(a, XmAccessibilityWidget(a, w));
  if (parent && XmIsList(w) && sync_native_list(a, parent)) {
    int position = ((XmListWidget)w)->list.CurrentKbdItem;
    if (position >= 0 && (size_t)position < parent->child_count && parent->children[position]->list_owner)
      return parent->children[position]->id;
  }
  return parent ? parent->id : 0;
}
static void list_changed(Widget w, XtPointer data, XtPointer call) {
  XmAccessibility *a = data;
  XmAccessibleNode *parent;
  XmAccessibleId *ids;
  size_t k, count;
  (void)call;
  ++a->dispatch_depth;
  parent = _XmAccessibilityNode(a, XmAccessibilityWidget(a, w));
  if (!parent || !sync_native_list(a, parent)) goto done;
  count = parent->child_count;
  ids = calloc(count ? count : 1, sizeof(*ids));
  if (!ids) goto done;
  for (k = 0; k < count; ++k) ids[k] = parent->children[k]->id;
  XmAccessibilityChanged(a, parent->id);
  for (k = 0; k < count && !a->destroy_requested; ++k) XmAccessibilityChanged(a, ids[k]);
  free(ids);
  notify_focus(a);
done:
  --a->dispatch_depth; _XmAccessibilityDispatchDone(a);
}
static void add_widgets(XmAccessibility *a, Widget w, XmAccessibleId parent) {
  XmAccessibleId id = XmAccessibilityWidget(a, w);
  WidgetList children = NULL;
  Cardinal count = 0, i;
  XmAccessibleNode *n;
  if (!id) {
    watch_display(a, w);
    n = add_node(a, parent);
    if (!n)
      return;
    if (!bind_widget(a, n, w)) { XmAccessibilityRemove(a, n->id); return; }
    if (XmIsScrollBar(w)) {
      size_t k;
      for (k = 0; k < XtNumber(scroll_callbacks); ++k)
        XtAddCallback(w, scroll_callbacks[k], text_value_changed, (XtPointer)a);
    }
    id = n->id;
    if (XmIsList(w)) XtAddCallback(w, XmNaccessibilityChangedCallback, list_changed, a);
    XtAddCallback(w, XmNdestroyCallback, node_destroyed, (XtPointer)a);
    if (XmIsDisclosure(w))
      XtAddCallback(w, XmNdisclosureStateCallback, disclosure_changed,
                    (XtPointer)a);
    if (XmIsText(w) || XmIsTextField(w))
      XtAddCallback(w, XmNvalueChangedCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsToggleSwitch(w))
      XtAddCallback(w, XmNvalueChangedCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsProgressBar(w))
      XtAddCallback(w, XmNprogressValueChangedCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsProgressRing(w))
      XtAddCallback(w, XmNprogressValueChangedCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsSpinner(w))
      XtAddCallback(w, XmNspinnerStateChangedCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsColorPicker(w)) {
      XtAddCallback(w, XmNcolorPickerValueChangedCallback, color_value_changed, (XtPointer)a);
      XtAddCallback(w, XmNcolorPickerPreviewCallback, color_value_changed, (XtPointer)a);
    }
    if (XmIsRatingControl(w))
      XtAddCallback(w, XmNratingValueChangedCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsInfoBar(w))
      XtAddCallback(w, XmNinfoDismissCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsBreadcrumbBar(w))
      XtAddCallback(w, XmNbreadcrumbCurrentChangedCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsTreeView(w)) {
      XtAddCallback(w, XmNtreeViewSelectionCallback, text_value_changed,
                    (XtPointer)a);
      XtAddCallback(w, XmNtreeViewExpansionCallback, text_value_changed,
                    (XtPointer)a);
    }
    if (XmIsCalendar(w))
      XtAddCallback(w, XmNcalendarDateChangedCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsDatePicker(w))
      XtAddCallback(w, XmNdatePickerDateChangedCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsTimePicker(w))
      XtAddCallback(w, XmNtimePickerValueChangedCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsDataGrid(w))
      XtAddCallback(w, XmNdataGridSelectionCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsSegmentedControl(w))
      XtAddCallback(w, XmNSegmentedSelectionCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsChip(w)) {
      XtAddCallback(w, XmNchipActivateCallback, text_value_changed,
                    (XtPointer)a);
      XtAddCallback(w, XmNchipRemoveCallback, text_value_changed,
                    (XtPointer)a);
    }
    if (XmIsLink(w))
      XtAddCallback(w, XmNlinkActivateCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsSearchBox(w)) {
      XtAddCallback(w, XmNsearchQueryChangedCallback, text_value_changed,
                    (XtPointer)a);
      XtAddCallback(w, XmNsearchCommittedCallback, text_value_changed,
                    (XtPointer)a);
      XtAddCallback(w, XmNsearchClearedCallback, text_value_changed,
                    (XtPointer)a);
    }
    if (XmIsNumberBox(w))
      XtAddCallback(w, XmNnumberValueChangedCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsStepper(w))
      XtAddCallback(w, XmNstepperValueChangedCallback, text_value_changed,
                    (XtPointer)a);
    if (XmIsLabeledScale(w)) {
      XtAddCallback(w, XmNlabeledScaleValueChangedCallback, text_value_changed,
                    (XtPointer)a);
      XtAddCallback(w, XmNlabeledScaleDragCallback, text_value_changed,
                    (XtPointer)a);
    }
    if (XmIsSplitLayout(w)) {
      XtAddCallback(w, XmNsplitPositionChangedCallback, split_value_changed,
                    (XtPointer)a);
      XtAddCallback(w, XmNsplitDragCallback, split_value_changed,
                    (XtPointer)a);
    }
    if (XtIsWidget(w)) {
      XtAddEventHandler(w,
                        FocusChangeMask | StructureNotifyMask |
                            PropertyChangeMask | KeyReleaseMask |
                            ButtonReleaseMask,
                        False, widget_event, (XtPointer)a);
      XtInsertRawEventHandler(w, KeyPressMask | KeyReleaseMask, False,
                              native_key_event, (XtPointer)a, XtListHead);
    }
  }
  if (XtIsWidget(w)) {
    CoreWidget core = (CoreWidget)w;
    for (i = 0; i < core->core.num_popups; i++)
      add_widgets(a, core->core.popup_list[i],
                  XmIsDialogShell(core->core.popup_list[i]) ? 1 : id);
  }
  if (XtIsComposite(w)) {
    XtVaGetValues(w, XtNchildren, &children, XtNnumChildren, &count, NULL);
    for (i = 0; i < count; i++)
      add_widgets(a, children[i], id);
  }
  if (XmIsList(w)) (void)sync_native_list(a, _XmAccessibilityNode(a, id));
}
XmAccessibility *XmAccessibilityCreate(Widget root, const char *name) {
  XmAccessibility *a;
  XmAccessibleNode *n;
  if (!root)
    return NULL;
  a = (XmAccessibility *)XtCalloc(1, sizeof(*a));
  if (!a)
    return NULL;
  a->root = root;
  a->app = XtWidgetToApplicationContext(root);
  a->name = XtNewString(name ? name : XtName(root));
  if (!a->name) {
    XmAccessibilityDestroy(a);
    return NULL;
  }
  a->status = XmACCESSIBILITY_NOT_BUILT;
  n = add_node(a, 0);
  if (!n) { XmAccessibilityDestroy(a); return NULL; }
  add_widgets(a, root, 1);
  register_app_bridge(a, False);
  return a;
}
XmAccessibility *XmAccessibilityGetDefault(Widget widget) {
  XtAppContext app;
  XmAutoBridgeEntry *entry;
  Widget top_shell;
  Display *dpy;
  String app_name = NULL, app_class = NULL;
  XmAccessibility *a;
  if (!widget || !XtIsObject(widget)) return NULL;
  app = XtWidgetToApplicationContext(widget);
  if (!app) return NULL;
  entry = find_app_bridge(app);
  if (entry && entry->bridge) {
    if (entry->bridge->destroy_requested) return NULL;
    if (entry->auto_owned) {
      top_shell = shell_for(widget);
      if (top_shell && !XmIsDisplay(top_shell) && !XmIsMenuShell(top_shell)) {
        if (!XmAccessibilityWidget(entry->bridge, top_shell))
          (void)XmAccessibilityAttachShell(entry->bridge, top_shell);
        else if (!XmAccessibilityWidget(entry->bridge, widget))
          add_widgets(entry->bridge, top_shell, 1);
      }
    }
    return entry->bridge;
  }
  if (!auto_accessibility_enabled(widget)) return NULL;
  top_shell = shell_for(widget);
  while (top_shell && XmIsMenuShell(top_shell) && XtParent(top_shell))
    top_shell = shell_for(XtParent(top_shell));
  if (!top_shell || XmIsDisplay(top_shell) || XmIsMenuShell(top_shell) ||
      top_shell->core.being_destroyed)
    return NULL;
  dpy = XtDisplayOfObject(top_shell);
  if (dpy) XtGetApplicationNameAndClass(dpy, &app_name, &app_class);
  a = XmAccessibilityCreate(
      top_shell, (app_name && app_name[0]) ? app_name : XtName(top_shell));
  if (!a) return NULL;
  a->auto_owned = True;
  entry = find_app_bridge(app);
  if (entry && entry->bridge == a) entry->auto_owned = True;
  (void)XmAccessibilityConnect(a);
  return a;
}
void _XmAccessibilityAutoRealizeShell(Widget shell) {
  XtAppContext app;
  XmAutoBridgeEntry *entry;
  if (!shell || !XtIsShell(shell) || XmIsDisplay(shell) ||
      XmIsMenuShell(shell) || shell->core.being_destroyed)
    return;
  app = XtWidgetToApplicationContext(shell);
  entry = app ? find_app_bridge(app) : NULL;
  if (entry && entry->bridge) {
    if (!entry->auto_owned || entry->bridge->destroy_requested) return;
    if (XmAccessibilityWidget(entry->bridge, shell)) {
      add_widgets(entry->bridge, shell, 1);
      XmAccessibilityChanged(entry->bridge, 1);
    } else {
      (void)XmAccessibilityAttachShell(entry->bridge, shell);
    }
    if (!entry->bridge->transport)
      (void)XmAccessibilityConnect(entry->bridge);
    return;
  }
  if (!auto_accessibility_enabled(shell)) return;
  (void)XmAccessibilityGetDefault(shell);
}
void _XmAccessibilityAutoDestroyShell(Widget shell) {
  XtAppContext app;
  XmAutoBridgeEntry *entry;
  XmAccessibleNode *root;
  size_t i;
  if (!shell || XmIsDisplay(shell) || XmIsMenuShell(shell)) return;
  app = XtWidgetToApplicationContext(shell);
  entry = app ? find_app_bridge(app) : NULL;
  if (!entry || !entry->bridge || !entry->auto_owned) return;
  root = _XmAccessibilityNode(entry->bridge, 1);
  if (root) {
    for (i = 0; i < root->child_count; ++i) {
      Widget w = root->children[i] ? root->children[i]->widget : NULL;
      if (w && w != shell && !w->core.being_destroyed &&
          XtIsShell(w) && !XmIsDisplay(w) && !XmIsMenuShell(w))
        return;
    }
  }
  XmAccessibilityDestroy(entry->bridge);
}
Boolean XmAccessibilityAttachShell(XmAccessibility *a, Widget shell) {
  if (!a || !shell || !XtIsShell(shell) ||
      XtWidgetToApplicationContext(shell) != a->app)
    return False;
  if (!a->root)
    a->root = shell;
  add_widgets(a, shell, 1);
  XmAccessibilityChanged(a, 1);
  return True;
}
void XmAccessibilityRefresh(XmAccessibility *a) {
  XmAccessibleNode *root;
  size_t i;
  if (!a || !(root = _XmAccessibilityNode(a, 1))) return;
  ++a->dispatch_depth;
  for (i = 0; i < root->child_count; ++i) {
    XmAccessibleNode *n = root->children[i];
    if (n->widget) add_widgets(a, n->widget, 1);
  }
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
}
XmAccessibleId XmAccessibilityRoot(XmAccessibility *a) { return a ? 1 : 0; }
static XmAccessibleId add_impl(XmAccessibility *a, XmAccessibleId parent,
                                  const XmAccessibleProvider *provider,
                                  XtPointer data) {
  XmAccessibleNode *n;
  if (!a || !provider || !provider->query || !_XmAccessibilityNode(a, parent))
    return 0;
  n = add_node(a, parent);
  if (!n)
    return 0;
  n->provider = *provider;
  n->data = data;
  {
    XmAccessibleId id = n->id;
    XmAccessibilityChanged(a, parent);
    if (_XmAccessibilityNode(a, id)) XmAccessibilityChanged(a, id);
    return _XmAccessibilityNode(a, id) ? id : 0;
  }
}
static void remove_callbacks(XmAccessibility *a, XmAccessibleNode *n) {
  if (n->widget) {
    if (XmIsList(n->widget)) XtRemoveCallback(n->widget, XmNaccessibilityChangedCallback, list_changed, a);
    if (XmIsScrollBar(n->widget)) {
      size_t k;
      for (k = 0; k < XtNumber(scroll_callbacks); ++k)
        XtRemoveCallback(n->widget, scroll_callbacks[k], text_value_changed,
                         (XtPointer)a);
    }
    XtRemoveCallback(n->widget, XmNdestroyCallback, node_destroyed,
                     (XtPointer)a);
    if (XmIsDisclosure(n->widget))
      XtRemoveCallback(n->widget, XmNdisclosureStateCallback,
                       disclosure_changed, (XtPointer)a);
    if (XmIsText(n->widget) || XmIsTextField(n->widget))
      XtRemoveCallback(n->widget, XmNvalueChangedCallback, text_value_changed,
                       (XtPointer)a);
    if (XmIsToggleSwitch(n->widget))
      XtRemoveCallback(n->widget, XmNvalueChangedCallback, text_value_changed,
                       (XtPointer)a);
    if (XmIsProgressBar(n->widget))
      XtRemoveCallback(n->widget, XmNprogressValueChangedCallback,
                       text_value_changed, (XtPointer)a);
    if (XmIsProgressRing(n->widget))
      XtRemoveCallback(n->widget, XmNprogressValueChangedCallback,
                       text_value_changed, (XtPointer)a);
    if (XmIsSpinner(n->widget))
      XtRemoveCallback(n->widget, XmNspinnerStateChangedCallback,
                       text_value_changed, (XtPointer)a);
    if (XmIsColorPicker(n->widget)) {
      XtRemoveCallback(n->widget, XmNcolorPickerValueChangedCallback, color_value_changed, (XtPointer)a);
      XtRemoveCallback(n->widget, XmNcolorPickerPreviewCallback, color_value_changed, (XtPointer)a);
    }
    if (XmIsRatingControl(n->widget))
      XtRemoveCallback(n->widget, XmNratingValueChangedCallback,
                       text_value_changed, (XtPointer)a);
    if (XmIsInfoBar(n->widget))
      XtRemoveCallback(n->widget, XmNinfoDismissCallback, text_value_changed,
                       (XtPointer)a);
    if (XmIsBreadcrumbBar(n->widget))
      XtRemoveCallback(n->widget, XmNbreadcrumbCurrentChangedCallback,
                       text_value_changed, (XtPointer)a);
    if (XmIsTreeView(n->widget)) {
      XtRemoveCallback(n->widget, XmNtreeViewSelectionCallback,
                       text_value_changed, (XtPointer)a);
      XtRemoveCallback(n->widget, XmNtreeViewExpansionCallback,
                       text_value_changed, (XtPointer)a);
    }
    if (XmIsCalendar(n->widget))
      XtRemoveCallback(n->widget, XmNcalendarDateChangedCallback,
                       text_value_changed, (XtPointer)a);
    if (XmIsDatePicker(n->widget))
      XtRemoveCallback(n->widget, XmNdatePickerDateChangedCallback,
                       text_value_changed, (XtPointer)a);
    if (XmIsTimePicker(n->widget))
      XtRemoveCallback(n->widget, XmNtimePickerValueChangedCallback,
                       text_value_changed, (XtPointer)a);
    if (XmIsDataGrid(n->widget))
      XtRemoveCallback(n->widget, XmNdataGridSelectionCallback,
                       text_value_changed, (XtPointer)a);
    if (XmIsSegmentedControl(n->widget))
      XtRemoveCallback(n->widget, XmNSegmentedSelectionCallback,
                       text_value_changed, (XtPointer)a);
    if (XmIsChip(n->widget)) {
      XtRemoveCallback(n->widget, XmNchipActivateCallback, text_value_changed,
                       (XtPointer)a);
      XtRemoveCallback(n->widget, XmNchipRemoveCallback, text_value_changed,
                       (XtPointer)a);
    }
    if (XmIsLink(n->widget))
      XtRemoveCallback(n->widget, XmNlinkActivateCallback, text_value_changed,
                       (XtPointer)a);
    if (XmIsSearchBox(n->widget)) {
      XtRemoveCallback(n->widget, XmNsearchQueryChangedCallback,
                       text_value_changed, (XtPointer)a);
      XtRemoveCallback(n->widget, XmNsearchCommittedCallback,
                       text_value_changed, (XtPointer)a);
      XtRemoveCallback(n->widget, XmNsearchClearedCallback,
                       text_value_changed, (XtPointer)a);
    }
    if (XmIsNumberBox(n->widget))
      XtRemoveCallback(n->widget, XmNnumberValueChangedCallback,
                       text_value_changed, (XtPointer)a);
    if (XmIsStepper(n->widget))
      XtRemoveCallback(n->widget, XmNstepperValueChangedCallback,
                       text_value_changed, (XtPointer)a);
    if (XmIsLabeledScale(n->widget)) {
      XtRemoveCallback(n->widget, XmNlabeledScaleValueChangedCallback,
                       text_value_changed, (XtPointer)a);
      XtRemoveCallback(n->widget, XmNlabeledScaleDragCallback,
                       text_value_changed, (XtPointer)a);
    }
    if (XmIsSplitLayout(n->widget)) {
      XtRemoveCallback(n->widget, XmNsplitPositionChangedCallback,
                       split_value_changed, (XtPointer)a);
      XtRemoveCallback(n->widget, XmNsplitDragCallback,
                       split_value_changed, (XtPointer)a);
    }
    if (XtIsWidget(n->widget)) {
      XtRemoveRawEventHandler(n->widget, KeyPressMask | KeyReleaseMask, False,
                              native_key_event, (XtPointer)a);
      XtRemoveEventHandler(n->widget,
                           FocusChangeMask | StructureNotifyMask |
                               PropertyChangeMask | KeyReleaseMask |
                               ButtonReleaseMask,
                           False, widget_event, (XtPointer)a);
    }
  }
}
void XmAccessibilityRemove(XmAccessibility *a, XmAccessibleId id) {
  XmAccessibleNode *root = _XmAccessibilityNode(a, id), *n, *parent;
  size_t index;
  if (!root || id <= 1) return;
  parent = _XmAccessibilityNode(a, root->parent);
  /* Only the surviving parent's array is shifted. Descendants are popped
     iteratively, avoiding both quadratic array shifts and recursive stacks. */
  if (parent) {
    index = root->child_index;
    if (parent->children == NULL || index >= parent->child_count ||
        parent->child_count > parent->child_capacity ||
        parent->children[index] != root)
      return;
    --parent->child_count;
    children_changed(parent);
    if (index < parent->child_count)
      memmove(parent->children + index, parent->children + index + 1,
              (parent->child_count - index) * sizeof(*parent->children));
    for (; index < parent->child_count; ++index) parent->children[index]->child_index = index;
    if (!parent->child_count) {
      free(parent->children); parent->children = NULL; parent->child_capacity = 0;
    } else if (parent->child_capacity > 4 && parent->child_count < parent->child_capacity / 4) {
      size_t capacity = parent->child_capacity / 2;
      XmAccessibleNode **children = (XmAccessibleNode **)realloc(parent->children, capacity * sizeof(*children));
      if (children) { parent->children = children; parent->child_capacity = capacity; }
    }
  }
  n = root;
  while (n) {
    XmAccessibleNode **link;
    if (n->child_count) { n = n->children[--n->child_count]; continue; }
    parent = n == root ? NULL : _XmAccessibilityNode(a, n->parent);
    remove_callbacks(a, n);
    unbind_widget(a, n);
    link = &a->id_buckets[id_hash(n->id, a->id_capacity)];
    while (*link && *link != n) link = &(*link)->id_next;
    if (*link) *link = n->id_next;
    if (n->previous) n->previous->next = n->next; else a->nodes = n->next;
    if (n->next) n->next->previous = n->previous;
    --a->node_count;
    n->removed = True;
    memset(&n->provider, 0, sizeof(n->provider)); n->data = NULL; n->widget = NULL;
    free(n->children); n->children = NULL; n->child_capacity = 0;
    _XmAccessibilityTransportRemoved(a, n->id, n->parent,
                                    bounded_child_index(n->child_index));
    if (a->dispatch_depth) { n->retired_next = a->retired_nodes; a->retired_nodes = n; }
    else { free(n->list_selected); free(n); }
    n = parent;
  }
  shrink_indexes(a);
}
static void deferred_destroy(XtPointer data, XtIntervalId *id) {
  XmAccessibility *a = (XmAccessibility *)data;
  (void)id;
  a->deferred_destroy = 0;
  if (a->dispatch_depth) { a->destroy_requested = True; return; }
  XmAccessibilityDestroy(a);
}
void XmAccessibilityDestroy(XmAccessibility *a) {
  XmAccessibleNode *n;
  if (!a)
    return;
  if (a->dispatch_depth) { a->destroy_requested = True; return; }
  unregister_app_bridge(a);
  a->destroy_requested = False;
  if (a->deferred_destroy)
    XtRemoveTimeOut(a->deferred_destroy);
  while (a->display_hooks) {
    XmAccessibleDisplayHook *hook = a->display_hooks;
    a->display_hooks = hook->next;
    XtRemoveCallback(hook->hooks, XtNchangeHook, resource_changed,
                     (XtPointer)a);
    XtFree((char *)hook);
  }
  _XmAccessibilityTransportDestroy(a);
  while (a->nodes) {
    n = a->nodes;
    if (n->id == 1) {
      a->nodes = n->next;
      free(n->children); free(n->list_selected); free(n);
    } else
      XmAccessibilityRemove(a, n->id);
  }
  _XmAccessibilityDispatchDone(a);
  free(a->id_buckets); free(a->widget_buckets);
  XtFree(a->name);
  XtFree((char *)a);
}
void XmAccessibleInfoClear(XmAccessibleInfo *i) {
  if (!i)
    return;
  XtFree(i->name);
  XtFree(i->description);
  XtFree(i->value_text);
  memset(i, 0, sizeof(*i));
}
/* XmText strings use the active locale. Convert Unicode scalar values to UTF-8
   explicitly instead of sending locale bytes as D-Bus UTF-8 strings. */
static char *locale_utf8(const char *s) {
  mbstate_t state;
  const char *p = s;
  size_t count;
  wchar_t *wide;
  char *result, *out;
  size_t i;
  if (s == NULL)
    return NULL;
  memset(&state, 0, sizeof(state));
  count = mbsrtowcs(NULL, &p, 0, &state);
  if (count == (size_t)-1 ||
      count > SIZE_MAX / sizeof(*wide) - 1 ||
      count > ((size_t)((Cardinal)~0) / sizeof(*wide)) - 1 ||
      count > (SIZE_MAX - 1) / 4 ||
      count > ((size_t)((Cardinal)~0) - 1) / 4)
    return NULL;
  wide = (wchar_t *)XtMalloc(
	(Cardinal)((count + 1) * sizeof(*wide)));
  if (!wide)
    return NULL;
  p = s;
  memset(&state, 0, sizeof(state));
  if (mbsrtowcs(wide, &p, count + 1, &state) == (size_t)-1) {
    XtFree((char *)wide);
    return NULL;
  }
  result = (char *)XtMalloc((Cardinal)(count * 4 + 1));
  if (!result) {
    XtFree((char *)wide);
    return NULL;
  }
  out = result;
  for (i = 0; i < count; i++) {
    uint32_t c = (uint32_t)wide[i];
    if (c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) {
      XtFree(result);
      XtFree((char *)wide);
      return NULL;
    }
    if (c < 0x80)
      *out++ = (char)c;
    else if (c < 0x800) {
      *out++ = (char)(0xc0 | (c >> 6));
      *out++ = (char)(0x80 | (c & 63));
    } else if (c < 0x10000) {
      *out++ = (char)(0xe0 | (c >> 12));
      *out++ = (char)(0x80 | ((c >> 6) & 63));
      *out++ = (char)(0x80 | (c & 63));
    } else {
      *out++ = (char)(0xf0 | (c >> 18));
      *out++ = (char)(0x80 | ((c >> 12) & 63));
      *out++ = (char)(0x80 | ((c >> 6) & 63));
      *out++ = (char)(0x80 | (c & 63));
    }
  }
  *out = 0;
  XtFree((char *)wide);
  return result;
}
/* Intersect one native region with every physical ancestor's content clip.
 * IsViewable alone includes mapped children outside a scrolled viewport.
 * Keep the intersection while translating to each parent: testing the original
 * region against each ancestor separately can accept an empty common clip.
 * A popup shell has its own window ancestry, independent of its logical owner.
 * Use actual window geometry: shell-child Xt resource coordinates can carry
 * top-level placement rather than the child's position in its native parent.
 */
static Boolean native_region_showing(Widget w, int64_t left, int64_t top,
                                     int64_t right, int64_t bottom) {
  Widget current;
  if (!XtIsRealized(w)) return False;
  for (current = w; current; current = XtParent(current)) {
    int x, y, width, height, border;
    if (!XtIsShell(current) && !XtIsManaged(current)) return False;
    if (XtIsWidget(current)) {
      XWindowAttributes attributes;
      if (!XGetWindowAttributes(XtDisplay(current), XtWindow(current), &attributes) ||
          attributes.map_state != IsViewable) return False;
      x = attributes.x; y = attributes.y;
      width = attributes.width; height = attributes.height;
      border = attributes.border_width;
    } else {
      Position local_x, local_y;
      Dimension local_width, local_height;
      XtVaGetValues(current, XmNx, &local_x, XmNy, &local_y,
                    XmNwidth, &local_width, XmNheight, &local_height, NULL);
      x = local_x; y = local_y; width = local_width; height = local_height;
      border = 0; /* Gadgets paint in their parent's native drawable. */
    }
    if (left < 0) left = 0;
    if (top < 0) top = 0;
    if (right > width) right = width;
    if (bottom > height) bottom = height;
    if (left >= right || top >= bottom) return False;
    if (XtIsShell(current)) return True;
    left += (int64_t)x + border; right += (int64_t)x + border;
    top += (int64_t)y + border; bottom += (int64_t)y + border;
  }
  return False;
}
static Boolean native_item_query(XmAccessibility *a, XmAccessibleNode *n, XmAccessibleInfo *info) {
  int position = native_item_position(a, n);
  XmListWidget list;
  XmString value;
  char *local;
  Position x, y, sx, sy;
  Dimension width, height;
  if (position < 0 || !_XmAccessibilityNode(a, n->parent)->list_sync_valid) return False;
  list = (XmListWidget)n->list_owner;
  value = list->list.items[position];
  local = XmStringUnparse(value, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
  info->name = locale_utf8(local ? local : ""); XtFree(local);
  if (!info->name) return False;
  info->role = XmACCESSIBLE_LIST_ITEM;
  info->action_count = 1;
  info->states = XmACCESSIBLE_STATE(22) | XmACCESSIBLE_STATE(30);
  if (XtIsSensitive((Widget)list)) info->states |= XmACCESSIBLE_STATE(8) | XmACCESSIBLE_STATE(24);
  if (list->primitive.traversal_on) info->states |= XmACCESSIBLE_STATE(11);
  if (list->list.InternalList[position]->selected) info->states |= XmACCESSIBLE_STATE(23);
  if (focused_widget(a) == (Widget)list && list->list.CurrentKbdItem == position) info->states |= XmACCESSIBLE_STATE(12);
  if (XtIsRealized((Widget)list) && XmListPosToBounds((Widget)list, position + 1, &x, &y, &width, &height)) {
    XtTranslateCoords((Widget)list, x, y, &sx, &sy);
    info->has_extents = True; info->screen_x = sx; info->screen_y = sy;
    info->width = width; info->height = height;
    if (native_region_showing((Widget)list, x, y,
                              (int64_t)x + width, (int64_t)y + height))
      info->states |= XmACCESSIBLE_STATE(25);
  }
  return True;
}
static char *wm_shell_title(Widget w) {
  String title = NULL;
  Atom encoding = None;
  if (!w || !XtIsWMShell(w))
    return NULL;
  XtVaGetValues(w, XtNtitle, &title, XtNtitleEncoding, &encoding, NULL);
  if (!title || !*title)
    return NULL;
  if (encoding != None && encoding != XA_STRING) {
    Display *display = XtDisplay(w);
    Atom utf8 = display ? XInternAtom(display, "UTF8_STRING", True) : None;
    if (display != NULL && encoding != utf8) {
      XTextProperty prop;
      char **list = NULL;
      int count = 0;
      prop.value = (unsigned char *)title;
      prop.encoding = encoding;
      prop.format = 8;
      prop.nitems = strlen(title);
      if (XmbTextPropertyToTextList(display, &prop, &list, &count) >= Success &&
          list != NULL) {
        char *decoded = (count > 0 && list[0] && *list[0])
                            ? XtNewString(list[0])
                            : NULL;
        XFreeStringList(list);
        if (decoded != NULL)
          return decoded;
      }
    }
  }
  return XtNewString(title);
}
static Boolean query_impl(XmAccessibility *a, XmAccessibleId id,
                             XmAccessibleInfo *i) {
  XmAccessibleNode *n = _XmAccessibilityNode(a, id);
  Widget w;
  XmString label = NULL;
  char *local = NULL;
  Boolean editable = False, checked = False;
  memset(i, 0, sizeof(*i));
  i->rows = i->columns = -1;
  if (!n)
    return False;
  if (id == 1) {
    i->role = XmACCESSIBLE_APPLICATION;
    i->name = XtNewString(a->name);
    return True;
  }
  if (n->list_owner) return native_item_query(a, n, i);
  if (n->provider.query) {
    Boolean result = n->provider.query(n->data, i);
    if (result && i->has_selection && (!n->provider.selection_count ||
        !n->provider.selected_child || !n->provider.child_selected)) result = False;
    if (result && i->has_text && i->text_length < 0) result = False;
    if (result && ((i->rows >= 0) != (i->columns >= 0) ||
        i->rows < -1 || i->columns < -1)) result = False;
    if (result && i->has_value &&
        (!isfinite(i->minimum_value) || !isfinite(i->maximum_value) ||
         !isfinite(i->current_value) || !isfinite(i->minimum_increment) ||
         i->minimum_value > i->maximum_value || i->minimum_increment < 0 ||
         i->current_value < i->minimum_value ||
         i->current_value > i->maximum_value))
      result = False;
    if (_XmAccessibilityNode(a, id) != n || a->destroy_requested) result = False;
    if (!result)
      XmAccessibleInfoClear(i);
    return result;
  }
  w = n->widget;
  if (!w) {
    i->states = XmACCESSIBLE_STATE(6);
    i->name = XtNewString("");
    return True;
  }
  if (XtIsRealized(w)) {
    Position x = 0, y = 0, screen_x = 0, screen_y = 0;
    Dimension width = 0, height = 0;
    XtVaGetValues(w, XmNx, &x, XmNy, &y, XmNwidth, &width, XmNheight, &height,
                  NULL);
    if (XtIsWidget(w))
      XtTranslateCoords(w, 0, 0, &screen_x, &screen_y);
    else
      XtTranslateCoords(XtParent(w), x, y, &screen_x, &screen_y);
    i->screen_x = screen_x;
    i->screen_y = screen_y;
    i->width = width;
    i->height = height;
    i->has_extents = True;
  }
  i->role = XmIsDialogShell(w)
                ? XmACCESSIBLE_DIALOG
                : (XtIsShell(w) ? XmACCESSIBLE_FRAME : XmACCESSIBLE_PANEL);
  if (XmIsDialogShell(w)) {
    WidgetList children = NULL;
    Cardinal count = 0, k;
    XmString fallback_title = NULL;
    XtVaGetValues(w, XtNchildren, &children, XtNnumChildren, &count, NULL);
    for (k = 0; k < count; ++k) {
      if (children[k] && XmIsBulletinBoard(children[k])) {
        XmString dialog_title = NULL;
        Boolean managed = XtIsManaged(children[k]);
        XtVaGetValues(children[k], XmNdialogTitle, &dialog_title, NULL);
        if (managed) {
          unsigned char style = XmDIALOG_MODELESS;
          XtVaGetValues(children[k], XmNdialogStyle, &style, NULL);
          if (style == XmDIALOG_PRIMARY_APPLICATION_MODAL ||
              style == XmDIALOG_FULL_APPLICATION_MODAL ||
              style == XmDIALOG_SYSTEM_MODAL)
            i->states |= XmACCESSIBLE_STATE(16); /* modal */
          if (!local && dialog_title != NULL) {
            local = XmStringUnparse(dialog_title, NULL, XmCHARSET_TEXT,
                                    XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
            if (local && !*local) {
              XtFree(local);
              local = NULL;
            }
          }
          if (dialog_title != NULL)
            XmStringFree(dialog_title);
        } else if (fallback_title == NULL && dialog_title != NULL) {
          fallback_title = dialog_title;
        } else if (dialog_title != NULL) {
          XmStringFree(dialog_title);
        }
      }
    }
    if (!local && fallback_title != NULL) {
      local = XmStringUnparse(fallback_title, NULL, XmCHARSET_TEXT,
                              XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
      if (local && !*local) {
        XtFree(local);
        local = NULL;
      }
    }
    if (fallback_title != NULL)
      XmStringFree(fallback_title);
  }
  if (!local && XtIsWMShell(w))
    local = wm_shell_title(w);
  if (XtIsShell(w) && active_shell(a) == w)
    i->states |= XmACCESSIBLE_STATE(1); /* active: actual WM/input ownership */
  i->states |= XmACCESSIBLE_STATE(30);
  if (XtIsSensitive(w))
    i->states |= XmACCESSIBLE_STATE(8) | XmACCESSIBLE_STATE(24);
  if (i->has_extents && native_region_showing(w, 0, 0, i->width, i->height))
    i->states |= XmACCESSIBLE_STATE(25);
  if (focused_identity(a) == id)
    i->states |= XmACCESSIBLE_STATE(12);
  if (XmIsList(w)) {
    XmListWidget list = (XmListWidget)w;
    i->role = XmACCESSIBLE_LIST;
    i->has_selection = sync_native_list(a, n);
    if (list->primitive.traversal_on) i->states |= XmACCESSIBLE_STATE(11);
    if (list->list.SelectionPolicy == XmMULTIPLE_SELECT || list->list.SelectionPolicy == XmEXTENDED_SELECT)
      i->states |= XmACCESSIBLE_STATE(18);
  }
  if (XmIsLabel(w) || XmIsLabelGadget(w)) {
    i->role = XmACCESSIBLE_LABEL;
    XtVaGetValues(w, XmNlabelString, &label, NULL);
    if (label) {
      local = XmStringUnparse(label, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT, NULL,
                              0, XmOUTPUT_ALL);
      /* Synthetic Label/LabelGadget getters return an owned copy. */
      XmStringFree(label);
      label = NULL;
    }
  }
  if (XmIsPushButton(w) || XmIsPushButtonGadget(w) || XmIsArrowButton(w) || color_pencil(w)>=0) {
    i->role = XmACCESSIBLE_BUTTON;
    i->action_count = 1;
    i->states |= XmACCESSIBLE_STATE(11);
    if (XmIsArrowButton(w) && XtParent(w) && XmIsSidebar(XtParent(w)) &&
        ((XmSidebarWidget)XtParent(w))->sidebar.toggle_button == w) {
      XtFree(local);
      local = XtNewString(XmSidebarGetExpanded(XtParent(w)) ?
                          "Collapse sidebar" : "Expand sidebar");
    }
  }
  if(XtParent(w) && XmIsColorPicker(XtParent(w)) && ((XmColorPickerWidget)XtParent(w))->color_picker.plane==w){
    XmColorPickerWidget picker=(XmColorPickerWidget)XtParent(w);
    XtFree(local);local=XtNewString(picker->color_picker.mode==XmCOLOR_PICKER_HSV?"Saturation and value color field":"Lab a star and b star color field");
    i->states |= XmACCESSIBLE_STATE(11);
  }
  if (XtParent(w) && (XmIsNumberBox(XtParent(w)) || XmIsStepper(XtParent(w)))) {
    Widget increment, decrement;
    if (XmIsNumberBox(XtParent(w))) {
      XmNumberBoxWidget owner = (XmNumberBoxWidget)XtParent(w);
      increment = owner->number_box.increment;
      decrement = owner->number_box.decrement;
    } else {
      XmStepperWidget owner = (XmStepperWidget)XtParent(w);
      increment = owner->stepper.increment;
      decrement = owner->stepper.decrement;
    }
    if (w == increment || w == decrement) {
      XtFree(local);
      local = XtNewString(w == increment ? "Increase value" : "Decrease value");
    }
  }
  if (XmIsToggleButton(w) || XmIsToggleButtonGadget(w) ||
      XmIsToggleSwitch(w)) {
    i->role = XmACCESSIBLE_CHECK_BOX;
    i->action_count = 1;
    i->states |= XmACCESSIBLE_STATE(11) | XmACCESSIBLE_STATE(41);
    XtVaGetValues(w, XmNset, &checked, NULL);
    if (checked)
      i->states |= XmACCESSIBLE_STATE(4);
  }
  if (XmIsProgressBar(w)) {
    int minimum, maximum;
    i->role = XmACCESSIBLE_PROGRESS_BAR;
    i->has_value = True;
    XmProgressBarGetRange(w, &minimum, &maximum);
    i->minimum_value = minimum;
    i->maximum_value = maximum;
    i->current_value = XmProgressBarGetValue(w);
    i->minimum_increment = 1;
    i->action_count = 0;
    if (XmProgressBarGetIndeterminate(w))
      i->states |= XmACCESSIBLE_STATE(32); /* busy */
    XtVaGetValues(w, XmNprogressLabelString, &label, NULL);
    if (label)
      local = XmStringUnparse(label, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                              NULL, 0, XmOUTPUT_ALL);
  }
  if (XmIsProgressRing(w)) {
    int minimum, maximum;
    i->role = XmACCESSIBLE_PROGRESS_BAR;
    i->has_value = True;
    XmProgressRingGetRange(w, &minimum, &maximum);
    i->minimum_value = minimum;
    i->maximum_value = maximum;
    i->current_value = XmProgressRingGetValue(w);
    i->minimum_increment = 1;
    i->action_count = 0;
    if (XmProgressRingGetIndeterminate(w))
      i->states |= XmACCESSIBLE_STATE(32);
    XtVaGetValues(w, XmNprogressLabelString, &label, NULL);
    if (label)
      local = XmStringUnparse(label, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                              NULL, 0, XmOUTPUT_ALL);
  }
  if (XmIsSpinner(w)) {
    i->role = XmACCESSIBLE_PROGRESS_BAR;
    i->states |= XmACCESSIBLE_STATE(32); /* busy */
    XtVaGetValues(w, XmNspinnerLabelString, &label, NULL);
    if (label)
      local = XmStringUnparse(label, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                              NULL, 0, XmOUTPUT_ALL);
  }
  if (XmIsColorPicker(w)) {
    char value_text[16];
    i->role = XmACCESSIBLE_COLOR_CHOOSER;
    i->action_count = 2;
    i->has_value = True;
    i->states |= XmACCESSIBLE_STATE(7);
    i->minimum_value = 0;
    i->maximum_value = 4294967295.0;
    i->current_value = (double)XmColorPickerGetValue(w);
    i->minimum_increment = 1;
    snprintf(value_text, sizeof(value_text), "#%08lx",
             XmColorPickerGetValue(w) & 0xffffffffUL);
    i->value_text = XtNewString(value_text);
  }
  if (color_channel(w) >= 0) {
    static const char *names[] = {"Red", "Green", "Blue", "Alpha"};
    int value,minimum,maximum;XtEnum channel_editable;Boolean traversal;
    int channel=color_channel(w);double divisor=channel>=4?10:1;
    XmScaleGetValue(w, &value);
    XtVaGetValues(w,XmNminimum,&minimum,XmNmaximum,&maximum,NULL);
    XtVaGetValues(w, XmNeditable, &channel_editable, XmNtraversalOn, &traversal, NULL);
    i->role = XmACCESSIBLE_SLIDER;i->has_value = True;
    i->minimum_value = minimum/divisor;i->maximum_value = maximum/divisor;
    i->current_value = value/divisor;i->minimum_increment = 1/divisor;
    i->action_count = channel_editable ? 2 : 0;
    if (channel_editable) i->states |= XmACCESSIBLE_STATE(7);
    if (traversal) i->states |= XmACCESSIBLE_STATE(11);
    const char *hsv[]={"Hue degrees","Saturation percent","Value percent"},*lab[]={"Lightness D50","a star","b star"};
    XmColorPickerWidget picker=(XmColorPickerWidget)XtParent(w);
    XtFree(local);local = XtNewString(channel<4?names[channel]:picker->color_picker.mode==XmCOLOR_PICKER_HSV?hsv[channel-4]:lab[channel-4]);
  }
  if (XmIsRatingControl(w)) {
    int count = 0;
    i->role = XmACCESSIBLE_PROGRESS_BAR;
    i->has_value = True;
    XtVaGetValues(w, XmNratingCount, &count, NULL);
    i->minimum_value = 0;
    i->maximum_value = count;
    i->current_value = XmRatingControlGetValue(w);
    i->minimum_increment = 1;
    /* RatingControl has no action dispatcher; expose its value only. */
    i->action_count = 0;
  }
  if (XmIsInfoBar(w)) {
    String message = NULL;
    i->role = XmACCESSIBLE_PANEL;
    i->has_text = True;
    XtVaGetValues(w, XmNinfoMessage, &message, NULL);
    i->text_length = bounded_text_length(message);
    i->value_text = XtNewString(message ? message : "");
  }
  if (XmIsBreadcrumbBar(w)) {
    int current = XmBreadcrumbBarGetCurrentIndex(w);
    Cardinal count = XmBreadcrumbBarGetSegmentCount(w);
    i->role = XmACCESSIBLE_LIST;
    i->has_text = True;
    i->has_selection = current >= 0;
    i->has_value = True;
    i->minimum_value = 0;
    i->maximum_value = bounded_index_max(count, 0);
    i->current_value = current < 0 ? 0 : current;
    i->minimum_increment = 1;
    i->text_length = 0;
    i->value_text = XtNewString("");
  }
  if (XmIsTreeView(w)) {
    XtPointer selected = XmTreeViewGetSelectedId(w);
    i->role = XmACCESSIBLE_TREE;
    i->action_count = _XmTreeViewHasSelectionAction(w) ? 1 : 0;
    i->has_selection = selected != NULL;
    i->has_value = True;
    i->minimum_value = 0;
    i->maximum_value = XmTreeViewGetNodeCount(w);
    i->current_value = selected ? 1 : 0;
    i->minimum_increment = 1;
  }
  if (XmIsCalendar(w)) {
    XmCalendarDate date = {0};
    Boolean have_date;
    i->role = XmACCESSIBLE_CALENDAR;
    have_date = XmCalendarGetDate(w, &date);
    i->has_selection = have_date;
    i->has_value = have_date;
    if (have_date) {
      i->minimum_value = 1;
      i->maximum_value = 9999;
      i->current_value = date.year;
      i->minimum_increment = 1;
    }
  }
  if (XmIsDatePicker(w)) {
    XmDatePickerDate date = {0};
    Boolean have_date;
    i->role = XmACCESSIBLE_TEXT;
    have_date = XmDatePickerGetDate(w, &date);
    i->has_value = have_date;
    if (have_date) {
      i->minimum_value = 1;
      i->maximum_value = 9999;
      i->current_value = date.year;
      i->minimum_increment = 1;
    }
  }
  if (XmIsTimePicker(w)) {
    XmTimePickerValue value = {0};
    Boolean have_value;
    i->role = XmACCESSIBLE_TEXT;
    have_value = XmTimePickerGetValue(w, &value);
    i->has_value = have_value;
    if (have_value) {
      i->minimum_value = 0;
      i->maximum_value = 86399;
      i->current_value = value.hour * 3600 + value.minute * 60 + value.second;
      i->minimum_increment = 1;
    }
  }
  if (XmIsDataGrid(w)) {
    Cardinal sel_row = 0, sel_col = 0;
    Boolean has_sel = XmDataGridGetSelectedIndices(w, &sel_row, &sel_col);
    i->role = XmACCESSIBLE_TABLE;
    i->rows = bounded_cardinal(XmDataGridGetRowCount(w));
    i->columns = bounded_cardinal(XmDataGridGetColumnCount(w));
    i->has_selection = has_sel;
    i->has_value = True;
    i->minimum_value = 0;
    i->maximum_value = i->rows;
    i->current_value = has_sel ? bounded_cardinal(sel_row) : 0;
    i->minimum_increment = 1;
  }
  if (XmIsSegmentedControl(w)) {
    int selected = XmSegmentedControlGetSelectedIndex(w);
    Cardinal count = XmSegmentedControlGetItemCount(w);
    i->role = XmACCESSIBLE_LIST;
    i->has_selection = selected >= 0;
    i->has_value = True;
    i->minimum_value = -1;
    i->maximum_value = bounded_index_max(count, -1);
    i->current_value = selected;
    i->minimum_increment = 1;
  }
  if (XmIsChip(w)) {
    XmString label_string = NULL;
    Boolean removable=False;
    i->role = XmACCESSIBLE_BUTTON;
    XtVaGetValues(w, XmNchipLabel, &label_string, XmNchipRemovable, &removable, NULL);
    i->action_count = removable ? 2 : 1;
    if (label_string)
      local = XmStringUnparse(label_string, NULL, XmCHARSET_TEXT,
                              XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
  }
  if (XmIsBadge(w)) {
    XmString label_string = NULL;
    char value[64];
    int displayed = XmBadgeGetDisplayedCount(w);
    i->role = XmACCESSIBLE_LABEL;
    i->has_value = displayed >= 0;
    i->minimum_value = 0;
    i->maximum_value = displayed >= 0 ? displayed : 0;
    i->current_value = displayed >= 0 ? displayed : 0;
    i->minimum_increment = 1;
    XtVaGetValues(w, XmNbadgeLabel, &label_string, NULL);
    if (displayed >= 0) {
      snprintf(value, sizeof(value), "%d", displayed);
      i->value_text = XtNewString(value);
    } else if (label_string) {
      i->value_text = XmStringUnparse(label_string, NULL, XmCHARSET_TEXT,
                                      XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
    }
  }
  if (XmIsIconLabel(w)) {
    XmString label_string = NULL;
    i->role = XmACCESSIBLE_LABEL;
    XtVaGetValues(w, XmNiconLabelLabel, &label_string, NULL);
    if (label_string)
      local = XmStringUnparse(label_string, NULL, XmCHARSET_TEXT,
                              XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
  }
  if (XmIsDivider(w)) {
    XmString label_string = NULL;
    i->role = XmACCESSIBLE_LABEL;
    XtVaGetValues(w, XmNdividerLabel, &label_string, NULL);
    if (label_string)
      local = XmStringUnparse(label_string, NULL, XmCHARSET_TEXT,
                              XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
    else
      local = XtNewString("Divider");
  }
  if (XmIsAvatar(w)) {
    XmString initials = NULL;
    i->role = XmACCESSIBLE_LABEL;
    XtVaGetValues(w, XmNavatarInitials, &initials, NULL);
    if (initials)
      local = XmStringUnparse(initials, NULL, XmCHARSET_TEXT,
                              XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
    if (!local || !*local) {
      if (local)
        XtFree(local);
      local = XtNewString("Avatar");
    }
  }
  if (XmIsLink(w)) {
    XmString label_string = NULL;
    i->role = XmACCESSIBLE_BUTTON;
    i->action_count = 1;
    XtVaGetValues(w, XmNlinkLabel, &label_string, NULL);
    if (label_string)
      local = XmStringUnparse(label_string, NULL, XmCHARSET_TEXT,
                              XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
  }
  if (XmIsSearchBox(w)) {
    char *query = XmSearchBoxGetString(w);
    i->role = XmACCESSIBLE_TEXT;
    i->has_text = True;
    i->text_length = bounded_text_length(query);
    i->action_count = 1 + (search_clear_available(w) ? 1 : 0);
    i->name = XtNewString("Search");
    if (query) XtFree(query);
  }
  if (XmIsPrompt(w)) {
    char *text = NULL;
    i->role = XmACCESSIBLE_LABEL;
    if (XmPromptGetVisible(w)) {
      XmString value = NULL;
      XtVaGetValues(w, XmNpromptText, &value, NULL);
      if (value) text = XmStringUnparse(value, NULL, XmCHARSET_TEXT,
                                        XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
    }
    if (text) {
      i->name = text;
      i->has_text = True;
      i->text_length = bounded_text_length(text);
    }
  }
  if (XmIsFormSection(w)) {
    XmString header = NULL;
    i->role = XmACCESSIBLE_PANEL;
    XtVaGetValues(w, XmNformSectionHeader, &header, NULL);
    if (header)
      local = XmStringUnparse(header, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                              NULL, 0, XmOUTPUT_ALL);
  }
  if (XmIsEmptyState(w)) {
    XmString message = NULL;
    Boolean action_mapped = False;
    i->role = XmACCESSIBLE_PANEL;
    XtVaGetValues(w, XmNemptyStateMessage, &message, NULL);
    if (message)
      local = XmStringUnparse(message, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                              NULL, 0, XmOUTPUT_ALL);
    if (XmEmptyStateGetAction(w))
      XtVaGetValues(XmEmptyStateGetAction(w), XmNmappedWhenManaged,
                    &action_mapped, NULL);
    if (action_mapped)
      i->action_count = 1;
  }
  if (XmIsToast(w)) {
    XmString message = NULL;
    XmString action_label = NULL;
    char *action_text = NULL;
    i->role = XmACCESSIBLE_PANEL;
    XtVaGetValues(w, XmNtoastMessage, &message, NULL);
    if (message)
      local = XmStringUnparse(message, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                              NULL, 0, XmOUTPUT_ALL);
    XtVaGetValues(w, XmNtoastActionLabel, &action_label, NULL);
    if (action_label)
      action_text = XmStringUnparse(action_label, NULL, XmCHARSET_TEXT,
                                    XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
    if (XmToastIsShown(w) && XtIsManaged(w) && action_text && *action_text)
      i->action_count = 1;
    XtFree(action_text);
  }
  if (XmIsTeachingTip(w)) {
    XmString tip_title = NULL;
    XmString tip_text = NULL;
    i->role = XmACCESSIBLE_PANEL;
    XtVaGetValues(w, XmNteachingTipTitle, &tip_title,
                  XmNteachingTipText, &tip_text, NULL);
    if (tip_title)
      local = XmStringUnparse(tip_title, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                              NULL, 0, XmOUTPUT_ALL);
    if ((!local || !*local) && tip_text) {
      XtFree(local);
      local = XmStringUnparse(tip_text, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                              NULL, 0, XmOUTPUT_ALL);
    }
    if (!local || !*local) {
      XtFree(local);
      local = XtNewString("Teaching tip");
    }
  }
  if (XmIsCommandPalette(w)) {
    i->role = XmACCESSIBLE_PANEL;
    i->action_count = 1;
    local = XtNewString("Command palette");
  }
  if (XmIsSkeleton(w)) {
    XmString skeleton_label = NULL;
    i->role = XmACCESSIBLE_PANEL;
    XtVaGetValues(w, XmNskeletonLabel, &skeleton_label, NULL);
    if (skeleton_label)
      local = XmStringUnparse(skeleton_label, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                              NULL, 0, XmOUTPUT_ALL);
  }
  if (XmIsRowActions(w)) {
    i->role = XmACCESSIBLE_PANEL;
    i->action_count = XmRowActionsIsRevealed(w) ? XmRowActionsGetItemCount(w) : 0;
    local = XtNewString("Row actions");
  }
  if (XmIsDropHighlight(w)) {
    XmString highlight_label = NULL;
    i->role = XmACCESSIBLE_PANEL;
    XtVaGetValues(w, XmNdropHighlightLabel, &highlight_label, NULL);
    if (highlight_label)
      local = XmStringUnparse(highlight_label, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                              NULL, 0, XmOUTPUT_ALL);
  }
  if (XmIsStatusBar(w)) {
    i->role = XmACCESSIBLE_PANEL;
    local = XtNewString("Status bar");
  }
  if (XmIsToolbar(w)) {
    i->role = XmACCESSIBLE_PANEL;
    /* The overflow menu is a child push button, not an action on the toolbar
     * itself. Do not advertise a slot that the bridge cannot dispatch. */
    i->action_count = 0;
    local = XtNewString("Toolbar");
  }
  if (XmIsSidebar(w)) {
    i->role = XmACCESSIBLE_PANEL;
    i->action_count = 1;
    local = XtNewString("Sidebar");
  }
  if (XmIsHeaderBar(w)) {
    XmHeaderBarWidget hb = (XmHeaderBarWidget)w;
    i->role = XmACCESSIBLE_PANEL;
    i->action_count = 0;
    if (hb->header_bar.title && !XmStringEmpty(hb->header_bar.title)) {
      XtFree(local);
      local = XmStringUnparse(hb->header_bar.title, NULL, XmCHARSET_TEXT,
                              XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
    }
    if (!local || !*local) {
      XtFree(local);
      local = XtNewString("Header bar");
    }
    if (hb->header_bar.subtitle && !XmStringEmpty(hb->header_bar.subtitle)) {
      char *sub = XmStringUnparse(hb->header_bar.subtitle, NULL,
                                  XmCHARSET_TEXT, XmCHARSET_TEXT,
                                  NULL, 0, XmOUTPUT_ALL);
      if (sub && *sub) {
        XtFree(i->description);
        i->description = locale_utf8(sub);
      }
      XtFree(sub);
    }
  }
  if (XmIsStackLayout(w)) {
    XmStackLayoutWidget sl = (XmStackLayoutWidget)w;
    i->role = XmACCESSIBLE_PANEL;
    i->action_count = 0;
    if (!local || !*local) {
      XtFree(local);
      local = XtNewString("Stack layout");
    }
    if (!i->description) {
      i->description = XtNewString(
          sl->stack.orientation == XmHORIZONTAL
              ? "Horizontal stack layout"
              : "Vertical stack layout");
    }
  }
  if (XmIsFlexLayout(w)) {
    XmFlexLayoutWidget fl = (XmFlexLayoutWidget)w;
    i->role = XmACCESSIBLE_PANEL;
    i->action_count = 0;
    if (!local || !*local) {
      XtFree(local);
      local = XtNewString(fl->flex.wrap != XmFLEX_WRAP_NONE
                              ? "Flow layout"
                              : "Flex layout");
    }
    if (!i->description) {
      i->description = XtNewString(
          fl->flex.wrap != XmFLEX_WRAP_NONE
              ? "Wrapping flex layout"
              : "Single-line flex layout");
    }
  }
  if (XmIsGridLayout(w)) {
    XmGridLayoutWidget gl = (XmGridLayoutWidget)w;
    char desc[64];
    i->role = XmACCESSIBLE_PANEL;
    i->action_count = 0;
    if (!local || !*local) {
      XtFree(local);
      local = XtNewString("Grid layout");
    }
    if (!i->description) {
      snprintf(desc, sizeof(desc), "%u by %u grid layout",
               (unsigned)gl->grid.resolved_rows,
               (unsigned)gl->grid.resolved_cols);
      i->description = XtNewString(desc);
    }
  }
  if (XmIsOverlayLayout(w)) {
    i->role = XmACCESSIBLE_PANEL;
    i->action_count = 0;
    if (!local || !*local) {
      XtFree(local);
      local = XtNewString("Overlay layout");
    }
    if (!i->description)
      i->description = XtNewString("Layered overlay layout");
  }
  if (XmIsSplitLayout(w)) {
    XmSplitLayoutWidget sp = (XmSplitLayoutWidget)w;
    i->role = XmACCESSIBLE_PANEL;
    i->action_count = 0;
    i->has_value = True;
    i->minimum_value = 0.0;
    i->maximum_value = 1000.0;
    i->current_value = (double)sp->split.split_ratio;
    i->minimum_increment = 50.0;
    i->states |= XmACCESSIBLE_STATE(7);
    i->states |= XmACCESSIBLE_STATE(sp->split.orientation == XmHORIZONTAL ? 14 : 29);
    if (!local || !*local) {
      XtFree(local);
      local = XtNewString("Split layout");
    }
    if (!i->description) {
      i->description = XtNewString(
          sp->split.orientation == XmHORIZONTAL
              ? "Horizontal split layout"
              : "Vertical split layout");
    }
  }
  if (XtParent(w) && XmIsSplitLayout(XtParent(w)) &&
      XmSplitLayoutGetDivider(XtParent(w)) == w) {
    XmSplitLayoutWidget sp = (XmSplitLayoutWidget)XtParent(w);
    i->role = XmACCESSIBLE_SLIDER;
    i->action_count = 2;
    i->has_value = True;
    i->minimum_value = 0.0;
    i->maximum_value = 1000.0;
    i->current_value = (double)sp->split.split_ratio;
    i->minimum_increment = 50.0;
    i->states |= XmACCESSIBLE_STATE(7) | XmACCESSIBLE_STATE(11);
    i->states |= XmACCESSIBLE_STATE(sp->split.orientation == XmHORIZONTAL ? 14 : 29);
    XtFree(local);
    local = XtNewString("Split divider");
  }
  if (XmIsDockLayout(w)) {
    i->role = XmACCESSIBLE_PANEL;
    i->action_count = 0;
    if (!local || !*local) {
      XtFree(local);
      local = XtNewString("Dock layout");
    }
    if (!i->description)
      i->description = XtNewString("Edge and center dock layout");
  }
  if (XmIsAutoSuggestBox(w)) {
    i->role = XmACCESSIBLE_PANEL;
    /* Action zero commits the first current suggestion. */
    i->action_count = XmAutoSuggestBoxGetSuggestionCount(w) ? 1 : 0;
    local = XtNewString("Suggestions");
  }
  if (XmIsNumberBox(w) || XmIsStepper(w)) {
    int minimum, maximum, increment;
    Boolean traversal;
    i->role = XmACCESSIBLE_SPIN_BUTTON;
    i->has_value = True;
    if (XmIsNumberBox(w)) {
      XmNumberBoxGetRange(w, &minimum, &maximum);
      i->current_value = XmNumberBoxGetValue(w);
      XtVaGetValues(w, XmNnumberStep, &increment, NULL);
      i->action_count = 4;
    } else {
      XmStepperGetRange(w, &minimum, &maximum);
      i->current_value = XmStepperGetValue(w);
      XtVaGetValues(w, XmNstepperStep, &increment, NULL);
      i->action_count = 2;
    }
    i->minimum_value = minimum;
    i->maximum_value = maximum;
    i->minimum_increment = increment;
    /* The scalar value is writable; the NumberBox editor independently
     * exposes its text editing contract. Sensitivity gates all mutations. */
    i->states |= XmACCESSIBLE_STATE(7);
    XtVaGetValues(w, XmNtraversalOn, &traversal, NULL);
    if (traversal) i->states |= XmACCESSIBLE_STATE(11);
  }
  if (XmIsLabeledScale(w)) {
    XmLabeledScaleWidget ls = (XmLabeledScaleWidget)w;
    int minimum, maximum;
    unsigned char orientation = XmHORIZONTAL;
    Boolean traversal = False;
    char formatted[96];
    i->role = XmACCESSIBLE_SLIDER;
    i->has_value = True;
    XmLabeledScaleGetRange(w, &minimum, &maximum);
    i->minimum_value = minimum;
    i->maximum_value = maximum;
    i->current_value = XmLabeledScaleGetValue(w);
    i->minimum_increment = 1;
    i->action_count = 4;
    XmLabeledScaleFormatValue(w, (int)i->current_value, formatted,
                              sizeof(formatted));
    if (formatted[0])
      i->value_text = locale_utf8(formatted);
    XtVaGetValues(w, XmNorientation, &orientation, XmNtraversalOn, &traversal,
                  NULL);
    i->states |= XmACCESSIBLE_STATE(7); /* editable */
    i->states |= XmACCESSIBLE_STATE(orientation == XmHORIZONTAL ? 14 : 29);
    if (traversal)
      i->states |= XmACCESSIBLE_STATE(11);
    if (ls->labeled_scale.title && !XmStringEmpty(ls->labeled_scale.title)) {
      XtFree(local);
      local = XmStringUnparse(ls->labeled_scale.title, NULL, XmCHARSET_TEXT,
                              XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
    }
  }
  if (XmIsText(w) || XmIsTextField(w)) {
    i->role = XmACCESSIBLE_TEXT;
    i->states |= XmACCESSIBLE_STATE(11) | XmACCESSIBLE_STATE(38);
    XtVaGetValues(w, XmNeditable, &editable, NULL);
    if (editable)
      i->states |= XmACCESSIBLE_STATE(7);
    i->has_text = True;
    i->text_length = bounded_text_position(XmIsText(w) ? XmTextGetLastPosition(w)
                                                       : XmTextFieldGetLastPosition(w));
    i->caret = bounded_text_position(XmIsText(w) ? XmTextGetInsertionPosition(w)
                                                 : XmTextFieldGetInsertionPosition(w));
  }
  if (XmIsScrollBar(w)) {
    int minimum, maximum, value, size, increment, page;
    unsigned char orientation;
    Boolean traversal;
    XmScrollBarGetValues(w, &value, &size, &increment, &page);
    XtVaGetValues(w, XmNminimum, &minimum, XmNmaximum, &maximum, XmNorientation,
                  &orientation, XmNeditable, &editable, XmNtraversalOn,
                  &traversal, NULL);
    i->role = XmACCESSIBLE_SCROLL_BAR;
    i->has_value = True;
    i->minimum_value = minimum;
    i->maximum_value = maximum - size;
    i->current_value = value;
    i->minimum_increment = increment;
    i->states |= XmACCESSIBLE_STATE(orientation == XmHORIZONTAL ? 14 : 29);
    if (traversal)
      i->states |= XmACCESSIBLE_STATE(11);
    if (editable)
      i->states |= XmACCESSIBLE_STATE(7);
    i->action_count = editable ? 6 : 0;
  }
  if (menu_pane(w)) {
    unsigned char type;
    XtVaGetValues(w, XmNrowColumnType, &type, NULL);
    i->role = type == XmMENU_BAR ? XmACCESSIBLE_MENU_BAR : XmACCESSIBLE_MENU;
  }
  if (menu_pane(XtParent(w))) {
    Boolean traversal = False;
    if (XmIsPushButton(w) || XmIsPushButtonGadget(w))
      i->role = XmACCESSIBLE_MENU_ITEM;
    if (XmIsToggleButton(w) || XmIsToggleButtonGadget(w)) {
      unsigned char indicator;
      XtVaGetValues(w, XmNindicatorType, &indicator, NULL);
      i->role = indicator == XmONE_OF_MANY || indicator == XmONE_OF_MANY_ROUND ||
                        indicator == XmONE_OF_MANY_DIAMOND
                    ? XmACCESSIBLE_RADIO_MENU_ITEM : XmACCESSIBLE_CHECK_MENU_ITEM;
    }
    if (XmIsCascadeButton(w) || XmIsCascadeButtonGadget(w)) {
      Widget submenu = NULL;
      i->role = XmACCESSIBLE_MENU_ITEM;
      i->action_count = 1;
      XtVaGetValues(w, XmNsubMenuId, &submenu, NULL);
      if (submenu) {
        i->states |= XmACCESSIBLE_STATE(9) | XmACCESSIBLE_STATE(42);
        if (submenu_posted(w, submenu)) i->states |= XmACCESSIBLE_STATE(10);
      }
    }
    if (i->action_count) {
      XtVaGetValues(w, XmNtraversalOn, &traversal, NULL);
      if (traversal) i->states |= XmACCESSIBLE_STATE(11);
      else i->states &= ~XmACCESSIBLE_STATE(11);
    }
  }
  {
    Widget section = XmIsDisclosure(w)
                         ? w
                         : (XtParent(w) && XmIsDisclosure(XtParent(w)) &&
                                    w != XmDisclosureGetContent(XtParent(w))
                                ? XtParent(w)
                                : NULL);
    if (section) {
      XtFree(local);
      local = NULL;
      /* Disclosure's ordinary resource is borrowed, unlike Label's
       * synthetic getter above. Convert it without taking ownership. */
      XtVaGetValues(section, XmNlabelString, &label, NULL);
      if (label)
        local = XmStringUnparse(label, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                                NULL, 0, XmOUTPUT_ALL);
      i->states |= XmACCESSIBLE_STATE(9); /* expandable */
      if (XmDisclosureGetExpanded(section))
        i->states |= XmACCESSIBLE_STATE(10);
      i->action_count = 1;
    }
  }
  i->name = locale_utf8(local ? local : XtName(w));
  XtFree(local);
  if (XmIsPrompt(w) && !XmPromptGetVisible(w)) {
    XtFree(i->name);
    i->name = NULL;
  }
  if (!i->name)
    i->name = XmIsPrompt(w) && !XmPromptGetVisible(w) ? NULL : XtNewString("");
  return True;
}
static char *text_impl(XmAccessibility *a, XmAccessibleId id, int start,
                          int end) {
  XmAccessibleNode *n = _XmAccessibilityNode(a, id);
  XmAccessibleInfo info;
  char *local, *result;
  size_t capacity, span, max_multibyte;
  int status;
  if (!n || start < 0 || end < start || !XmAccessibilityQuery(a, id, &info))
    return NULL;
  if (!info.has_text || info.role == XmACCESSIBLE_PASSWORD_TEXT ||
      end > info.text_length) {
    XmAccessibleInfoClear(&info);
    return NULL;
  }
  XmAccessibleInfoClear(&info);
  if (start == end)
    return XtNewString("");
  if (n->provider.text) {
    result = n->provider.text(n->data, start, end);
    if (_XmAccessibilityNode(a, id) != n || a->destroy_requested) {
      XtFree(result);
      return NULL;
    }
    return result;
  }
  if (!n->widget || (!XmIsText(n->widget) && !XmIsTextField(n->widget)))
    return NULL;
  /* Compute the non-negative range before narrowing it to an int.  The
   * signed subtraction can overflow for a large accessibility request even
   * though both endpoints have already passed their ordering checks. */
  span = (size_t)end - (size_t)start;
  max_multibyte = (size_t)MB_CUR_MAX;
  if (max_multibyte == 0 ||
      span > (size_t)(INT_MAX - 1) / max_multibyte)
    return NULL;
  capacity = span * max_multibyte + 1;
  if (capacity > (size_t)((Cardinal)~0))
    return NULL;
  local = XtMalloc((Cardinal)capacity);
  if (local == NULL)
    return NULL;
  status = XmIsText(n->widget)
               ? XmTextGetSubstring(n->widget, start, (int)span,
                                    (int)capacity, local)
               : XmTextFieldGetSubstring(n->widget, start, (int)span,
                                         (int)capacity, local);
  if (status != XmCOPY_SUCCEEDED) {
    XtFree(local);
    return NULL;
  }
  result = locale_utf8(local);
  XtFree(local);
  return result;
}
/* Semantic providers have no implicit application-wide native owner. Resolve
 * live ancestry for every admission, including after callbacks that may remove
 * nodes, destroy widgets or change the modal cascade. Retired node storage is
 * retained by the surrounding dispatch guard, never evidence of liveness. */
static Boolean input_allowed(XmAccessibility *a, XmAccessibleId id,
                             XmAccessibleNode *expected) {
  XmAccessibleNode *n;
  if (a->destroy_requested || !(n = _XmAccessibilityNode(a, id)) || n != expected)
    return False;
  while (n) {
    Widget owner = n->widget ? n->widget : n->list_owner;
    if (owner) return _XmModalInputAllowed(owner);
    n = _XmAccessibilityNode(a, n->parent);
  }
  return False;
}
static Boolean search_clear_available(Widget widget) {
  Boolean clear_button = False;
  Boolean editable = False;
  char *query;
  Boolean available;

  if (widget == NULL || !XmIsSearchBox(widget) || !XtIsSensitive(widget))
    return False;
  XtVaGetValues(widget, XmNsearchClearButton, &clear_button,
                XmNeditable, &editable, NULL);
  query = XmSearchBoxGetString(widget);
  available = clear_button && editable && query != NULL && query[0] != '\0';
  XtFree(query);
  return available;
}
static Boolean action_impl(XmAccessibility *a, XmAccessibleId id,
                              unsigned int action) {
  XmAccessibleNode *n = _XmAccessibilityNode(a, id);
  if (!n || (n->widget && n->widget->core.being_destroyed) ||
      (n->list_owner && n->list_owner->core.being_destroyed) ||
      !input_allowed(a, id, n))
    return False;
  if (n->list_owner) {
    if (action || native_item_position(a, n) < 0 || !_XmAccessibilityNode(a, n->parent)->list_sync_valid) return False;
    return _XmListChangeSelection(n->list_owner, 0, n->list_token);
  }
  if (n->provider.action)
    return n->provider.action(n->data, action);
  if (n->widget && XmIsScrollBar(n->widget)) {
    XmAccessibleInfo info;
    int value, size, increment, page;
    double next;
    if (action >= 6 || !XmAccessibilityQuery(a, id, &info))
      return False;
    XmScrollBarGetValues(n->widget, &value, &size, &increment, &page);
    next = action == 0   ? (double)value + increment
           : action == 1 ? (double)value - increment
           : action == 2 ? (double)value + page
           : action == 3 ? (double)value - page
           : action == 4 ? info.minimum_value
                         : info.maximum_value;
    if (next < info.minimum_value)
      next = info.minimum_value;
    if (next > info.maximum_value)
      next = info.maximum_value;
    XmAccessibleInfoClear(&info);
    return XmAccessibilitySetValue(a, id, next);
  }
  if (n->widget && (XmIsNumberBox(n->widget) || XmIsStepper(n->widget))) {
    Widget widget = n->widget;
    Boolean number = XmIsNumberBox(widget);
    if (!XtIsSensitive(widget) || action >= (number ? 4u : 2u)) return False;
    /* Use the native stepping contract, including wrap, page step and
     * exactly-once value callbacks. A callback may destroy the widget. */
    if (number) XmNumberBoxStep(widget, (action & 1) ? -1 : 1, action >= 2, True);
    else XmStepperStep(widget, action ? -1 : 1, True);
    return True;
  }
  if (n->widget && XmIsLabeledScale(n->widget)) {
    Widget widget = n->widget;
    int minimum, maximum, value, step = 1, multiple = 0;
    int64_t next;
    if (!XtIsSensitive(widget) || action >= 4u)
      return False;
    XmLabeledScaleGetRange(widget, &minimum, &maximum);
    value = XmLabeledScaleGetValue(widget);
    if (action >= 2u) {
      int64_t span = (int64_t)maximum - (int64_t)minimum;
      XtVaGetValues(widget, XmNscaleMultiple, &multiple, NULL);
      if (multiple > 0)
        step = multiple;
      else
        step = (int)MAX(1, span / 10);
    }
    next = (int64_t)value + ((action & 1u) ? -(int64_t)step : (int64_t)step);
    if (next < minimum)
      next = minimum;
    if (next > maximum)
      next = maximum;
    XmLabeledScaleSetValue(widget, (int)next, True);
    return True;
  }
  if (n->widget && XmIsColorPicker(n->widget)) {
    if (action > 1 || !XtIsSensitive(n->widget)) return False;
    if (action == 0) return XmColorPickerCommit(n->widget, True);
    XmColorPickerRevert(n->widget);return True;
  }
  if (n->widget && color_channel(n->widget) >= 0) {
    int value,minimum,maximum;
    if (action > 1 || !XtIsManaged(n->widget)) return False;
    XmScaleGetValue(n->widget, &value);
    XtVaGetValues(n->widget,XmNminimum,&minimum,XmNmaximum,&maximum,NULL);
    double divisor=color_channel(n->widget)>=4?10:1;
    return XmAccessibilitySetValue(a, id, MAX(minimum, MIN(maximum, value + (action ? -1 : 1)))/divisor);
  }
  if (n->widget && XmIsChip(n->widget)) {
    Boolean removable=False;
    if (!XtIsSensitive(n->widget) || action>1) return False;
    XtVaGetValues(n->widget,XmNchipRemovable,&removable,NULL);
    if (action && !removable) return False;
    if (action) XmChipRemove(n->widget,NULL);
    else XmChipInvoke(n->widget,NULL);
    return True;
  }
  if (n->widget && XmIsSearchBox(n->widget)) {
    if (!XtIsSensitive(n->widget) || action > 1) return False;
    if (action) {
      if (!search_clear_available(n->widget)) return False;
      XmSearchBoxClear(n->widget);
    } else XmSearchBoxCommit(n->widget, NULL);
    return True;
  }
  if (n->widget && XmIsSidebar(n->widget) && action == 0 &&
      XtIsSensitive(n->widget)) {
    XmSidebarToggle(n->widget, NULL);
    return True;
  }
  if (n->widget && XtParent(n->widget) && XmIsSplitLayout(XtParent(n->widget)) &&
      XmSplitLayoutGetDivider(XtParent(n->widget)) == n->widget) {
    XmSplitLayoutWidget sp = (XmSplitLayoutWidget)XtParent(n->widget);
    int step = MAX(1, (int)sp->split.keyboard_step);
    if (!XtIsSensitive((Widget)sp) || action > 1)
      return False;
    return XmSplitLayoutMoveBy((Widget)sp, action == 0 ? step : -step, True);
  }
  if (n->widget && XmIsAutoSuggestBox(n->widget) && action == 0 &&
      XtIsSensitive(n->widget)) {
    if (XmAutoSuggestBoxGetSuggestionCount(n->widget) == 0)
      return False;
    XmAutoSuggestBoxCommit(n->widget, 0, NULL);
    return True;
  }
  if (!n->widget || action || !XtIsSensitive(n->widget))
    return False;
  if (menu_pane(XtParent(n->widget))) {
    XtActionProc activate = NULL;
    Cardinal count = 0;
    if (XmIsPrimitive(n->widget))
      activate = ((XmPrimitiveWidgetClass)XtClass(n->widget))->primitive_class.arm_and_activate;
    else if (XmIsGadget(n->widget))
      activate = ((XmGadgetClass)XtClass(n->widget))->gadget_class.arm_and_activate;
    /* Use the native menu activation contract: callbacks alone leave menu
     * grabs, focus and posted panes behind. Labels have no activation method. */
    if (!activate) return False;
    activate(n->widget, NULL, NULL, &count);
    if (!a->destroy_requested) {
      notify_focus(a);
      if (_XmAccessibilityNode(a, id)) XmAccessibilityChanged(a, id);
    }
    return True;
  }
  if (XmIsTreeView(n->widget))
    return _XmTreeViewActivateSelection(n->widget, NULL);
  if (XmIsDisclosure(n->widget)) {
    XmDisclosureSetExpanded(n->widget, !XmDisclosureGetExpanded(n->widget),
                            True);
    return True;
  }
  if (XmIsLink(n->widget)) {
    XmLinkActivate(n->widget, NULL);
    return True;
  }
  if (XmIsEmptyState(n->widget) && action == 0) {
    Boolean action_mapped = False;
    if (XmEmptyStateGetAction(n->widget))
      XtVaGetValues(XmEmptyStateGetAction(n->widget), XmNmappedWhenManaged,
                    &action_mapped, NULL);
    if (!action_mapped)
      return False;
    XmEmptyStateInvokeAction(n->widget, NULL);
    return True;
  }
  if (XmIsToast(n->widget) && action == 0) {
    XmToastInvokeAction(n->widget, NULL);
    return True;
  }
  if (XmIsCommandPalette(n->widget) && action == 0) {
    XmCommandPaletteInvokeSelection(n->widget, NULL);
    return True;
  }
  if (XmIsRowActions(n->widget) && XmRowActionsIsRevealed(n->widget)) {
    XmRowActionsInvoke(n->widget, action, NULL);
    return action < XmRowActionsGetItemCount(n->widget);
  }
  if (XmIsArrowButton(n->widget)) {
    XmArrowButtonCallbackStruct cb;
    cb.reason = XmCR_ACTIVATE;
    cb.event = NULL;
    cb.click_count = 1;
    XtCallCallbacks(n->widget, XmNactivateCallback, &cb);
    return True;
  }
  if (XmIsToggleButton(n->widget)) {
    XmToggleButtonSetState(n->widget, !XmToggleButtonGetState(n->widget), True);
    return True;
  }
  if (XmIsToggleSwitch(n->widget)) {
    XmToggleSwitchSetState(n->widget, !XmToggleSwitchGetState(n->widget), True);
    return True;
  }
  if (XmIsToggleButtonGadget(n->widget)) {
    XmToggleButtonGadgetSetState(
        n->widget, !XmToggleButtonGadgetGetState(n->widget), True);
    return True;
  }
  if(color_pencil(n->widget)>=0){
    if(!XtIsManaged(n->widget))return False;
    XmDrawnButtonCallbackStruct cb={XmCR_ACTIVATE,NULL,XtWindow(n->widget),1};
    (void)_XmCallCallbacksUntilDestroyed(n->widget,XmNactivateCallback,&cb);return True;
  }
  if (!XmIsPushButton(n->widget) && !XmIsPushButtonGadget(n->widget))
    return False;
  {
    XmPushButtonCallbackStruct cb;
    /* One semantic activation has no native input event or multi-click
     * sequence. Preserve the full native callback contract for both classes. */
    cb.reason = XmCR_ACTIVATE;
    cb.event = NULL;
    cb.click_count = 1;
    XtCallCallbacks(n->widget, XmNactivateCallback, &cb);
  }
  return True;
}
static char *action_name_impl(XmAccessibility *a, XmAccessibleId id,
                                unsigned int action) {
  static const char *names[] = {"increment",      "decrement",
                                "page-increment", "page-decrement",
                                "to-minimum",     "to-maximum"};
  XmAccessibleNode *n = _XmAccessibilityNode(a, id);
  XmAccessibleInfo info;
  if (!n || !XmAccessibilityQuery(a, id, &info))
    return NULL;
  if (action >= info.action_count) {
    XmAccessibleInfoClear(&info);
    return NULL;
  }
  XmAccessibleInfoClear(&info);
  if (n->list_owner) return XtNewString("select");
  if (n->widget && XmIsSearchBox(n->widget))
    return XtNewString(action == 0 ? "commit" : "clear");
  if (n->widget && XmIsSidebar(n->widget))
    return XtNewString("toggle");
  if (n->widget && XmIsAutoSuggestBox(n->widget))
    return XtNewString("commit-first-suggestion");
  if (n->provider.action_name)
    return n->provider.action_name(n->data, action);
  if (n->widget && XmIsSearchBox(n->widget))
    return XtNewString(action ? "clear" : "commit");
  if (n->widget && XmIsColorPicker(n->widget))
    return XtNewString(action ? "revert" : "apply");
  if (n->widget && color_channel(n->widget) >= 0)
    return XtNewString(names[action]);
  if (n->widget && XmIsChip(n->widget))
    return XtNewString(action ? "remove" : "activate");
  {
    Boolean is_split_div =
        n->widget && XtParent(n->widget) && XmIsSplitLayout(XtParent(n->widget)) &&
        XmSplitLayoutGetDivider(XtParent(n->widget)) == n->widget;
    const char *name =
        n->widget && (XmIsScrollBar(n->widget) || XmIsNumberBox(n->widget) ||
                      XmIsStepper(n->widget) || XmIsLabeledScale(n->widget) ||
                      is_split_div)
            ? names[action] : "activate";
    return XtNewString(name);
  }
}
const char *_XmAccessibilityRoleName(unsigned int role) {
  switch (role) {
  case XmACCESSIBLE_APPLICATION:
    return "application";
  case XmACCESSIBLE_DIALOG:
    return "dialog";
  case XmACCESSIBLE_FRAME:
    return "frame";
  case XmACCESSIBLE_PANEL:
    return "panel";
  case XmACCESSIBLE_LABEL:
    return "label";
  case XmACCESSIBLE_BUTTON:
    return "push button";
  case XmACCESSIBLE_CHECK_BOX:
    return "check box";
  case XmACCESSIBLE_TEXT:
    return "text";
  case XmACCESSIBLE_PASSWORD_TEXT:
    return "password text";
  case XmACCESSIBLE_SCROLL_BAR:
    return "scroll bar";
  case XmACCESSIBLE_LIST:
    return "list";
  case XmACCESSIBLE_LIST_ITEM:
    return "list item";
  case XmACCESSIBLE_MENU:
    return "menu";
  case XmACCESSIBLE_MENU_BAR:
    return "menu bar";
  case XmACCESSIBLE_MENU_ITEM:
    return "menu item";
  case XmACCESSIBLE_CHECK_MENU_ITEM:
    return "check menu item";
  case XmACCESSIBLE_RADIO_MENU_ITEM:
    return "radio menu item";
  case XmACCESSIBLE_TABLE:
    return "table";
  case XmACCESSIBLE_TABLE_CELL:
    return "table cell";
  case XmACCESSIBLE_PROGRESS_BAR:
    return "progress bar";
  case XmACCESSIBLE_TREE:
    return "tree";
  case XmACCESSIBLE_CALENDAR:
    return "calendar";
  case XmACCESSIBLE_SPIN_BUTTON:
    return "spin button";
  case XmACCESSIBLE_COLOR_CHOOSER:
    return "color chooser";
  case XmACCESSIBLE_SLIDER:
    return "slider";
  default:
    return "unknown";
  }
}
static Boolean set_value_impl(XmAccessibility *a, XmAccessibleId id,
                                double value) {
  XmAccessibleNode *n = _XmAccessibilityNode(a, id);
  XmAccessibleInfo info;
  Boolean allowed;
  if (!n || !input_allowed(a, id, n) || !isfinite(value) ||
      !XmAccessibilityQuery(a, id, &info))
    return False;
  allowed = info.has_value && isfinite(info.minimum_value) &&
            isfinite(info.maximum_value) && value >= info.minimum_value &&
            value <= info.maximum_value &&
            (info.states & XmACCESSIBLE_STATE(8)) &&
            (info.states & XmACCESSIBLE_STATE(7));
  XmAccessibleInfoClear(&info);
  if (!allowed || !input_allowed(a, id, n))
    return False;
  if (n->provider.set_value)
    return n->provider.set_value(n->data, value);
  if (n->widget && XmIsColorPicker(n->widget)) {
    if (value < 0 || value > 4294967295.0 || value != (double)(uint32_t)value) return False;
    XmColorPickerSetValue(n->widget, (unsigned long)(uint32_t)value, True);return True;
  }
  if (n->widget && color_channel(n->widget) >= 0) {
    Widget widget = n->widget;int previous,minimum,maximum;
    if(!XtIsManaged(widget))return False;
    XtVaGetValues(widget,XmNminimum,&minimum,XmNmaximum,&maximum,NULL);
    double native=value*(color_channel(widget)>=4?10:1);
    if (native < minimum || native > maximum || fabs(native-round(native))>1e-7) return False;
    value=round(native);
    XmScaleGetValue(widget, &previous);
    if (previous != (int)value) {
      XmScaleCallbackStruct callback = {XmCR_VALUE_CHANGED, NULL, (int)value};
      XmScaleSetValue(widget, (int)value);
      (void)_XmCallCallbacksUntilDestroyed(widget, XmNvalueChangedCallback, &callback);
    }
    return True;
  }
  if (!n->widget || value < INT_MIN || value > INT_MAX ||
      value != (double)(int)value)
    return False;
  if (XmIsNumberBox(n->widget))
    XmNumberBoxSetValue(n->widget, (int)value, True);
  else if (XmIsStepper(n->widget))
    XmStepperSetValue(n->widget, (int)value, True);
  else if (XmIsLabeledScale(n->widget))
    XmLabeledScaleSetValue(n->widget, (int)value, True);
  else if (XmIsSplitLayout(n->widget))
    XmSplitLayoutSetRatio(n->widget, value / 1000.0, True);
  else if (XtParent(n->widget) && XmIsSplitLayout(XtParent(n->widget)) &&
           XmSplitLayoutGetDivider(XtParent(n->widget)) == n->widget)
    XmSplitLayoutSetRatio(XtParent(n->widget), value / 1000.0, True);
  else if (XmIsScrollBar(n->widget))
    XmScrollBarSetValues(n->widget, (int)value, 0, 0, 0, True);
  else return False;
  return True;
}
static Boolean focus_impl(XmAccessibility *a, XmAccessibleId id) {
  XmAccessibleNode *n = _XmAccessibilityNode(a, id);
  if (!n || !input_allowed(a, id, n))
    return False;
  if (n->list_owner) {
    int position = native_item_position(a, n);
    Widget owner = n->list_owner;
    uint64_t token = n->list_token;
    if (position < 0 || !XtIsSensitive(owner)) return False;
    if (!XmProcessTraversal(owner, XmTRAVERSE_CURRENT)) return False;
    /* Traversal may execute focus callbacks. Re-resolve the exact token. */
    n = _XmAccessibilityNode(a, id);
    if (!n || n->list_token != token || !input_allowed(a, id, n) ||
        (position = native_item_position(a, n)) < 0) return False;
    if (!XmListSetKbdItemPos(owner, position + 1)) return False;
    if (!input_allowed(a, id, n)) return False;
    notify_focus(a); return True;
  }
  if (n->provider.focus)
    return n->provider.focus(n->data);
  if (n->widget) {
    Widget target = XmIsDisclosure(n->widget) ? XmDisclosureGetHeader(n->widget)
                    : (XmIsLabeledScale(n->widget) && XmLabeledScaleGetScale(n->widget))
                        ? XmLabeledScaleGetScale(n->widget)
                        : n->widget;
    Boolean success = XmProcessTraversal(target, XmTRAVERSE_CURRENT);
    if (!input_allowed(a, id, n)) return False;
    notify_focus(a);
    return success;
  }
  return False;
}
void XmAccessibilityChanged(XmAccessibility *a, XmAccessibleId id) {
  if (!a || !id) return;
  ++a->dispatch_depth;
  {
    XmAccessibleNode *node = _XmAccessibilityNode(a, id);
    if (node && node->change_serial != UINT64_MAX) ++node->change_serial;
  }
  _XmAccessibilityTransportChanged(a, id);
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
}
XmAccessibilityStatus XmAccessibilityConnect(XmAccessibility *a) {
  return _XmAccessibilityTransportConnect(a);
}
XmAccessibilityStatus XmAccessibilityGetStatus(XmAccessibility *a) {
  return a->status;
}
const char *XmAccessibilityBusName(XmAccessibility *a) {
  return _XmAccessibilityTransportBusName(a);
}
Boolean XmAccessibilityQuery(XmAccessibility *a, XmAccessibleId id, XmAccessibleInfo *info) {
  Boolean result;
  if (!a) return False;
  ++a->dispatch_depth;
  result = query_impl(a, id, info);
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
  return result;
}

char *XmAccessibilityText(XmAccessibility *a, XmAccessibleId id, int start, int end) {
  char * result;
  if (!a) return NULL;
  ++a->dispatch_depth;
  result = text_impl(a, id, start, end);
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
  return result;
}

Boolean XmAccessibilityAction(XmAccessibility *a, XmAccessibleId id, unsigned int action) {
  Boolean result;
  if (!a) return False;
  ++a->dispatch_depth;
  result = action_impl(a, id, action);
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
  return result;
}

char *XmAccessibilityActionName(XmAccessibility *a, XmAccessibleId id, unsigned int action) {
  char * result;
  if (!a) return NULL;
  ++a->dispatch_depth;
  result = action_name_impl(a, id, action);
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
  return result;
}

Boolean XmAccessibilitySetValue(XmAccessibility *a, XmAccessibleId id, double value) {
  Boolean result;
  if (!a) return False;
  ++a->dispatch_depth;
  result = set_value_impl(a, id, value);
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
  return result;
}

Boolean XmAccessibilityFocus(XmAccessibility *a, XmAccessibleId id) {
  Boolean result;
  if (!a) return False;
  ++a->dispatch_depth;
  result = focus_impl(a, id);
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
  return result;
}

XmAccessibleId XmAccessibilityTableCell(XmAccessibility *a, XmAccessibleId id,
                                        int row, int column) {
  XmAccessibleNode *n;
  XmAccessibleInfo info;
  XmAccessibleId cell = XmACCESSIBLE_NONE;
  if (!a || row < 0 || column < 0) return XmACCESSIBLE_NONE;
  ++a->dispatch_depth;
  if (a->destroy_requested || !XmAccessibilityQuery(a, id, &info)) goto done;
  if (info.rows < 0 || info.columns < 0 || row >= info.rows || column >= info.columns) {
    XmAccessibleInfoClear(&info);
    goto done;
  }
  XmAccessibleInfoClear(&info);
  n = _XmAccessibilityNode(a, id);
  if (!n || a->destroy_requested || !n->provider.cell) goto done;
  cell = n->provider.cell(n->data, row, column);
  if (a->destroy_requested || _XmAccessibilityNode(a, id) != n) {
    cell = XmACCESSIBLE_NONE;
    goto done;
  }
  if (cell != XmACCESSIBLE_NONE && !_XmAccessibilityNode(a, cell))
    cell = XmACCESSIBLE_NONE;
done:
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
  return cell;
}

XmAccessibleId XmAccessibilityAdd(XmAccessibility *a, XmAccessibleId parent, const XmAccessibleProvider *provider, XtPointer data) {
  XmAccessibleId result;
  if (!a) return 0;
  ++a->dispatch_depth;
  result = add_impl(a, parent, provider, data);
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
  return result;
}

static XmAccessibleNode *selection_owner(XmAccessibility *a, XmAccessibleId id) {
  XmAccessibleInfo info;
  XmAccessibleNode *n;
  if (a->destroy_requested || !XmAccessibilityQuery(a, id, &info)) return NULL;
  if (!info.has_selection) { XmAccessibleInfoClear(&info); return NULL; }
  XmAccessibleInfoClear(&info);
  n = _XmAccessibilityNode(a, id);
  return n;
}
static Boolean selection_stable(XmAccessibility *a, XmAccessibleNode *n,
    XmAccessibleId id, uint64_t children_serial, uint64_t change_serial) {
  return !a->destroy_requested && _XmAccessibilityNode(a, id) == n &&
      children_serial != UINT64_MAX && change_serial != UINT64_MAX &&
      n->children_serial == children_serial && n->change_serial == change_serial;
}
int XmAccessibilitySelectionCount(XmAccessibility *a, XmAccessibleId id) {
  XmAccessibleNode *n;
  uint64_t children_serial, change_serial;
  int count = -1;
  if (!a) return -1;
  ++a->dispatch_depth;
  n = selection_owner(a, id);
  if (!n) goto done;
  children_serial = n->children_serial; change_serial = n->change_serial;
  if (!selection_stable(a, n, id, children_serial, change_serial)) goto done;
  if (n->widget && XmIsList(n->widget))
    count = bounded_child_index(n->list_selected_count);
  else if (n->provider.selection_count) count = n->provider.selection_count(n->data);
  if (!selection_stable(a, n, id, children_serial, change_serial) ||
      count < 0 || (size_t)count > n->child_count) count = -1;
done:
  --a->dispatch_depth; _XmAccessibilityDispatchDone(a); return count;
}
XmAccessibleId XmAccessibilitySelectedChild(XmAccessibility *a, XmAccessibleId id, int index) {
  XmAccessibleNode *n, *child;
  uint64_t children_serial, change_serial;
  XmAccessibleId result = 0;
  if (!a || index < 0) return 0;
  ++a->dispatch_depth;
  n = selection_owner(a, id);
  if (!n) goto done;
  children_serial = n->children_serial; change_serial = n->change_serial;
  if (index >= XmAccessibilitySelectionCount(a, id) ||
      !selection_stable(a, n, id, children_serial, change_serial)) goto done;
  if (n->widget && XmIsList(n->widget)) result = n->list_selected[index];
  else if (n->provider.selected_child) result = n->provider.selected_child(n->data, index);
  child = _XmAccessibilityNode(a, result);
  if (!selection_stable(a, n, id, children_serial, change_serial) ||
      !child || child->parent != id) result = 0;
done:
  --a->dispatch_depth; _XmAccessibilityDispatchDone(a); return result;
}
Boolean XmAccessibilityChildSelected(XmAccessibility *a, XmAccessibleId id, XmAccessibleId child_id) {
  XmAccessibleNode *n, *child;
  uint64_t children_serial, change_serial;
  Boolean result = False;
  if (!a) return False;
  ++a->dispatch_depth;
  n = selection_owner(a, id); child = _XmAccessibilityNode(a, child_id);
  if (!n || !child || child->parent != id) goto done;
  children_serial = n->children_serial; change_serial = n->change_serial;
  if (!selection_stable(a, n, id, children_serial, change_serial)) goto done;
  if (n->widget && XmIsList(n->widget)) {
    int pos = native_item_position(a, child);
    if (pos >= 0) result = ((XmListWidget)n->widget)->list.InternalList[pos]->selected;
  } else if (n->provider.child_selected) result = n->provider.child_selected(n->data, child_id);
  if (!selection_stable(a, n, id, children_serial, change_serial) ||
      _XmAccessibilityNode(a, child_id) != child) result = False;
done:
  --a->dispatch_depth; _XmAccessibilityDispatchDone(a); return result;
}
/* Provider reads can reenter the bridge. Every callback boundary validates the
   exact hierarchy and semantic epoch; selected IDs form a unique coherent set. */
static Boolean selection_snapshot(XmAccessibility *a, XmAccessibleNode *n,
    XmAccessibleId id, XmAccessibleId *ids, unsigned char *seen,
    size_t capacity, int *count) {
  uint64_t children_serial = n->children_serial, change_serial = n->change_serial;
  int length, final_length, k;
  if (!selection_stable(a, n, id, children_serial, change_serial) ||
      n->child_count != capacity || !n->provider.selection_count ||
      !n->provider.selected_child) return False;
  length = n->provider.selection_count(n->data);
  if (!selection_stable(a, n, id, children_serial, change_serial) ||
      length < 0 || (size_t)length > capacity) return False;
  memset(seen, 0, capacity);
  for (k = 0; k < length; ++k) {
    XmAccessibleNode *child;
    ids[k] = n->provider.selected_child(n->data, k);
    if (!selection_stable(a, n, id, children_serial, change_serial)) return False;
    child = _XmAccessibilityNode(a, ids[k]);
    if (!child || child->parent != id || child->child_index >= capacity ||
        seen[child->child_index]) return False;
    seen[child->child_index] = 1;
  }
  final_length = n->provider.selection_count(n->data);
  if (!selection_stable(a, n, id, children_serial, change_serial) ||
      final_length != length) return False;
  *count = length;
  return True;
}
Boolean XmAccessibilityChangeSelection(XmAccessibility *a, XmAccessibleId id,
    XmAccessibleSelectionOperation operation, XmAccessibleId child_id) {
  XmAccessibleNode *n, *child = NULL;
  XmAccessibleInfo info;
  XmAccessibleId *before = NULL, *after = NULL;
  unsigned char *seen = NULL;
  size_t capacity;
  uint64_t children_serial;
  int count, next_count;
  Boolean result = False;
  if (!a || operation < XmACCESSIBLE_SELECT_CHILD || operation > XmACCESSIBLE_CLEAR_SELECTION) return False;
  ++a->dispatch_depth;
  n = selection_owner(a, id);
  if (!n || !input_allowed(a, id, n) || !XmAccessibilityQuery(a, id, &info)) goto done;
  result = (info.states & XmACCESSIBLE_STATE(8)) && (info.states & XmACCESSIBLE_STATE(24));
  XmAccessibleInfoClear(&info);
  if (!result || !input_allowed(a, id, n)) { result = False; goto done; }
  result = False;
  if (operation < XmACCESSIBLE_SELECT_ALL) {
    child = _XmAccessibilityNode(a, child_id);
    if (!child || child->parent != id) goto done;
  } else if (child_id) goto done;
  if (n->widget && XmIsList(n->widget)) {
    if (child && native_item_position(a, child) < 0) goto done;
    result = _XmListChangeSelection(n->widget, (unsigned int)operation, child ? child->list_token : 0);
    goto done;
  }
  if (!n->provider.change_selection) goto done;
  capacity = n->child_count;
  before = calloc(capacity ? capacity : 1, sizeof(*before));
  after = calloc(capacity ? capacity : 1, sizeof(*after));
  seen = calloc(capacity ? capacity : 1, sizeof(*seen));
  children_serial = n->children_serial;
  if (!before || !after || !seen ||
      !selection_snapshot(a, n, id, before, seen, capacity, &count)) goto done;
  if (child && _XmAccessibilityNode(a, child_id) != child) goto done;
  if (!input_allowed(a, id, n)) goto done;
  result = n->provider.change_selection(n->data, operation, child_id);
  if (!result || a->destroy_requested || _XmAccessibilityNode(a, id) != n) { result = False; goto done; }
  if (n->children_serial != children_serial ||
      !selection_snapshot(a, n, id, after, seen, capacity, &next_count)) {
    result = False; goto done;
  }
  if (count != next_count || (count && memcmp(before, after, (size_t)count * sizeof(*before)))) {
    XmAccessibilityChanged(a, id);
    if (_XmAccessibilityNode(a, id) == n) _XmAccessibilityTransportSelectionChanged(a, id);
  }
done:
  free(before); free(after); free(seen);
  --a->dispatch_depth; _XmAccessibilityDispatchDone(a); return result;
}
Boolean _XmAccessibilityNativeTextSelection(XmAccessibility *a, XmAccessibleId id,
                                            Boolean *selected, int *first, int *last) {
  XmAccessibleNode *n = _XmAccessibilityNode(a, id);
  XmTextPosition start = 0, end = 0;
  Boolean value;
  if (!n || !n->widget || !selected || !first || !last) return False;
  if (XmIsText(n->widget)) value = XmTextGetSelectionPosition(n->widget, &start, &end);
  else if (XmIsTextField(n->widget)) value = XmTextFieldGetSelectionPosition(n->widget, &start, &end);
  else return False;
  if (value && (start < 0 || end < start || end > INT_MAX)) return False;
  *selected = value;
  *first = value ? bounded_text_position(start) : 0;
  *last = value ? bounded_text_position(end) : 0;
  return True;
}
Boolean XmAccessibilityVisualLine(XmAccessibility *a, XmAccessibleId id, int offset,
                                  int direction, int *first, int *last) {
  XmAccessibleNode *n;
  XmAccessibleInfo info;
  Boolean result = False;
  if (!a || !first || !last || offset < 0 || direction < -1 || direction > 1) return False;
  ++a->dispatch_depth;
  n = _XmAccessibilityNode(a, id);
  if (!n || !XmAccessibilityQuery(a, id, &info)) goto done;
  if (!info.has_text || offset > info.text_length) { XmAccessibleInfoClear(&info); goto done; }
  {
    int length = info.text_length;
    XmAccessibleInfoClear(&info);
    if (n->provider.visual_line) {
      result = n->provider.visual_line(n->data, offset, direction, first, last);
      if (result && (_XmAccessibilityNode(a, id) != n || *first < 0 || *last < *first || *last > length)) result = False;
    } else if (n->widget && XmIsTextField(n->widget)) {
      *first = direction > 0 ? length : 0;
      *last = direction < 0 ? 0 : length;
      result = True;
    } else if (n->widget && XmIsText(n->widget)) {
      XmTextWidget text = (XmTextWidget)n->widget;
      XmTextLineTable lines = text->text.line_table;
      int count = text->text.total_lines, lower = 0, upper = count, index;
      if (!lines || count <= 0) goto done;
      while (lower < upper) {
        int middle = lower + (upper - lower) / 2;
        if (lines[middle].start_pos <= (unsigned int)offset) lower = middle + 1;
        else upper = middle;
      }
      index = lower - 1 + direction;
      if (index < 0) *first = *last = 0;
      else if (index >= count) *first = *last = length;
      else {
        *first = bounded_text_position(lines[index].start_pos);
        *last = index + 1 < count ?
          bounded_text_position(lines[index + 1].start_pos) : length;
      }
      result = *first >= 0 && *last >= *first && *last <= length;
    }
  }
done:
  --a->dispatch_depth;
  _XmAccessibilityDispatchDone(a);
  return result;
}
#ifndef HAVE_ATSPI_DBUS
void _XmAccessibilityTransportDestroy(XmAccessibility *a) { (void)a; }
XmAccessibilityStatus _XmAccessibilityTransportConnect(XmAccessibility *a) {
  return a->status = XmACCESSIBILITY_NOT_BUILT;
}
void _XmAccessibilityTransportSelectionChanged(XmAccessibility *a, XmAccessibleId id) { (void)a; (void)id; }
void _XmAccessibilityTransportChanged(XmAccessibility *a, XmAccessibleId id) {
  (void)a;
  (void)id;
}
Boolean _XmAccessibilityTransportKey(XmAccessibility *a, const XKeyEvent *event,
                                      KeySym symbol, const char *label,
                                      Boolean is_text) {
  (void)a; (void)event; (void)symbol; (void)label; (void)is_text;
  return False;
}
void _XmAccessibilityTransportRemoved(XmAccessibility *a, XmAccessibleId id,
                                     XmAccessibleId parent, int index) {
  (void)a; (void)id; (void)parent; (void)index;
}
const char *_XmAccessibilityTransportBusName(XmAccessibility *a) {
  (void)a;
  return "";
}
#endif
