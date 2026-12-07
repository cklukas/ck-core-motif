/* 
 * Motif
 *
 * Copyright (c) 1987-2012, The Open Group. All rights reserved.
 *
 * These libraries and programs are free software; you can
 * redistribute them and/or modify them under the terms of the GNU
 * Lesser General Public License as published by the Free Software
 * Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * These libraries and programs are distributed in the hope that
 * they will be useful, but WITHOUT ANY WARRANTY; without even the
 * implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
 * PURPOSE. See the GNU Lesser General Public License for more
 * details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with these librararies and programs; if not, write
 * to the Free Software Foundation, Inc., 51 Franklin Street, Fifth
 * Floor, Boston, MA 02110-1301 USA
*/ 
#ifdef REV_INFO
#ifndef lint
static char rcsid[] = "$TOG: Display.c /main/23 1997/06/18 17:36:59 samborn $"
#endif
#endif

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif


#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>

#include <X11/Intrinsic.h>
#include <X11/Xresource.h>
#include <X11/extensions/shape.h>

#include <X11/Xatom.h>
#include <Xm/AtomMgr.h>
#include <Xm/DisplayP.h>
#include <X11/ShellP.h>
#include <Xm/DropTransP.h>
#include <Xm/MenuShell.h>
#include <Xm/ScreenP.h>
#include <Xm/TransltnsP.h>
#include "XmI.h"
#include "DisplayI.h"
#include "DragBSI.h"
#include "DragCI.h"
#include "DragICCI.h"
#include "MessagesI.h"
#include "VirtKeysI.h"
#include "ColorObjI.h"
#include "ResConverI.h"
#ifdef HAVE_XLIBRE_DPI
#include "XlibreDpiI.h"
#endif
#ifdef HAVE_WAYLAND_BACKEND
#include "WaylandBackendI.h"
#endif
  
#define MESSAGE1 _XmMMsgDisplay_0001
#define MESSAGE2 _XmMMsgDisplay_0002
#define MESSAGE3 _XmMMsgDisplay_0003

#define TheDisplay(dd) (XtDisplayOfObject((Widget)dd))
#define TheScreen(dd) (XtScreen((Widget)dd))

#define Offset(x) (XtOffsetOf( struct _XmDisplayRec, x))

#define CHECK_TIME(dc, time) \
  ((dc->drag.dragStartTime <= time) && \
   ((dc->drag.dragFinishTime == 0) || (time <= dc->drag.dragFinishTime)))

#define INVALID_PROTOCOL_VALUE 255


/********    Static Function Declarations    ********/

static void DisplayClassPartInitialize( 
                        WidgetClass wc) ;
static void DisplayClassInitialize( void ) ;
static void SetDragReceiverInfo( 
                        Widget w,
                        XtPointer client_data,
                        XEvent *event,
                        Boolean *dontSwallow) ;
static void TreeUpdateHandler( 
                        Widget w,
                        XtPointer client,
                        XtPointer call) ;
static void DisplayInitialize( 
                        Widget requested_widget,
                        Widget new_widget,
                        ArgList args,
                        Cardinal *num_args) ;
static void DisplayInsertChild( 
                        Widget w) ;
static void DisplayDeleteChild( 
                        Widget w) ;
static void DisplayDestroy( 
                        Widget w) ;
static XmDragContext FindDC( 
                        XmDisplay xmDisplay,
                        Time time,
#if NeedWidePrototypes
                        int sourceIsExternal) ;
#else
                        Boolean sourceIsExternal) ;
#endif /* NeedWidePrototypes */
static int isMine( 
                        Display *dpy,
                        register XEvent *event,
                        char *arg) ;
static void ReceiverShellExternalSourceHandler( 
                        Widget w,
                        XtPointer client_data,
                        XEvent *event,
                        Boolean *dontSwallow) ;
static Widget GetDisplay( 
                        Display *display) ;

/********    End Static Function Declarations    ********/

externaldef(displaymsg) String	_Xm_MOTIF_DRAG_AND_DROP_MESSAGE = NULL;

static XContext	displayContext = 0;
static XContext	displayScaleOverrideContext = 0;
static WidgetClass curDisplayClass = NULL;

typedef struct {
  double scale;
} XmDisplayScaleOverride;

typedef struct _XmScaleCallback XmScaleCallback;
typedef struct _XmScaleWidgetState XmScaleWidgetState;
typedef struct _XmScaleDisplayState XmScaleDisplayState;

struct _XmScaleDisplayState {
  Display *display;
  Boolean transaction_active;
  Widget hooks;
  XmScaleDisplayState *next;
};

struct _XmScaleCallback {
  XmScaleWidgetState *state;
  _XmScaleChangeProc proc;
  XtPointer closure;
  unsigned int references;
  Boolean retired;
  XmScaleCallback *next;
};

struct _XmScaleWidgetState {
  Widget widget;
  Display *display;
  XmScaleCallback *callbacks;
  unsigned int references;
  Boolean retired;
  XmScaleWidgetState *next;
};

static XmScaleWidgetState *scaleWidgetStates;
static XmScaleDisplayState *scaleDisplayStates;

static Boolean
scale_transaction_begin(Display *display)
{
  XmScaleDisplayState *state;

  _XmProcessLock();
  for (state = scaleDisplayStates; state != NULL; state = state->next)
    if (state->display == display)
      break;
  if (state == NULL) {
    state = (XmScaleDisplayState *)XtCalloc(1, sizeof(*state));
    if (state == NULL) {
      _XmProcessUnlock();
      return False;
    }
    state->display = display;
    state->next = scaleDisplayStates;
    scaleDisplayStates = state;
  }
  if (state->transaction_active) {
    _XmProcessUnlock();
    return False;
  }
  state->transaction_active = True;
  _XmProcessUnlock();
  return True;
}

static void
scale_transaction_end(Display *display)
{
  XmScaleDisplayState *state;

  _XmProcessLock();
  for (state = scaleDisplayStates; state != NULL; state = state->next)
    if (state->display == display)
      break;
  if (state != NULL)
    state->transaction_active = False;
  _XmProcessUnlock();
}

Boolean
_XmScaleChangeInProgress(Display *display)
{
  XmScaleDisplayState *state;
  Boolean active = False;

  _XmProcessLock();
  for (state = scaleDisplayStates; state != NULL; state = state->next)
    if (state->display == display) {
      active = state->transaction_active;
      break;
    }
  _XmProcessUnlock();
  return active;
}

static void
retire_scale_widget_state(XmScaleWidgetState *state)
{
  XmScaleWidgetState **link=&scaleWidgetStates;
  XmScaleCallback *callback;
  state->retired=True;state->widget=NULL;
  while (*link && *link!=state) link=&(*link)->next;
  if (*link) *link=state->next;
  for(callback=state->callbacks;callback;callback=callback->next)callback->retired=True;
  if(!state->references) {
    callback=state->callbacks;
    while(callback){XmScaleCallback *next=callback->next;XtFree((char *)callback);callback=next;}
    XtFree((char *)state);
  }
}
static void
scale_destroying(Widget hooks,XtPointer closure,XtPointer data)
{
  XtDestroyHookData destroyed=data;XmScaleWidgetState *state;
  (void)hooks;(void)closure;if(!destroyed)return;
  _XmProcessLock();
  for(state=scaleWidgetStates;state;state=state->next)
    if(state->widget==destroyed->widget){retire_scale_widget_state(state);break;}
  _XmProcessUnlock();
}
static void
scale_hooks_destroyed(Widget hooks,XtPointer closure,XtPointer data)
{(void)hooks;(void)data;((XmScaleDisplayState *)closure)->hooks=NULL;}
static Boolean
ensure_scale_destroy_hook(Display *display)
{
  XmScaleDisplayState *state;
  _XmProcessLock();
  for(state=scaleDisplayStates;state;state=state->next)if(state->display==display)break;
  if(!state){
    state=(XmScaleDisplayState *)XtCalloc(1,sizeof(*state));
    if(!state){_XmProcessUnlock();return False;}
    state->display=display;state->next=scaleDisplayStates;scaleDisplayStates=state;
  }
  _XmProcessUnlock();
  if(!state->hooks){
    state->hooks=XtHooksOfDisplay(display);
    XtAddCallback(state->hooks,XtNdestroyHook,scale_destroying,state);
    XtAddCallback(state->hooks,XtNdestroyCallback,scale_hooks_destroyed,state);
  }
  return True;
}
static void
scale_display_destroyed(Display *display)
{
  XmScaleDisplayState **link,*state;XmScaleWidgetState *widget,*next;
  _XmProcessLock();
  for(widget=scaleWidgetStates;widget;widget=next){
    next=widget->next;
    if(widget->display==display)retire_scale_widget_state(widget);
  }
  link=&scaleDisplayStates;
  while(*link && (*link)->display!=display)link=&(*link)->next;
  if((state=*link)!=NULL){
    *link=state->next;
    if(state->hooks){
      XtRemoveCallback(state->hooks,XtNdestroyHook,scale_destroying,state);
      XtRemoveCallback(state->hooks,XtNdestroyCallback,scale_hooks_destroyed,state);
    }
    XtFree((char *)state);
  }
  _XmProcessUnlock();
}

Boolean
_XmRegisterScaleChange(Widget widget, _XmScaleChangeProc proc,
                       XtPointer closure)
{
  XmScaleWidgetState *state;
  XmScaleCallback *callback;

  if (widget == NULL || proc == NULL || !XtIsRectObj(widget))
    return False;
  if (!ensure_scale_destroy_hook(XtDisplayOfObject(widget))) return False;

  _XmProcessLock();
  for (state = scaleWidgetStates; state != NULL; state = state->next)
    if (state->widget == widget)
      break;
  if (state == NULL) {
    state = (XmScaleWidgetState *)XtCalloc(1, sizeof(*state));
    if (state == NULL) {
      _XmProcessUnlock();
      return False;
    }
    state->widget = widget;
    state->display = XtDisplayOfObject(widget);
    state->next = scaleWidgetStates;
    scaleWidgetStates = state;
  }
  for (callback = state->callbacks; callback != NULL;
       callback = callback->next)
    if (!callback->retired && callback->proc == proc &&
        callback->closure == closure) {
      _XmProcessUnlock();
      return True;
    }
  callback = (XmScaleCallback *)XtCalloc(1, sizeof(*callback));
  if (callback == NULL) {
    _XmProcessUnlock();
    return False;
  }
  callback->state = state;
  callback->proc = proc;
  callback->closure = closure;
  callback->next = state->callbacks;
  state->callbacks = callback;
  _XmProcessUnlock();
  return True;
}

