#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <Xm/Label.h>
#include <Xm/PushB.h>
#include <Xm/RowColumn.h>
#include <Xm/ToolbarP.h>
#include <Xm/VaSimpleP.h>
#include <Xm/XmP.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>

static void Initialize(Widget, Widget, ArgList, Cardinal *);
static void Destroy(Widget);
static void Resize(Widget);
static void ChangeManaged(Widget);
static Boolean SetValues(Widget, Widget, Widget, ArgList, Cardinal *);
static XtGeometryResult GeometryManager(Widget, XtWidgetGeometry *,
                                        XtWidgetGeometry *);
static XtGeometryResult QueryGeometry(Widget, XtWidgetGeometry *,
                                      XtWidgetGeometry *);
static void activate(Widget, XtPointer, XtPointer);
static void overflow_button_activated(Widget, XtPointer, XtPointer);
static void overflow_button_destroyed(Widget, XtPointer, XtPointer);
static void overflow_menu_map(Widget, XtPointer, XtPointer);
static void overflow_menu_destroyed(Widget, XtPointer, XtPointer);
static void action_child_destroyed(Widget, XtPointer, XtPointer);
static void child_change_hook(Widget, XtPointer, XtPointer);
static void layout(XmToolbarWidget);

#define Offset(field) XtOffsetOf(XmToolbarRec, toolbar.field)
static XtResource resources[] = {
    {XmNtoolbarSpacing, XmCToolbarSpacing, XmRHorizontalDimension,
     sizeof(Dimension), Offset(spacing), XmRImmediate, (XtPointer)4},
    {XmNtoolbarOverflowLabel, XmCToolbarOverflowLabel, XmRString,
     sizeof(String), Offset(overflow_label), XmRImmediate, (XtPointer)"More"},
    {XmNtoolbarActivateCallback, XmCToolbarActivateCallback, XmRCallback,
     sizeof(XtCallbackList), Offset(activate_callback), XmRPointer, NULL}
};

externaldef(xmtoolbarclassrec) XmToolbarClassRec xmToolbarClassRec = {
    {.superclass = (WidgetClass)&xmManagerClassRec,
     .class_name = "XmToolbar", .widget_size = sizeof(XmToolbarRec),
     .initialize = Initialize, .realize = XtInheritRealize,
     .resources = resources, .num_resources = XtNumber(resources),
     .compress_motion = True, .compress_exposure = XtExposeCompressMultiple,
     .compress_enterleave = True, .destroy = Destroy, .resize = Resize,
     .set_values = SetValues, .set_values_almost = XtInheritSetValuesAlmost,
     .version = XtVersion, .tm_table = XtInheritTranslations,
     .query_geometry = QueryGeometry},
    {.geometry_manager = GeometryManager, .change_managed = ChangeManaged,
     .insert_child = XtInheritInsertChild, .delete_child = XtInheritDeleteChild},
    {.constraint_size = sizeof(XmManagerConstraintRec)},
    {.translations = XtInheritTranslations,
     .parent_process = XmInheritParentProcess},
    {NULL}};

externaldef(xmtoolbarwidgetclass) WidgetClass xmToolbarWidgetClass =
    (WidgetClass)&xmToolbarClassRec;

static XmString string_copy(XmString value)
{
    return value ? XmStringCopy(value) : XmStringCreateLocalized("");
}

static XmString action_label(const XmToolbarAction *action)
{
    XmString result = action->label ? XmStringCopy(action->label)
                                    : XmStringCreateLocalized("");
    if (!result) return NULL;
    if (action->shortcut && !XmStringEmpty(action->shortcut)) {
        XmString separator = XmStringCreateLocalized("  ");
        XmString shortcut = XmStringCopy(action->shortcut);
        XmString combined;
        if (!separator || !shortcut) {
            XmStringFree(separator);
            XmStringFree(shortcut);
            XmStringFree(result);
            return NULL;
        }
        combined = XmStringConcat(result, separator);
        XmStringFree(result);
        XmStringFree(separator);
        if (!combined) {
            XmStringFree(shortcut);
            return NULL;
        }
        result = XmStringConcat(combined, shortcut);
        XmStringFree(combined);
        XmStringFree(shortcut);
    }
    return result;
}

static unsigned long
layout_total_add(unsigned long total, Dimension width, Dimension spacing,
                 Boolean separated)
{
    unsigned long addition = (unsigned long)width;

    if (separated) {
        if (addition > ULONG_MAX - (unsigned long)spacing)
            return ULONG_MAX;
        addition += (unsigned long)spacing;
    }
    return addition > ULONG_MAX - total ? ULONG_MAX : total + addition;
}

static void detach_action_destroy_callbacks(XmToolbarWidget toolbar,
                                            XmToolbarStoredAction *actions,
                                            Cardinal count)
{
    Cardinal i;
    if (toolbar == NULL || actions == NULL)
        return;
    for (i = 0; i < count; ++i) {
        if (actions[i].button != NULL &&
            !actions[i].button->core.being_destroyed)
            XtRemoveCallback(actions[i].button, XmNdestroyCallback,
                             action_child_destroyed, toolbar);
        if (actions[i].menu_button != NULL &&
            !actions[i].menu_button->core.being_destroyed)
            XtRemoveCallback(actions[i].menu_button, XmNdestroyCallback,
                             action_child_destroyed, toolbar);
    }
}

static void free_action_array(XmToolbarStoredAction *actions, Cardinal count,
                              Boolean destroy_children)
{
    Cardinal i;
    if (actions == NULL)
        return;
    for (i = 0; i < count; ++i) {
        Widget button = actions[i].button;
        Widget menu_button = actions[i].menu_button;
        actions[i].button = NULL;
        actions[i].menu_button = NULL;
        if (destroy_children) {
            if (button != NULL && !button->core.being_destroyed)
                XtDestroyWidget(button);
            if (menu_button != NULL && !menu_button->core.being_destroyed)
                XtDestroyWidget(menu_button);
        }
        XtFree(actions[i].id);
        XmStringFree(actions[i].label);
        XmStringFree(actions[i].shortcut);
    }
    XtFree((char *)actions);
}

static void free_actions(XmToolbarWidget toolbar, Boolean destroy_children)
{
    XmToolbarStoredAction *actions = toolbar->toolbar.actions;
    Cardinal count = toolbar->toolbar.action_count;
    toolbar->toolbar.actions = NULL;
    toolbar->toolbar.action_count = 0;
    toolbar->toolbar.visible_count = 0;
    toolbar->toolbar.overflow_count = 0;
    if (destroy_children)
        detach_action_destroy_callbacks(toolbar, actions, count);
    free_action_array(actions, count, destroy_children);
}

static void dismiss_overflow_menu(XmToolbarWidget toolbar)
{
    if (toolbar != NULL &&
        toolbar->toolbar.overflow_menu != NULL &&
        !toolbar->toolbar.overflow_menu->core.being_destroyed &&
        XtIsManaged(toolbar->toolbar.overflow_menu))
        XtUnmanageChild(toolbar->toolbar.overflow_menu);
}

static void ensure_overflow_menu(XmToolbarWidget toolbar)
{
    Arg margs[2];
    if (toolbar == NULL || toolbar->core.being_destroyed)
        return;
    if (toolbar->toolbar.overflow_menu != NULL &&
        !toolbar->toolbar.overflow_menu->core.being_destroyed)
        return;
    XtSetArg(margs[0], XmNpopupEnabled, XmPOPUP_DISABLED);
    XtSetArg(margs[1], XmNmenuPost, (XtArgVal)"<Btn1Down>");
    toolbar->toolbar.overflow_menu = XmCreatePopupMenu(
        (Widget)toolbar, (char *)"overflowMenu", margs, 2);
    if (toolbar->toolbar.overflow_menu != NULL) {
        XtAddCallback(toolbar->toolbar.overflow_menu, XmNmapCallback,
                      overflow_menu_map, toolbar);
        XtAddCallback(toolbar->toolbar.overflow_menu, XmNdestroyCallback,
                      overflow_menu_destroyed, toolbar);
    }
}

static Boolean action_has_live_button(const XmToolbarStoredAction *action)
{
    return action != NULL && action->button != NULL &&
           !action->button->core.being_destroyed;
}

static Boolean action_has_live_menu_button(const XmToolbarStoredAction *action)
{
    return action != NULL && action->menu_button != NULL &&
           !action->menu_button->core.being_destroyed;
}

static void sync_action_overflow_item(XmToolbarWidget toolbar,
                                      XmToolbarStoredAction *action)
{
    XmString current = NULL;
    Boolean sensitive;
    Boolean prev_laying_out;

    if (toolbar == NULL || action == NULL ||
        action->button == NULL || action->button->core.being_destroyed ||
        action->menu_button == NULL ||
        action->menu_button->core.being_destroyed)
        return;

    sensitive = XtIsSensitive(action->button);
    prev_laying_out = toolbar->toolbar.laying_out;
    toolbar->toolbar.laying_out = True;
    if (XmIsLabel(action->button))
        XtVaGetValues(action->button, XmNlabelString, &current, NULL);
    if (current != NULL) {
        XmString menu_current = NULL;
        XtVaGetValues(action->menu_button, XmNlabelString, &menu_current, NULL);
        if (menu_current == NULL || !XmStringCompare(current, menu_current))
            XtVaSetValues(action->menu_button, XmNlabelString, current, NULL);
        if (menu_current != NULL)
            XmStringFree(menu_current);
        XmStringFree(current);
    }
    if (XtIsSensitive(action->menu_button) != sensitive)
        XtSetSensitive(action->menu_button, sensitive);
    toolbar->toolbar.laying_out = prev_laying_out;
}

static void refresh_overflow_items(XmToolbarWidget toolbar)
{
    Cardinal i;
    if (toolbar == NULL || !XmIsToolbar((Widget)toolbar) ||
        toolbar->core.being_destroyed)
        return;
    for (i = 0; i < toolbar->toolbar.action_count; ++i) {
        XmToolbarStoredAction *action = &toolbar->toolbar.actions[i];
        if (action->overflowable && !action->visible)
            sync_action_overflow_item(toolbar, action);
    }
}

static void overflow_menu_map(Widget menu, XtPointer client, XtPointer call)
{
    XmToolbarWidget toolbar = (XmToolbarWidget)client;
    (void)menu;
    (void)call;
    if (toolbar == NULL || !XmIsToolbar((Widget)toolbar) ||
        toolbar->core.being_destroyed)
        return;
    refresh_overflow_items(toolbar);
}