void
_XmUnregisterScaleChange(Widget widget, _XmScaleChangeProc proc,
                         XtPointer closure)
{
  XmScaleWidgetState *state;
  XmScaleCallback **link;
  XmScaleCallback *callback;

  if (widget == NULL || proc == NULL)
    return;
  _XmProcessLock();
  for (state = scaleWidgetStates; state != NULL; state = state->next)
    if (state->widget == widget)
      break;
  if (state == NULL) {
    _XmProcessUnlock();
    return;
  }
  link = &state->callbacks;
  while (*link != NULL) {
    callback = *link;
    if (!callback->retired && callback->proc == proc &&
        callback->closure == closure) {
      callback->retired = True;
      *link = callback->next;
      if (callback->references == 0)
        XtFree((char *)callback);
      break;
    }
    link = &callback->next;
  }
  _XmProcessUnlock();
}

static Boolean
scale_widget_is_descendant(Widget widget, Widget root)
{
  Widget current;

  if (root == NULL)
    return True;
  for (current = widget; current != NULL; current = XtParent(current))
    if (current == root)
      return True;
  return False;
}

static unsigned int
scale_widget_depth(Widget widget)
{
  unsigned int depth = 0;
  for (Widget cur = widget; cur != NULL; cur = XtParent(cur))
    ++depth;
  return depth;
}

typedef struct {
  Boolean eligible;
  Dimension shell_w;
  Dimension shell_h;
  int min_w;
  int min_h;
  int max_w;
  int max_h;
} XmScaleShellSnapshot;

static Widget
scale_find_shell_child(Widget shell)
{
  CompositeWidget cw;
  Cardinal i;

  if (shell == NULL || !XtIsComposite(shell))
    return NULL;
  cw = (CompositeWidget)shell;
  for (i = 0; i < cw->composite.num_children; ++i) {
    Widget child = cw->composite.children[i];
    if (child != NULL && !child->core.being_destroyed &&
        XtIsManaged(child) && XtIsRectObj(child) &&
        child->core.widget_class != coreWidgetClass)
      return child;
  }
  return NULL;
}

static long
scale_clamp_long(long value, long lo, long hi)
{
  if (value < lo)
    return lo;
  if (value > hi)
    return hi;
  return value;
}

static void
scale_snapshot_shell(Widget root, double old_scale, double new_scale,
                     XmScaleShellSnapshot *snap)
{
  Boolean override_redirect = False;
  Widget child;

  memset(snap, 0, sizeof(*snap));
  snap->min_w = XtUnspecifiedShellInt;
  snap->min_h = XtUnspecifiedShellInt;
  snap->max_w = XtUnspecifiedShellInt;
  snap->max_h = XtUnspecifiedShellInt;

  if (root == NULL || !XtIsShell(root) || !XtIsRealized(root) ||
      root->core.being_destroyed || !XtIsWMShell(root) ||
      XmIsDisplay(root) || XmIsMenuShell(root) ||
      old_scale <= 0.0 || new_scale <= 0.0 ||
      fabs(new_scale - old_scale) < 0.01)
    return;

  XtVaGetValues(root, XmNoverrideRedirect, &override_redirect, NULL);
  if (override_redirect)
    return;

  /* Skip unmapped popup/dialog shells (popped down via XtPopdown or
   * XtUnmanageChild). TopLevelShell and ApplicationShell windows are not
   * popped up via XtPopup and may be unmapped on another workspace, so
   * they remain eligible for live DPI resizing. */
  if (XtIsTransientShell(root) && !((ShellWidget)root)->shell.popped_up)
    return;

  child = scale_find_shell_child(root);
  if (child == NULL)
    return;

  XtVaGetValues(root,
                XmNwidth, &snap->shell_w,
                XmNheight, &snap->shell_h,
                XmNminWidth, &snap->min_w,
                XmNminHeight, &snap->min_h,
                XmNmaxWidth, &snap->max_w,
                XmNmaxHeight, &snap->max_h,
                NULL);
  if (snap->shell_w == 0 || snap->shell_h == 0)
    return;

  /* Fullscreen shells (such as lockscreen covers or fullscreen viewers) must
   * keep covering the entire screen rather than being scaled or clamped to
   * (screen_w - 32) x (screen_h - 64). */
  {
    Screen *screen = XtScreen(root);
    if (screen != NULL &&
        (long)snap->shell_w >= (long)WidthOfScreen(screen) &&
        (long)snap->shell_h >= (long)HeightOfScreen(screen))
      return;
  }

  snap->eligible = True;
}

static void
scale_resize_shell(Display *display, Widget root,
                   double old_scale, double new_scale,
                   const XmScaleShellSnapshot *snap)
{
  double ratio;
  Screen *screen;
  long screen_w, screen_h, max_screen_w, max_screen_h;
  long target_w, target_h;
  Widget child;
  XtWidgetGeometry pref;
  Arg args[6];
  Cardinal n = 0;
  long new_min_w = XtUnspecifiedShellInt;
  long new_min_h = XtUnspecifiedShellInt;
  long new_max_w = XtUnspecifiedShellInt;
  long new_max_h = XtUnspecifiedShellInt;
  Boolean update_min_w = False, update_min_h = False;
  Boolean update_max_w = False, update_max_h = False;
  Dimension cur_w = 0, cur_h = 0;

  if (display == NULL || root == NULL || snap == NULL || !snap->eligible ||
      !XtIsShell(root) || !XtIsRealized(root) || root->core.being_destroyed)
    return;

  ratio = new_scale / old_scale;
  if (!isfinite(ratio) || ratio <= 0.0)
    return;

  screen = XtScreen(root);
  screen_w = (screen != NULL) ? (long)WidthOfScreen(screen) : 1024L;
  screen_h = (screen != NULL) ? (long)HeightOfScreen(screen) : 768L;
  max_screen_w = (screen_w > 64L) ? (screen_w - 32L) : (screen_w > 1L ? screen_w : 1L);
  max_screen_h = (screen_h > 128L) ? (screen_h - 64L) : (screen_h > 1L ? screen_h : 1L);
  if (max_screen_w > 32766L)
    max_screen_w = 32766L;
  if (max_screen_h > 32766L)
    max_screen_h = 32766L;

  XtVaGetValues(root, XmNwidth, &cur_w, XmNheight, &cur_h, NULL);

  /* If the shell already negotiated a resize during descendant scale updates
   * (e.g. XmNallowShellResize == True), preserve its negotiated dimension
   * rather than overriding an exact child-driven fit; otherwise scale
   * proportionally from the pre-scale snapshot. */
  if (ratio > 1.0) {
    target_w = (cur_w > snap->shell_w) ? (long)cur_w
                                       : lround((double)snap->shell_w * ratio);
    target_h = (cur_h > snap->shell_h) ? (long)cur_h
                                       : lround((double)snap->shell_h * ratio);
  } else {
    target_w = (cur_w < snap->shell_w) ? (long)cur_w
                                       : lround((double)snap->shell_w * ratio);
    target_h = (cur_h < snap->shell_h) ? (long)cur_h
                                       : lround((double)snap->shell_h * ratio);
  }
  if (target_w < 1L)
    target_w = 1L;
  if (target_h < 1L)
    target_h = 1L;

  child = scale_find_shell_child(root);
  if (child != NULL && ratio > 1.0) {
    memset(&pref, 0, sizeof(pref));
    (void)XtQueryGeometry(child, NULL, &pref);
    if ((pref.request_mode & CWWidth) && pref.width > 0 &&
        (long)pref.width > target_w)
      target_w = (long)pref.width;
    if ((pref.request_mode & CWHeight) && pref.height > 0 &&
        (long)pref.height > target_h)
      target_h = (long)pref.height;
  }

  /* Scale WM normal size hints proportionally so neither old 1x maxima nor
   * old 2x minima trap the resized shell. */
  if (snap->min_w > 0 && snap->min_w != XtUnspecifiedShellInt) {
    new_min_w = scale_clamp_long(lround((double)snap->min_w * ratio),
                                 1L, max_screen_w);
    update_min_w = True;
    if (target_w < new_min_w)
      target_w = new_min_w;
  }
  if (snap->min_h > 0 && snap->min_h != XtUnspecifiedShellInt) {
    new_min_h = scale_clamp_long(lround((double)snap->min_h * ratio),
                                 1L, max_screen_h);
    update_min_h = True;
    if (target_h < new_min_h)
      target_h = new_min_h;
  }
  if (snap->max_w > 0 && snap->max_w != XtUnspecifiedShellInt &&
      snap->max_w < 32767) {
    long lo = update_min_w ? new_min_w : 1L;
    new_max_w = scale_clamp_long(lround((double)snap->max_w * ratio),
                                 lo, 32766L);
    update_max_w = True;
  }
  if (snap->max_h > 0 && snap->max_h != XtUnspecifiedShellInt &&
      snap->max_h < 32767) {
    long lo = update_min_h ? new_min_h : 1L;
    new_max_h = scale_clamp_long(lround((double)snap->max_h * ratio),
                                 lo, 32766L);
    update_max_h = True;
  }

  target_w = scale_clamp_long(target_w, 1L, max_screen_w);
  target_h = scale_clamp_long(target_h, 1L, max_screen_h);

  /* Keep the resized window inside the screen's right and bottom edges so a
   * window positioned away from (0, 0) (e.g. dtfile at +700+0) does not
   * overflow past the monitor frame when scaled up. */
  {
    Position abs_x = 0, abs_y = 0;
    long right_margin = 24L;
    long bottom_margin = 64L;
    XtTranslateCoords(root, 0, 0, &abs_x, &abs_y);
    if (abs_x >= 0 && (long)abs_x + target_w > screen_w - right_margin) {
      long avail_w = screen_w - (long)abs_x - right_margin;
      long floor_w = update_min_w ? new_min_w : 1L;
      if (avail_w >= floor_w && avail_w >= 200L)
        target_w = avail_w;
    }
    if (abs_y >= 0 && (long)abs_y + target_h > screen_h - bottom_margin) {
      long avail_h = screen_h - (long)abs_y - bottom_margin;
      long floor_h = update_min_h ? new_min_h : 1L;
      if (avail_h >= floor_h && avail_h >= 120L)
        target_h = avail_h;
    }
  }

  if (update_max_w && new_max_w < target_w)
    new_max_w = target_w;
  if (update_max_h && new_max_h < target_h)
    new_max_h = target_h;

  if (update_min_w) {
    XtSetArg(args[n], XmNminWidth, (int)new_min_w);
    n++;
  }
  if (update_min_h) {
    XtSetArg(args[n], XmNminHeight, (int)new_min_h);
    n++;
  }
  if (update_max_w) {
    XtSetArg(args[n], XmNmaxWidth, (int)new_max_w);
    n++;
  }
  if (update_max_h) {
    XtSetArg(args[n], XmNmaxHeight, (int)new_max_h);
    n++;
  }

  if ((Dimension)target_w != cur_w) {
    XtSetArg(args[n], XmNwidth, (Dimension)target_w);
    n++;
  }
  if ((Dimension)target_h != cur_h) {
    XtSetArg(args[n], XmNheight, (Dimension)target_h);
    n++;
  }

  if (n > 0)
    XtSetValues(root, args, n);

  /* Ensure the managed child fills the shell and lays out its scaled
   * descendants even if the shell geometry request was clamped or deferred. */
  child = scale_find_shell_child(root);
  if (child != NULL && XtIsWidget(child)) {
    Dimension final_w = 0, final_h = 0;
    XtVaGetValues(root, XmNwidth, &final_w, XmNheight, &final_h, NULL);
    if (final_w > 0 && final_h > 0 &&
        (XtWidth(child) != final_w || XtHeight(child) != final_h))
      XtResizeWidget(child, final_w, final_h, child->core.border_width);
  }
}