static void overflow_menu_destroyed(Widget menu, XtPointer client, XtPointer call)
{
    XmToolbarWidget toolbar = (XmToolbarWidget)client;
    (void)call;
    if (toolbar != NULL && XmIsToolbar((Widget)toolbar) &&
        toolbar->toolbar.overflow_menu == menu)
        toolbar->toolbar.overflow_menu = NULL;
}

static void overflow_button_destroyed(Widget btn, XtPointer client, XtPointer call)
{
    XmToolbarWidget toolbar = (XmToolbarWidget)client;
    (void)call;
    if (toolbar != NULL && XmIsToolbar((Widget)toolbar) &&
        toolbar->toolbar.overflow_button == btn)
        toolbar->toolbar.overflow_button = NULL;
}

static void action_child_destroyed(Widget child, XtPointer client, XtPointer call)
{
    XmToolbarWidget toolbar = (XmToolbarWidget)client;
    Cardinal i;
    (void)call;
    if (toolbar == NULL || !XmIsToolbar((Widget)toolbar) ||
        toolbar->toolbar.actions == NULL)
        return;
    for (i = 0; i < toolbar->toolbar.action_count; ++i) {
        XmToolbarStoredAction *action = &toolbar->toolbar.actions[i];
        if (action->button == child) {
            Widget menu_button = action->menu_button;
            action->button = NULL;
            action->visible = False;
            if (toolbar->core.being_destroyed)
                return;
            action->menu_button = NULL;
            if (menu_button != NULL && !menu_button->core.being_destroyed) {
                XtRemoveCallback(menu_button, XmNdestroyCallback,
                                 action_child_destroyed, toolbar);
                if (XtIsManaged(menu_button))
                    XtUnmanageChild(menu_button);
                XtDestroyWidget(menu_button);
            }
            if (!toolbar->toolbar.laying_out)
                layout(toolbar);
            return;
        }
        if (action->menu_button == child) {
            action->menu_button = NULL;
            if (!toolbar->core.being_destroyed && !toolbar->toolbar.laying_out)
                layout(toolbar);
            return;
        }
    }
}

static void overflow_button_activated(Widget btn, XtPointer client,
                                      XtPointer call)
{
    XmToolbarWidget toolbar = (XmToolbarWidget)client;
    XmAnyCallbackStruct *cb = (XmAnyCallbackStruct *)call;
    Position rx = 0, ry = 0;
    XButtonPressedEvent bev;
    Boolean has_live_item = False;
    Cardinal i;

    if (toolbar == NULL || !XmIsToolbar((Widget)toolbar) ||
        toolbar->core.being_destroyed || !XtIsSensitive((Widget)toolbar) ||
        btn == NULL || btn->core.being_destroyed || !XtIsRealized(btn) ||
        !XtIsSensitive(btn) || toolbar->toolbar.overflow_menu == NULL ||
        toolbar->toolbar.overflow_menu->core.being_destroyed ||
        toolbar->toolbar.overflow_count == 0)
        return;

    if (XtIsManaged(toolbar->toolbar.overflow_menu)) {
        dismiss_overflow_menu(toolbar);
        return;
    }

    refresh_overflow_items(toolbar);
    for (i = 0; i < toolbar->toolbar.action_count; ++i) {
        XmToolbarStoredAction *action = &toolbar->toolbar.actions[i];
        if (action->overflowable && !action->visible &&
            action_has_live_menu_button(action) &&
            XtIsManaged(action->menu_button)) {
            has_live_item = True;
            break;
        }
    }
    if (!has_live_item)
        return;

    XtTranslateCoords(btn, 0, (Position)btn->core.height, &rx, &ry);
    memset(&bev, 0, sizeof(bev));
    bev.type = ButtonPress;
    bev.display = XtDisplay(btn);
    bev.window = XtWindow(btn);
    bev.root = RootWindowOfScreen(XtScreen(btn));
    bev.x_root = rx;
    bev.y_root = ry;
    bev.button = Button1;
    if (cb != NULL && cb->event != NULL) {
        if (cb->event->type == ButtonRelease ||
            cb->event->type == ButtonPress)
            bev.time = cb->event->xbutton.time;
        else if (cb->event->type == KeyPress ||
                 cb->event->type == KeyRelease)
            bev.time = cb->event->xkey.time;
        else
            bev.time = CurrentTime;
    } else {
        bev.time = CurrentTime;
    }
    XmMenuPosition(toolbar->toolbar.overflow_menu, &bev);
    XtManageChild(toolbar->toolbar.overflow_menu);
}

static void child_change_hook(Widget hooks, XtPointer closure, XtPointer data)
{
    XmToolbarWidget toolbar = (XmToolbarWidget)closure;
    XtChangeHookData change = (XtChangeHookData)data;
    Cardinal i;
    (void)hooks;
    if (toolbar == NULL || !XmIsToolbar((Widget)toolbar) ||
        toolbar->core.being_destroyed || toolbar->toolbar.initializing ||
        toolbar->toolbar.laying_out || change == NULL ||
        change->widget == NULL || change->type == NULL ||
        strcmp(change->type, XtHsetValues) != 0)
        return;
    if (change->widget->core.being_destroyed ||
        XtParent(change->widget) != (Widget)toolbar)
        return;
    for (i = 0; i < toolbar->toolbar.action_count; ++i) {
        if (toolbar->toolbar.actions[i].button == change->widget) {
            sync_action_overflow_item(toolbar, &toolbar->toolbar.actions[i]);
            return;
        }
    }
}