static Boolean
apply_scale_change(Display *display, Widget root,
                   double old_scale, double new_scale)
{
  XmScaleWidgetState *state;
  XmScaleCallback *callback;
  XmScaleCallback **callbacks = NULL;
  size_t count = 0;
  size_t i = 0;
  Boolean success = True;
  XmScaleShellSnapshot shell_snap;

  if (display == NULL || !isfinite(old_scale) || !isfinite(new_scale) ||
      old_scale <= 0.0 || new_scale <= 0.0)
    return False;
  if (!scale_transaction_begin(display))
    return False;
  if (fabs(old_scale - new_scale) < 0.000001)
    {
      scale_transaction_end(display);
      return True;
    }

  scale_snapshot_shell(root, old_scale, new_scale, &shell_snap);

  _XmProcessLock();
  for (state = scaleWidgetStates; state != NULL; state = state->next)
    if (!state->retired && state->display == display &&
        scale_widget_is_descendant(state->widget, root))
      for (callback = state->callbacks; callback != NULL;
           callback = callback->next)
        if (!callback->retired)
          ++count;
  if (count != 0)
    callbacks = (XmScaleCallback **)calloc(count, sizeof(*callbacks));
  if (count != 0 && callbacks == NULL) {
    _XmProcessUnlock();
    scale_transaction_end(display);
    return False;
  }
  for (state = scaleWidgetStates; state != NULL; state = state->next)
    if (!state->retired && state->display == display &&
        scale_widget_is_descendant(state->widget, root))
      for (callback = state->callbacks; callback != NULL;
           callback = callback->next)
        if (!callback->retired) {
          callback->references++;
          state->references++;
          callbacks[i++] = callback;
        }
  /* Stable bottom-up ordering: update nested descendants (scrollbars, spinboxes,
   * buttons, scrolled lists) before enclosing composite managers (MainWindow,
   * FileSelectionBox, SelectionBox, Command, Notebook) query child geometry. */
  for (size_t a = 1; a < count; ++a) {
    XmScaleCallback *key = callbacks[a];
    unsigned int key_depth = scale_widget_depth(key->state->widget);
    size_t b = a;
    while (b > 0 && scale_widget_depth(callbacks[b - 1]->state->widget) < key_depth) {
      callbacks[b] = callbacks[b - 1];
      --b;
    }
    callbacks[b] = key;
  }
  _XmProcessUnlock();

  /* Appearance preparation can fail. Do it before legacy void callbacks so
   * the caller can roll back scale metadata without partially changing them. */
  success = _XmApplyAppearanceScale(display, root);
  for (i = 0; i < count; ++i) {
    XmScaleWidgetState *callback_state = callbacks[i]->state;
    if (success && !callbacks[i]->retired)
      callbacks[i]->proc(callback_state->widget, old_scale, new_scale,
                         callbacks[i]->closure);
    _XmProcessLock();
    if (callbacks[i]->references != 0)
      --callbacks[i]->references;
    if (callback_state->references != 0)
      --callback_state->references;
    if (callbacks[i]->retired && callbacks[i]->references == 0) {
      XmScaleCallback **link = &callback_state->callbacks;
      while (*link != NULL && *link != callbacks[i])
        link = &(*link)->next;
      if (*link == callbacks[i]) {
        *link = callbacks[i]->next;
        XtFree((char *)callbacks[i]);
      }
    }
    if (callback_state->retired && callback_state->references == 0 &&
        callback_state->callbacks == NULL) {
      XtFree((char *)callback_state);
    }
    _XmProcessUnlock();
  }
  free(callbacks);
  if (success && shell_snap.eligible)
    scale_resize_shell(display, root, old_scale, new_scale, &shell_snap);
  scale_transaction_end(display);
  return success;
}

Boolean
_XmApplyScaleChange(Display *display, double old_scale, double new_scale)
{
  return apply_scale_change(display, NULL, old_scale, new_scale);
}

Boolean
_XmApplyScaleChangeForWidget(Widget root, double old_scale, double new_scale)
{
  if (root == NULL)
    return False;
  return apply_scale_change(XtDisplayOfObject(root), root,
                            old_scale, new_scale);
}

void
_XmScaleRelayoutWidget(Widget widget, double old_scale, double new_scale,
                       XtPointer closure)
{
  Dimension width, height, border_width;
  (void)old_scale;
  (void)new_scale;
  (void)closure;

  if (widget == NULL || !XtIsWidget(widget) || !XtIsRealized(widget))
    return;
  XtVaGetValues(widget, XmNwidth, &width, XmNheight, &height,
                XmNborderWidth, &border_width, NULL);
  XtResizeWidget(widget, width, height, border_width);
}

static Boolean
get_display_scale_override(Display *display, double *scale_return)
{
  XmDisplayScaleOverride *override;
  XContext context;

  if (display == NULL || scale_return == NULL)
    return False;

  _XmProcessLock();
  context = displayScaleOverrideContext;
  if (context == 0 || XFindContext(display, None, context,
                                  (char **)&override)) {
    _XmProcessUnlock();
    return False;
  }
  *scale_return = override->scale;
  _XmProcessUnlock();
  return True;
}

Boolean
XmSetDisplayScaleOverride(Display *display, double scale)
{
  XmDisplayScaleOverride *override;
  XContext context;
  double old_scale = 1.0;
  Boolean had_old = False;

  if (display != NULL) {
    had_old = get_display_scale_override(display, &old_scale);
    if (!had_old)
      had_old = _XmGetGlobalDpiScale(display, &old_scale);
    if (!had_old)
      old_scale = 1.0;
  }

  if (display == NULL || !isfinite(scale) || scale <= 0.0)
    return False;

  _XmProcessLock();
  if (displayScaleOverrideContext == 0)
    displayScaleOverrideContext = XUniqueContext();
  context = displayScaleOverrideContext;
  if (context == 0) {
    _XmProcessUnlock();
    return False;
  }
  if (!XFindContext(display, None, context, (char **)&override)) {
    override->scale = scale;
    _XmProcessUnlock();
    if (_XmApplyScaleChange(display, old_scale, scale))
      return True;
    _XmProcessLock();
    if (!XFindContext(display, None, context, (char **)&override))
      override->scale = old_scale;
    _XmProcessUnlock();
    return False;
  }
  override = (XmDisplayScaleOverride *)XtMalloc(sizeof(*override));
  if (override == NULL) {
    _XmProcessUnlock();
    return False;
  }
  override->scale = scale;
  if (XSaveContext(display, None, context, (char *)override) != 0) {
    XtFree((char *)override);
    _XmProcessUnlock();
    return False;
  }
  _XmProcessUnlock();
  if (_XmApplyScaleChange(display, old_scale, scale))
    return True;
  _XmProcessLock();
  if (!XFindContext(display, None, context, (char **)&override)) {
    if (XDeleteContext(display, None, context) == 0)
      XtFree((char *)override);
  }
  _XmProcessUnlock();
  return False;
}

Boolean
XmGetDisplayScaleOverride(Display *display, double *scale_return)
{
  return get_display_scale_override(display, scale_return);
}

Boolean
XmClearDisplayScaleOverride(Display *display)
{
  XmDisplayScaleOverride *override;
  XmDisplayScaleOverride *rollback;
  XContext context;
  double old_scale;

  if (display == NULL)
    return False;

  rollback = (XmDisplayScaleOverride *)XtMalloc(sizeof(*rollback));
  if (rollback == NULL)
    return False;

  _XmProcessLock();
  context = displayScaleOverrideContext;
  if (context == 0 || XFindContext(display, None, context,
                                  (char **)&override)) {
    _XmProcessUnlock();
    XtFree((char *)rollback);
    return False;
  }
  old_scale = override->scale;
  rollback->scale = old_scale;
  if (XDeleteContext(display, None, context) != 0) {
    _XmProcessUnlock();
    XtFree((char *)rollback);
    return False;
  }
  _XmProcessUnlock();
  XtFree((char *)override);
  {
    double new_scale;
    if (!_XmGetGlobalDpiScale(display, &new_scale))
      new_scale = 1.0;
    if (_XmApplyScaleChange(display, old_scale, new_scale)) {
      XtFree((char *)rollback);
      return True;
    }
    _XmProcessLock();
    if (displayScaleOverrideContext != 0 &&
        XSaveContext(display, None, displayScaleOverrideContext,
                     (char *)rollback) == 0) {
      rollback = NULL;
    }
    _XmProcessUnlock();
    if (rollback != NULL)
      XtFree((char *)rollback);
    return False;
  }
}

Boolean
_XmGetGlobalDpiScale(Display *display, double *scale)
{
  XrmDatabase db;
  XrmValue value;
  char *type;
  char *endptr;
  double dpi;
  Boolean owns_db = False;

  if (display == NULL || scale == NULL)
    return False;

  if (get_display_scale_override(display, scale))
    return True;

  db = XrmGetDatabase(display);
  if (db == NULL)
    {
      char *res = XResourceManagerString(display);
      if (res == NULL)
	return False;
      db = XrmGetStringDatabase(res);
      if (db == NULL)
	return False;
      owns_db = True;
    }

  if (!XrmGetResource(db, "Xft.dpi", "Xft.Dpi", &type, &value) ||
      value.addr == NULL)
    {
      if (owns_db)
	XrmDestroyDatabase(db);
      return False;
    }

  errno = 0;
  dpi = strtod((char *) value.addr, &endptr);
  while (isspace((unsigned char)*endptr)) ++endptr;
  if (endptr == value.addr || *endptr != '\0' || errno == ERANGE ||
      !isfinite(dpi) || dpi <= 0.0)
    {
      if (owns_db)
	XrmDestroyDatabase(db);
      return False;
    }

  *scale = dpi / 96.0;

  if (owns_db)
    XrmDestroyDatabase(db);

  return True;
}

Boolean
_XmGetDpiScale(Display *display, double *scale)
{
  return _XmGetGlobalDpiScale(display, scale);
}

Boolean
_XmGetWidgetDpiScale(Widget widget, double *scale)
{
  if (widget != NULL &&
      get_display_scale_override(XtDisplayOfObject(widget), scale))
    return True;
#ifdef HAVE_XLIBRE_DPI
  if (widget != NULL && _XmXlibreDpiGetWidgetScale(widget, scale))
    return True;
#endif
  return widget != NULL &&
         _XmGetGlobalDpiScale(XtDisplayOfObject(widget), scale);
}