static void preferred(Widget child, Dimension *width, Dimension *height)
{
    XtWidgetGeometry wanted;

    if (width == NULL || height == NULL)
        return;
    if (child == NULL) {
        *width = 0;
        *height = 0;
        return;
    }
    if (child->core.being_destroyed) {
        *width = 0;
        *height = 0;
        return;
    }
    wanted.request_mode = 0;
    XtQueryGeometry(child, NULL, &wanted);
    *width = wanted.request_mode & CWWidth ? wanted.width : child->core.width;
    *height = wanted.request_mode & CWHeight ? wanted.height : child->core.height;
}

static void natural(XmToolbarWidget toolbar, Dimension *width, Dimension *height)
{
    Cardinal i;
    Dimension child_width, child_height;
    unsigned long total = 0;
    Boolean any_seen = False;

    *height = 1;
    for (i = 0; i < toolbar->toolbar.action_count; ++i) {
        if (!action_has_live_button(&toolbar->toolbar.actions[i]))
            continue;
        preferred(toolbar->toolbar.actions[i].button, &child_width, &child_height);
        if (total < USHRT_MAX) {
            unsigned long addition = (unsigned long)child_width;
            if (any_seen) addition += toolbar->toolbar.spacing;
            total = addition > USHRT_MAX - total ? USHRT_MAX : total + addition;
        }
        any_seen = True;
        if (child_height > *height)
            *height = child_height;
    }
    *width = (Dimension)(total > USHRT_MAX ? USHRT_MAX : total ? total : 1);
}

static Cardinal choose_actions(XmToolbarWidget toolbar, Boolean *chosen,
                               Dimension *action_width,
                               Dimension *action_height)
{
    Cardinal i, selected = 0;
    unsigned long total = 0;
    Dimension width, height;

    for (i = 0; i < toolbar->toolbar.action_count; ++i) {
        if (!action_has_live_button(&toolbar->toolbar.actions[i]))
            continue;
        preferred(toolbar->toolbar.actions[i].button, &width, &height);
        action_width[i] = width;
        action_height[i] = height;
        if (!toolbar->toolbar.actions[i].overflowable) {
            chosen[i] = True;
            total = layout_total_add(total, width, toolbar->toolbar.spacing,
                                     selected != 0);
            ++selected;
        }
    }
    for (;;) {
        Cardinal candidate = toolbar->toolbar.action_count;
        unsigned char priority = 0;
        for (i = 0; i < toolbar->toolbar.action_count; ++i) {
            if (!action_has_live_button(&toolbar->toolbar.actions[i]) ||
                chosen[i] || !toolbar->toolbar.actions[i].overflowable ||
                (candidate < toolbar->toolbar.action_count &&
                 toolbar->toolbar.actions[i].priority <= priority))
                continue;
            candidate = i;
            priority = toolbar->toolbar.actions[i].priority;
        }
        if (candidate == toolbar->toolbar.action_count)
            break;
        if (total && layout_total_add(total, action_width[candidate],
                                      toolbar->toolbar.spacing, True) >
                         toolbar->core.width)
            break;
        if (!total && action_width[candidate] > toolbar->core.width &&
            toolbar->core.width)
            break;
        chosen[candidate] = True;
        total = layout_total_add(total, action_width[candidate],
                                 toolbar->toolbar.spacing, selected != 0);
        ++selected;
    }
    return selected;
}

static void layout(XmToolbarWidget toolbar)
{
    Cardinal i, visible, overflow = 0;
    long x = 0;
    Dimension width, height, *action_width, *action_height;
    Boolean *chosen;
    unsigned long total = 0;
    Boolean has_overflow = False;
    Boolean scratch_overflow;
    uintmax_t action_count;

    if (toolbar->toolbar.initializing || toolbar->toolbar.laying_out)
        return;
    toolbar->toolbar.laying_out = True;
    action_count = toolbar->toolbar.action_count;
    scratch_overflow = action_count >
                       (uintmax_t)UINT_MAX / sizeof(*chosen) ||
                       toolbar->toolbar.action_count >
                       UINT_MAX / sizeof(*action_width) ||
                       toolbar->toolbar.action_count >
                       UINT_MAX / sizeof(*action_height);
    chosen = toolbar->toolbar.action_count && !scratch_overflow
                 ? XtCalloc(toolbar->toolbar.action_count, sizeof(Boolean)) : NULL;
    action_width = toolbar->toolbar.action_count && !scratch_overflow
                       ? (Dimension *)XtCalloc(toolbar->toolbar.action_count,
                                               sizeof(Dimension)) : NULL;
    action_height = toolbar->toolbar.action_count && !scratch_overflow
                        ? (Dimension *)XtCalloc(toolbar->toolbar.action_count,
                                                sizeof(Dimension)) : NULL;
    if (toolbar->toolbar.action_count &&
        (chosen == NULL || action_width == NULL || action_height == NULL)) {
        for (i = 0; i < toolbar->toolbar.action_count; ++i) {
            toolbar->toolbar.actions[i].visible = False;
            if (action_has_live_button(&toolbar->toolbar.actions[i]))
                XtSetMappedWhenManaged(toolbar->toolbar.actions[i].button, False);
            if (action_has_live_menu_button(&toolbar->toolbar.actions[i]))
                XtSetMappedWhenManaged(toolbar->toolbar.actions[i].menu_button,
                                       False);
        }
        dismiss_overflow_menu(toolbar);
        if (toolbar->toolbar.overflow_button != NULL &&
            !toolbar->toolbar.overflow_button->core.being_destroyed)
            XtUnmanageChild(toolbar->toolbar.overflow_button);
        toolbar->toolbar.visible_count = 0;
        toolbar->toolbar.overflow_count = toolbar->toolbar.action_count;
        XtFree((char *)action_height);
        XtFree((char *)action_width);
        XtFree((char *)chosen);
        toolbar->toolbar.laying_out = False;
        XtWarning("XmToolbar: unable to allocate layout scratch storage");
        return;
    }
    visible = choose_actions(toolbar, chosen, action_width, action_height);
    for (i = 0; i < toolbar->toolbar.action_count; ++i)
        if (action_has_live_button(&toolbar->toolbar.actions[i]) &&
            action_has_live_menu_button(&toolbar->toolbar.actions[i]) &&
            toolbar->toolbar.actions[i].overflowable && !chosen[i]) {
            has_overflow = True;
            ++overflow;
        }
    if (has_overflow) {
        preferred(toolbar->toolbar.overflow_button, &width, &height);
        total = 0;
        for (i = 0; i < toolbar->toolbar.action_count; ++i)
            if (chosen[i])
                total = layout_total_add(total, action_width[i],
                                         toolbar->toolbar.spacing, total != 0);
        while (visible && layout_total_add(total, width,
                                           toolbar->toolbar.spacing, True) >
                              toolbar->core.width) {
            Cardinal candidate = toolbar->toolbar.action_count;
            unsigned char priority = UCHAR_MAX;
            for (i = 0; i < toolbar->toolbar.action_count; ++i)
                if (chosen[i] && toolbar->toolbar.actions[i].overflowable &&
                    toolbar->toolbar.actions[i].priority <= priority) {
                    candidate = i;
                    priority = toolbar->toolbar.actions[i].priority;
                }
            if (candidate == toolbar->toolbar.action_count)
                break;
            chosen[candidate] = False;
            --visible;
            total = 0;
            for (i = 0; i < toolbar->toolbar.action_count; ++i)
                if (chosen[i])
                    total = layout_total_add(total, action_width[i],
                                             toolbar->toolbar.spacing,
                                             total != 0);
        }
        overflow = 0;
        for (i = 0; i < toolbar->toolbar.action_count; ++i)
            if (action_has_live_button(&toolbar->toolbar.actions[i]) &&
                action_has_live_menu_button(&toolbar->toolbar.actions[i]) &&
                toolbar->toolbar.actions[i].overflowable && !chosen[i])
                ++overflow;
        if (overflow > 0 && toolbar->toolbar.overflow_button != NULL &&
            !toolbar->toolbar.overflow_button->core.being_destroyed)
            XtManageChild(toolbar->toolbar.overflow_button);
        else if (overflow == 0) {
            has_overflow = False;
            dismiss_overflow_menu(toolbar);
            if (toolbar->toolbar.overflow_button != NULL &&
                !toolbar->toolbar.overflow_button->core.being_destroyed)
                XtUnmanageChild(toolbar->toolbar.overflow_button);
        }
    } else {
        dismiss_overflow_menu(toolbar);
        if (toolbar->toolbar.overflow_button != NULL &&
            !toolbar->toolbar.overflow_button->core.being_destroyed)
            XtUnmanageChild(toolbar->toolbar.overflow_button);
        for (i = 0; i < toolbar->toolbar.action_count; ++i)
            if (action_has_live_menu_button(&toolbar->toolbar.actions[i]))
                XtUnmanageChild(toolbar->toolbar.actions[i].menu_button);
    }
    for (i = 0; i < toolbar->toolbar.action_count; ++i) {
        XmToolbarStoredAction *action = &toolbar->toolbar.actions[i];
        action->visible = chosen && chosen[i] && action_has_live_button(action);
        if (action_has_live_button(action))
            XtSetMappedWhenManaged(action->button, action->visible);
        if (has_overflow && action->overflowable && !action->visible &&
            action_has_live_button(action) && action_has_live_menu_button(action))
        {
            sync_action_overflow_item(toolbar, action);
            if (action->menu_button != NULL)
                XtManageChild(action->menu_button);
        }
        else if (action_has_live_menu_button(action))
            XtUnmanageChild(action->menu_button);
        if (action->visible) {
            Position placement = x > SHRT_MAX ? SHRT_MAX : (Position)x;
            if (action_has_live_button(action))
                XmeConfigureObject(action->button, placement, 0,
                                   action_width[i], action_height[i], 0);
            if (x <= SHRT_MAX)
                x += action_width[i] + toolbar->toolbar.spacing;
        }
    }
    if (has_overflow && toolbar->toolbar.overflow_button != NULL &&
        !toolbar->toolbar.overflow_button->core.being_destroyed) {
        preferred(toolbar->toolbar.overflow_button, &width, &height);
        {
            Position placement = x > SHRT_MAX ? SHRT_MAX : (Position)x;
            XmeConfigureObject(toolbar->toolbar.overflow_button, placement,
                               0, width, height, 0);
        }
    }
    toolbar->toolbar.visible_count = visible;
    toolbar->toolbar.overflow_count = overflow;
    XtFree((char *)action_height);
    XtFree((char *)action_width);
    XtFree((char *)chosen);
    toolbar->toolbar.laying_out = False;
}