Boolean
XmGetWidgetScale(Widget widget, double *scale_return)
{
  double scale = 1.0;
  if (widget == NULL || scale_return == NULL) return False;
  (void)_XmGetWidgetDpiScale(widget, &scale);
  *scale_return = scale > 1.0 ? scale : 1.0;
  return True;
}

/* Explicit application dimensions bypass this bounded default conversion. */
Dimension
_XmDpiScaleDimension(double scale, Dimension baseline)
{
  double size;
  Dimension maximum = (Dimension)~(Dimension)0;
  if (!isfinite(scale) || scale <= 1.0)
    return baseline;
  size = baseline * scale + 0.5;
  if (size >= maximum) return maximum;
  return (Dimension)size;
}

Dimension
_XmDpiDefaultDimension(Widget widget, Dimension baseline)
{
  double scale;
  if (!_XmGetWidgetDpiScale(widget, &scale))
    return baseline;
  return _XmDpiScaleDimension(scale, baseline);
}

static XtResource resources[] = {
    {
	XmNdropSiteManagerClass, XmCDropSiteManagerClass, XmRWidgetClass,
	sizeof(WidgetClass), Offset(display.dropSiteManagerClass), 
	XmRImmediate, (XtPointer)&xmDropSiteManagerClassRec,
    },
    {
	XmNdropTransferClass, XmCDropTransferClass, XmRWidgetClass,
	sizeof(WidgetClass), Offset(display.dropTransferClass), 
	XmRImmediate, (XtPointer)&xmDropTransferClassRec,
    },
    {
	XmNdragContextClass, XmCDragContextClass, XmRWidgetClass,	
	sizeof(WidgetClass), Offset(display.dragContextClass), 
	XmRImmediate, (XtPointer)&xmDragContextClassRec,
    },
    {
	XmNdragInitiatorProtocolStyle, XmCDragInitiatorProtocolStyle,
	XmRDragInitiatorProtocolStyle, sizeof(unsigned char), 
	Offset(display.dragInitiatorProtocolStyle), 
	XmRImmediate, (XtPointer)XmDRAG_PREFER_RECEIVER,
    },
    {
	XmNdragReceiverProtocolStyle, XmCDragReceiverProtocolStyle,
	XmRDragReceiverProtocolStyle, sizeof(unsigned char), 
	Offset(display.dragReceiverProtocolStyle), 
	XmRImmediate, (XtPointer) XmDRAG_PREFER_PREREGISTER,
    },
    {
	XmNdefaultVirtualBindings, XmCDefaultVirtualBindings,
	XmRString, sizeof(String),
	Offset(display.bindingsString),
	XmRImmediate, (XtPointer)NULL,
    },
    {
        XmNuserData, XmCUserData, XmRPointer, 
        sizeof(XtPointer), Offset(display.user_data),
        XmRImmediate, (XtPointer) NULL
    },
    {
        XmNmotifVersion, XmCMotifVersion, XmRInt, 
        sizeof(int), Offset(display.motif_version),
        XmRImmediate, (XtPointer) XmVersion
    },
    {
        XmNenableWarp, XmCEnableWarp, XmREnableWarp, 
        sizeof(XtEnum), Offset(display.enable_warp),
        XmRImmediate, (XtPointer) True
    },

    {
        XmNdragStartCallback, XmCCallback,
 	XmRCallback, sizeof(XtCallbackList),
 	Offset(display.dragStartCallback),
        XmRImmediate, (XtPointer)NULL,
    },

    {
        XmNnoFontCallback, XmCCallback,
 	XmRCallback, sizeof(XtCallbackList),
 	Offset(display.noFontCallback),
        XmRImmediate, (XtPointer)NULL,
    },

    {
        XmNnoRenditionCallback, XmCCallback,
 	XmRCallback, sizeof(XtCallbackList),
 	Offset(display.noRenditionCallback),
        XmRImmediate, (XtPointer)NULL,
    },

    {   
        XmNenableBtn1Transfer, XmCEnableBtn1Transfer,
        XmREnableBtn1Transfer, sizeof(XtEnum),
	Offset(display.enable_btn1_transfer),
	XmRImmediate, (XtPointer) XmOFF
    },

    {
        XmNenableButtonTab, XmCEnableButtonTab,
	XmRBoolean, sizeof(Boolean),
	Offset(display.enable_button_tab),
	XmRImmediate, (XtPointer) False
    },

    {
        XmNenableEtchedInMenu, XmCEnableEtchedInMenu,
	XmRBoolean, sizeof(Boolean),
	Offset(display.enable_etched_in_menu),
	XmRImmediate, (XtPointer) False
    },

    {
        XmNdefaultButtonEmphasis, XmCDefaultButtonEmphasis,
	XmRDefaultButtonEmphasis, sizeof(XtEnum),
	Offset(display.default_button_emphasis),
	XmRImmediate, (XtPointer) XmEXTERNAL_HIGHLIGHT
    },

    {
        XmNenableToggleColor, XmCEnableToggleColor,
	XmRBoolean, sizeof(Boolean),
	Offset(display.enable_toggle_color),
	XmRImmediate, (XtPointer) False
    },

    {
        XmNenableToggleVisual, XmCEnableToggleVisual,
	XmRBoolean, sizeof(Boolean),
	Offset(display.enable_toggle_visual),
	XmRImmediate, (XtPointer) False
    },

    {
        XmNenableDragIcon, XmCEnableDragIcon,
	XmRBoolean, sizeof(Boolean),
	Offset(display.enable_drag_icon),
	XmRImmediate, (XtPointer) False
    },

    {
        XmNenableUnselectableDrag, XmCEnableUnselectableDrag,
	XmRBoolean, sizeof(Boolean),
	Offset(display.enable_unselectable_drag),
	XmRImmediate, (XtPointer) True
    },

    {
        XmNenableThinThickness, XmCEnableThinThickness,
	XmRBoolean, sizeof(Boolean),
	Offset(display.enable_thin_thickness),
	XmRImmediate, (XtPointer) False
    },

    {
        XmNenableMultiKeyBindings, XmCEnableMultiKeyBindings, 
	XmRBoolean, sizeof(Boolean), 
	Offset(display.enable_multi_key_bindings),
        XmRImmediate, (XtPointer) False
    },

    {
        XmNfocusHighlightPolicy, XmCFocusHighlightPolicy,
	XmRUnsignedChar, sizeof(unsigned char),
	Offset(display.focus_highlight_policy),
	XmRImmediate, (XtPointer) XmFOCUS_HIGHLIGHT_ALWAYS
    },

    /* Force this resource to avoid loop in the pixmap conversion.
       XmDisplay is a VendorShell, so when iconPixmap is set in 
       a resource file, the VendorShell converter is called, but 
       since it needs an XmDisplay (via an XmScreen resource), it
       goes and create the XmDisplay, for which the iconPixmap is
       also converted: loop. By forcing it to Bitmap, the screen
       bitmapConversionModel is not needed and it works. This is a 
       small limitation in XmDisplay */
    {   XmNiconPixmap, XmCIconPixmap, XmRBitmap,
	sizeof(Pixmap),
	XtOffsetOf(WMShellRec, wm.wm_hints.icon_pixmap), 
	XmRImmediate, NULL
    }, 
};

#undef Offset

static XmBaseClassExtRec baseClassExtRec = {
    NULL,
    NULLQUARK,
    XmBaseClassExtVersion,
    sizeof(XmBaseClassExtRec),
    (XtInitProc)NULL,			/* InitializePrehook	*/
    (XtSetValuesFunc)NULL,		/* SetValuesPrehook	*/
    (XtInitProc)NULL,			/* InitializePosthook	*/
    (XtSetValuesFunc)NULL,		/* SetValuesPosthook	*/
    NULL,				/* secondaryObjectClass	*/
    (XtInitProc)NULL,			/* secondaryCreate	*/
    (XmGetSecResDataFunc)NULL,        	/* getSecRes data	*/
    { 0 },     				/* fastSubclass flags	*/
    (XtArgsProc)NULL,			/* getValuesPrehook	*/
    (XtArgsProc)NULL,			/* getValuesPosthook	*/
    (XtWidgetClassProc)NULL,               /* classPartInitPrehook */
    (XtWidgetClassProc)NULL,               /* classPartInitPosthook*/
    NULL,               /* ext_resources        */
    NULL,               /* compiled_ext_resources*/
    0,                  /* num_ext_resources    */
    FALSE,              /* use_sub_resources    */
    (XmWidgetNavigableProc)NULL,               /* widgetNavigable      */
    (XmFocusChangeProc)NULL,               /* focusChange          */
    (XmWrapperData)NULL	/* wrapperData		*/
};


externaldef(xmdisplayclassrec)
XmDisplayClassRec xmDisplayClassRec = {
    {	
	(WidgetClass) &applicationShellClassRec,	/* superclass		*/   
	"XmDisplay",			/* class_name 		*/   
	sizeof(XmDisplayRec),	 	/* size 		*/   
	DisplayClassInitialize,		/* Class Initializer 	*/   
	DisplayClassPartInitialize,	/* class_part_init 	*/ 
	FALSE, 				/* Class init'ed ? 	*/   
	DisplayInitialize,		/* initialize         	*/   
 	_XmColorObjCreate,		/* initialize_notify    */ 
	XtInheritRealize,		/* realize            	*/   
	NULL,	 			/* actions            	*/   
	0,				/* num_actions        	*/   
	resources,			/* resources          	*/   
	XtNumber(resources),		/* resource_count     	*/   
	NULLQUARK, 			/* xrm_class          	*/   
	FALSE, 				/* compress_motion    	*/   
	FALSE, 				/* compress_exposure  	*/   
	FALSE, 				/* compress_enterleave	*/   
	FALSE, 				/* visible_interest   	*/   
	DisplayDestroy,			/* destroy            	*/   
	(XtWidgetProc)NULL, 		/* resize             	*/   
	(XtExposeProc)NULL, 		/* expose             	*/   
	(XtSetValuesFunc)NULL, 		/* set_values         	*/   
	(XtArgsFunc)NULL, 		/* set_values_hook      */ 
	(XtAlmostProc)NULL,	 	/* set_values_almost    */ 
	(XtArgsProc)NULL,		/* get_values_hook      */ 
	(XtAcceptFocusProc)NULL, 	/* accept_focus       	*/   
	XtVersion, 			/* intrinsics version 	*/   
	NULL, 				/* callback offsets   	*/   
	NULL,				/* tm_table           	*/   
	(XtGeometryHandler)NULL, 	/* query_geometry       */ 
	(XtStringProc)NULL, 		/* display_accelerator  */ 
	(XtPointer)&baseClassExtRec, 	/* extension            */ 
    },	
    { 					/* composite class record */
	(XtGeometryHandler)NULL,	/* geometry_manager 	*/
	(XtWidgetProc)NULL,		/* change_managed	*/
	DisplayInsertChild,		/* insert_child		*/
	DisplayDeleteChild, 		/* from the shell 	*/
	NULL, 				/* extension record     */
    },
    { 					/* shell class record 	*/
	NULL, 				/* extension record     */
    },
    { 					/* wm shell class record */
	NULL, 				/* extension record     */
    },
    { 					/* vendor shell class record */
	NULL,				/* extension record     */
    },
    { 					/* toplevelclass record */
	NULL, 				/* extension record     */
    },
    { 					/* appShell record 	*/
	NULL, 				/* extension record     */
    },
    {					/* Display class	*/
	GetDisplay,			/* GetDisplay		*/
	NULL,				/* extension		*/
    },
};