static void negotiate(XmToolbarWidget toolbar)
{
    Dimension width, height, reply_width, reply_height;
    XtGeometryResult result;

    if (toolbar->toolbar.initializing || toolbar->toolbar.laying_out)
        return;
    natural(toolbar, &width, &height);
    result = XtMakeResizeRequest((Widget)toolbar, width, height, &reply_width,
                                 &reply_height);
    if (result == XtGeometryAlmost)
        XtMakeResizeRequest((Widget)toolbar, reply_width, reply_height, NULL, NULL);
    layout(toolbar);
}

static void Initialize(Widget request, Widget widget, ArgList args, Cardinal *count)
{
    XmToolbarWidget toolbar = (XmToolbarWidget)widget;
    XmString label;
    (void)request;
    (void)args;
    (void)count;
    toolbar->toolbar.initializing = True;
    toolbar->toolbar.laying_out = False;
    toolbar->toolbar.overflow_menu = NULL;
    ensure_overflow_menu(toolbar);
    /* XmNtoolbarOverflowLabel is an optional String resource. SetValues
     * already treats NULL as an intentionally blank label; initialization
     * must make the same promise instead of passing NULL into the XmString
     * conversion path. */
    label = XmStringCreateLocalized(toolbar->toolbar.overflow_label
                                    ? toolbar->toolbar.overflow_label : "");
    toolbar->toolbar.overflow_button = XtVaCreateWidget(
        "overflow", xmPushButtonWidgetClass, widget, XmNlabelString, label,
        XmNborderWidth, 0, NULL);
    if (toolbar->toolbar.overflow_button != NULL) {
        XtAddCallback(toolbar->toolbar.overflow_button, XmNactivateCallback,
                      overflow_button_activated, toolbar);
        XtAddCallback(toolbar->toolbar.overflow_button, XmNdestroyCallback,
                      overflow_button_destroyed, toolbar);
    }
    XmStringFree(label);
    XtAddCallback(XtHooksOfDisplay(XtDisplay(widget)), XtNchangeHook,
                  child_change_hook, toolbar);
    toolbar->toolbar.initializing = False;
}

static void Destroy(Widget widget)
{
    XmToolbarWidget toolbar = (XmToolbarWidget)widget;
    XtRemoveCallback(XtHooksOfDisplay(XtDisplay(widget)), XtNchangeHook,
                     child_change_hook, toolbar);
    dismiss_overflow_menu(toolbar);
    if (toolbar->toolbar.overflow_menu != NULL &&
        !toolbar->toolbar.overflow_menu->core.being_destroyed) {
        XtRemoveCallback(toolbar->toolbar.overflow_menu, XmNmapCallback,
                         overflow_menu_map, toolbar);
        XtRemoveCallback(toolbar->toolbar.overflow_menu, XmNdestroyCallback,
                         overflow_menu_destroyed, toolbar);
    }
    if (toolbar->toolbar.overflow_button != NULL &&
        !toolbar->toolbar.overflow_button->core.being_destroyed) {
        XtRemoveCallback(toolbar->toolbar.overflow_button, XmNactivateCallback,
                         overflow_button_activated, toolbar);
        XtRemoveCallback(toolbar->toolbar.overflow_button, XmNdestroyCallback,
                         overflow_button_destroyed, toolbar);
    }
    /* Xt is already destroying every internal child as part of the parent
     * teardown; only release the copied model here. */
    free_actions(toolbar, False);
}

static void Resize(Widget widget) { layout((XmToolbarWidget)widget); }
static void ChangeManaged(Widget widget) { negotiate((XmToolbarWidget)widget); }

static Boolean SetValues(Widget old_widget, Widget request, Widget widget,
                         ArgList args, Cardinal *count)
{
    XmToolbarWidget old = (XmToolbarWidget)old_widget;
    XmToolbarWidget toolbar = (XmToolbarWidget)widget;
    Boolean spacing_changed = old->toolbar.spacing != toolbar->toolbar.spacing;
    Boolean label_changed = old->toolbar.overflow_label != toolbar->toolbar.overflow_label;
    (void)request;
    (void)args;
    (void)count;
    if (!XtIsSensitive(widget))
        dismiss_overflow_menu(toolbar);
    if (label_changed &&
        toolbar->toolbar.overflow_button != NULL &&
        !toolbar->toolbar.overflow_button->core.being_destroyed) {
        XmString label = XmStringCreateLocalized(
            toolbar->toolbar.overflow_label ? toolbar->toolbar.overflow_label : "");
        if (label != NULL) {
            XtVaSetValues(toolbar->toolbar.overflow_button,
                          XmNlabelString, label, NULL);
            XmStringFree(label);
        }
    }
    if (spacing_changed) {
        negotiate(toolbar);
        return True;
    }
    if (label_changed) {
        layout(toolbar);
        return True;
    }
    return False;
}

static XtGeometryResult GeometryManager(Widget child, XtWidgetGeometry *request,
                                        XtWidgetGeometry *reply)
{
    XmToolbarWidget toolbar = (XmToolbarWidget)XtParent(child);
    if (request->request_mode & (CWX | CWY | CWBorderWidth | CWSibling | CWStackMode))
        return XtGeometryNo;
    if (!toolbar->toolbar.laying_out && !(request->request_mode & XtCWQueryOnly))
        negotiate(toolbar);
    reply->request_mode = CWWidth | CWHeight;
    reply->width = child->core.width;
    reply->height = child->core.height;
    if (((request->request_mode & CWWidth) && request->width != reply->width) ||
        ((request->request_mode & CWHeight) && request->height != reply->height))
        return XtGeometryAlmost;
    return request->request_mode & XtCWQueryOnly ? XtGeometryYes : XtGeometryDone;
}

static XtGeometryResult QueryGeometry(Widget widget, XtWidgetGeometry *request,
                                      XtWidgetGeometry *reply)
{
    XmToolbarWidget toolbar = (XmToolbarWidget)widget;
    natural(toolbar, &reply->width, &reply->height);
    reply->request_mode = CWWidth | CWHeight;
    return XmeReplyToQueryGeometry(widget, request, reply);
}

static void activate(Widget child, XtPointer client, XtPointer call)
{
    XmToolbarWidget toolbar = (XmToolbarWidget)client;
    Cardinal i;
    XmToolbarCallbackStruct callback;
    if (toolbar == NULL || !XmIsToolbar((Widget)toolbar) ||
        toolbar->core.being_destroyed || !XtIsSensitive((Widget)toolbar)) return;
    for (i = 0; i < toolbar->toolbar.action_count; ++i) {
        XmToolbarStoredAction *action = &toolbar->toolbar.actions[i];
        if (action->button == child || action->menu_button == child) {
            callback.reason = XmTOOLBAR_REASON_INVOKED;
            callback.event = call ? ((XmPushButtonCallbackStruct *)call)->event : NULL;
            callback.id = action->id;
            callback.user_data = action->user_data;
            XtCallCallbacks((Widget)toolbar, XmNtoolbarActivateCallback, &callback);
            return;
        }
    }
}

Widget XmCreateToolbar(Widget parent, char *name, ArgList args, Cardinal count)
{
    return XtCreateWidget(name, xmToolbarWidgetClass, parent, args, count);
}

Widget XmVaCreateToolbar(Widget parent, char *name, ...)
{
    Widget widget;
    va_list values;
    int count;
    Va_start(values, name);
    count = XmeCountVaListSimple(values);
    va_end(values);
    Va_start(values, name);
    widget = XmeVLCreateWidget(name, xmToolbarWidgetClass, parent, False,
                               values, count);
    va_end(values);
    return widget;
}

Widget XmVaCreateManagedToolbar(Widget parent, char *name, ...)
{
    Widget widget;
    va_list values;
    int count;
    Va_start(values, name);
    count = XmeCountVaListSimple(values);
    va_end(values);
    Va_start(values, name);
    widget = XmeVLCreateWidget(name, xmToolbarWidgetClass, parent, True,
                               values, count);
    va_end(values);
    return widget;
}