externaldef(xmdisplayclass) WidgetClass 
      xmDisplayClass = (WidgetClass) (&xmDisplayClassRec);



static void 
DisplayClassPartInitialize(
	WidgetClass wc )
{
	_XmFastSubclassInit(wc, XmDISPLAY_BIT);
}

static void 
DisplayClassInitialize( void )
{
	baseClassExtRec.record_type = XmQmotif;
    _Xm_MOTIF_DRAG_AND_DROP_MESSAGE =
		XmMakeCanonicalString("_MOTIF_DRAG_AND_DROP_MESSAGE");
}    

/*ARGSUSED*/
static void 
SetDragReceiverInfo(
        Widget w,
        XtPointer client_data,
        XEvent *event,
        Boolean *dontSwallow )
{
    XmDisplay	dd = (XmDisplay) XmGetXmDisplay(XtDisplay(w));

    if (XtIsRealized(w)) {
	_XmSetDragReceiverInfo(dd, (Widget)client_data);
	XtRemoveEventHandler(w, StructureNotifyMask, False,
			     SetDragReceiverInfo,
			     client_data);
    }
}

/*
 * this routine is registered on the XmNtreeUpdateProc resource of the
 * dropSiteManager.  It is called whenever the tree is changed.
 */
/*ARGSUSED*/
static void 
TreeUpdateHandler(
        Widget w,
        XtPointer client,
        XtPointer call )
{
    XmAnyCallbackStruct	    	*anyCB = (XmAnyCallbackStruct *)call;
    XmDisplay	  	dd = (XmDisplay) XmGetXmDisplay(XtDisplay(w));

    if (dd == NULL || dd->display.dragReceiverProtocolStyle == XmDRAG_NONE)
		return;

    switch(anyCB->reason) {
      case XmCR_DROP_SITE_TREE_ADD:
	{
	    XmDropSiteTreeAddCallback cb =
	      (XmDropSiteTreeAddCallback)anyCB;

	    if (XtIsRealized(cb->rootShell)) {
		_XmSetDragReceiverInfo(dd, cb->rootShell);
	    }
	    else {
		XtAddEventHandler(cb->rootShell, 
				  StructureNotifyMask, False,
				  SetDragReceiverInfo,
				  (XtPointer)cb->rootShell);
	    }
	    /*
	     * ClientMessages are not maskable so all we have to
	     * do is indicate interest in non-maskable events.
	     */
	    XtAddEventHandler(cb->rootShell, NoEventMask, True,
			      ReceiverShellExternalSourceHandler,
			      (XtPointer)dd);
	}
	break;
      case XmCR_DROP_SITE_TREE_REMOVE:
	{
	    XmDropSiteTreeRemoveCallback cb =
	      (XmDropSiteTreeRemoveCallback)anyCB;
	    XtRemoveEventHandler(cb->rootShell, NoEventMask, True,
				 ReceiverShellExternalSourceHandler,
				 (XtPointer)dd);
	    if (XtIsRealized(cb->rootShell))
	      _XmClearDragReceiverInfo(cb->rootShell);
	}
	break;
      default:
	break;
    }
}

/************************************************************************
 *
 *  DisplayInitialize
 *
 ************************************************************************/
/* ARGSUSED */
static void 
DisplayInitialize(
        Widget requested_widget,
        Widget new_widget,
        ArgList args,
        Cardinal *num_args )
{
    static char *atom_names[] = {	
      "Customize Data:0",	/* XmSCUSTOMIZE_DATA + "0" */
      XmIATOM_PAIR, XmIAVERAGE_WIDTH, XmIPIXEL_SIZE, XmIRESOLUTION_Y,
      XmIWM_DELETE_WINDOW, XmI_MOTIF_DRAG_ATOMS,
      XmI_MOTIF_DRAG_INITIATOR_INFO, XmI_MOTIF_DRAG_PROXY_WINDOW,
      XmI_MOTIF_DRAG_RECEIVER_INFO, XmI_MOTIF_DRAG_TARGETS,
      XmI_MOTIF_DRAG_WINDOW, 
      XmSCLIPBOARD, XmSCLIP_TEMPORARY, XmSCOMPOUND_TEXT, XmSDELETE,
      XmSINCR, XmSINSERT_SELECTION, XmSLENGTH, XmSLINK_SELECTION, 
      XmSMULTIPLE, XmSNULL, XmSTARGETS, XmSTEXT, XmSTIMESTAMP,
      XmSTRANSFER_FAILURE, XmSTRANSFER_SUCCESS, XmSWM_STATE,
      XmS_MOTIF_ATOM_0, XmS_MOTIF_CLIP_DATA_DELETE,
      XmS_MOTIF_CLIP_DATA_REQUEST, XmS_MOTIF_CLIP_HEADER,
      XmS_MOTIF_CLIP_LOCK_ACCESS_VALID, XmS_MOTIF_CLIP_MESSAGE,
      XmS_MOTIF_CLIP_NEXT_ID, XmS_MOTIF_CLIP_TIME,
      XmS_MOTIF_CLIPBOARD_TARGETS, XmS_MOTIF_DESTINATION,
      XmS_MOTIF_DRAG_OFFSET, XmS_MOTIF_DEFERRED_CLIPBOARD_TARGETS,
      XmS_MOTIF_DROP, XmS_MOTIF_EXPORT_TARGETS, XmS_MOTIF_LOSE_SELECTION, 
      _XA_MOTIF_BINDINGS, _XA_MOTIF_WM_HINTS, _XA_MOTIF_WM_INFO,
      _XA_MOTIF_WM_MENU, _XA_MOTIF_WM_MESSAGES, _XA_MOTIF_WM_OFFSET,
      "WM_PROTOCOLS"
    };

    Atom	atoms[XtNumber(atom_names)];
    XmDisplay	xmDisplay = (XmDisplay)new_widget;
    int		dummy1, dummy2;
    XContext 	context;

    /*
     * Pre-load the Xlib atom cache with atoms we are likely to use,
     * similar to the way _XmInitAtomPairs() did in  Motif 1.2.x.
     */
    XInternAtoms(XtDisplay(xmDisplay), atom_names, XtNumber(atom_names),
		 False, atoms); 

    xmDisplay->display.shellCount = 0;

    xmDisplay->display.numModals = 0;
    xmDisplay->display.modals = NULL;
    xmDisplay->display.maxModals = 0;
    xmDisplay->display.userGrabbed = False;
    xmDisplay->display.activeDC = NULL;
    xmDisplay->display.dsm = (XmDropSiteManagerObject) NULL;

    xmDisplay->display.proxyWindow =
      _XmGetDragProxyWindow(XtDisplay(xmDisplay));

    _XmInitByteOrderChar();
    xmDisplay->display.xmim_info = NULL;

    xmDisplay->display.displayInfo = (XtPointer) XtNew(XmDisplayInfo);
    if (xmDisplay->display.displayInfo == NULL)
	return;
    ((XmDisplayInfo *)(xmDisplay->display.displayInfo))->SashCursor = 0L;
    ((XmDisplayInfo *)(xmDisplay->display.displayInfo))->TearOffCursor = 0L;
    ((XmDisplayInfo *)(xmDisplay->display.displayInfo))->UniqueStamp = 0L;
    ((XmDisplayInfo *)(xmDisplay->display.displayInfo))->destinationWidget= 
	(Widget)NULL;
    ((XmDisplayInfo *)(xmDisplay->display.displayInfo))->excParentPane.pane =
	(Widget *)NULL;
    ((XmDisplayInfo *)(xmDisplay->display.displayInfo))->focus_visible_keyboard =
	True;
    ((XmDisplayInfo *)(xmDisplay->display.displayInfo))->excParentPane.pane_list_size = 0;
    ((XmDisplayInfo *)(xmDisplay->display.displayInfo))->excParentPane.num_panes= 0;
    ((XmDisplayInfo *)(xmDisplay->display.displayInfo))->resetFocusFlag = 0;
    ((XmDisplayInfo *)(xmDisplay->display.displayInfo))->traversal_in_progress=
	FALSE;

    xmDisplay->display.displayHasShapeExtension = 
      XShapeQueryExtension(XtDisplay(xmDisplay), &dummy1, &dummy2);

    /* Handle dynamic default of receiver protocol style */
    if (xmDisplay->display.dragReceiverProtocolStyle == 
	INVALID_PROTOCOL_VALUE) {
      if (xmDisplay->display.displayHasShapeExtension)
	xmDisplay->display.dragReceiverProtocolStyle = XmDRAG_PREFER_DYNAMIC;
      else
	xmDisplay->display.dragReceiverProtocolStyle =
	  XmDRAG_PREFER_PREREGISTER;
    }

    _XmVirtKeysInitialize (new_widget);

    _XmProcessLock();
    if (displayContext == 0)
      displayContext = XUniqueContext();
    context = displayContext;
    _XmProcessUnlock();
	
	if (! XFindContext(XtDisplay(xmDisplay), None, context,
		(char **) &xmDisplay))
	{
		/*
		 * There's one already created for this display.
		 * What should we do?  If we destroy the previous one, we may
		 * wreak havoc with shell modality and screen objects.  BUT,
		 * Xt doesn't really give us a way to abort a create.  We'll
		 * just let the new one dangle.
		 */

		XmeWarning((Widget) xmDisplay, MESSAGE1);
	}
	else
	{
		XSaveContext(XtDisplayOfObject((Widget)xmDisplay),
			 None,
			 context,
			 (char *)xmDisplay);
	}

    if (xmDisplay->display.enable_multi_key_bindings) {
	Display * display = XtDisplay(new_widget);
	int i, num_screens = ScreenCount(display);
	XrmDatabase new_db;

	for (i = 0; i < num_screens; i++)  {
	    Screen * screen = ScreenOfDisplay(display, i);
	    XrmDatabase db = XtScreenDatabase(screen);
	    new_db = XrmGetStringDatabase(_XmDisplay_baseTranslations);
	    XrmCombineDatabase(new_db, &db, False);
	}
    }

    _XmAppearanceInitializeDisplay(new_widget);
#ifdef HAVE_WAYLAND_BACKEND
    _XmWaylandAttachDisplay(new_widget);
#endif
    _XmXi2AttachDisplay(new_widget);
}


/************************************************************************
 *
 *  DisplayInsertChild
 *
 ************************************************************************/
static void 
DisplayInsertChild(
        Widget w )
{
	if (XtIsRectObj(w)) {
		XtWidgetProc insert_child;

		_XmProcessLock();
		insert_child = ((CompositeWidgetClass)compositeWidgetClass)
				->composite_class.insert_child;
		_XmProcessUnlock();
		(*insert_child)(w);
	}
}


/************************************************************************
 *
 *  DisplayDeleteChild
 *
 ************************************************************************/
static void 
DisplayDeleteChild(
        Widget w )
{
	if (XtIsRectObj(w)) {
		XtWidgetProc delete_child;

		_XmProcessLock();
		delete_child = ((CompositeWidgetClass)compositeWidgetClass)
				->composite_class.delete_child;
		_XmProcessUnlock();	
		(*delete_child)(w);
	}
}

/************************************************************************
 *
 *  DisplayDestroy
 *
 ************************************************************************/
/* ARGSUSED */
static void 
DisplayDestroy(
        Widget w )
{
    XmDisplay dd = (XmDisplay) w ;
    XContext context;

    _XmProcessLock();
    context = displayContext;
    _XmProcessUnlock();


    XtFree((char *) dd->display.modals);

    if (((XmDisplayInfo *)(dd->display.displayInfo))
		->excParentPane.pane != (Widget *)NULL)
	XtFree((char *) ((XmDisplayInfo *)(dd->display.displayInfo))
		->excParentPane.pane);
    XtFree((char *) dd->display.displayInfo);

    /* Destroy the DropSiteManager object. */
    if (dd->display.dsm != NULL)
	XtDestroyWidget((Widget) dd->display.dsm);

    _XmClearDisplayTables(XtDisplay(w));
    _XmFreeDefaultRenderTable(XtDisplay(w));

    _XmVirtKeysDestroy (w);

    _XmProcessLock();
    if (displayScaleOverrideContext != 0) {
        XmDisplayScaleOverride *override = NULL;
        if (!XFindContext(XtDisplay(w), None, displayScaleOverrideContext,
                          (char **)&override)) {
            if (XDeleteContext(XtDisplay(w), None,
                               displayScaleOverrideContext) == 0)
                XtFree((char *)override);
        }
    }
    _XmProcessUnlock();

    scale_display_destroyed(XtDisplay(w));
    _XmDestroyAppearanceDisplay(XtDisplay(w));
#ifdef HAVE_XLIBRE_DPI
    _XmXlibreDpiDetachDisplay(XtDisplay(w));
#endif
    _XmXi2DetachDisplay(XtDisplay(w));
#ifdef HAVE_WAYLAND_BACKEND
    _XmWaylandDetachDisplay(w);
#endif

    XDeleteContext( XtDisplay( w), None, context) ;
}

/*ARGSUSED*/
XmDropSiteManagerObject 
_XmGetDropSiteManagerObject(
        XmDisplay xmDisplay )
{
  /* Defer the creation of the XmDisplayObject's DropSiteManager until
   *   it is referenced, since the converters of some DSM resources
   *   (animationPixmap, for instance) depend on the presence of the
   *   Display/Screen objects, and a circular recursive creation loop
   *   results if the DSM is created during DisplayInitialize.
   */
  if (xmDisplay == NULL)
    return NULL;
  if(    xmDisplay->display.dsm == NULL    )
    {   
      Arg lclArgs[1] ;

      XtSetArg( lclArgs[0], XmNtreeUpdateProc, TreeUpdateHandler) ;
      xmDisplay->display.dsm = (XmDropSiteManagerObject) XtCreateWidget( "dsm",
                                       xmDisplay->display.dropSiteManagerClass,
                                              (Widget) xmDisplay, lclArgs, 1) ;
    } 
  return( xmDisplay->display.dsm);
}


unsigned char 
_XmGetDragProtocolStyle(
        Widget w )
{
    XmDisplay		xmDisplay;
    unsigned char	style;

    if (w == NULL)
        return XmDRAG_NONE;
    xmDisplay = (XmDisplay) XmGetXmDisplay(XtDisplay(w));
    if (xmDisplay == NULL)
        return XmDRAG_NONE;

    switch(xmDisplay->display.dragReceiverProtocolStyle) {
	  case XmDRAG_NONE:
	  case XmDRAG_DROP_ONLY:
	    style = XmDRAG_NONE;
	    break;
	  case XmDRAG_DYNAMIC:
	    style = XmDRAG_DYNAMIC;
	    break;
	  case XmDRAG_PREFER_DYNAMIC:
	  case XmDRAG_PREFER_PREREGISTER:
	  case XmDRAG_PREREGISTER:
	    style = XmDRAG_PREREGISTER;
	    break;
	  default:
	    style = XmDRAG_NONE;
	    break;
	}
    return style;
}

Widget 
XmGetDragContext(
        Widget w,
        Time time )
{
	XmDisplay		xmDisplay;
	XmDragContext	matchedDC = NULL, dc = NULL;
	Cardinal		i;

        if (w == NULL)
                return NULL;
	_XmWidgetToAppContext(w);
	_XmAppLock(app);

	xmDisplay = (XmDisplay)XmGetXmDisplay(XtDisplay(w));
	if (xmDisplay == NULL) {
		_XmAppUnlock(app);
		return NULL;
	}
	for(i = 0; i < xmDisplay->composite.num_children; i++)
	{
		dc = (XmDragContext)(xmDisplay->composite.children[i]);
		if ((XmIsDragContext((Widget) dc)) && (CHECK_TIME(dc, time)) &&
			((!matchedDC) ||
				(matchedDC->drag.dragStartTime
					< dc->drag.dragStartTime)) &&
			!dc->core.being_destroyed)
			matchedDC = dc;
	}
	_XmAppUnlock(app);
	return((Widget)matchedDC);
}

Widget 
_XmGetDragContextFromHandle(
        Widget w,
        Atom iccHandle )
{
	XmDisplay		xmDisplay;
	XmDragContext	dc;
	XmDragContext	xdndFallback = NULL;
	Atom			xdndSelection;
	Cardinal		i;

        if (w == NULL)
                return NULL;
	xmDisplay = (XmDisplay)XmGetXmDisplay(XtDisplay(w));
	if (xmDisplay == NULL)
		return NULL;

	xdndSelection = XInternAtom(XtDisplay(w), "XdndSelection", False);

	for(i = 0; i < xmDisplay->composite.num_children; i++)
	{
		dc = (XmDragContext)(xmDisplay->composite.children[i]);
		if ((XmIsDragContext((Widget) dc)) &&
			!dc->core.being_destroyed)
		{
			if (dc->drag.iccHandle == iccHandle)
				return((Widget)dc);
			if (iccHandle == xdndSelection && !dc->drag.sourceIsExternal)
			{
				if (!xdndFallback ||
				    dc->drag.dragStartTime >= xdndFallback->drag.dragStartTime)
					xdndFallback = dc;
			}
		}
	}
	return((Widget)xdndFallback);
}




static XmDragContext 
FindDC(
        XmDisplay xmDisplay,
        Time time,
#if NeedWidePrototypes
        int sourceIsExternal )
#else
        Boolean sourceIsExternal )
#endif /* NeedWidePrototypes */
{
	XmDragContext	dc = NULL;
	Cardinal			i;

	for(i = 0; i < xmDisplay->composite.num_children; i++)
	{
		dc = (XmDragContext)(xmDisplay->composite.children[i]);
		if ((XmIsDragContext((Widget) dc)) &&
			(CHECK_TIME(dc, time)) &&
			(dc->drag.sourceIsExternal == sourceIsExternal) &&
			!dc->core.being_destroyed)
			return(dc);
	}
	return(NULL);
}

/*ARGSUSED*/
static int 
isMine(
        Display *dpy,
        register XEvent *event,
        char *arg )
{
	XmDisplayEventQueryStruct 	*q = (XmDisplayEventQueryStruct *) arg;
	XmICCCallbackStruct		callback, *cb = &callback;

	/* Once we have a drop start we must stop looking at the queue */
	if (q->hasDropStart)
		return(False);

	if (!_XmICCEventToICCCallback((XClientMessageEvent *)event, 
			cb, XmICC_INITIATOR_EVENT))
		return(False);

	if ((cb->any.reason == XmCR_DROP_SITE_ENTER) ||
		(cb->any.reason == XmCR_DROP_SITE_LEAVE))
	{
		/*
		 * We must assume this to be a dangling set of messages, so
		 * we will quietly consume it in the interest of hygene.
		 */
		return(True);
	}


	if (!q->dc)
		q->dc = FindDC(q->dd, cb->any.timeStamp, True);
	/*
	 * if we can find a dc then we have already processed
	 * an enter for this shell.
	 */

	switch(cb->any.reason)
	{
		case XmCR_TOP_LEVEL_ENTER:
			q->hasLeave = False;
			if (q->dc == NULL)
			{
				*(q->enterCB) = *(XmTopLevelEnterCallbackStruct *)cb;
				q->hasEnter = True;
			}
		break;
		case XmCR_TOP_LEVEL_LEAVE:
			if (q->dc != NULL)
			{
				*(q->leaveCB) = *(XmTopLevelLeaveCallbackStruct *)cb;
				q->hasLeave = True;
				q->hasMotion = False;
			}
			else
			{
			  /*
			   * hasEnter is true if we are missing a 
			   * drag context because an enter got compressed.
			   * In that case, all is OK, and no warning is 
			   * needed. ??? Is a warning ever needed ???
			   */
			  if (!q->hasEnter)
			    XmeWarning((Widget) q->dd, MESSAGE2);
			}
			q->hasEnter = False;
		break;
		case XmCR_DRAG_MOTION:
			*(q->motionCB) = *(XmDragMotionCallbackStruct *)cb;
			q->hasMotion = True;
		break;
		case XmCR_DROP_START:
			*(q->dropStartCB) = *(XmDropStartCallbackStruct *)cb;
			q->hasDropStart = True;
		break;
		default:
		break;
	}
	return True;
}

static XmDragContext
FindXdndDC(XmDisplay xmDisplay, Window srcWindow)
{
    Cardinal i;
    for (i = 0; i < xmDisplay->composite.num_children; i++) {
	XmDragContext dc = (XmDragContext)(xmDisplay->composite.children[i]);
	if (XmIsDragContext((Widget)dc) &&
	    dc->drag.sourceIsExternal &&
	    dc->drag.isXdnd &&
	    dc->drag.srcWindow == srcWindow &&
	    !dc->core.being_destroyed)
	    return dc;
    }
    return NULL;
}