void XmToolbarSetActions(Widget widget, const XmToolbarAction *actions,
                         Cardinal count)
{
    XmToolbarWidget toolbar;
    XmToolbarStoredAction *replacement = NULL;
    Cardinal i;
    if (!widget || !XmIsToolbar(widget) || widget->core.being_destroyed ||
        (count && !actions))
        return;
    toolbar = (XmToolbarWidget)widget;
    if (count && (
#if SIZE_MAX <= UINT_MAX
                  (size_t)count > SIZE_MAX / sizeof(*toolbar->toolbar.actions) ||
#endif
                  (size_t)count > UINT_MAX / sizeof(*toolbar->toolbar.actions)))
        return;
    if (count) {
        ensure_overflow_menu(toolbar);
        replacement = (XmToolbarStoredAction *)XtCalloc(
            count, sizeof(*replacement));
        if (replacement == NULL) {
            XtWarning("XmToolbarSetActions: unable to allocate action array");
            return;
        }
    }
    toolbar->toolbar.laying_out = True;
    for (i = 0; i < count; ++i) {
        XmString label = action_label(&actions[i]);
        XmToolbarStoredAction *stored = &replacement[i];
        if (label == NULL) {
            detach_action_destroy_callbacks(toolbar, replacement, count);
            free_action_array(replacement, count, True);
            toolbar->toolbar.laying_out = False;
            return;
        }
        stored->id = XtNewString(actions[i].id ? actions[i].id : "");
        stored->label = string_copy(actions[i].label);
        stored->shortcut = string_copy(actions[i].shortcut);
        if (stored->id == NULL || stored->label == NULL ||
            (actions[i].shortcut != NULL && stored->shortcut == NULL)) {
            XmStringFree(label);
            detach_action_destroy_callbacks(toolbar, replacement, count);
            free_action_array(replacement, count, True);
            toolbar->toolbar.laying_out = False;
            return;
        }
        stored->overflowable = actions[i].overflowable;
        stored->priority = actions[i].priority;
        stored->user_data = actions[i].user_data;
        stored->icon = None;
        stored->button = XtVaCreateManagedWidget(
            "action", xmPushButtonWidgetClass, widget, XmNlabelString, label,
            XmNborderWidth, 0, NULL);
        stored->menu_button = toolbar->toolbar.overflow_menu != NULL
            ? XtVaCreateWidget(
                "overflowAction", xmPushButtonWidgetClass,
                toolbar->toolbar.overflow_menu, XmNlabelString, label,
                XmNborderWidth, 0, NULL)
            : NULL;
        if (stored->button == NULL || stored->menu_button == NULL) {
            XmStringFree(label);
            detach_action_destroy_callbacks(toolbar, replacement, count);
            free_action_array(replacement, count, True);
            toolbar->toolbar.laying_out = False;
            return;
        }
        if (stored->button != NULL) {
            XtAddCallback(stored->button, XmNactivateCallback, activate, toolbar);
            XtAddCallback(stored->button, XmNdestroyCallback,
                          action_child_destroyed, toolbar);
        }
        if (stored->menu_button != NULL) {
            XtAddCallback(stored->menu_button, XmNactivateCallback, activate,
                          toolbar);
            XtAddCallback(stored->menu_button, XmNdestroyCallback,
                          action_child_destroyed, toolbar);
        }
        XmStringFree(label);
    }
    dismiss_overflow_menu(toolbar);
    free_actions(toolbar, True);
    toolbar->toolbar.actions = replacement;
    toolbar->toolbar.action_count = count;
    toolbar->toolbar.laying_out = False;
    layout(toolbar);
    negotiate(toolbar);
}

void XmToolbarSetActionIcons(Widget widget, const Pixmap *icons,
                             Cardinal count)
{
    XmToolbarWidget toolbar;
    Cardinal i;
    if (!widget || !XmIsToolbar(widget) || widget->core.being_destroyed ||
        (count && !icons))
        return;
    toolbar = (XmToolbarWidget)widget;
    if (count > toolbar->toolbar.action_count)
        count = toolbar->toolbar.action_count;
    for (i = 0; i < count; ++i) {
        toolbar->toolbar.actions[i].icon = icons[i];
        {
            Widget targets[2] = {toolbar->toolbar.actions[i].button,
                                 toolbar->toolbar.actions[i].menu_button};
            Cardinal target;
            for (target = 0; target < XtNumber(targets); ++target) {
                Arg args[2];
                if (targets[target] == NULL ||
                    targets[target]->core.being_destroyed)
                    continue;
                if (icons[i] != None && icons[i] != XmUNSPECIFIED_PIXMAP) {
                    XtSetArg(args[0], XmNlabelType, XmPIXMAP);
                    XtSetArg(args[1], XmNlabelPixmap, icons[i]);
                    XtSetValues(targets[target], args, 2);
                } else {
                    XtSetArg(args[0], XmNlabelType, XmSTRING);
                    XtSetValues(targets[target], args, 1);
                }
            }
        }
    }
    layout(toolbar);
    negotiate(toolbar);
}

Widget XmToolbarGetActionButton(Widget widget, Cardinal index, Boolean overflow)
{
    XmToolbarWidget toolbar;
    Widget result;
    if (!widget || !XmIsToolbar(widget) || widget->core.being_destroyed)
        return NULL;
    toolbar = (XmToolbarWidget)widget;
    if (index >= toolbar->toolbar.action_count)
        return NULL;
    result = overflow ? toolbar->toolbar.actions[index].menu_button
                      : toolbar->toolbar.actions[index].button;
    return (result != NULL && !result->core.being_destroyed) ? result : NULL;
}

Cardinal XmToolbarGetActionCount(Widget widget)
{
    return widget && XmIsToolbar(widget) && !widget->core.being_destroyed
               ? ((XmToolbarWidget)widget)->toolbar.action_count : 0;
}

Cardinal XmToolbarGetVisibleActionCount(Widget widget)
{
    return widget && XmIsToolbar(widget) && !widget->core.being_destroyed
               ? ((XmToolbarWidget)widget)->toolbar.visible_count : 0;
}

Cardinal XmToolbarGetOverflowCount(Widget widget)
{
    return widget && XmIsToolbar(widget) && !widget->core.being_destroyed
               ? ((XmToolbarWidget)widget)->toolbar.overflow_count : 0;
}

void XmToolbarInvoke(Widget widget, Cardinal index, XEvent *event)
{
    XmToolbarWidget toolbar;
    XmToolbarCallbackStruct callback;
    if (!widget || !XmIsToolbar(widget) || widget->core.being_destroyed)
        return;
    toolbar = (XmToolbarWidget)widget;
    if (index >= toolbar->toolbar.action_count)
        return;
    callback.reason = XmTOOLBAR_REASON_INVOKED;
    callback.event = event;
    callback.id = toolbar->toolbar.actions[index].id;
    callback.user_data = toolbar->toolbar.actions[index].user_data;
    XtCallCallbacks(widget, XmNtoolbarActivateCallback, &callback);
}