static Boolean
HandleXdndReceiverEvent(Widget shell, XmDisplay dd,
                        XmDropSiteManagerObject dsm, XEvent *event)
{
    Display *dpy = XtDisplayOfObject(shell);
    XClientMessageEvent *cm;
    Atom xdndEnter, xdndPosition, xdndLeave, xdndDrop;
    Atom msgType;
    Window srcWindow;
    XmDragContext dc;
    XmDragTopLevelClientDataStruct topClientData = {0};
    Position shellX = 0, shellY = 0;

    if (event == NULL || event->type != ClientMessage ||
        event->xclient.format != 32)
	return False;

    cm = &event->xclient;
    msgType = cm->message_type;
    xdndEnter = XInternAtom(dpy, "XdndEnter", False);
    xdndPosition = XInternAtom(dpy, "XdndPosition", False);
    xdndLeave = XInternAtom(dpy, "XdndLeave", False);
    xdndDrop = XInternAtom(dpy, "XdndDrop", False);

    if (msgType != xdndEnter && msgType != xdndPosition &&
        msgType != xdndLeave && msgType != xdndDrop)
	return False;

    srcWindow = (Window)cm->data.l[0];
    XtTranslateCoords(shell, 0, 0, &shellX, &shellY);
    topClientData.destShell = shell;
    topClientData.xOrigin = shellX;
    topClientData.yOrigin = shellY;
    topClientData.width = XtWidth(shell);
    topClientData.height = XtHeight(shell);
    topClientData.sourceIsExternal = True;
    topClientData.iccInfo = NULL;
    topClientData.window = XtWindow(shell);
    topClientData.dragOver = NULL;

    if (msgType == xdndEnter) {
	int version = (int)((cm->data.l[1] >> 24) & 0xff);
	Boolean moreThan3 = (cm->data.l[1] & 1L) != 0;
	Atom inlineTargets[3];
	Atom *exportTargets = inlineTargets;
	Cardinal numTargets = 0;
	unsigned char *propData = NULL;
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long nitems = 0, bytesAfter = 0;
	Atom xdndSelection = XInternAtom(dpy, "XdndSelection", False);
	Arg args[8];
	Cardinal n = 0;
	XmTopLevelEnterCallbackStruct enterCB;

	if (version < 3)
	    return True;

	dc = FindXdndDC(dd, srcWindow);
	if (dc != NULL) {
	    XtDestroyWidget((Widget)dc);
	    dc = NULL;
	}

	if (moreThan3) {
	    Atom typeListAtom = XInternAtom(dpy, "XdndTypeList", False);
	    if (XGetWindowProperty(dpy, srcWindow, typeListAtom, 0L, 1024L,
	                           False, XA_ATOM, &actualType, &actualFormat,
	                           &nitems, &bytesAfter, &propData) == Success &&
	        propData != NULL && actualType == XA_ATOM && actualFormat == 32 &&
	        nitems > 0) {
		exportTargets = (Atom *)propData;
		numTargets = (Cardinal)(nitems > 1024UL ? 1024UL : nitems);
	    }
	}
	if (numTargets == 0) {
	    int k;
	    for (k = 2; k <= 4; ++k) {
		if ((Atom)cm->data.l[k] != None)
		    inlineTargets[numTargets++] = (Atom)cm->data.l[k];
	    }
	    exportTargets = inlineTargets;
	}

	_XmSyncDropSiteTree(shell);

	XtSetArg(args[n], XmNsourceWindow, srcWindow); n++;
	XtSetArg(args[n], XmNsourceIsExternal, True); n++;
	XtSetArg(args[n], XmNstartTime, (Time)0); n++;
	XtSetArg(args[n], XmNiccHandle, xdndSelection); n++;
	XtSetArg(args[n], XmNexportTargets, exportTargets); n++;
	XtSetArg(args[n], XmNnumExportTargets, numTargets); n++;
	XtSetArg(args[n], XmNdragOperations,
	         XmDROP_COPY | XmDROP_MOVE | XmDROP_LINK); n++;
	dc = (XmDragContext)XtCreateWidget(
	    "dragContext", dd->display.dragContextClass, (Widget)dd, args, n);
	if (propData != NULL)
	    XFree(propData);
	if (dc == NULL)
	    return True;

	dc->drag.isXdnd = True;
	dc->drag.xdndVersion = version;
	dc->drag.xdndTargetWindow = XtWindow(shell);
	dc->drag.xdndProposedAction = None;
	dc->drag.xdndAcceptedAction = None;
	dc->drag.xdndStatusSent = False;
	dc->drag.xdndLastX = shellX;
	dc->drag.xdndLastY = shellY;
	dc->drag.activeProtocolStyle = XmDRAG_DYNAMIC;
	dc->drag.currReceiverInfo = _XmAllocReceiverInfo(dc);
	if (dc->drag.currReceiverInfo == NULL) {
	    XtDestroyWidget((Widget)dc);
	    return True;
	}
	dc->drag.currReceiverInfo->shell = shell;
	dc->drag.currReceiverInfo->window = XtWindow(shell);
	dc->drag.currReceiverInfo->xOrigin = shellX;
	dc->drag.currReceiverInfo->yOrigin = shellY;
	dc->drag.currReceiverInfo->width = XtWidth(shell);
	dc->drag.currReceiverInfo->height = XtHeight(shell);
	dc->drag.currReceiverInfo->dragProtocolStyle = XmDRAG_DYNAMIC;

	memset(&enterCB, 0, sizeof(enterCB));
	enterCB.reason = XmCR_TOP_LEVEL_ENTER;
	enterCB.timeStamp = (Time)0;
	enterCB.screen = XtScreen(shell);
	enterCB.window = srcWindow;
	enterCB.x = shellX;
	enterCB.y = shellY;
	enterCB.dragProtocolStyle = XmDRAG_DYNAMIC;
	enterCB.iccHandle = xdndSelection;
	_XmDSMUpdate(dsm, (XtPointer)&topClientData, (XtPointer)&enterCB);
	return True;
    }

    if (msgType == xdndPosition) {
	Position rx = (Position)(short)((cm->data.l[2] >> 16) & 0xffff);
	Position ry = (Position)(short)(cm->data.l[2] & 0xffff);
	Time timestamp = (Time)cm->data.l[3];
	Atom action = (Atom)cm->data.l[4];
	Atom actMove = XInternAtom(dpy, "XdndActionMove", False);
	Atom actLink = XInternAtom(dpy, "XdndActionLink", False);
	Atom actCopy = XInternAtom(dpy, "XdndActionCopy", False);
	unsigned char op = XmDROP_COPY;
	unsigned char ops = XmDROP_COPY;
	XmDragMotionCallbackStruct motionCB;
	XmDragMotionClientDataStruct motionData;

	dc = FindXdndDC(dd, srcWindow);
	if (dc == NULL)
	    return True;

	if (action == actMove) {
	    op = XmDROP_MOVE;
	    ops = XmDROP_MOVE;
	} else if (action == actLink) {
	    op = XmDROP_LINK;
	    ops = XmDROP_LINK;
	} else if (action == actCopy) {
	    op = XmDROP_COPY;
	    ops = XmDROP_COPY;
	} else {
	    op = XmDROP_COPY;
	    ops = XmDROP_COPY | XmDROP_MOVE | XmDROP_LINK;
	}

	dc->drag.xdndTargetWindow = XtWindow(shell);
	dc->drag.xdndProposedAction = action;
	dc->drag.xdndStatusSent = False;
	dc->drag.xdndLastX = rx;
	dc->drag.xdndLastY = ry;

	motionData.window = XtWindow(shell);
	motionData.dragOver = NULL;

	memset(&motionCB, 0, sizeof(motionCB));
	motionCB.reason = XmCR_DRAG_MOTION;
	motionCB.timeStamp = timestamp;
	motionCB.x = rx;
	motionCB.y = ry;
	motionCB.operation = op;
	motionCB.operations = ops;
	motionCB.dropSiteStatus = XmNO_DROP_SITE;
	_XmDSMUpdate(dsm, (XtPointer)&motionData, (XtPointer)&motionCB);

	if (!dc->drag.xdndStatusSent) {
	    XEvent reply;
	    memset(&reply, 0, sizeof(reply));
	    reply.xclient.type = ClientMessage;
	    reply.xclient.display = dpy;
	    reply.xclient.window = srcWindow;
	    reply.xclient.message_type = XInternAtom(dpy, "XdndStatus", False);
	    reply.xclient.format = 32;
	    reply.xclient.data.l[0] = (long)XtWindow(shell);
	    reply.xclient.data.l[1] = 0L;
	    reply.xclient.data.l[4] = (long)None;
	    XSendEvent(dpy, srcWindow, False, NoEventMask, &reply);
	    XFlush(dpy);
	    dc->drag.xdndStatusSent = True;
	}
	return True;
    }

    if (msgType == xdndLeave) {
	XmTopLevelLeaveCallbackStruct leaveCB;
	dc = FindXdndDC(dd, srcWindow);
	if (dc == NULL)
	    return True;
	memset(&leaveCB, 0, sizeof(leaveCB));
	leaveCB.reason = XmCR_TOP_LEVEL_LEAVE;
	leaveCB.timeStamp = (Time)0;
	leaveCB.screen = XtScreen(shell);
	leaveCB.window = srcWindow;
	_XmDSMUpdate(dsm, (XtPointer)&topClientData, (XtPointer)&leaveCB);
	XtDestroyWidget((Widget)dc);
	return True;
    }

    if (msgType == xdndDrop) {
	Time timestamp = (Time)cm->data.l[2];
	XmTopLevelLeaveCallbackStruct leaveCB;
	XmDropStartCallbackStruct dropStartCB;
	unsigned char savedStatus;
	unsigned char op;

	dc = FindXdndDC(dd, srcWindow);
	if (dc == NULL)
	    return True;

	savedStatus = dsm->dropManager.curDropSiteStatus;
	op = (dc->drag.operation != XmDROP_NOOP) ? dc->drag.operation : XmDROP_COPY;
	dc->drag.dragFinishTime = timestamp;

	memset(&leaveCB, 0, sizeof(leaveCB));
	leaveCB.reason = XmCR_TOP_LEVEL_LEAVE;
	leaveCB.timeStamp = timestamp;
	leaveCB.screen = XtScreen(shell);
	leaveCB.window = srcWindow;
	_XmDSMUpdate(dsm, (XtPointer)&topClientData, (XtPointer)&leaveCB);

	memset(&dropStartCB, 0, sizeof(dropStartCB));
	dropStartCB.reason = XmCR_DROP_START;
	dropStartCB.timeStamp = timestamp;
	dropStartCB.operation = op;
	dropStartCB.operations = op;
	dropStartCB.dropSiteStatus = savedStatus;
	dropStartCB.dropAction = XmDROP;
	dropStartCB.x = dc->drag.xdndLastX;
	dropStartCB.y = dc->drag.xdndLastY;
	dropStartCB.window = srcWindow;
	dropStartCB.iccHandle = dc->drag.iccHandle;
	_XmDSMUpdate(dsm, (XtPointer)&topClientData, (XtPointer)&dropStartCB);
	return True;
    }

    return False;
}

/*
 * this handler is used to catch messages from external drag
 * contexts that want to map motion or drop events
 */
/*ARGSUSED*/
static void 
ReceiverShellExternalSourceHandler(
        Widget w,
        XtPointer client_data,
        XEvent *event,
        Boolean *dontSwallow )
{
    XmDragTopLevelClientDataStruct 	topClientData = {0};
    XmTopLevelEnterCallbackStruct	enterCB;
    XmTopLevelLeaveCallbackStruct	leaveCB;
    XmDropStartCallbackStruct		dropStartCB;
    XmDragMotionCallbackStruct		motionCB;
    XmDisplayEventQueryStruct		 		q;	
    Widget	  			shell = w;
    XmDisplay			dd = (XmDisplay) XmGetXmDisplay(XtDisplay(w));
    XmDragContext			dc;
    XmDropSiteManagerObject		dsm = _XmGetDropSiteManagerObject( dd);

    /*
     * If dd has an active dc then we are the initiator.  We shouldn't
     * do receiver processing as the initiator, so bail out.
     */
    if (dd == NULL || dd->display.activeDC != NULL)
	return;

    if (HandleXdndReceiverEvent(shell, dd, dsm, event))
	return;

    q.dd = dd;
    q.dc = (XmDragContext)NULL;
    q.enterCB = &enterCB;
    q.leaveCB = &leaveCB;
    q.motionCB = &motionCB;
    q.dropStartCB = &dropStartCB;
    q.hasEnter =
      q.hasDropStart = 
	q.hasLeave = 
	  q.hasMotion = False;
    /*
     * Since this event handler gets called for all non-maskable events,
     * we want to bail out now with don't swallow if we don't want this
     * event.  Otherwise we'll swallow it.
     */
    
     /*
	  * process the event that fired this event handler.
	  * If it's not a Receiver DND event, bail out.
	  */
    if (!isMine(XtDisplayOfObject(w), event, (char*)&q))
		return;

    /*
     * swallow all the pending messages inline except the last motion
     */
    while (XCheckIfEvent( XtDisplayOfObject(w), event, isMine, (char*)&q))
      /*EMPTY*/;

    dc = q.dc;

    if (q.hasEnter || q.hasMotion || q.hasDropStart || q.hasLeave) {
	/*
	 * handle a dangling leave first
	 */
	if (q.hasLeave) 
	  {
	      XmTopLevelLeaveCallback	callback = &leaveCB;
	      
	      topClientData.destShell = shell;
	      topClientData.xOrigin = shell->core.x;
	      topClientData.yOrigin = shell->core.y;
	      topClientData.sourceIsExternal = True;
	      topClientData.iccInfo = NULL;
	      topClientData.window = XtWindow(w);
	      topClientData.dragOver = NULL;
	      
	      _XmDSMUpdate(dsm, 
			   (XtPointer)&topClientData, 
			   (XtPointer)callback);
	      /* destroy it if no drop. otherwise done in dropTransfer */
	      if (!q.hasDropStart)
	      {
		XtDestroyWidget((Widget)dc);
		q.dc = dc = NULL;
	      }
	  }
	/*
	 * check for a dropStart from a preregister client or an enter
	 * either of which require a dc to be alloced
	 */
	if (q.hasEnter || q.hasDropStart) {
	    if (!q.dc) {
		Arg		args[4];
		Cardinal	i = 0;
		Time		timeStamp;
		Window		window;
		Atom		iccHandle;

		if (q.hasDropStart) {
		    XmDropStartCallback	dsCallback = &dropStartCB;
		    
		    timeStamp = dsCallback->timeStamp;
		    window = dsCallback->window;
		    iccHandle = dsCallback->iccHandle;
		}
		else {
		    XmTopLevelEnterCallback teCallback = &enterCB;	    
		    
		    timeStamp = teCallback->timeStamp;
		    window = teCallback->window;
		    iccHandle = teCallback->iccHandle;
		}
		XtSetArg(args[i], XmNsourceWindow, window);i++;
		XtSetArg(args[i], XmNsourceIsExternal,True);i++;
		XtSetArg(args[i], XmNstartTime, timeStamp);i++;
		XtSetArg(args[i], XmNiccHandle, iccHandle);i++;
		dc = (XmDragContext) XtCreateWidget("dragContext", 
			dd->display.dragContextClass, (Widget)dd, args, i);
		_XmReadInitiatorInfo((Widget)dc);
		/*
		 * force in value for dropTransfer to use in selection
		 * calls.
		 */
		dc->drag.currReceiverInfo =
		  _XmAllocReceiverInfo(dc);
		if (dc->drag.currReceiverInfo == NULL) {
		    XtDestroyWidget((Widget)dc);
		    q.dc = dc = NULL;
		} else {
		dc->drag.currReceiverInfo->shell = shell;
                dc->drag.currReceiverInfo->dragProtocolStyle = 
			                  dd->display.dragReceiverProtocolStyle;
		}
	    }
	    topClientData.destShell = shell;
	    topClientData.xOrigin = XtX(shell);
	    topClientData.yOrigin = XtY(shell);
	    topClientData.width = XtWidth(shell);
	    topClientData.height = XtHeight(shell);
	    topClientData.sourceIsExternal = True;
	    topClientData.iccInfo = NULL;
	}

	if (!dc) return;

	if (q.hasDropStart) {
	    dc->drag.dragFinishTime = dropStartCB.timeStamp;
	    _XmDSMUpdate(dsm,
			 (XtPointer)&topClientData, 
			 (XtPointer)&dropStartCB);
	}
	/* 
	 * we only see enters if they're not matched with a leave
	 */
	if (q.hasEnter) {
	    _XmDSMUpdate(dsm,
			 (XtPointer)&topClientData, 
			 (XtPointer)&enterCB);
	}
	if (q.hasMotion) {
	    XmDragMotionCallback	callback = &motionCB;
	    XmDragMotionClientDataStruct	motionData;
	    
	    motionData.window = XtWindow(w);
	    motionData.dragOver = NULL;
	    _XmDSMUpdate(dsm, (XtPointer)&motionData, (XtPointer)callback);
	}
    }
}

static Widget 
GetDisplay(
        Display *display )
{
	XmDisplay	xmDisplay = NULL;
	XContext        context;
	Arg args[3];
	int n;

	_XmProcessLock();
	context = displayContext;
	_XmProcessUnlock();

	if ((context == 0) ||
		(XFindContext(display, None, context,
			(char **) &xmDisplay)))
	{
		String	name, w_class;

		XtGetApplicationNameAndClass(display, &name, &w_class);

		n = 0;
		XtSetArg(args[n], XmNmappedWhenManaged, False); n++;
		XtSetArg(args[n], XmNwidth, 1); n++;
		XtSetArg(args[n], XmNheight, 1); n++;
		xmDisplay = (XmDisplay) XtAppCreateShell(name, w_class,
			xmDisplayClass, display, args, n);
	}

	/* We need a window to be useful */
	if (!XtIsRealized((Widget)xmDisplay))
	  {
	    XtRealizeWidget((Widget)xmDisplay);

	    /*
	     * Got the resources - get rid of name-type properties.
	     * Otherwise, clients (ie: xwd) may get the wrong window
	     * using the -name option.
	     */
	    XDeleteProperty(display, XtWindow(xmDisplay), XA_WM_NAME);
	    XDeleteProperty(display, XtWindow(xmDisplay), XA_WM_ICON_NAME);
	    XDeleteProperty(display, XtWindow(xmDisplay), XA_WM_CLASS);
	  }

	return ((Widget)xmDisplay);
}

Widget
XmGetXmDisplay(
        Display *display )
{
	XmDisplayClass dC;
	Widget w;

        if (display == NULL)
                return NULL;
	_XmDisplayToAppContext(display);

	/*
	 * We have a chicken and egg problem here; we'd like to get
	 * the display via a class function, but we don't know which
	 * class to use.  Hence the magic functions _XmGetXmDisplayClass
	 * and _XmSetXmDisplayClass.
	 */
	
	_XmAppLock(app);
	_XmProcessLock();
	dC = (XmDisplayClass) _XmGetXmDisplayClass();
	w = (*(dC->display_class.GetDisplay))(display);
	_XmProcessUnlock();
	_XmAppUnlock(app);

	return w;
}

/*
 * It would be nice if the next two functions were methods, but
 * for obvious reasons they're not.
 */

WidgetClass
_XmGetXmDisplayClass( void )
{
	WidgetClass class;

	_XmProcessLock();
	if (curDisplayClass == NULL)
		curDisplayClass = xmDisplayClass;
	class = curDisplayClass;
	_XmProcessUnlock();
	return class;
}

WidgetClass
_XmSetXmDisplayClass(
	WidgetClass wc )
{
	WidgetClass oldDisplayClass;
	WidgetClass sc = wc;

	_XmProcessLock();
	oldDisplayClass = curDisplayClass;
	/*
	 * We aren't going to let folks just set any old class in as the
	 * display class.  They will have to use subclasses of xmDisplay.
	 */
	while ((sc != NULL) && (sc != xmDisplayClass))
		sc = sc->core_class.superclass;

	if (sc != NULL)
		curDisplayClass = wc;
	else
		XmeWarning(NULL, MESSAGE3);

	_XmProcessUnlock();
	return(oldDisplayClass);
}

/**********************************************************************
 *
 * _XmSetThickness
 * This procedure is called as the resource default XtRCallProc
 * to default the shadow and highlight thickness resources.  If
 * enablethinThickness is true (CDE apps), the value is "1 pixel",
 * else defaults to "2".  
 **********************************************************************/
void 
_XmSetThickness(
        Widget widget,
        int offset,
        XrmValue *value )
{
	XmDisplay	 xmDisplay;
	static Dimension thickness;

	xmDisplay = widget != NULL ? (XmDisplay)XmGetXmDisplay(XtDisplay(widget)) : NULL;

	if (xmDisplay != NULL && xmDisplay->display.enable_thin_thickness) {
		thickness = 1;
	}
	else {
		thickness = 2;
	}

	value->addr = (XPointer)&thickness;

}

/**********************************************************************
 *
 * _XmSetThicknessDefault0
 * This procedure is called as the resource default XtRCallProc
 * to default the shadow and highlight thickness resources.  If
 * enablethinThickness is true (CDE apps), the value is "1 pixel",
 * else defaults to "0".  
 **********************************************************************/
void 
_XmSetThicknessDefault0(
        Widget widget,
        int offset,
        XrmValue *value )
{
	XmDisplay	 xmDisplay;
	static Dimension thickness;

	xmDisplay = widget != NULL ? (XmDisplay)XmGetXmDisplay(XtDisplay(widget)) : NULL;

	if (xmDisplay != NULL && xmDisplay->display.enable_thin_thickness) {
		thickness = 1;
	}
	else {
		thickness = 0;
	}

	value->addr = (XPointer)&thickness;

}
