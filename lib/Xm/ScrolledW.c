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
static char rcsid[] = "$TOG: ScrolledW.c /main/16 1997/07/25 16:49:57 samborn $"
#endif
#endif

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#ifndef X_NOT_STDC_ENV
#include <stdlib.h>                               /* for abs, float operation... */
#endif
#include <math.h>

#include <Xm/ClipWindowP.h>
#include <Xm/List.h>
#include <Xm/Text.h>
#include <Xm/TreeView.h>
#include <Xm/DataGrid.h>
#include <X11/StringDefs.h>
#include <dlfcn.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <Xm/Wayland.h>
#include "VendorSI.h"
#include <Xm/DragDrop.h>
#include <Xm/DrawP.h>
#include <Xm/NavigatorT.h>
#include <Xm/ScrollBarP.h>                        /* might be worth getting rid of this one */
#include <Xm/TraitP.h>
#include <Xm/TransltnsP.h>
#include <Xm/VaSimpleP.h>
#include "GeoUtilsI.h"
#include "MessagesI.h"
#include "RepTypeI.h"
#include "ScrolledWI.h"
#include "ScrollFramTI.h"
#include "TraversalI.h"
#include "XmI.h"
#include "AppearanceDrawI.h"

#define MAXPOS ((1 << 15)-1)

#define SB_BORDER_WIDTH 0
#define DEFAULT_SPACING 4
#define DEFAULT_SIZE 100
#define ExistManaged( wid)      (wid && XtIsManaged( wid))
#define defaultTranslations _XmScrolledW_ScrolledWindowXlations

static Position
scw_bounded_position(long long value)
{
    if (value < SHRT_MIN)
	return (Position)SHRT_MIN;
    if (value > SHRT_MAX)
	return (Position)SHRT_MAX;
    return (Position)value;
}

static int
scw_bounded_int(long long value)
{
    if (value < INT_MIN)
	return INT_MIN;
    if (value > INT_MAX)
	return INT_MAX;
    return (int)value;
}

static unsigned short
scw_bounded_extent(long long value)
{
    if (value <= 0)
	return 0;
    if (value > USHRT_MAX)
	return USHRT_MAX;
    return (unsigned short)value;
}

/* Auto drag private ********/

#define FORWARD 0
#define BACKWARD 1

typedef struct _AutoDragClosure
{
    Widget widget;
    Widget owner;
    unsigned char direction ;
    Boolean active;
    Boolean cancelled;
} AutoDragClosure;

typedef struct _AutoDragRects
{
    XRectangle up;
    XRectangle left;
} AutoDragRectsRec, *AutoDragRects;

#define POINT_IN_RECT(X, Y, rect) \
    (((X) >= rect.x) && ((Y) >= rect.y) && \
    ((X) <= rect.x + rect.width) && ((Y) <= rect.y + rect.height))

/*********/

#define SWMessage6  _XmMMsgScrolledW_0004
#define SWMessage7  _XmMMsgScrolledW_0005
#define SWMessage8  _XmMMsgScrolledW_0006
#define SWMessage9  _XmMMsgScrolledW_0007
#define SWMessage10 _XmMMsgScrolledW_0008
#define SWMessage11 _XmMMsgScrolledW_0009

/********    Static Function Declarations    ********/

static void ScrollBarPlacementDefault (
    Widget w,
    int offset,
    XrmValue *value);

static void VisualPolicyDefault(
    Widget widget,
    int offset,
    XrmValue *value) ;

static void SliderMove(
    Widget w,
    XtPointer closure,
    XtPointer cd) ;

static void MoveWindow(
    XmScrolledWindowWidget sw,
    int value,
    unsigned char direction) ;

static void LeftEdge(
    Widget wid,
    XEvent *event,
    String *params,
    Cardinal *num_params) ;

static void RightEdge(
    Widget wid,
    XEvent *event,
    String *params,
    Cardinal *num_params) ;

static void TopEdge(
    Widget wid,
    XEvent *event,
    String *params,
    Cardinal *num_params) ;

static void BottomEdge(
    Widget wid,
    XEvent *event,
    String *params,
    Cardinal *num_params) ;

static void PageLeft(
    Widget wid,
    XEvent *event,
    String *params,
    Cardinal *num_params) ;

static void PageRight(
    Widget wid,
    XEvent *event,
    String *params,
    Cardinal *num_params) ;

static void PageUp(
    Widget wid,
    XEvent *event,
    String *params,
    Cardinal *num_params) ;

static void PageDown(
    Widget wid,
    XEvent *event,
    String *params,
    Cardinal *num_params) ;

static void ClassPartInitialize(
    WidgetClass wc) ;

static void Initialize(
    Widget rw,
    Widget nw,
    ArgList args,
    Cardinal *num_args) ;

static void ScaleChanged(
    Widget widget,
    double old_scale,
    double new_scale,
    XtPointer closure) ;

static void Redisplay(
    Widget wid,
    XEvent *event,
    Region region) ;

static void ComputeLocations(
    XmScrolledWindowWidget sw,
    Dimension HSBht, Dimension VSBht,
    Boolean HasHSB, Boolean HasVSB,
    Position * newx, Position * newy,
    Position * hsbX, Position * hsbY,
    Position * vsbX, Position * vsbY);

static void BoundViewport(
    XmScrolledWindowWidget sw,
    Position *x, Position *y,
    int *width, int *height);

static void VariableLayout(
    XmScrolledWindowWidget sw) ;

static void ConstantLayout(
    XmScrolledWindowWidget sw) ;

static void Resize(
    Widget wid) ;

static void Destroy(
    Widget wid) ;

static void GetVariableSize(
    XmScrolledWindowWidget sw,
    Dimension *pwidth,
    Dimension *pheight) ;

static XtGeometryResult GeometryManager(
    Widget w,
    XtWidgetGeometry *request,
    XtWidgetGeometry *reply) ;

static void ChangeManaged(
    Widget wid) ;

static void InsertChild(
    Widget w) ;

static void DeleteChild(
    Widget w) ;

static XtGeometryResult QueryGeometry(
    Widget wid,
    XtWidgetGeometry *request,
    XtWidgetGeometry *ret) ;

static Boolean SetValues(
    Widget cw,
    Widget rw,
    Widget nw,
    ArgList args,
    Cardinal *num_args) ;

static void ConstraintInitialize(
    Widget rw,
    Widget nw,
    ArgList args,
    Cardinal *num_args) ;

static void GetHorRects(
    Widget sw,
    XRectangle ** hrect,
    Cardinal * num_hrect);

static void GetVertRects(
    Widget sw,
    XRectangle ** vrect,
    Cardinal * num_vrect);

static void HandleDrop(
    Widget       w,
    XtPointer    client_data,
    XtPointer    call_data);

static void HandleDrag(
    Widget       w,
    XtPointer    client_data,
    XtPointer    call_data);

static void CancelAutoDrag(
    XmScrolledWindowWidget sw);

static void AutoDragWidgetDestroyed(
    Widget widget,
    XtPointer closure,
    XtPointer call_data);

static void FreeAutoDragClosureTimeout(
    XtPointer closure,
    XtIntervalId *id);

static void ReleaseAutoDragClosure(
    AutoDragClosure *closure);

static void ScrollFrameInit (
    Widget sf,
    XtCallbackProc moveCB,
    Widget scrollable);

static Boolean  GetInfo(
    Widget sf,
    Cardinal * dimension,
    Widget ** nav_list,
    Cardinal * num_nav_list) ;

static void AddNavigator(
    Widget sf,
    Widget nav,
    Mask dimMask);

static void RemoveNavigator(
    Widget sf,
    Widget nav);

static void UpdateOrigGeom(Widget sf,
    Widget child,
    XtWidgetGeometry *geom);

static void CheckKids(
    XmScrolledWindowWidget sw);

/********    End Static Function Declarations    ********/

/************************************************************************
 *									*
 * Scrolled Window Resources						*
 *									*
 ************************************************************************/

static XtResource resources[] =
{

    {
        XmNhorizontalScrollBar, XmCHorizontalScrollBar,
        XmRWidget, sizeof(Widget),
        XtOffsetOf(XmScrolledWindowRec, swindow.hScrollBar),
        XmRImmediate, NULL
    },
    {
        XmNverticalScrollBar, XmCVerticalScrollBar, XmRWidget, sizeof(Widget),
        XtOffsetOf(XmScrolledWindowRec, swindow.vScrollBar),
        XmRImmediate, NULL
    },
    {
        XmNworkWindow, XmCWorkWindow, XmRWidget, sizeof(Widget),
        XtOffsetOf(XmScrolledWindowRec, swindow.WorkWindow),
        XmRImmediate, NULL
    },
    {
        XmNclipWindow, XmCClipWindow, XmRWidget, sizeof(Widget),
        XtOffsetOf(XmScrolledWindowRec, swindow.ClipWindow),
        XmRImmediate, NULL
    },
    {
        XmNscrollingPolicy, XmCScrollingPolicy, XmRScrollingPolicy,
        sizeof(unsigned char),
        XtOffsetOf(XmScrolledWindowRec, swindow.ScrollPolicy),
        XmRImmediate, (XtPointer)  XmAPPLICATION_DEFINED
    },
    {
        /* Obsolete resource */
        XmNvisualPolicy, XmCVisualPolicy, XmRVisualPolicy,
        sizeof (unsigned char),
        XtOffsetOf(XmScrolledWindowRec, swindow.VisualPolicy),
        XmRCallProc,  (XtPointer) VisualPolicyDefault
    },
    {
        XmNscrollBarDisplayPolicy, XmCScrollBarDisplayPolicy,
        XmRScrollBarDisplayPolicy, sizeof (char),
        XtOffsetOf(XmScrolledWindowRec, swindow.ScrollBarPolicy),
        XmRImmediate,  (XtPointer) RESOURCE_DEFAULT
    },
    {
        XmNscrollBarPlacement, XmCScrollBarPlacement, XmRScrollBarPlacement,
        sizeof (unsigned char),
        XtOffsetOf(XmScrolledWindowRec, swindow.Placement),
        XmRCallProc, (XtPointer) ScrollBarPlacementDefault
    },

    {
        XmNscrolledWindowMarginWidth, XmCScrolledWindowMarginWidth,
        XmRHorizontalDimension, sizeof (Dimension),
        XtOffsetOf(XmScrolledWindowRec, swindow.WidthPad),
        XmRImmediate, (XtPointer) 0
    },
    {
        XmNscrolledWindowMarginHeight, XmCScrolledWindowMarginHeight,
        XmRVerticalDimension, sizeof (Dimension),
        XtOffsetOf(XmScrolledWindowRec, swindow.HeightPad),
        XmRImmediate, (XtPointer) 0
    },

    {
        XmNspacing, XmCSpacing, XmRHorizontalDimension, sizeof (Dimension),
        XtOffsetOf(XmScrolledWindowRec, swindow.pad),
        XmRImmediate,  (XtPointer) RESOURCE_DEFAULT
    },

    {
        XmNshadowThickness, XmCShadowThickness, XmRHorizontalDimension,
        sizeof (Dimension),
        XtOffsetOf(XmScrolledWindowRec, manager.shadow_thickness),
        XmRImmediate,  (XtPointer) RESOURCE_DEFAULT
    },
    {
        XmNtraverseObscuredCallback, XmCCallback, XmRCallback,
        sizeof(XtCallbackList),
        XtOffsetOf(XmScrolledWindowRec, swindow.traverseObscuredCallback),
        XmRImmediate, NULL
    },
    {
        XmNautoDragModel, XmCAutoDragModel, XmRAutoDragModel,
        sizeof(XtEnum),
        XtOffsetOf(XmScrolledWindowRec, swindow.auto_drag_model),
        XmRImmediate, (XtPointer) XmAUTO_DRAG_ENABLED
    }
};

static XtResource constraints[] =
{
    {
        XmNscrolledWindowChildType, XmCScrolledWindowChildType,
        XmRScrolledWindowChildType,
        sizeof (unsigned char),
        XtOffsetOf(XmScrolledWindowConstraintRec, swindow.child_type),
        XmRImmediate, (XtPointer) RESOURCE_DEFAULT
    },
};

/****************
 *
 * Resolution independent resources
 *
 ****************/

static XmSyntheticResource syn_resources[] =
{
    {
        XmNscrolledWindowMarginWidth,
        sizeof (Dimension),
        XtOffsetOf(XmScrolledWindowRec, swindow.WidthPad),
        XmeFromHorizontalPixels,
        XmeToHorizontalPixels
    },

    {
        XmNscrolledWindowMarginHeight,
        sizeof (short),
        XtOffsetOf(XmScrolledWindowRec, swindow.HeightPad),
        XmeFromVerticalPixels,
        XmeToVerticalPixels
    },

    {
        XmNspacing,
        sizeof (Dimension),
        XtOffsetOf(XmScrolledWindowRec, swindow.pad),
        XmeFromHorizontalPixels ,
        XmeToHorizontalPixels
    },

};

/****************
 * Actions for the ScrolledWindow.
 * Those actions are called by the ClipWindow when it receives
 * the grabbed events. They might also be called in the context of the
 * SW directly (in the margins).
 ****************/

static void WheelScroll(Widget, XEvent *, String *, Cardinal *);
static void WheelChildCreated(Widget, XtPointer, XtPointer);
static void WheelPrepare(Widget, XtPointer, XEvent *, Boolean *);
static void WheelReleaseEH(Widget, XtPointer, XEvent *, Boolean *);
static void WheelActionHook(Widget, XtPointer, String, XEvent *, String *, Cardinal *);
static void AttachWheelHandlersRecursive(Widget, Widget);
static XtTranslations wheel_translations;

static XtActionsRec actions[] =
{
    {"ScrolledWindowWheel", WheelScroll},
    {"SWBeginLine",        LeftEdge},
    {"SWEndLine",          RightEdge},
    {"SWTopLine",          TopEdge},
    {"SWBottomLine",       BottomEdge},
    {"SWLeftPage",         PageLeft},
    {"SWRightPage",        PageRight},
    {"SWUpPage",           PageUp},
    {"SWDownPage",         PageDown},
};

/*******************************************/
/*  Declaration of class extension records */
/*******************************************/

static XmScrolledWindowClassExtRec scrolled_windowClassExtRec =
{
    NULL,
    NULLQUARK,
    XmScrolledWindowClassExtVersion,
    sizeof(XmScrolledWindowClassExtRec),
    GetHorRects,                                  /* auto drag get_hor_rects */
    GetVertRects,                                 /* auto drag get_vert_rects */
};

/****************************************************************
 *
 * Full class record constant
 *
 ****************************************************************/

externaldef(xmscrolledwindowclassrec) XmScrolledWindowClassRec
xmScrolledWindowClassRec =
{
    {
        /* core_class fields      */
        (WidgetClass) &xmManagerClassRec,         /* superclass         */
        "XmScrolledWindow",                       /* class_name         */
        sizeof(XmScrolledWindowRec),              /* widget_size        */
        NULL,                                     /* class_initialize   */
        ClassPartInitialize,                      /* class_partinit     */
        FALSE,                                    /* class_inited       */
        Initialize,                               /* initialize         */
        NULL,                                     /* Init hook	  */
        XtInheritRealize,                         /* realize            */
        actions,                                  /* actions		  */
        XtNumber(actions),                        /* num_actions	  */
        resources,                                /* resources          */
        XtNumber(resources),                      /* num_resources      */
        NULLQUARK,                                /* xrm_class          */
        TRUE,                                     /* compress_motion	  */
        XtExposeCompressMaximal,                  /* compress_exposure  */
        TRUE,                                     /* compress_enterleave*/
        FALSE,                                    /* visible_interest   */
        Destroy,                                  /* destroy            */
        Resize,                                   /* resize             */
        Redisplay,                                /* expose             */
        SetValues,                                /* set_values         */
        (XtArgsFunc)NULL,                         /* set values hook    */
        XtInheritSetValuesAlmost,                 /* set values almost  */
        NULL,                                     /* get values hook    */
        NULL,                                     /* accept_focus       */
        XtVersion,                                /* Version            */
        NULL,                                     /* PRIVATE cb list    */
        XtInheritTranslations,                    /* tm_table		  */
        QueryGeometry,                            /* query_geometry     */
        NULL,                                     /* display_accelerator*/
        NULL,                                     /* extension          */
    },
    {
        /* composite_class fields */
        GeometryManager,                          /* geometry_manager   */
        ChangeManaged,                            /* change_managed     */
        InsertChild,                              /* insert_child	  */
        DeleteChild,                              /* delete_child	  */
        NULL,                                     /* Extension          */
    }
    ,
    {
        /* Constraint class Init */
        constraints,                              /* resource list        */
        XtNumber(constraints),                    /* num resources        */
        sizeof (XmScrolledWindowConstraintRec),   /* constraint size      */
        ConstraintInitialize,                     /* init proc            */
        NULL,                                     /* destroy proc         */
        NULL,                                     /* set values proc      */
        NULL,
    },
    /* Manager Class */
    {
        defaultTranslations,                      /* translations        */
        syn_resources,                            /* get resources      	  */
        XtNumber(syn_resources),                  /* num syn_resources 	  */
        NULL,                                     /* get_cont_resources     */
        0,                                        /* num_get_cont_resources */
        XmInheritParentProcess,                   /* parent_process         */
        NULL,                                     /* extension           */
    },

    {
        /* Scrolled Window class */
        (XtPointer) &scrolled_windowClassExtRec,  /* auto drag extension */
    }
};

externaldef(xmscrolledwindowwidgetclass) WidgetClass
xmScrolledWindowWidgetClass = (WidgetClass)&xmScrolledWindowClassRec;

/* Trait record for ScrolledWindow */

static XmConst XmScrollFrameTraitRec scrolledWindowSFT =
{
    1,                                            /* version	   */
    ScrollFrameInit,                              /* init		   */
    GetInfo,                                      /* getInfo	   */
    AddNavigator,                                 /* addNavigation   */
    RemoveNavigator,                              /* removeNavigator */
    UpdateOrigGeom,                               /* updateOrigGeom */
};

/*********************************************************************
 *
 * ScrollBarPlacementDefault
 *    This procedure provides the dynamic default behavior for
 *    the scrollbar placement.
 *
 *********************************************************************/

/*ARGSUSED*/
static void
ScrollBarPlacementDefault (Widget widget,
int offset,                                       /* unused */
XrmValue *value)
{
    static unsigned char placement;

    value->addr = (char*) &placement;

    if (LayoutIsRtoLM(((XmScrolledWindowWidget)widget)))
        placement = XmBOTTOM_LEFT;
    else
        placement = XmBOTTOM_RIGHT;

}


/*********************************************************************
 *
 * VisualPolicyDefault
 *    This procedure provides the dynamic default behavior for
 *    the visualPolicy. VisualPolicy is obsolete, the default set it
 *    to whatever is correct (depending on scrollpolicy) and Initialize
 *    checks that this default hasn't changed.
 *
 *********************************************************************/
/*ARGSUSED*/
static void
VisualPolicyDefault(
Widget widget,
int offset,                                       /* unused */
XrmValue *value )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) widget;
    static unsigned char visual_policy ;

    value->addr = (XPointer) &visual_policy;

    if (sw->swindow.ScrollPolicy == XmAUTOMATIC)
        visual_policy = XmCONSTANT ;
    else
        visual_policy = XmVARIABLE ;
}


/************************************************************************
 *									*
 *  SliderMove							        *
 *  Callback for the value changes of navigators.	                *
 *  That's the only place where AUTO scrolledWindow directly moves      *
 *   the clipped kids. Everywhere it uses the navigator API to move it.
 *  This function loops the clip window child list and applies a
 *   move depending on the child_type resource.
 *
 ************************************************************************/
/* ARGSUSED */
static void
SliderMove(
Widget w,
XtPointer closure,
XtPointer cd )
{
    /* w is a navigator widget */

    XmClipWindowWidget clip = (XmClipWindowWidget) closure;

    if (clip == NULL)
	return;

    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) clip->core.parent;
    Cardinal i ;
    XmScrolledWindowConstraint swc;
    Widget child ;
    XmNavigatorDataRec nav_data ;
    XmNavigatorTrait nav_trait;

    /* get the navigator information using the trait getValue since I
       cannot use a callback struct */

    nav_data.valueMask = NavValue ;
    nav_trait = (XmNavigatorTrait)
        XmeTraitGet((XtPointer) XtClass(w), XmQTnavigator);
    if (nav_trait == NULL || nav_trait->getValue == NULL)
        return;
    nav_trait->getValue(w, &nav_data);

    /* look at the kind of navigator and make the appropriate move */

    if (nav_data.dimMask & NavigDimensionX)
    {
        sw->swindow.hOrigin = nav_data.value.x;

        for (i = 0; i < clip->composite.num_children; i++)
        {
            child = clip->composite.children[i];
            if (XtIsManaged(child) && !child->core.being_destroyed)
            {
                swc = GetSWConstraint(child);

                /* only regular work_area and scroll_hor kids
                   can move in this direction */
                if ((swc->child_type == XmWORK_AREA) ||
                    (swc->child_type == XmSCROLL_HOR))
                {
                    Position real_orig_x ;

                    if (LayoutIsRtoL((Widget)sw))
                        real_orig_x = clip->core.width - swc->orig_x
                            - child->core.width;
                    else
                        real_orig_x = swc->orig_x ;

                    if (LayoutIsRtoLM(sw))
                        XmeConfigureObject(child,
                            real_orig_x + nav_data.value.x,
                            child->core.y,
                            child->core.width,
                            child->core.height,
                            child->core.border_width);
                    else
                        XmeConfigureObject(child,
                            swc->orig_x - nav_data.value.x,
                            child->core.y,
                            child->core.width,
                            child->core.height,
                            child->core.border_width);
                }
            }
        }
    }

    if (nav_data.dimMask & NavigDimensionY)
    {
        sw->swindow.vOrigin = nav_data.value.y;

        for (i = 0; i < clip->composite.num_children; i++)
        {
            child = clip->composite.children[i];
            if (XtIsManaged(child) && !child->core.being_destroyed)
            {
                swc = GetSWConstraint(child);

                /* only regular work_area and scroll_vert kids
                   can move in this direction */
                if ((swc->child_type == XmWORK_AREA) ||
                    (swc->child_type == XmSCROLL_VERT))
                {
                    XmeConfigureObject(child, child->core.x,
                        swc->orig_y - nav_data.value.y,
                        child->core.width,
                        child->core.height,
                        child->core.border_width);
                }
            }
        }
    }

    /* now update the other navigator value */
    _XmSFUpdateNavigatorsValue((Widget)sw, &nav_data, False);

}


/************************************************************************
 *									*
 *  MoveWindow	: called for paging only		                *
 *       Set the scrollbar (h or v) value and move the workwindow       *
 *		using the sb callback and deal with traversal           *
 *									*
 ************************************************************************/
static void
MoveWindow(
XmScrolledWindowWidget sw,
int value,
unsigned char orientation)
{
    Widget focus ;
    XtCallbackList tmp ;
    XmNavigatorDataRec nav_data ;

    if (sw->swindow.ScrollPolicy == XmAUTOMATIC)
    {

        /* Save the focus before pagin.bg */
        focus = XmGetFocusWidget((Widget) sw);

        /* possible value for orientation: horizontal or vertical */
        if (orientation == XmHORIZONTAL)
        {
            nav_data.value.x = value ;
            nav_data.dimMask = NavigDimensionX ;
        }
        else
        {
            nav_data.value.y = value ;
            nav_data.dimMask = NavigDimensionY ;
        }

        nav_data.valueMask = NavValue ;
        _XmSFUpdateNavigatorsValue((Widget)sw, &nav_data, True);

        /* CR 7095: Don't move focus unless we must. */

        /* Call XmProcessTraversal after having removed the
         * traverseObscuredCallback, so that it isn't called and
         * result in the paging operation going back to origin.
         */
        tmp = sw->swindow.traverseObscuredCallback ;
        sw->swindow.traverseObscuredCallback = NULL ;
        if (focus && XmIsTraversable(focus))
            XmProcessTraversal(focus, XmTRAVERSE_CURRENT);
        else
            XmProcessTraversal(sw->swindow.WorkWindow, XmTRAVERSE_CURRENT);
        sw->swindow.traverseObscuredCallback = tmp ;
    }
}


/************************************************************************
 *                                                                      *
 * LeftEdge - move the view to the left edge                            *
 *                                                                      *
 ************************************************************************/
/* ARGSUSED */
static void
LeftEdge(
Widget wid,
XEvent *event,
String *params,
Cardinal *num_params )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) wid ;

    if (!sw->swindow.hScrollBar) return ;

    MoveWindow (sw, sw->swindow.hmin,
        sw->swindow.hScrollBar->scrollBar.orientation);
}


/************************************************************************
 *                                                                      *
 * RightEdge - move the view to the Right edge                          *
 *                                                                      *
 ************************************************************************/
/* ARGSUSED */
static void
RightEdge(
Widget wid,
XEvent *event,
String *params,
Cardinal *num_params )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) wid ;

    if (!sw->swindow.hScrollBar) return ;

    MoveWindow (sw, sw->swindow.hmax - sw->swindow.hExtent,
        sw->swindow.hScrollBar->scrollBar.orientation);
}


/************************************************************************
 *                                                                      *
 * TopEdge - move the view to the Top edge                              *
 *                                                                      *
 ************************************************************************/
/* ARGSUSED */
static void
TopEdge(
Widget wid,
XEvent *event,
String *params,
Cardinal *num_params )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) wid ;

    if (!sw->swindow.vScrollBar) return ;

    MoveWindow (sw, sw->swindow.vmin,
        sw->swindow.vScrollBar->scrollBar.orientation);
}


/************************************************************************
 *                                                                      *
 * BottomEdge - move the view to the Bottom edge                        *
 *                                                                      *
 ************************************************************************/
/* ARGSUSED */
static void
BottomEdge(
Widget wid,
XEvent *event,
String *params,
Cardinal *num_params )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) wid ;

    if (!sw->swindow.vScrollBar) return ;

    MoveWindow (sw, sw->swindow.vmax - sw->swindow.vExtent,
        sw->swindow.vScrollBar->scrollBar.orientation);
}


/************************************************************************
 *                                                                      *
 * PageLeft - Scroll left a page                                        *
 *                                                                      *
 ************************************************************************/
/* ARGSUSED */
static void
PageLeft(
Widget wid,
XEvent *event,
String *params,
Cardinal *num_params )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) wid ;
    int value ;

    if (sw->swindow.hScrollBar)
        value = scw_bounded_int((long long)sw->swindow.hOrigin -
            (long long)(sw->swindow.hScrollBar)->scrollBar.page_increment);
    else {
        if (sw->swindow.WorkWindow)
            value = scw_bounded_int((long long)sw->swindow.hOrigin -
            (long long)sw->swindow.WorkWindow->core.width);
        else
            return;
    }

    MoveWindow (sw, MAX(value, sw->swindow.hmin), XmHORIZONTAL);
}


/************************************************************************
 *                                                                      *
 * PageRight - Scroll Right a page                                      *
 *                                                                      *
 ************************************************************************/
/* ARGSUSED */
static void
PageRight(
Widget wid,
XEvent *event,
String *params,
Cardinal *num_params )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) wid ;
    int value ;

    if (sw->swindow.hScrollBar)
        value = scw_bounded_int((long long)sw->swindow.hOrigin +
            (long long)(sw->swindow.hScrollBar)->scrollBar.page_increment);
    else {
        if (sw->swindow.WorkWindow)
            value = scw_bounded_int((long long)sw->swindow.hOrigin +
            (long long)sw->swindow.WorkWindow->core.width);
        else
            return;
    }

    MoveWindow (sw, MIN(value, (sw->swindow.hmax - sw->swindow.hExtent)),
        XmHORIZONTAL);
}


/************************************************************************
 *                                                                      *
 * PageUp - Scroll up a page                                            *
 *                                                                      *
 ************************************************************************/
/* ARGSUSED */
static void
PageUp(
Widget wid,
XEvent *event,
String *params,
Cardinal *num_params )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) wid ;
    int value ;

    if (sw->swindow.vScrollBar)
        value = scw_bounded_int((long long)sw->swindow.vOrigin -
            (long long)(sw->swindow.vScrollBar)->scrollBar.page_increment);
    else {
        if (sw->swindow.WorkWindow)
            value = scw_bounded_int((long long)sw->swindow.vOrigin -
            (long long)sw->swindow.WorkWindow->core.height);
        else
            return;
    }

    MoveWindow (sw, MAX(value, sw->swindow.vmin), XmVERTICAL);
}


/************************************************************************
 *                                                                      *
 * PageDown - Scroll Down a page                                        *
 *                                                                      *
 ************************************************************************/
/* ARGSUSED */
static void
PageDown(
Widget wid,
XEvent *event,
String *params,
Cardinal *num_params )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) wid ;
    int value ;

    if (sw->swindow.vScrollBar)
        value = scw_bounded_int((long long)sw->swindow.vOrigin +
            (long long)(sw->swindow.vScrollBar)->scrollBar.page_increment);
    else {
        if (sw->swindow.WorkWindow)
            value = scw_bounded_int((long long)sw->swindow.vOrigin +
            (long long)sw->swindow.WorkWindow->core.height);
        else
            return;
    }

    MoveWindow (sw, MIN(value, (sw->swindow.vmax - sw->swindow.vExtent)),
        XmVERTICAL);

}


/************************************************************************
 *									*
 *  ClassPartInitialize - Set up the fast subclassing.			*
 *									*
 ************************************************************************/
static void
ClassPartInitialize(
WidgetClass wc )
{
    XmScrolledWindowWidgetClass swc = (XmScrolledWindowWidgetClass) wc;
    XmScrolledWindowWidgetClass super =
        (XmScrolledWindowWidgetClass) wc->core_class.superclass;
    XmScrolledWindowClassExt         *wcePtr, *scePtr;

    /* Inheritance of the auto drag drop site rectangles */

    wcePtr = _XmGetScrolledWindowClassExtPtr(swc, NULLQUARK);

    if (((WidgetClass)swc != xmScrolledWindowWidgetClass) && (*wcePtr))
    {

        scePtr = _XmGetScrolledWindowClassExtPtr(super, NULLQUARK);

        if ((*wcePtr)->get_hor_rects == XmInheritGetAutoDragRectsProc)
            (*wcePtr)->get_hor_rects = (*scePtr)->get_hor_rects;

        if ((*wcePtr)->get_vert_rects == XmInheritGetAutoDragRectsProc)
            (*wcePtr)->get_vert_rects = (*scePtr)->get_vert_rects;

    }

    if (!wheel_translations)
        wheel_translations = XtParseTranslationTable(
            "<Btn4Down>,<Btn4Up>: ScrolledWindowWheel()\n"
            "<Btn5Down>,<Btn5Up>: ScrolledWindowWheel()\n"
            /* Xt names only buttons 1..5. The generic fallback admits 6/7
             * in the action and leaves all other buttons untouched. */
            "<BtnDown>,<BtnUp>: ScrolledWindowWheel()");

    _XmFastSubclassInit (wc, XmSCROLLED_WINDOW_BIT);

    /* Install the scrollFrame trait for all subclasses as well. */
    XmeTraitSet((XtPointer)wc, XmQTscrollFrame, (XtPointer)&scrolledWindowSFT);
}


/************************************************************************
 *									*
 *  Initialize								*
 *									*
 ************************************************************************/
/* ARGSUSED */
static void
Initialize(
Widget rw,
Widget nw,
ArgList args,
Cardinal *num_args )
{
    XmScrolledWindowWidget request = (XmScrolledWindowWidget) rw ;
    XmScrolledWindowWidget new_w = (XmScrolledWindowWidget) nw ;
    Cardinal n;
    Arg loc_args[5] ;

    /****************
     *
     *  Check validity
     *
     ****************/

    if(!XmRepTypeValidValue( XmRID_SCROLLING_POLICY,
        new_w->swindow.ScrollPolicy, (Widget) new_w)    )
    {
        new_w->swindow.ScrollPolicy = XmAPPLICATION_DEFINED;
    }

    /* VisualPolicy has already been set using ScrollPolicy in the
       default proc, check that no one changed it */
    if(!XmRepTypeValidValue( XmRID_VISUAL_POLICY,
        new_w->swindow.VisualPolicy, (Widget) new_w)    )
    {
        if (new_w->swindow.ScrollPolicy == XmAUTOMATIC)
            new_w->swindow.VisualPolicy = XmCONSTANT;
        else
            new_w->swindow.VisualPolicy = XmVARIABLE;
    }

    if ((new_w->swindow.ScrollPolicy == XmAPPLICATION_DEFINED) &&
        (new_w->swindow.VisualPolicy != XmVARIABLE))
    {
        XmeWarning( (Widget) new_w, SWMessage11);
        new_w->swindow.VisualPolicy = XmVARIABLE;
    }

    /* force constant & automatic */
    if (new_w->swindow.ScrollPolicy == XmAUTOMATIC)
        new_w->swindow.VisualPolicy = XmCONSTANT;

    if (new_w->swindow.ScrollBarPolicy == (unsigned char)RESOURCE_DEFAULT)
    {
        if (new_w->swindow.ScrollPolicy == XmAUTOMATIC)
            new_w->swindow.ScrollBarPolicy = XmAS_NEEDED;
        else
            new_w->swindow.ScrollBarPolicy = XmSTATIC;
    }

    if(!XmRepTypeValidValue(XmRID_SCROLL_BAR_DISPLAY_POLICY,
        new_w->swindow.ScrollBarPolicy, (Widget) new_w) )
    {
        if (new_w->swindow.ScrollPolicy == XmAUTOMATIC)
            new_w->swindow.ScrollBarPolicy = XmAS_NEEDED;
        else
            new_w->swindow.ScrollBarPolicy = XmSTATIC;
    }

    if ((new_w->swindow.VisualPolicy == XmVARIABLE) &&
        (request->swindow.ScrollBarPolicy == XmAS_NEEDED))
    {
        XmeWarning( (Widget) new_w, SWMessage8);
        new_w->swindow.ScrollBarPolicy = XmSTATIC;
    }

    if(!XmRepTypeValidValue( XmRID_SCROLL_BAR_PLACEMENT,
        new_w->swindow.Placement, (Widget) new_w)    )
    {
        new_w->swindow.Placement = XmBOTTOM_RIGHT;
    }

    if (new_w->swindow.pad == (Dimension)RESOURCE_DEFAULT)
        new_w->swindow.pad = DEFAULT_SPACING;

    if (request->manager.shadow_thickness == (Dimension)RESOURCE_DEFAULT)
    {
        if (new_w->swindow.ScrollPolicy == XmAUTOMATIC)
        {
            new_w->manager.shadow_thickness = 2;
        }
        else
        {
            new_w->manager.shadow_thickness = 0;
        }
    }

    /****************
     *
     * Init internal fields now
     *
     ****************/

    new_w->swindow.FromResize = FALSE;
    new_w->swindow.wheel_action_hook = NULL;
    new_w->swindow.wheel_window = None;
    new_w->swindow.wheel_button = 0;
    new_w->swindow.wheel_claimed = False;

    /* the mins actually never change, the others, max, extent, etc,
       get update the first time the SW is resized */
    new_w->swindow.hmin = 0 ;
    new_w->swindow.vmin = 0 ;

    /****************
     *
     * We will set the X and Y offsets to the pad values. That lets us use
     * the four variables as a "margin" to the user, but MainWindow can still
     * dink around with them if it wants.
     *
     ****************/
    new_w->swindow.XOffset = new_w->swindow.WidthPad;
    new_w->swindow.YOffset = new_w->swindow.HeightPad;

    /* these fields are used to find out if the object need
       to be reposition according to the scrollbars minima. */
    /* that happens the first time and
       when the scrollbars disappears too */
    new_w->swindow.sw_prev_x = MAXPOS;
    new_w->swindow.sw_prev_y = MAXPOS;

    /****************
     *
     * Add our class translation table
     *
     ****************/
    XtAugmentTranslations((Widget) new_w, (XtTranslations)
        ((XmManagerClassRec *)XtClass(new_w))->
        manager_class.translations);

    /***********************
      Initialize the auto_drag timer */

    new_w->swindow.auto_drag_timer = 0 ;

    /***********************
      Initialize the auto_drag rectangles */

    if (new_w->swindow.auto_drag_model == XmAUTO_DRAG_ENABLED)
    {
        new_w->swindow.auto_drag_rects = XtCalloc(1, sizeof(AutoDragRectsRec));
        if (new_w->swindow.auto_drag_rects == NULL)
            new_w->swindow.auto_drag_model = XmAUTO_DRAG_DISABLED;
    }
    else
        new_w->swindow.auto_drag_rects = NULL;

    /***********************
      Initialize the scroll_frame flag */

    new_w->swindow.scroll_frame_inited = False;
    new_w->swindow.scale_default_width = (request->core.width == 0);
    new_w->swindow.scale_default_height = (request->core.height == 0);
    new_w->swindow.scale_last_width =
        _XmDpiDefaultDimension((Widget)new_w, DEFAULT_SIZE);
    new_w->swindow.scale_last_height =
        _XmDpiDefaultDimension((Widget)new_w, DEFAULT_SIZE);
    (void)_XmRegisterScaleChange((Widget)new_w, ScaleChanged, NULL);

    /****************
     *
     * APPLICATION_DEFINED : we're almost done.
     *
     ****************/
    if (new_w->swindow.ScrollPolicy == XmAPPLICATION_DEFINED)
    {
        Dimension future_width, future_height ;   /* without kids */

        new_w->swindow.InInit = False;

        /* Need to default AreaWidth&Height to something that makes
           sense, since they might be used in Redisplay before layout
           if no kid is present in the SW.
           They will be changed if the SW gets a child.
           If the SW doesn't get a child, its size will be DEFAULT_SIZE if
           it hasn't one already (if it is null). */

        if (new_w->core.width == 0)
            future_width = _XmDpiDefaultDimension((Widget)new_w,
                                                   DEFAULT_SIZE);
        else future_width = new_w->core.width ;
        if (new_w->core.height == 0)
            future_height = _XmDpiDefaultDimension((Widget)new_w,
                                                    DEFAULT_SIZE);
        else future_height = new_w->core.height ;

        if (future_width > new_w->manager.shadow_thickness*2)
            new_w->swindow.AreaWidth = future_width
                - (new_w->manager.shadow_thickness * 2);
        else
            new_w->swindow.AreaWidth = 2 ;

        if (future_height > new_w->manager.shadow_thickness*2)
            new_w->swindow.AreaHeight = future_height
                - (new_w->manager.shadow_thickness * 2);
        else
            new_w->swindow.AreaHeight = 2 ;

        /* Register wheel fallback handlers for APPLICATION_DEFINED scrolled
           windows as well so custom work areas (DrawingArea, TermView, etc.)
           scroll their managed vertical/horizontal ScrollBar under the cursor
           without initializing the AUTOMATIC scrollFrame trait. */
        XtAddCallback(XtHooksOfDisplay(XtDisplay(nw)), XtNcreateHook,
                      WheelChildCreated, nw);
        XtAugmentTranslations(nw, wheel_translations);
        XtInsertEventHandler(nw, ButtonPressMask, False, WheelPrepare, NULL, XtListHead);
        XtInsertEventHandler(nw, ButtonReleaseMask, False, WheelReleaseEH, NULL, XtListTail);
        new_w->swindow.wheel_action_hook = XtAppAddActionHook(
            XtWidgetToApplicationContext(nw), WheelActionHook, nw);

        /* In app defined, we do not initialize the scrollframe,
           so that List and Text could check that it
           hasn't been done yet and do it */

        return;
    }

    /***************--------------------------***********************
     *
     * Else we're in AUTOMATIC, and we are about to create private
     *  children, so set up a flag for use in InsertChild
     *
     *****************/

    XtAddCallback(XtHooksOfDisplay(XtDisplay(nw)), XtNcreateHook,
                  WheelChildCreated, nw);
    XtAugmentTranslations(nw, wheel_translations);
    XtInsertEventHandler(nw, ButtonPressMask, False, WheelPrepare, NULL, XtListHead);
    XtInsertEventHandler(nw, ButtonReleaseMask, False, WheelReleaseEH, NULL, XtListTail);
    new_w->swindow.wheel_action_hook = XtAppAddActionHook(
        XtWidgetToApplicationContext(nw), WheelActionHook, nw);
    new_w->swindow.InInit = True;

    /* Default dimension here, not in ChangeManaged because
       auto mode isn't based on children size */
    if (new_w->core.width == 0)
        new_w->core.width = _XmDpiDefaultDimension((Widget)new_w,
                                                    DEFAULT_SIZE);
    if (new_w->core.height == 0)
        new_w->core.height = _XmDpiDefaultDimension((Widget)new_w,
                                                     DEFAULT_SIZE);
    new_w->swindow.scale_last_width = new_w->core.width;
    new_w->swindow.scale_last_height = new_w->core.height;

    /* default Area fields too, see above comments */
    if (new_w->core.width > new_w->manager.shadow_thickness*2)
        new_w->swindow.AreaWidth = new_w->core.width
            - (new_w->manager.shadow_thickness * 2);
    else
        new_w->swindow.AreaWidth = 2 ;

    if (new_w->core.height > new_w->manager.shadow_thickness*2)
        new_w->swindow.AreaHeight = new_w->core.height
            - (new_w->manager.shadow_thickness * 2);
    else
        new_w->swindow.AreaHeight = 2 ;

    /****************
     *
     * create a clip window.
     *
     ****************/

    n = 0 ;
    XtSetArg (loc_args[n], XmNscrolledWindowChildType, XmCLIP_WINDOW); n++ ;
    /* give an initial size to the clipwindow, since when layoutDirection
       is reversed, the clipwindow size is used from ConstraintInitialize
       (before the first layout, which resizes the clipwindow) */
    XtSetArg (loc_args[n], XmNwidth, new_w->swindow.AreaWidth); n++ ;
    XtSetArg (loc_args[n], XmNheight, new_w->swindow.AreaHeight); n++ ;
    new_w->swindow.ClipWindow = (XmDrawingAreaWidget)
        XtCreateManagedWidget("ClipWindow", xmClipWindowWidgetClass,
        (Widget) new_w, loc_args, n);

    /***********************
      Initialize the scrollFrame with move callback for Automatic */

    if (new_w->swindow.ClipWindow != NULL)
    {
        XmScrollFrameTrait scroll_frame = (XmScrollFrameTrait)
            XmeTraitGet((XtPointer) XtClass(nw), XmQTscrollFrame);
        if (scroll_frame != NULL && scroll_frame->init != NULL)
            scroll_frame->init(nw, SliderMove,
                               (Widget) new_w->swindow.ClipWindow);
    }

    /****************
     *
     *  create the scroll bars.
     *  location and size don't matter right now -
     *  we'll figure them out for real at changemanaged time.
     *
     *  The trait AddNavigator method will be set up in
     *  InsertChild so that APP_DEFINED (ScrolledList, Text, etc)
     *  get it for their scrollbars as well.
     *
     ****************/

    /**********************
     * vertical scrollbar */

    n = 0 ;
    XtSetArg (loc_args[n], XmNorientation, XmVERTICAL); n++;
    new_w->swindow.vScrollBar = (XmScrollBarWidget)
        XtCreateManagedWidget("VertScrollBar", xmScrollBarWidgetClass,
        (Widget) new_w, loc_args, n);

    /************************
     * horizontal scrollbar */

    n = 0 ;
    XtSetArg (loc_args[n], XmNorientation, XmHORIZONTAL); n++;
    new_w->swindow.hScrollBar = (XmScrollBarWidget)
        XtCreateManagedWidget("HorScrollBar", xmScrollBarWidgetClass,
        (Widget) new_w, loc_args, n);

    /* could set childType for the scrollbar here too, but it's more
       convenient to do that in InsertChild, since app defined scrollbar
       are only available down there */

    /* turn off the InsertChild flag */
    new_w->swindow.InInit = FALSE;
}

static void
ScaleChanged(Widget widget, double old_scale, double new_scale,
             XtPointer closure)
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget)widget;
    Dimension width = sw->core.width;
    Dimension height = sw->core.height;
    Boolean changed = False;
    (void)closure;

    if (sw->swindow.scale_default_width) {
        if (sw->core.width != sw->swindow.scale_last_width)
            sw->swindow.scale_default_width = False;
        else {
            width = _XmDpiScaleDimension(new_scale, DEFAULT_SIZE);
            sw->swindow.scale_last_width = width;
            changed = True;
        }
    }
    if (sw->swindow.scale_default_height) {
        if (sw->core.height != sw->swindow.scale_last_height)
            sw->swindow.scale_default_height = False;
        else {
            height = _XmDpiScaleDimension(new_scale, DEFAULT_SIZE);
            sw->swindow.scale_last_height = height;
            changed = True;
        }
    }
    (void)old_scale;
    if (!changed || !XtIsRealized(widget))
        return;
    /* A DPI default is a preferred size, not permission to bypass the
     * parent's attachments or fixed allocation. Negotiate the new geometry;
     * Resize recomputes the viewport only for an accepted allocation. */
    {
        Dimension reply_width, reply_height;
        XtGeometryResult result = XtMakeResizeRequest(widget, width, height,
                                                      &reply_width, &reply_height);
        if (result == XtGeometryAlmost)
            (void)XtMakeResizeRequest(widget, reply_width, reply_height,
                                      NULL, NULL);
    }
    if (sw->swindow.scale_default_width)
        sw->swindow.scale_last_width = sw->core.width;
    if (sw->swindow.scale_default_height)
        sw->swindow.scale_last_height = sw->core.height;
}


/************************************************************************
 *									*
 *  Redisplay - General redisplay function called on exposure events.	*
 *									*
 ************************************************************************/
static void
Redisplay(
Widget wid,
XEvent *event,
Region region )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) wid ;
    Dimension st, bw;

    if (!XtIsRealized (wid)) return ;             /* get rid of that when GM redone*/

    st = sw->manager.shadow_thickness;
    if (_XmAppearanceConnectedScrolledWindow(wid)) {
        Widget hbar=(Widget)sw->swindow.hScrollBar, vbar=(Widget)sw->swindow.vScrollBar;
        Boolean visible_h=hbar && XtIsManaged(hbar) && hbar->core.x < sw->core.width && hbar->core.y < sw->core.height;
        Boolean visible_v=vbar && XtIsManaged(vbar) && vbar->core.x < sw->core.width && vbar->core.y < sw->core.height;
        if (visible_h && visible_v && sw->swindow.WorkWindow) {
            XGCValues values;
            GC gc;
            values.foreground = sw->swindow.WorkWindow->core.background_pixel;
            gc = XCreateGC(XtDisplay(wid), XtWindow(wid), GCForeground, &values);
            if (gc) {
                XFillRectangle(XtDisplay(wid), XtWindow(wid), gc,
                    vbar->core.x, hbar->core.y, vbar->core.width, hbar->core.height);
                XFreeGC(XtDisplay(wid), gc);
            }
        }
        if (visible_h || visible_v || sw->swindow.ScrollBarPolicy == XmSTATIC)
            _XmAppearanceDrawFrameRegion(wid, sw->swindow.XOffset, sw->swindow.YOffset,
                (int)sw->core.width-sw->swindow.XOffset-sw->swindow.WidthPad,
                (int)sw->core.height-sw->swindow.YOffset-sw->swindow.HeightPad,st);
        XmeRedisplayGadgets(wid,event,region);
        return;
    }
    if (sw->swindow.ScrollPolicy == XmAUTOMATIC)
    {
        XmeDrawShadows (XtDisplay (sw), XtWindow (sw),
            sw -> manager.bottom_shadow_GC,
            sw -> manager.top_shadow_GC,
            sw->swindow.ClipWindow->core.x - st,
            sw->swindow.ClipWindow->core.y - st,
            sw -> swindow.AreaWidth + (st * 2),
            sw -> swindow.AreaHeight + (st * 2),
            sw->manager.shadow_thickness,
            XmSHADOW_OUT);
    }
    else
    {
        if (sw->swindow.WorkWindow)
        {
            bw = sw->swindow.WorkWindow->core.border_width;
            XmeDrawShadows (XtDisplay (sw), XtWindow (sw),
                sw -> manager.bottom_shadow_GC,
                sw -> manager.top_shadow_GC,
                sw->swindow.WorkWindow->core.x - st,
                sw->swindow.WorkWindow->core.y - st,
                sw -> swindow.AreaWidth + ((bw + st) * 2),
                sw -> swindow.AreaHeight + ((bw + st) * 2),
                sw->manager.shadow_thickness,
                XmSHADOW_OUT);
        }
        else
            XmeDrawShadows (XtDisplay (sw), XtWindow (sw),
                sw -> manager.bottom_shadow_GC,
                sw -> manager.top_shadow_GC,
                0, 0,
                sw -> swindow.AreaWidth + (st * 2),
                sw -> swindow.AreaHeight + (st * 2),
                sw->manager.shadow_thickness,
                XmSHADOW_OUT);
    }

    XmeRedisplayGadgets(wid, event, region);

}


/************************************************************************
 *									*
 *  InsertChild: set internal pointers					*
 *									*
 ************************************************************************/
static void
InsertChild(
Widget w )
{

    XmManagerWidgetClass superclass =
        (XmManagerWidgetClass) xmManagerWidgetClass;
    XmScrolledWindowWidget   sw = (XmScrolledWindowWidget)w->core.parent ;
    XmScrolledWindowConstraint swc = GetSWConstraint(w);
    Arg args[5] ;
    Cardinal n ;
    XtWidgetProc insert_child;

    if (!XtIsRectObj(w)) return;

    _XmProcessLock();
    insert_child = superclass->composite_class.insert_child;
    _XmProcessUnlock();

    /****************
     * Manage the child type defaulting first -
     * for auto created children (clip/scrollbars/sep) as well
     *
     ****************/
    if (swc->child_type == (unsigned char) RESOURCE_DEFAULT)
    {

        if (XmIsScrollBar(w))
        {
            if (((XmScrollBarWidget) w)->scrollBar.orientation
                == XmHORIZONTAL)
            {
                swc->child_type = XmHOR_SCROLLBAR ;
            }
            else
            {
                swc->child_type = XmVERT_SCROLLBAR ;
            }
        }
        else
        {
            swc->child_type = XmWORK_AREA ;
        }
    }

    if ((swc->child_type == XmHOR_SCROLLBAR) ||
        (swc->child_type == XmVERT_SCROLLBAR))
    {
        /************************/
        /* Deal with the Scrollbar auto drag drop site register here, */
        /* create the dropsite only if resource says so */
        /* The model is: the scrollbars are used as drop site,
           with 2 rectangles around the workarea, defined
           upon resize using XmDropSiteUpdate in UpdateAutoDrag */

        /* this is done for both AUTO and APP_DEFINED scrollbars */

        if (sw->swindow.auto_drag_model == XmAUTO_DRAG_ENABLED)
        {
            n = 0 ;
            XtSetArg(args[n], XmNdropProc, HandleDrop); n++ ;
            XtSetArg(args[n], XmNdragProc, HandleDrag); n++ ;
            /* Scroll-only sites consume no data. Widget pointers are not X atoms. */
            XtSetArg(args[n], XmNnumImportTargets, 0); n++ ;
            XtSetArg(args[n], XmNimportTargets, NULL); n++ ;
            XmDropSiteRegister(w, args, n);
        }
    }

    /************************
      Do the navigator association now.
      ************************/
    if (swc->child_type == XmHOR_SCROLLBAR)
        ((XmScrollFrameTrait)
        XmeTraitGet((XtPointer) XtClass((Widget)(sw)), XmQTscrollFrame))->
        addNavigator((Widget)sw, w, NavigDimensionX);
    else
    if (swc->child_type == XmVERT_SCROLLBAR)
        ((XmScrollFrameTrait)
        XmeTraitGet((XtPointer) XtClass((Widget)(sw)), XmQTscrollFrame))->
        addNavigator((Widget)sw, w, NavigDimensionY);

    /************************
      Check if auto created child (Clipwindow, Scrollbars)
       if yes, insert using superclass method */
    if (sw->swindow.InInit)
    {
        (*insert_child)(w);
        AttachWheelHandlersRecursive(w, (Widget)sw);
    }
    else
    {

        /****************
         *
         * APP_DEFINED, handle scrollbars case, set the workwindow if not
         *         already set.
         *
         ****************/

        if (sw->swindow.ScrollPolicy == XmAPPLICATION_DEFINED)
        {

            if (swc->child_type == XmHOR_SCROLLBAR)
                sw->swindow.hScrollBar = (XmScrollBarWidget) w;
            else
            if (swc->child_type == XmVERT_SCROLLBAR)
                sw->swindow.vScrollBar = (XmScrollBarWidget) w;
            else
            if (swc->child_type == XmWORK_AREA)
            {
                if (!sw->swindow.WorkWindow) sw->swindow.WorkWindow = w;
            }
        }

        /****************
         *
         *  AUTOMATIC: set the workwindow and reparent it to the clipwindow .
         *
         ****************/
        else
        {
            /* maintain the old workwindow semantics */
            if (swc->child_type == XmWORK_AREA) sw->swindow.WorkWindow = w;

            /* reparent all the clipped type children */
            if ((swc->child_type == XmWORK_AREA) ||
                (swc->child_type == XmSCROLL_HOR) ||
                (swc->child_type == XmSCROLL_VERT) ||
                (swc->child_type == XmNO_SCROLL))
            {
                w->core.parent = (Widget )sw->swindow.ClipWindow;
            }
        }

        /* call insert child now. For the reparented workarea, that will
           insert it in the clipwindow child list */

        (*insert_child)(w);
        AttachWheelHandlersRecursive(w, (Widget)sw);

        /* Widgets already there might still be hanging around,
           it is the responsability of the application to destroy
           or unmanage or unmap them */
    }

}


/************************************************************************
 *									*
 *  DeleteChild: reset internal pointers to NULL			*
 *									*
 ************************************************************************/
static void
DeleteChild(
Widget child )
{
    Widget swWid = XtParent(child);
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) swWid;
    XtWidgetProc      delete_child;

    if (child == sw->swindow.WorkWindow)
        sw->swindow.WorkWindow = NULL;
    /* Retire a pending or active auto-drag callback before releasing either
       scrollbar.  The callback may be in a reentrant value notification. */
    if (child == (Widget) sw->swindow.hScrollBar ||
        child == (Widget) sw->swindow.vScrollBar)
        CancelAutoDrag(sw);
    if (child == (Widget) sw->swindow.hScrollBar)
        sw->swindow.hScrollBar = NULL;
    if (child == (Widget) sw->swindow.vScrollBar)
        sw->swindow.vScrollBar = NULL;

    /* Clean up the Navigator.  Metro Link fix, suggested by
     * Kevin B. Hendricks of Java-Linux project. */
    if (XmeTraitGet((XtPointer) XtClass(child), XmQTnavigator) != NULL)
      RemoveNavigator(swWid, child);

    _XmProcessLock();
    delete_child =
        ((CompositeWidgetClass)xmScrolledWindowClassRec.core_class.superclass)
        ->composite_class.delete_child;
    _XmProcessUnlock();
    (*delete_child)(child);
}


/************************************************************************
 *									*
 * ComputeLocations - position the scrollbars and the workarea		*
 *       using the scrollbar placement resource				*
 *	Used in both Variable and Constant layout			*
 *									*
 ************************************************************************/
/* Connected modern chrome shares a perimeter; no inset belongs between
 * the viewport and its navigators. This also applies to MainWindow offsets. */
static void
ConnectedGeometry(XmScrolledWindowWidget sw, Boolean horizontal, Boolean vertical,
    Position *x, Position *y, Position *hx, Position *hy, Position *vx, Position *vy,
    int *width, int *height)
{
    int left=sw->swindow.XOffset, top=sw->swindow.YOffset;
    int w=MAX(1,(int)sw->core.width-left-sw->swindow.WidthPad);
    int h=MAX(1,(int)sw->core.height-top-sw->swindow.HeightPad);
    int frame=MIN(sw->manager.shadow_thickness,MIN((w-1)/2,(h-1)/2));
    int vw=vertical ? sw->swindow.vScrollBar->core.width : 0;
    int hh=horizontal ? sw->swindow.hScrollBar->core.height : 0;
    Boolean on_left=sw->swindow.Placement==XmTOP_LEFT || sw->swindow.Placement==XmBOTTOM_LEFT;
    Boolean on_top=sw->swindow.Placement==XmTOP_LEFT || sw->swindow.Placement==XmTOP_RIGHT;
    *width=MAX(1,w-2*frame-vw); *height=MAX(1,h-2*frame-hh);
    *x=left+frame+(on_left?vw:0); *y=top+frame+(on_top?hh:0);
    *hx=*x; *hy=on_top?top+frame:*y+*height;
    *vx=on_left?left+frame:*x+*width; *vy=*y;
}

static void
ComputeLocations(
XmScrolledWindowWidget sw,
Dimension HSBht, Dimension VSBht,
Boolean HasHSB, Boolean HasVSB,
Position * newx, Position * newy,
Position * hsbX, Position * hsbY,
Position * vsbX, Position * vsbY)
{
    Dimension shad = sw->manager.shadow_thickness,
        pad = sw->swindow.pad,
        vsb_width, hsb_height;
    int vsb_pos, hsb_pos;

    vsb_width = (HasVSB) ? (sw->swindow.vScrollBar->core.width) : 0;

    hsb_height = (HasHSB) ? (sw->swindow.hScrollBar->core.height) : 0;

    /****************
     *
     * Initialize the placement variables - these are correct for
     * bottom-right placement of the scrollbars.
     *
     ****************/
    *newx = scw_bounded_position((long long)sw->swindow.XOffset + shad + HSBht);
    *newy = scw_bounded_position((long long)sw->swindow.YOffset + shad + VSBht);
    *hsbX = scw_bounded_position(sw->swindow.XOffset);
    *vsbY = scw_bounded_position(sw->swindow.YOffset);
    vsb_pos = (int) sw->core.width - (int) sw->swindow.WidthPad -
        (int) vsb_width;
    hsb_pos = (int) sw->core.height - (int) sw->swindow.HeightPad -
        (int) hsb_height;
    *vsbX = (HasVSB) ? scw_bounded_position((vsb_pos > 0) ? vsb_pos : 0) :
        scw_bounded_position(sw->core.width);
    *hsbY = (HasHSB) ? scw_bounded_position((hsb_pos > 0) ? hsb_pos : 0) :
        scw_bounded_position(sw->core.height);
    /****************
     *
     * Check out the scrollbar placement policy and hack the locations
     * accordingly.
     *
     ****************/
    switch (sw->swindow.Placement)
    {
        case XmTOP_LEFT:
            *newx = (HasVSB) ? scw_bounded_position((long long)vsb_width +
                sw->swindow.XOffset + pad + shad + HSBht)
                : scw_bounded_position((long long)sw->swindow.XOffset + shad + HSBht);

            *newy = (HasHSB) ? scw_bounded_position((long long)hsb_height +
                sw->swindow.YOffset + pad + shad + VSBht)
                : scw_bounded_position((long long)sw->swindow.YOffset + shad + VSBht);

            *hsbX = scw_bounded_position((long long)*newx - HSBht - shad);
            *hsbY = scw_bounded_position(sw->swindow.YOffset);
            *vsbX = scw_bounded_position(sw->swindow.XOffset);
            *vsbY = scw_bounded_position((long long)*newy - VSBht - shad);
            break;
        case XmTOP_RIGHT:
            *newy = (HasHSB) ? scw_bounded_position((long long)hsb_height +
                sw->swindow.YOffset + pad + shad + VSBht)
                : scw_bounded_position((long long)sw->swindow.YOffset + shad + VSBht);

            *vsbY = scw_bounded_position((long long)*newy - shad - VSBht);
            *hsbY = scw_bounded_position(sw->swindow.YOffset);
            break;
        case XmBOTTOM_LEFT:
            *newx = (HasVSB) ? scw_bounded_position((long long)vsb_width +
                sw->swindow.XOffset + pad + shad + HSBht)
                : scw_bounded_position((long long)sw->swindow.XOffset + shad + HSBht);
            *hsbX = scw_bounded_position((long long)*newx - HSBht - shad);
            *vsbX = scw_bounded_position(sw->swindow.XOffset);
            break;
        default:
            break;
    }
}


static void
CheckKids(
XmScrolledWindowWidget sw )
{

    /* do a sanity check */
    if( sw->swindow.WorkWindow != NULL &&
        sw->swindow.WorkWindow->core.being_destroyed )
    {
        sw->swindow.WorkWindow = NULL;
    }
    if( sw->swindow.hScrollBar != NULL &&
        sw->swindow.hScrollBar->core.being_destroyed )
    {
        sw->swindow.hScrollBar = NULL;
    }
    if( sw->swindow.vScrollBar != NULL &&
        sw->swindow.vScrollBar->core.being_destroyed )
    {
        sw->swindow.vScrollBar = NULL;
    }
}

/* Decorative insets cannot place a viewport outside a tiny allocation. */
static void
BoundViewport(XmScrolledWindowWidget sw, Position *x, Position *y,
              int *width, int *height)
{
    int max_x = (int)sw->core.width - 1;
    int max_y = (int)sw->core.height - 1;
    *x = scw_bounded_position(MAX(0, MIN((int)*x, MAX(0, max_x))));
    *y = scw_bounded_position(MAX(0, MIN((int)*y, MAX(0, max_y))));
    *width = MAX(1, MIN(*width, (int)sw->core.width - (int)*x));
    *height = MAX(1, MIN(*height, (int)sw->core.height - (int)*y));
}


/************************************************************************
 *									*
 * VariableLayout - Layout the workarea and the scrollbars for    	*
 *      APPLICATION_DEFINED. ScrolledWindow has a size already.    	*
 *   APP_DEFINED SW still use sw->swindow.WorkWindow			*
 ************************************************************************/
static void
VariableLayout(
XmScrolledWindowWidget sw )
{
    Position     newx, newy, vsbX, vsbY, hsbX, hsbY;
    Dimension HSBht = 0, VSBht = 0, VSBwidth = 0, HSBheight = 0;
    int MyWidth, MyHeight, childWidth, childHeight;
    Dimension shad = sw->manager.shadow_thickness,
        pad = sw->swindow.pad, bw;
    int tmp;
    Boolean HasHSB, HasVSB, HSBTrav = True, VSBTrav = True;
    XtWidgetGeometry  desired, preferred;

    CheckKids(sw);

    /* no Workwindow, make scrollbars invisible --
       Doesn't seem right to do that given app_defined policy... */
    if (!ExistManaged(sw->swindow.WorkWindow))
    {
        if (sw->swindow.vScrollBar)
            XmeConfigureObject((Widget) sw->swindow.vScrollBar,
                sw->core.width, 0,
                (sw->swindow.vScrollBar)->core.width,
                (sw->swindow.vScrollBar)->core.height,
                (sw->swindow.vScrollBar)->core.border_width);

        if (sw->swindow.hScrollBar)
            XmeConfigureObject((Widget) sw->swindow.hScrollBar,
                0, sw->core.height,
                (sw->swindow.hScrollBar)->core.width,
                (sw->swindow.hScrollBar)->core.height,
                (sw->swindow.hScrollBar)->core.border_width);
        return;
    }

    bw = sw->swindow.WorkWindow->core.border_width ;

    /* Compute the available size after a subclass, like mainwindow,
       has taken its share of layout. */

    /* worry about going negative */
    tmp = (int) sw->core.width - sw->swindow.XOffset - sw->swindow.WidthPad;
    if (tmp <= 0)
        MyWidth = 1;
    else
        MyWidth = (Dimension )tmp;
    tmp = (int) sw->core.height - sw->swindow.YOffset - sw->swindow.HeightPad;
    if (tmp <= 0)
        MyHeight = 1;
    else
        MyHeight = (Dimension )tmp;

    /* CR 5319 begin */
    if (sw->core.width > sw->swindow.WidthPad + shad*2)
        sw->swindow.AreaWidth = sw->core.width - sw->swindow.WidthPad
            - ((shad * 2) );
    else
        sw->swindow.AreaWidth = 0;
    if (sw->core.height > sw->swindow.HeightPad + shad*2)
        sw->swindow.AreaHeight = sw->core.height - sw->swindow.HeightPad
            - ((shad * 2) );
    else
        sw->swindow.AreaHeight = 0;
    /* CR 5319 end */

    tmp = (int) MyWidth - (((int )shad+(int )bw) * 2);
    if (tmp <= 0)
        childWidth = 1;
    else
        childWidth = (Dimension )tmp;

    tmp = (int )MyHeight - (((int )shad+(int )bw) * 2);
    if (tmp <= 0)
        childHeight = 1;
    else
        childHeight = (Dimension )tmp;

    /****************
     *
     * OK, we just figured out the maximum size for the child (with no
     * scrollbars (it's in childWidth, childHeight). Now query the
     * kid geometry - tell him that we are going to resize him to childWidth,
     * childHeight and give him a chance to muck with the scrollbars or whatever.
     * Then, we re-layout according to the current scrollbar config.
     *
     ****************/

    desired.x = shad + sw->swindow.XOffset;
    desired.y = shad + sw->swindow.YOffset;
    desired.border_width = bw;
    desired.height = childHeight;
    desired.width = childWidth;
    desired.request_mode = (CWWidth | CWHeight);

    /* child may manage or unmanage the scrollbars, set a flag up
       and check for it in ChangeManaged */
    sw->swindow.FromResize = TRUE;

    XtQueryGeometry(sw->swindow.WorkWindow, &desired, &preferred);

    sw->swindow.FromResize = FALSE;

    bw = preferred.border_width;

    HasHSB = ExistManaged((Widget) sw->swindow.hScrollBar);
    HasVSB = ExistManaged((Widget) sw->swindow.vScrollBar);

    if (HasHSB)
    {
        HSBht = sw->swindow.hScrollBar->primitive.highlight_thickness ;
        HSBTrav = sw->swindow.hScrollBar->primitive.traversal_on ;
        HSBheight = sw->swindow.hScrollBar->core.height ;
    }

    if (HasVSB)
    {
        VSBht = sw->swindow.vScrollBar->primitive.highlight_thickness ;
        VSBTrav = sw->swindow.vScrollBar->primitive.traversal_on ;
        VSBwidth = sw->swindow.vScrollBar->core.width ;
    }

    /****************
     *
     * Here's a cool undocumented feature. If the scrollbar is not
     * traversable,but has a highlight thickness, we assume it's something
     * that wants to draw the highlight around the workwindow, and wants to
     * have the scrollbars line up properly. Something like Scrolled Text,
     * for instance :-)
     *
     ****************/
    if (ExistManaged(sw->swindow.WorkWindow) &&
        XmIsPrimitive(sw->swindow.WorkWindow))
    {
        if (HSBht && !HSBTrav) HSBht = 0;
        if (VSBht && !VSBTrav) VSBht = 0;
    }

    /* At tiny automatic allocations, a full navigator thickness can consume
     * the entire cross-axis. Suppress only the optional bar that cannot fit;
     * policy is reevaluated on every layout so normal growth restores it. */
    if (HasHSB && sw->swindow.hScrollBar->core.height &&
        MyHeight <= (int)sw->swindow.hScrollBar->core.height +
            2 * (int)HSBht + SB_BORDER_WIDTH +
            2 * ((int)VSBht + (int)shad +
                 (sw->swindow.WorkWindow ? (int)sw->swindow.WorkWindow->core.border_width : 0)) +
            (int)pad) {
        HasHSB = False;
        HSBht = 0;
    }
    if (HasVSB && sw->swindow.vScrollBar->core.width &&
        MyWidth <= (int)sw->swindow.vScrollBar->core.width +
            2 * (int)VSBht + SB_BORDER_WIDTH +
            2 * ((int)HSBht + (int)shad +
                 (sw->swindow.WorkWindow ? (int)sw->swindow.WorkWindow->core.border_width : 0)) +
            (int)pad) {
        HasVSB = False;
        VSBht = 0;
    }

    /****************
     *
     * Get the position for scrollbars and workarea
     *
     ****************/
    ComputeLocations(sw,
        HSBht, VSBht, HasHSB, HasVSB,
        &newx, &newy, &hsbX, &hsbY, &vsbX, &vsbY);

    /* reset the child sizes */

    childWidth = (HasVSB) ? MyWidth - (VSBwidth +
        (2 * VSBht) + SB_BORDER_WIDTH + ((HSBht + bw + shad)*2) + pad )
        : MyWidth - ((HSBht + shad+bw) * 2);

    childHeight = (HasHSB) ? MyHeight - (HSBheight +
        (2 * HSBht) + SB_BORDER_WIDTH + ((VSBht + shad + bw)*2) + pad )
        : MyHeight - ((VSBht + shad+bw) * 2);

    if (childWidth > MyWidth) childWidth = 2;
    if (childHeight > MyHeight) childHeight = 2;
    if (_XmAppearanceConnectedScrolledWindow((Widget)sw))
        ConnectedGeometry(sw,HasHSB,HasVSB,&newx,&newy,&hsbX,&hsbY,&vsbX,&vsbY,&childWidth,&childHeight);
    BoundViewport(sw, &newx, &newy, &childWidth, &childHeight);

    XmeConfigureObject(sw->swindow.WorkWindow, newx, newy,
        childWidth, childHeight, bw);

    /* not needed here, because never auto, but we leave it for now */
    if (sw->swindow.ClipWindow)
        XmeConfigureObject((Widget) sw->swindow.ClipWindow, newx,
            newy, childWidth, childHeight, 0);

    sw->swindow.AreaWidth = childWidth;
    sw->swindow.AreaHeight = childHeight;

    /* always forces one scrollbar dimension */
    sw->swindow.hsbWidth = childWidth  + ((HSBht + shad + bw) * 2);
    sw->swindow.vsbHeight = childHeight  + ((VSBht + shad + bw) * 2);

    if (_XmAppearanceConnectedScrolledWindow((Widget)sw)) {
        sw->swindow.hsbWidth = sw->swindow.AreaWidth;
        sw->swindow.vsbHeight = sw->swindow.AreaHeight;
    }
    if (HasVSB)
        XmeConfigureObject((Widget) sw->swindow.vScrollBar, vsbX, vsbY,
            VSBwidth, sw->swindow.vsbHeight,
            SB_BORDER_WIDTH);
    else if (ExistManaged((Widget)sw->swindow.vScrollBar))
        XmeConfigureObject((Widget)sw->swindow.vScrollBar,
            sw->core.width, 0, sw->swindow.vScrollBar->core.width,
            MAX(1, MyHeight), SB_BORDER_WIDTH);

    if (HasHSB)
        XmeConfigureObject((Widget) sw->swindow.hScrollBar, hsbX, hsbY,
            sw->swindow.hsbWidth, HSBheight,
            SB_BORDER_WIDTH);
    else if (ExistManaged((Widget)sw->swindow.hScrollBar))
        XmeConfigureObject((Widget)sw->swindow.hScrollBar,
            0, sw->core.height, MAX(1, MyWidth),
            sw->swindow.hScrollBar->core.height, SB_BORDER_WIDTH);

}


/************************************************************************
 *									*
 * ConstantLayout - Layout the scrolled window for AUTOMATIC		*
 *									*
 ************************************************************************/

static void
ConstantLayout(
XmScrolledWindowWidget sw )
{
    XmDrawingAreaWidget clip = (XmDrawingAreaWidget) sw->swindow.ClipWindow ;
    int i, hinc, hpage_inc, vinc, vpage_inc;
    Position newx, newy;
    Position hsbX, hsbY, vsbX, vsbY, clipX, clipY;
    int clipWidth, clipHeight;
    int MyWidth, MyHeight;
    Dimension  HSBht, VSBht,
        shad = sw->manager.shadow_thickness,
        pad = sw->swindow.pad;

    if (clip == NULL)
	return;
    Boolean HasHSB = False, HasVSB = False, HSBExists, VSBExists, no_scroll_present = False;
    XmScrolledWindowConstraint swc;
    Widget child ;
    XmNavigatorDataRec nav_data ;

    /* Compute the available size after a subclass, like mainwindow,
       has taken its share of layout. */

    MyWidth = (int)sw->core.width - (int)sw->swindow.XOffset -
              (int)sw->swindow.WidthPad;
    MyHeight = (int)sw->core.height - (int)sw->swindow.YOffset -
               (int)sw->swindow.HeightPad;

    HSBExists = ExistManaged((Widget) sw->swindow.hScrollBar);
    VSBExists = ExistManaged((Widget) sw->swindow.vScrollBar);

    /* If there's no kid to clip, keep the scrollbars invisible
       by moving them out of the frame */

    for (i = 0; (Cardinal)i < clip->composite.num_children; i++)
    {
        if (XtIsManaged(clip->composite.children[i])) break ;
    }

    /* ran thru the entire list: no managed child in the clipwindow */
    if ((Cardinal)i == clip->composite.num_children)
    {
        if (VSBExists)
        {
            XmeConfigureObject((Widget) sw->swindow.vScrollBar,
                sw->core.width,
                sw->swindow.vScrollBar->core.y,
                (sw->swindow.vScrollBar)->core.width,
                (sw->swindow.vScrollBar)->core.height,
                (sw->swindow.vScrollBar)->core.border_width);
            sw->swindow.vsbX = sw->swindow.vScrollBar->core.x;
        }
        if (HSBExists)
        {
            XmeConfigureObject((Widget) sw->swindow.hScrollBar,
                sw->swindow.hScrollBar->core.x,
                sw->core.height,
                (sw->swindow.hScrollBar)->core.width,
                (sw->swindow.hScrollBar)->core.height,
                (sw->swindow.hScrollBar)->core.border_width);
            sw->swindow.hsbY = sw->swindow.hScrollBar->core.y;
        }

        clipX = shad + sw->swindow.XOffset;
        clipY = shad + sw->swindow.YOffset;
        clipWidth = MyWidth - 2 * (int)shad;
        clipHeight = MyHeight - 2 * (int)shad;
        if (_XmAppearanceConnectedScrolledWindow((Widget)sw))
        ConnectedGeometry(sw,HasHSB,HasVSB,&clipX,&clipY,&hsbX,&hsbY,&vsbX,&vsbY,&clipWidth,&clipHeight);
    BoundViewport(sw, &clipX, &clipY, &clipWidth, &clipHeight);
        sw->swindow.AreaWidth = clipWidth;
        sw->swindow.AreaHeight = clipHeight;
        XmeConfigureObject((Widget)clip, clipX, clipY, clipWidth, clipHeight, 0);
        return;
    }

    {
        Boolean connected = _XmAppearanceConnectedScrolledWindow((Widget)sw);
        HSBht = (HSBExists && !connected) ?
            sw->swindow.hScrollBar->primitive.highlight_thickness : 0;
        VSBht = (VSBExists && !connected) ?
            sw->swindow.vScrollBar->primitive.highlight_thickness : 0;
    }

    /* At tiny automatic allocations, a full navigator thickness can consume
     * the entire cross-axis. Suppress only the optional bar that cannot fit;
     * policy is reevaluated on every layout so normal growth restores it. */
    if (HSBExists && sw->swindow.hScrollBar->core.height &&
        MyHeight <= (int)sw->swindow.hScrollBar->core.height +
            2 * (int)HSBht + SB_BORDER_WIDTH +
            2 * ((int)VSBht + (int)shad +
                 (sw->swindow.WorkWindow ? (int)sw->swindow.WorkWindow->core.border_width : 0)) +
            (int)pad) {
        HSBExists = False;
        HSBht = 0;
    }
    if (VSBExists && sw->swindow.vScrollBar->core.width &&
        MyWidth <= (int)sw->swindow.vScrollBar->core.width +
            2 * (int)VSBht + SB_BORDER_WIDTH +
            2 * ((int)HSBht + (int)shad +
                 (sw->swindow.WorkWindow ? (int)sw->swindow.WorkWindow->core.border_width : 0)) +
            (int)pad) {
        VSBExists = False;
        VSBht = 0;
    }

    /* find the new min x and y children orig position and the
       new max width and height (position+dimension) stuff as well */

    newx = MAXPOS;
    newy = MAXPOS;
    sw->swindow.hmax = 0;
    sw->swindow.vmax = 0;

    for (i = 0; (Cardinal)i < clip->composite.num_children; i++)
    {
        child = clip->composite.children[i];
        if (ExistManaged(child))
        {
            swc = GetSWConstraint(child);

            /* only regular work_area and scroll_vert kids
               count for the vmax calculation */
            if ((swc->child_type == XmWORK_AREA) ||
                (swc->child_type == XmSCROLL_VERT))
            {
                newy = MIN(newy, swc->orig_y);
                sw->swindow.vmax = MAX(sw->swindow.vmax,
                    swc->orig_y + child->core.height
                    + 2*child->core.border_width);
            }

            /* only regular work_area and scroll_hor kids
               count for the hmax calculation */
            if ((swc->child_type == XmWORK_AREA) ||
                (swc->child_type == XmSCROLL_HOR))
            {
                newx = MIN(newx, swc->orig_x);
                sw->swindow.hmax = MAX(sw->swindow.hmax,
                    swc->orig_x + child->core.width
                    + 2*child->core.border_width);
            }

            if (swc->child_type == XmNO_SCROLL)
                no_scroll_present = True ;
        }
    }

    /* here we have to have an additional check for the case
       there is no WORKAREA but only HOR or VERT SCROLL.
       We want to get a h/vmax not null in this case. */

    if (sw->swindow.hmax && !sw->swindow.vmax)
    {
        sw->swindow.vmax = MyHeight - (shad*2) ;
        newy = 0 ;
    }

    if (!sw->swindow.hmax && sw->swindow.vmax)
    {
        sw->swindow.hmax = MyWidth - (shad*2) ;
        newx = 0 ;
    }

    if (!sw->swindow.hmax && !sw->swindow.vmax)
    {
        /* check if there is only a NO_SCROLL... */
        if (no_scroll_present)
        {
            sw->swindow.vmax = MyHeight - (shad*2) ;
            sw->swindow.hmax = MyWidth - (shad*2) ;
            newx = 0 ;
            newy = 0 ;
        }
        else
        {
            return ;
        }
    }

    /****************
     *
     * Look at my size and set the clip dimensions accordingly. If the kid
     * fits easily into the space, and we can ditch the scrollbars, set
     * the clip dimension to the size of the window and flag the scrollbars
     * as false. If the kid won't fit in either direction, or if the
     * scrollbars are constantly in the way, set the clip dimensions to the
     * minimum area and flag both scrollbars as true. Otherwise, look at
     * the dimensions, and see if either one needs a scrollbar.
     *
     ****************/

    if (((MyHeight - (shad*2)) >= sw->swindow.vmax) &&
        ((MyWidth - (shad*2)) >= sw->swindow.hmax) &&
        (sw->swindow.ScrollBarPolicy == XmAS_NEEDED))
    {
        clipWidth = MyWidth - (shad * 2);
        clipHeight = MyHeight - (shad * 2);
        HasVSB = HasHSB = FALSE;
        /* no visible scrollbar anymore, move the objects to their
           origin */
        sw->swindow.sw_prev_x = MAXPOS ;
        sw->swindow.sw_prev_y = MAXPOS ;
    }
    else
    {
        clipHeight = (HSBExists) ?
            MyHeight - (sw->swindow.hScrollBar->core.height +
            SB_BORDER_WIDTH + ((HSBht + shad) * 2 + pad))
            : MyHeight - ((VSBht + shad) * 2 );
        clipWidth = (VSBExists) ?
            MyWidth - (sw->swindow.vScrollBar->core.width +
            SB_BORDER_WIDTH + ((VSBht + shad) * 2 + pad))
            : MyWidth - ((HSBht + shad) * 2 );

        if ((((MyHeight - (shad*2)) < sw->swindow.vmax) &&
            ((MyWidth - (shad*2)) < sw->swindow.hmax))  ||
            (sw->swindow.ScrollBarPolicy == XmSTATIC))
        {
            HasVSB = HasHSB = TRUE;
        }
        else
        {
            HasVSB = HasHSB = TRUE;
            /* Test the viewport that will actually remain after removing
             * this bar, including the recovered highlight inset. Comparing
             * against the two-bar viewport makes fill-to-viewport children
             * oscillate between the two layouts. */
            if ((sw->swindow.vmax <= clipHeight + VSBht) ||
                (!VSBExists))
            {
                clipWidth = MyWidth - ((HSBht + shad) * 2);
                clipHeight += VSBht;
                sw->swindow.sw_prev_y = MAXPOS ;
                HasVSB = FALSE;
            }
            if ((sw->swindow.hmax <= clipWidth + HSBht) ||
                (!HSBExists))
            {
                clipHeight = MyHeight - ((VSBht + shad) * 2);
                clipWidth += HSBht;
                sw->swindow.sw_prev_x = MAXPOS ;
                HasHSB = FALSE;
            }
        }
    }

    HasVSB = (HasVSB && VSBExists);
    HasHSB = (HasHSB && HSBExists);

    /* A navigator needs its full cross-axis thickness plus a positive
     * viewport. Hide optional chrome when that allocation cannot fit; do not
     * squeeze it over the content or beyond the parent's window. Reevaluate
     * from the requested policy on every layout so growth restores it. */
    {
        Boolean hadHSB = HasHSB, hadVSB = HasVSB;
        if (HasHSB && MyHeight <= (int)sw->swindow.hScrollBar->core.height +
                SB_BORDER_WIDTH + pad + 2 * (shad + VSBht))
            HasHSB = False;
        if (HasVSB && MyWidth <= (int)sw->swindow.vScrollBar->core.width +
                SB_BORDER_WIDTH + pad + 2 * (shad + HSBht))
            HasVSB = False;
        if (HasHSB != hadHSB || HasVSB != hadVSB) {
            HSBht = HasHSB ? HSBht : 0;
            VSBht = HasVSB ? VSBht : 0;
            clipWidth = MyWidth - 2 * (shad + HSBht) -
                (HasVSB ? sw->swindow.vScrollBar->core.width +
                 SB_BORDER_WIDTH + pad : 0);
            clipHeight = MyHeight - 2 * (shad + VSBht) -
                (HasHSB ? sw->swindow.hScrollBar->core.height +
                 SB_BORDER_WIDTH + pad : 0);
        }
    }

    /* Resolve the viewport before navigator extents. At undersized
     * allocations, decorative insets must yield to a positive bounded clip;
     * retaining the old two-pixel minimum placed it outside a one-pixel pane. */
    ComputeLocations(sw, HasHSB ? HSBht : 0, HasVSB ? VSBht : 0,
        HasHSB, HasVSB, &clipX, &clipY, &hsbX, &hsbY, &vsbX, &vsbY);
    if (_XmAppearanceConnectedScrolledWindow((Widget)sw))
        ConnectedGeometry(sw,HasHSB,HasVSB,&clipX,&clipY,&hsbX,&hsbY,&vsbX,&vsbY,&clipWidth,&clipHeight);
    BoundViewport(sw, &clipX, &clipY, &clipWidth, &clipHeight);

    /****************
     *
     * Now set characteristics for every navigators.
     *  we update the navigators even unmanaged, so that an application can
     *  unamanaged them and still use them as "movers".
     * If the new minimum position has changed (in either x or y direction)
     * we set the value to 0. otherwise, it stays what it was.
     *
     ****************/
    nav_data.valueMask = NavValue;

    /* slider size = extent */
    if ((sw->swindow.vmax - sw->swindow.vmin) < clipHeight)
        sw->swindow.vExtent = sw->swindow.vmax - sw->swindow.vmin;
    else
        sw->swindow.vExtent = clipHeight;

    /* always true the first time */
    if (newy != sw->swindow.sw_prev_y)
    {
        /* move all the navigators to 0,
           which doesn't mean move the scrolled object to 0,
           since they can have offset now */
        sw->swindow.vOrigin = 0;
        nav_data.value.y = sw->swindow.vOrigin ;
        nav_data.dimMask = NavigDimensionY ;
        _XmSFUpdateNavigatorsValue((Widget)sw, &nav_data, True);
        sw->swindow.sw_prev_y = newy ;
    }

    if (sw->swindow.vOrigin > (sw->swindow.vmax - sw->swindow.vExtent))
    {
        sw->swindow.vOrigin = sw->swindow.vmax - sw->swindow.vExtent;
        nav_data.value.y = sw->swindow.vOrigin ;
        nav_data.dimMask = NavigDimensionY;
        _XmSFUpdateNavigatorsValue((Widget)sw, &nav_data, True);
    }

    if ((vinc = (sw->swindow.vmax / 10)) < 1) vinc = 1;
    {
        int vrange = sw->swindow.vmax - sw->swindow.vExtent;
        int max_vinc = clipHeight / 12 > 18 ? clipHeight / 12 : 18;
        if (vrange > 0 && vrange / 6 < max_vinc)
            max_vinc = vrange / 6 > 1 ? vrange / 6 : 1;
        if (vinc > max_vinc) vinc = max_vinc;
    }
    if ((vpage_inc = (clipHeight - (clipHeight / 10))) < 1)
        vpage_inc = clipHeight;

    if ((sw->swindow.hmax - sw->swindow.hmin) < clipWidth)
        sw->swindow.hExtent = sw->swindow.hmax - sw->swindow.hmin;
    else
        sw->swindow.hExtent = clipWidth;

    if (newx != sw->swindow.sw_prev_x)
    {
        sw->swindow.hOrigin = 0;
        nav_data.value.x = sw->swindow.hOrigin ;
        nav_data.dimMask = NavigDimensionX ;
        _XmSFUpdateNavigatorsValue((Widget)sw, &nav_data, True);
        /* when reversed, the moving proc has to be called manually,
           for the reverse configure to happen. I might not get called
           by the navigator API when the value already matches */
        if (LayoutIsRtoLM((Widget)sw))
            SliderMove((Widget)sw->swindow.hScrollBar, clip, NULL);
        sw->swindow.sw_prev_x = newx ;
    }

    if (sw->swindow.hOrigin > (sw->swindow.hmax - sw->swindow.hExtent))
    {
        sw->swindow.hOrigin = sw->swindow.hmax - sw->swindow.hExtent;
        nav_data.value.x = sw->swindow.hOrigin ;
        nav_data.dimMask = NavigDimensionX ;
        _XmSFUpdateNavigatorsValue((Widget)sw, &nav_data, True);
    }

    if ((hinc = (sw->swindow.hmax / 10)) < 1) hinc = 1;
    {
        int hrange = sw->swindow.hmax - sw->swindow.hExtent;
        int max_hinc = clipWidth / 12 > 18 ? clipWidth / 12 : 18;
        if (hrange > 0 && hrange / 6 < max_hinc)
            max_hinc = hrange / 6 > 1 ? hrange / 6 : 1;
        if (hinc > max_hinc) hinc = max_hinc;
    }
    if ((hpage_inc = (clipWidth - (clipWidth / 10))) < 1)
        hpage_inc = clipWidth;

    nav_data.value.x = sw->swindow.hOrigin ;
    nav_data.value.y = sw->swindow.vOrigin ;
    nav_data.minimum.x = sw->swindow.hmin ;
    nav_data.minimum.y = sw->swindow.vmin ;
    nav_data.maximum.x = sw->swindow.hmax ;
    nav_data.maximum.y = sw->swindow.vmax ;
    nav_data.slider_size.x = sw->swindow.hExtent ;
    nav_data.slider_size.y = sw->swindow.vExtent ;
    nav_data.increment.x = hinc ;
    nav_data.increment.y = vinc ;
    nav_data.page_increment.x = hpage_inc ;
    nav_data.page_increment.y = vpage_inc ;

    nav_data.dimMask = NavigDimensionX|NavigDimensionY ;
    nav_data.valueMask = NavValue|NavMinimum|NavMaximum|
        NavSliderSize|NavIncrement|NavPageIncrement;

    _XmSFUpdateNavigatorsValue((Widget)sw, &nav_data, False);

    /****************
     *
     * Now the layout.
     *
     ****************/

    if (HasHSB)
        if (!HasVSB)
            sw->swindow.hsbWidth = MyWidth;
    else
        sw->swindow.hsbWidth = clipWidth  + ((HSBht + shad) * 2);
    else
        sw->swindow.hsbWidth = MyWidth;

    if (HasVSB)
        if (!HasHSB)
            sw->swindow.vsbHeight = MyHeight;
    else
        sw->swindow.vsbHeight = clipHeight  + ((VSBht + shad) * 2);
    else
        sw->swindow.vsbHeight = MyHeight;

    HSBht = (HasHSB)
        ? sw->swindow.hScrollBar->primitive.highlight_thickness : 0;

    VSBht = (HasVSB)
        ? sw->swindow.vScrollBar->primitive.highlight_thickness : 0;

    /****************
     *
     * Get the position for scrollbars and workarea
     *
     ****************/
    ComputeLocations(sw,
        HSBht, VSBht, HasHSB, HasVSB,
        &clipX, &clipY, &hsbX, &hsbY, &vsbX, &vsbY);
    if (_XmAppearanceConnectedScrolledWindow((Widget)sw))
        ConnectedGeometry(sw,HasHSB,HasVSB,&clipX,&clipY,&hsbX,&hsbY,&vsbX,&vsbY,&clipWidth,&clipHeight);
    BoundViewport(sw, &clipX, &clipY, &clipWidth, &clipHeight);

    /****************
     *
     * Finally - move the widgets.
     *
     ****************/
    XmeConfigureObject((Widget) sw->swindow.ClipWindow,
        clipX, clipY, clipWidth, clipHeight, 0);
    sw->swindow.AreaWidth = clipWidth;
    sw->swindow.AreaHeight = clipHeight;

    if (_XmAppearanceConnectedScrolledWindow((Widget)sw)) {
        sw->swindow.hsbWidth = sw->swindow.AreaWidth;
        sw->swindow.vsbHeight = sw->swindow.AreaHeight;
    }
    if (HasVSB)
        XmeConfigureObject( (Widget) sw->swindow.vScrollBar, vsbX, vsbY,
            sw->swindow.vScrollBar->core.width, sw->swindow.vsbHeight,
            SB_BORDER_WIDTH);
    else
    if (VSBExists)
    {
        XmeConfigureObject((Widget) sw->swindow.vScrollBar, sw->core.width,
            sw->swindow.YOffset, sw->swindow.vScrollBar->core.width,
            sw->swindow.vsbHeight, SB_BORDER_WIDTH);
        if (_XmFocusIsHere( (Widget) sw->swindow.vScrollBar))
            XmProcessTraversal( (Widget) sw, XmTRAVERSE_NEXT_TAB_GROUP);
    }

    if (HasHSB)
        XmeConfigureObject( (Widget) sw->swindow.hScrollBar, hsbX, hsbY,
            sw->swindow.hsbWidth,
            sw->swindow.hScrollBar->core.height, SB_BORDER_WIDTH);
    else
    if (HSBExists)
    {
        XmeConfigureObject( (Widget) sw->swindow.hScrollBar,
            sw->swindow.XOffset, sw->core.height, sw->swindow.hsbWidth,
            sw->swindow.hScrollBar->core.height, SB_BORDER_WIDTH);
        if (_XmFocusIsHere( (Widget) sw->swindow.hScrollBar))
            XmProcessTraversal( (Widget) sw, XmTRAVERSE_NEXT_TAB_GROUP);
    }

    if (VSBExists) sw->swindow.vsbX = sw->swindow.vScrollBar->core.x;
    if (HSBExists) sw->swindow.hsbY = sw->swindow.hScrollBar->core.y;
}


/************************************************************************
 *									*
 * HandleDrop:	does nothing special                    	        *
 *									*
 ************************************************************************/
/*ARGSUSED*/
static void
HandleDrop(
Widget    w,                                      /* unused */
XtPointer client_data,                            /* unused */
XtPointer call_data)
{
    XmDropProcCallback      DropProc;
    Widget          dc;
    Arg args[1] ;

    DropProc = (XmDropProcCallback)call_data;
    dc = DropProc->dragContext;
    XtSetArg(args[0], XmNtransferStatus, XmTRANSFER_FAILURE);
    XmDropTransferStart(dc, args, 1);
}


/*ARGSUSED*/
static void
TimerEvent(
XtPointer closure,
XtIntervalId *id)                                 /* unused */
{
    AutoDragClosure * auto_clos = (AutoDragClosure *) closure ;
    XmScrollBarWidget scrb;
    XmScrolledWindowWidget sw;
    unsigned char direction;
    Boolean hit = False ;
    int value ;
    XmNavigatorDataRec nav_data ;
    int repeat_delay = 100 ;

    (void)id;
    if (auto_clos == NULL)
        return;
    if (auto_clos->cancelled || auto_clos->owner == NULL ||
        ((Widget)auto_clos->owner)->core.being_destroyed) {
        ReleaseAutoDragClosure(auto_clos);
        return;
    }
    sw = (XmScrolledWindowWidget)auto_clos->owner;
    auto_clos->active = True;
    sw->swindow.auto_drag_timer = 0;
    scrb = (XmScrollBarWidget)auto_clos->widget;
    direction = auto_clos->direction;

    /* for now, I don't have the get_range for all navigators,
       so special case the scrollbar which I know */
    if (!XmIsScrollBar(auto_clos->widget)) {
        auto_clos->active = False;
        ReleaseAutoDragClosure(auto_clos);
        return;
    }

    /* use XmScrollBar: value, increment, maximum, slider_size, minimum */

    if (direction == FORWARD)
    {
        if ((scrb->scrollBar.value + scrb->scrollBar.increment) <=
            (scrb->scrollBar.maximum - scrb->scrollBar.slider_size))
            value = scrb->scrollBar.value + scrb->scrollBar.increment ;
        else
        {
            value = scrb->scrollBar.maximum - scrb->scrollBar.slider_size ;
            hit = True ;
        }
    }
    else
    {
        if ((scrb->scrollBar.value - scrb->scrollBar.increment) >=
            scrb->scrollBar.minimum)
            value = scrb->scrollBar.value - scrb->scrollBar.increment ;
        else
        {
            value = scrb->scrollBar.minimum ;
            hit = True ;
        }
    }

    nav_data.valueMask = NavValue ;

    /* possible value for direction: horizontal or vertical */
    if (scrb->scrollBar.orientation == XmHORIZONTAL)
    {
        nav_data.value.x = value ;
        nav_data.dimMask = NavigDimensionX ;
    }
    else
    {
        nav_data.value.y = value ;
        nav_data.dimMask = NavigDimensionY ;
    }

    _XmSFUpdateNavigatorsValue ((Widget)sw, &nav_data, True);

    /* The value callback may disable auto-drag, destroy the scrollbar, or
       destroy the scrolled window.  CancelAutoDrag marks this closure before
       releasing the owning widget, so no widget record is touched here. */
    if (auto_clos->cancelled || auto_clos->owner == NULL) {
        auto_clos->active = False;
        ReleaseAutoDragClosure(auto_clos);
        return;
    }
    sw = (XmScrolledWindowWidget)auto_clos->owner;

    XSync (XtDisplay (scrb), False);              /* needed ? */

    /* reactivate the timer with the same closure if not hit */
    if (!hit)
    {
        XtVaGetValues(auto_clos->widget, XmNrepeatDelay, &repeat_delay, NULL);
        sw->swindow.auto_drag_timer = XtAppAddTimeOut (
            XtWidgetToApplicationContext((Widget) scrb),
            repeat_delay,
            TimerEvent, closure);
        auto_clos->active = False;
    }
    else
    {
        /* free the closure and mark the timer as non existent */
        sw->swindow.auto_drag_closure = NULL;
        auto_clos->active = False;
        XtRemoveCallback(auto_clos->widget, XmNdestroyCallback,
                         AutoDragWidgetDestroyed, (XtPointer)sw);
        ReleaseAutoDragClosure(auto_clos);
        sw->swindow.auto_drag_timer = 0 ;
    }
}


/*ARGSUSED*/
static void
HandleDrag(
Widget   w,
XtPointer    client_data,                         /* unused */
XtPointer    call_data)
{
    XmDragProcCallback  dragProc = (XmDragProcCallback)call_data;
    int initial_delay = 250;
    AutoDragClosure * auto_clos;
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) XtParent(w) ;
    AutoDragRects rects = (AutoDragRects) sw -> swindow.auto_drag_rects;

    if (dragProc == NULL || rects == NULL)
        return;

    /* w is one of the scrollbar */

    if (dragProc->reason ==  XmCR_DROP_SITE_ENTER_MESSAGE)
    {
        /* add a start update so that scrollbar moves generating widget
           configurations be bracketed for dropsite update. */

        XmDropSiteStartUpdate(w);

        /* if that fails, initial_delay will stay 250 */
        XtVaGetValues(w, XmNinitialDelay, &initial_delay, NULL);

        if (sw->swindow.auto_drag_timer == 0)
        {
            sw->swindow.auto_drag_closure = auto_clos =
                (AutoDragClosure *) XtMalloc(sizeof(AutoDragClosure)) ;
            if (auto_clos == NULL) {
                sw->swindow.auto_drag_closure = NULL;
                XmDropSiteEndUpdate(w);
                return;
            }
            auto_clos->widget = w ;
            auto_clos->owner = (Widget)sw;
            auto_clos->active = False;
            auto_clos->cancelled = False;
            XtAddCallback(w, XmNdestroyCallback, AutoDragWidgetDestroyed,
                          (XtPointer)sw);

            /* Here we need to find in which direction to move.
               This is done using a private protocol between the
               GetAutoDragRects procs and this function: each scrollbar is
               a drop site with potentially multiple rectangles,
               the first half of them define the backward scroll and the
               second half the forward scroll.
               For now we only handle 2 rectangles, one top or left and
               one bottom or right of the corresp. scrollbar */

            /* see if the current location is in the first rectangle*/
            /* don't bother checking num_rect */
            if (POINT_IN_RECT(dragProc->x, dragProc->y, rects -> up) ||
                POINT_IN_RECT(dragProc->x, dragProc->y, rects -> left))
                auto_clos->direction = BACKWARD ;
            else
                auto_clos->direction = FORWARD ;

            sw->swindow.auto_drag_timer =
                XtAppAddTimeOut (XtWidgetToApplicationContext(w),
                initial_delay,
                TimerEvent, (XtPointer) auto_clos);
        }
    } else
    if (dragProc->reason ==  XmCR_DROP_SITE_LEAVE_MESSAGE)
    {
        /* end the update when leaving the dropsite, which means
           when all move have been completed */

        XmDropSiteEndUpdate(w);

        CancelAutoDrag(sw);
    }
}

static void
CancelAutoDrag(
XmScrolledWindowWidget sw)
{
    AutoDragClosure *closure;
    XtIntervalId timer;
    Boolean destroying;

    if (sw == NULL)
        return;
    destroying = sw->core.being_destroyed;
    timer = sw->swindow.auto_drag_timer;
    closure = (AutoDragClosure *)sw->swindow.auto_drag_closure;
    sw->swindow.auto_drag_timer = 0;
    sw->swindow.auto_drag_closure = NULL;
    if (timer)
        XtRemoveTimeOut(timer);
    if (closure != NULL) {
        if (!destroying && !closure->cancelled && closure->widget != NULL)
            XtRemoveCallback(closure->widget, XmNdestroyCallback,
                             AutoDragWidgetDestroyed, (XtPointer)sw);
        closure->cancelled = True;
        closure->owner = NULL;
        if (!closure->active)
            XtFree((char *)closure);
    }
}

static void
ReleaseAutoDragClosure(
AutoDragClosure *closure)
{
    XmScrolledWindowWidget sw;

    if (closure == NULL)
        return;
    sw = (XmScrolledWindowWidget)closure->owner;
    if (sw != NULL && sw->swindow.auto_drag_closure == closure)
        sw->swindow.auto_drag_closure = NULL;
    closure->owner = NULL;
    XtFree((char *)closure);
}

static void
AutoDragWidgetDestroyed(
Widget widget,
XtPointer closure,
XtPointer call_data)
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget)closure;
    AutoDragClosure *auto_clos;
    XtIntervalId timer;

    (void)call_data;
    if (sw == NULL || sw->swindow.auto_drag_closure == NULL)
        return;
    auto_clos = (AutoDragClosure *)sw->swindow.auto_drag_closure;
    if (auto_clos->widget != widget)
        return;
    timer = sw->swindow.auto_drag_timer;
    sw->swindow.auto_drag_timer = 0;
    if (timer)
        XtRemoveTimeOut(timer);
    auto_clos->cancelled = True;
    sw->swindow.auto_drag_closure = NULL;
    auto_clos->owner = NULL;
    if (!auto_clos->active)
        XtAppAddTimeOut(XtWidgetToApplicationContext(widget), 0,
                        FreeAutoDragClosureTimeout, (XtPointer)auto_clos);
}

static void
FreeAutoDragClosureTimeout(
XtPointer closure,
XtIntervalId *id)
{
    (void)id;
    XtFree((char *)closure);
}


/************************************************************************
 *									*
 *  GetAutoDragRects class methods                                      *
 *									*
 ************************************************************************/

static void
GetHorRects(
Widget sw,
XRectangle ** hrect,
Cardinal * num_hrect)
{
    Widget w ;
    XmScrolledWindowWidget scw = (XmScrolledWindowWidget) sw ;

    *num_hrect = 0 ;
    *hrect = (XRectangle *) XtMalloc(sizeof(XRectangle) * 2) ;
    if (*hrect == NULL)
        return;
    *num_hrect = 2 ;

    /* The hor rectangles are the ones that horizontally auto scroll,
       they are defined by areas on the left and right of the
       workarea, e.g. the margins, the spacing, the scrollbars
       and the shadows */

    /* Both rects are computed using only the relative work_area or
       clipwindow (in AUTO) location within the scrolled window:
       this is the area between the widget and its parent frame.
       Then they need to be translated into the scrollbar coord system. */

    /* what id to use for the sw child frame */
    if (scw->swindow.ScrollPolicy == XmAPPLICATION_DEFINED)
    {
        w = scw->swindow.WorkWindow;
        if (!w) w = sw ;                          /* fallback */
    } else
    w = (Widget) scw->swindow.ClipWindow;

    /* The first rectangle is the one that makes the scrollbar goes left */
    (*hrect)[0].x = scw_bounded_position(
	-(long long)scw->swindow.hScrollBar->core.x);
    (*hrect)[0].y = scw_bounded_position((long long)w->core.y -
	 scw->swindow.hScrollBar->core.y);
    (*hrect)[0].width = scw_bounded_extent(MAX(2, w->core.x));
    (*hrect)[0].height = scw_bounded_extent(w->core.height);

    /* The second rectangle is the one that makes the scrollbar goes right */
    (*hrect)[1].x = scw_bounded_position((long long)w->core.x +
	 w->core.width - scw->swindow.hScrollBar->core.x);
    (*hrect)[1].y = (*hrect)[0].y ;
    {
        int hwidth = (int)sw->core.width - (int)(*hrect)[1].x;
        (*hrect)[1].width = scw_bounded_extent(hwidth > 2 ? hwidth : 2);
    }
    /* if width too small, set it to 2 *inside* the SW frame */
    if ((*hrect)[1].width <= 2)
    {
        (*hrect)[1].width = 2 ;
        (*hrect)[1].x = scw_bounded_position((long long)(*hrect)[1].x - 2);
    }
    (*hrect)[1].height = (*hrect)[0].height;

}


static void
GetVertRects(
Widget sw,
XRectangle ** vrect,
Cardinal * num_vrect)
{
    Widget w ;
    XmScrolledWindowWidget scw = (XmScrolledWindowWidget) sw ;

    *num_vrect = 0 ;
    *vrect = (XRectangle *) XtMalloc(sizeof(XRectangle) * 2) ;
    if (*vrect == NULL)
        return;
    *num_vrect = 2 ;

    /* The vertical rectangles are the ones that vertically auto scroll,
       they are defined by areas on the top and bottom of the
       workarea, e.g. the margins, the spacing, the scrollbars
       and the shadows */

    /* Both rects are computed using only the relative work_area or
       clipwindow (in AUTO) location within the scrolled window:
       this is the area between the widget and its parent frame.
       Then they need to be translated into the scrollbar coord system. */

    /* what id to use for the sw child frame */
    if (scw->swindow.ScrollPolicy == XmAPPLICATION_DEFINED)
    {
        w = scw->swindow.WorkWindow;
        if (!w) w = sw ;                          /* fallback */
    } else
    w = (Widget) scw->swindow.ClipWindow;

    /* The first rectangle is the one that makes the scrollbar goes up */
    (*vrect)[0].x = scw_bounded_position((long long)w->core.x -
	 scw->swindow.vScrollBar->core.x);
    (*vrect)[0].y = scw_bounded_position(
	-(long long)scw->swindow.vScrollBar->core.y);
    (*vrect)[0].width = scw_bounded_extent(w->core.width);
    (*vrect)[0].height = scw_bounded_extent(MAX(2, w->core.y));

    /* The second rectangle is the one that makes the scrollbar goes down */
    (*vrect)[1].x = (*vrect)[0].x ;
    (*vrect)[1].y = scw_bounded_position((long long)w->core.y +
	 w->core.height - scw->swindow.vScrollBar->core.y);
    (*vrect)[1].width = (*vrect)[0].width ;
    {
        int vheight = (int)sw->core.height - (int)(*vrect)[1].y;
        (*vrect)[1].height = scw_bounded_extent(vheight > 2 ? vheight : 2);
    }

    /* if height too small, set it to 2 *inside* the SW frame */
    if ((*vrect)[1].height <= 2)
    {
        (*vrect)[1].height = 2 ;
        (*vrect)[1].y = scw_bounded_position((long long)(*vrect)[1].y - 2);
    }
}


/************************************************************************
 *									*
 *  UpdateAutoDrag						        *
 *    update the dropsite size or create them the first time	        *
 *									*
 ************************************************************************/
static void
UpdateAutoDrag(
XmScrolledWindowWidget sw)

{
    Widget hsb = (Widget) sw->swindow.hScrollBar,
        vsb = (Widget) sw->swindow.vScrollBar;
    Arg args[10] ;
    Cardinal n ;
    XRectangle *hrect, *vrect;
    Cardinal num_hrect, num_vrect ;
    AutoDragRects rects = (AutoDragRects) sw -> swindow.auto_drag_rects;

    if (rects == NULL)
        return;

    /* Entering here we know we have valid dropsites,
       we now update their size */

    /* Each drop site is associated with a scrollbar, it has
       2 rectangles corresponding to the areas (on both side
       of the workarea) that autoscrolls this scrollbar */

    if (hsb)
    {

        /* Get the 2 horizontal rectangles defining the drop site
           for horizontal autoscroll using a class method, so that
           subclasses can override them */

        XmScrolledWindowClassExt              *wcePtr;
        WidgetClass  wc = XtClass((Widget) sw);

        wcePtr = _XmGetScrolledWindowClassExtPtr(wc, NULLQUARK);

        if (*wcePtr && (*wcePtr)->get_hor_rects)
        {
            (*((*wcePtr)->get_hor_rects)) ((Widget) sw, &hrect, &num_hrect) ;
        }
        else
        {
            /* no extension found or an extension with NULL proc,
               so use the standard one */
            GetHorRects ((Widget) sw, &hrect, &num_hrect) ;
        }

        if (hrect == NULL || num_hrect == 0)
        {
            if (hrect != NULL)
                XtFree((char *)hrect);
            return;
        }

        n = 0 ;
        XtSetArg(args[n], XmNdropRectangles, hrect); n++ ;
        XtSetArg(args[n], XmNnumDropRectangles, num_hrect); n++ ;
        XmDropSiteUpdate(hsb, args, n);

        /* Assign drop data in auto_drag_rects */
        rects -> left = hrect[0];

        #ifdef AUTODRAG_DEBUG
        printf("hrect %d %d %d %d / %d %d %d %d \n",
            hrect[0].x, hrect[0].y, hrect[0].width, hrect[0].height,
            hrect[1].x, hrect[1].y, hrect[1].width, hrect[1].height);
        #endif

        XtFree((char *)hrect);
    }

    if (vsb)
    {
        /* Get the 2 vertical rectangles defining the drop site
           for vertical autoscroll using a class method, so that
           subclasses can override them */

        XmScrolledWindowClassExt              *wcePtr;
        WidgetClass   wc = XtClass((Widget) sw);

        wcePtr = _XmGetScrolledWindowClassExtPtr(wc, NULLQUARK);

        if (*wcePtr && (*wcePtr)->get_vert_rects)
        {
            (*((*wcePtr)->get_vert_rects)) ((Widget) sw, &vrect, &num_vrect) ;
        }
        else
        {
            /* no extension found or an extension with NULL proc,
               so use the standard one */
            GetVertRects ((Widget) sw, &vrect, &num_vrect) ;
        }

        if (vrect == NULL || num_vrect == 0)
        {
            if (vrect != NULL)
                XtFree((char *)vrect);
            return;
        }

        n = 0 ;
        XtSetArg(args[n], XmNdropRectangles, vrect); n++ ;
        XtSetArg(args[n], XmNnumDropRectangles, num_vrect); n++ ;
        XmDropSiteUpdate(vsb, args, n);

        /* Assign drop data in auto_drag_rects */
        rects -> up = vrect[0];

        #ifdef AUTODRAG_DEBUG
        printf("vrect %d %d %d %d / %d %d %d %d \n",
            vrect[0].x, vrect[0].y, vrect[0].width, vrect[0].height,
            vrect[1].x, vrect[1].y, vrect[1].width, vrect[1].height);
        #endif

        XtFree((char *)vrect);
    }
}


/* Xt resolves action names through ancestor classes. Event handlers on press
 * (head) and release (tail) plus augmented translations supply a wheel fallback
 * for both AUTOMATIC and APPLICATION_DEFINED ScrolledWindows, even when a child
 * widget defines generic <BtnDown>/<BtnUp> actions (such as DrawingAreaInput)
 * or calls XtUninstallTranslations/XtOverrideTranslations after creation. */
static struct {
    XmScrolledWindowWidget sw;
    Window window;
    unsigned int button;
    Boolean passthrough_seen;
    Widget vbar;
    int vval;
    Widget hbar;
    int hval;
} g_wheel_press_snapshot;

static XmScrolledWindowWidget
WheelOwner(Widget widget)
{
    for (; widget; widget = XtParent(widget)) {
        if (XmIsScrollBar(widget) || XmIsList(widget) || XmIsText(widget) ||
            XmIsTreeView(widget) || XmIsDataGrid(widget) || XtIsShell(widget))
            return NULL;
        if (XmIsScrolledWindow(widget))
            return (XmScrolledWindowWidget)widget;
    }
    return NULL;
}

static void
AttachWheelHandlersRecursive(Widget w, Widget owner)
{
    if (!w || !XtIsWidget(w) || w->core.being_destroyed)
        return;
    if ((Widget)WheelOwner(w) == owner) {
        XtAugmentTranslations(w, wheel_translations);
        XtRemoveEventHandler(w, ButtonPressMask, False, WheelPrepare, NULL);
        XtInsertEventHandler(w, ButtonPressMask, False,
                             WheelPrepare, NULL, XtListHead);
        XtRemoveEventHandler(w, ButtonReleaseMask, False, WheelReleaseEH, NULL);
        XtInsertEventHandler(w, ButtonReleaseMask, False,
                             WheelReleaseEH, NULL, XtListTail);
    }
    if (XtIsComposite(w) && !XmIsScrolledWindow(w)) {
        CompositeWidget cw = (CompositeWidget)w;
        Cardinal i;
        for (i = 0; i < cw->composite.num_children; ++i)
            AttachWheelHandlersRecursive(cw->composite.children[i], owner);
    }
}

static void
WheelChildCreated(Widget hooks, XtPointer closure, XtPointer call_data)
{
    XtCreateHookData data = (XtCreateHookData)call_data;
    Widget owner = (Widget)closure;
    (void)hooks;
    if (data && data->widget && XtIsWidget(data->widget) &&
        (Widget)WheelOwner(data->widget) == owner) {
        AttachWheelHandlersRecursive(data->widget, owner);
    }
}

static Boolean
WheelActionIsPassThrough(String action)
{
    if (!action)
        return True;
    return !strcmp(action, "ScrolledWindowWheel") ||
           !strcmp(action, "DrawingAreaInput") ||
           !strcmp(action, "ManagerGadgetArm") ||
           !strcmp(action, "ManagerGadgetActivate") ||
           !strcmp(action, "ManagerGadgetMultiArm") ||
           !strcmp(action, "ManagerGadgetMultiActivate") ||
           !strcmp(action, "ManagerGadgetButtonMotion") ||
           !strcmp(action, "ManagerGadgetDrag") ||
           !strcmp(action, "ManagerParentActivate") ||
           !strcmp(action, "PrimitiveParentActivate") ||
           !strcmp(action, "Enter") ||
           !strcmp(action, "Leave") ||
           !strcmp(action, "PrimitiveEnter") ||
           !strcmp(action, "PrimitiveLeave") ||
           !strcmp(action, "ManagerEnter") ||
           !strcmp(action, "ManagerLeave") ||
           !strcmp(action, "ClearTraversal");
}

/* An existing press-only action and our longer fallback sequence can share
 * an Xt translation prefix. Record ownership through the public action hook,
 * rather than inspecting Xt's private translation-table representation. */
static void
WheelPrepare(Widget widget, XtPointer closure, XEvent *event, Boolean *dispatch)
{
    XmScrolledWindowWidget sw = WheelOwner(widget);
    (void)closure; (void)dispatch;
    if (!sw || !event || event->type != ButtonPress || sw->core.being_destroyed)
        return;
    if (event->xbutton.button < 4 || event->xbutton.button > 7)
        return;
    sw->swindow.wheel_window = event->xbutton.window;
    sw->swindow.wheel_button = event->xbutton.button;
    sw->swindow.wheel_claimed = False;

    _XmProcessLock();
    g_wheel_press_snapshot.sw = sw;
    g_wheel_press_snapshot.window = event->xbutton.window;
    g_wheel_press_snapshot.button = event->xbutton.button;
    g_wheel_press_snapshot.passthrough_seen = False;
    g_wheel_press_snapshot.vbar = (Widget)sw->swindow.vScrollBar;
    g_wheel_press_snapshot.vval =
        (sw->swindow.vScrollBar && !sw->swindow.vScrollBar->core.being_destroyed)
            ? sw->swindow.vScrollBar->scrollBar.value : 0;
    g_wheel_press_snapshot.hbar = (Widget)sw->swindow.hScrollBar;
    g_wheel_press_snapshot.hval =
        (sw->swindow.hScrollBar && !sw->swindow.hScrollBar->core.being_destroyed)
            ? sw->swindow.hScrollBar->scrollBar.value : 0;
    _XmProcessUnlock();
}

static void
WheelActionHook(Widget widget, XtPointer closure, String action, XEvent *event,
                String *params, Cardinal *count)
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget)closure;
    (void)params; (void)count;
    if (!event || (event->type != ButtonPress && event->type != ButtonRelease) ||
        event->xbutton.button < 4 || event->xbutton.button > 7 ||
        sw->core.being_destroyed || WheelOwner(widget) != sw) return;
    if (WheelActionIsPassThrough(action)) {
        if (action && strcmp(action, "ScrolledWindowWheel") != 0 &&
            event->xbutton.window == sw->swindow.wheel_window &&
            event->xbutton.button == sw->swindow.wheel_button) {
            _XmProcessLock();
            if (g_wheel_press_snapshot.sw == sw)
                g_wheel_press_snapshot.passthrough_seen = True;
            _XmProcessUnlock();
        }
        return;
    }
    if (event->xbutton.window == sw->swindow.wheel_window &&
        event->xbutton.button == sw->swindow.wheel_button)
        sw->swindow.wheel_claimed = True;
}

static Boolean xi2_is_emulated_wheel_event(Display *dpy, const XEvent *event);

static void
WheelScrollCore(Widget widget, XEvent *event)
{
    XmScrolledWindowWidget sw;
    Widget bar;
    Boolean horizontal;
    Boolean bar_already_moved = False;
    XtEnum editable = True;
    unsigned char direction = XmMAX_ON_BOTTOM;
    int value, size, increment, page, minimum, maximum, step_inc;
    int64_t next, limit, delta;
    unsigned button;

    if (!event || event->type != ButtonRelease || !XtIsSensitive(widget) ||
        !_XmModalInputAllowed(widget) ||
        (event->xbutton.state & (ControlMask | Mod1Mask | Mod4Mask))) return;
    if (xi2_is_emulated_wheel_event(XtDisplay(widget), event))
        return;
    button = event->xbutton.button;
    if (button < 4 || button > 7 || !(sw = WheelOwner(widget)) ||
        sw->core.being_destroyed) return;
    if (sw->swindow.wheel_window != event->xbutton.window ||
        sw->swindow.wheel_button != button || sw->swindow.wheel_claimed) return;
    sw->swindow.wheel_window = None;

    horizontal = button >= 6 || (event->xbutton.state & ShiftMask);
    bar = (Widget)(horizontal ? sw->swindow.hScrollBar : sw->swindow.vScrollBar);
    if (!bar || bar->core.being_destroyed || !XtIsManaged(bar) ||
        !XtIsSensitive(bar)) {
        return;
    }

    XtVaGetValues(bar, XmNminimum, &minimum, XmNmaximum, &maximum,
        XmNprocessingDirection, &direction, XmNeditable, &editable, NULL);
    XmScrollBarGetValues(bar, &value, &size, &increment, &page);

    _XmProcessLock();
    if (g_wheel_press_snapshot.sw == sw &&
        g_wheel_press_snapshot.window == event->xbutton.window &&
        g_wheel_press_snapshot.button == button) {
        int raw_bar_val = ((XmScrollBarWidget)bar)->scrollBar.value;
        if ((bar == g_wheel_press_snapshot.vbar && raw_bar_val != g_wheel_press_snapshot.vval) ||
            (bar == g_wheel_press_snapshot.hbar && raw_bar_val != g_wheel_press_snapshot.hval)) {
            bar_already_moved = True;
        }
    }
    _XmProcessUnlock();
    if (bar_already_moved)
        return;

    if (!editable)
        return;
    limit = (int64_t)maximum - size;
    if (limit <= minimum)
        return;
    step_inc = increment > 0 ? increment : (page > 0 ? (page / 10 > 0 ? page / 10 : 1) : 1);
    delta = (int64_t)_XmGetWheelScrollSpeed() * step_inc;
    if (button == 4 || button == 6)
        delta = -delta;
    if (direction == XmMAX_ON_TOP || direction == XmMAX_ON_LEFT) delta = -delta;
    next = (int64_t)value + delta;
    if (next < minimum) next = minimum;
    if (next > limit) next = limit;
    if (next == value)
        return;
    /* One clamped update, including the native scroll-frame callback. A
     * callback can destroy the scrollbar or owner: never access either again. */
    XmScrollBarSetValues(bar, (int)next, size, increment > 0 ? increment : step_inc, page, True);
}

static void
WheelScroll(Widget widget, XEvent *event, String *params, Cardinal *count)
{
    (void)params; (void)count;
    WheelScrollCore(widget, event);
}

static void
WheelReleaseEH(Widget widget, XtPointer closure, XEvent *event, Boolean *dispatch)
{
    Boolean allow_eh = False;
    XmScrolledWindowWidget sw;
    (void)closure; (void)dispatch;
    if (!event || event->type != ButtonRelease || !(sw = WheelOwner(widget)))
        return;
    _XmProcessLock();
    if (g_wheel_press_snapshot.sw == sw &&
        g_wheel_press_snapshot.window == event->xbutton.window &&
        g_wheel_press_snapshot.button == event->xbutton.button &&
        g_wheel_press_snapshot.passthrough_seen) {
        allow_eh = True;
    }
    _XmProcessUnlock();
    /* Also allow fallback when translations were uninstalled completely */
    if (!allow_eh && widget->core.tm.translations == NULL)
        allow_eh = True;
    if (allow_eh)
        WheelScrollCore(widget, event);
}

static int g_wheel_scroll_lines = 3;

void
_XmSetWheelScrollSpeed(int lines_per_notch)
{
    if (lines_per_notch < 1)
        lines_per_notch = 1;
    if (lines_per_notch > 20)
        lines_per_notch = 20;
    _XmProcessLock();
    g_wheel_scroll_lines = lines_per_notch;
    _XmProcessUnlock();
}

int
_XmGetWheelScrollSpeed(void)
{
    int v;
    _XmProcessLock();
    v = g_wheel_scroll_lines;
    _XmProcessUnlock();
    return v;
}

Boolean
_XmForwardWheelEvent(Widget from_widget, XEvent *event)
{
    Widget cur;
    unsigned int button;
    Boolean horizontal;

    if (from_widget == NULL || event == NULL)
        return False;
    if (event->type != ButtonPress && event->type != ButtonRelease)
        return False;
    if (xi2_is_emulated_wheel_event(XtDisplay(from_widget), event))
        return True;
    button = event->xbutton.button;
    if (button < 4 || button > 7)
        return False;
    horizontal = button >= 6 || (event->xbutton.state & ShiftMask);

    for (cur = XtParent(from_widget); cur != NULL; cur = XtParent(cur)) {
        if (XtIsShell(cur))
            break;
        if (XmIsScrolledWindow(cur)) {
            XmScrolledWindowWidget sw = (XmScrolledWindowWidget)cur;
            Widget bar;
            XtEnum editable = True;
            unsigned char direction = XmMAX_ON_BOTTOM;
            int value, size, increment, page, minimum, maximum, step_inc;
            int64_t next, limit, delta;

            if (sw->core.being_destroyed || !XtIsSensitive(cur))
                continue;
            bar = (Widget)(horizontal ? sw->swindow.hScrollBar : sw->swindow.vScrollBar);
            if (!bar || bar->core.being_destroyed || !XtIsManaged(bar) ||
                !XtIsSensitive(bar))
                continue;
            XtVaGetValues(bar, XmNminimum, &minimum, XmNmaximum, &maximum,
                          XmNprocessingDirection, &direction,
                          XmNeditable, &editable, NULL);
            if (!editable)
                continue;
            XmScrollBarGetValues(bar, &value, &size, &increment, &page);
            limit = (int64_t)maximum - size;
            if (limit <= minimum)
                continue;
            step_inc = increment > 0 ? increment : (page > 0 ? (page / 10 > 0 ? page / 10 : 1) : 1);
            delta = (int64_t)_XmGetWheelScrollSpeed() * step_inc;
            if (button == 4 || button == 6)
                delta = -delta;
            if (direction == XmMAX_ON_TOP || direction == XmMAX_ON_LEFT)
                delta = -delta;
            next = (int64_t)value + delta;
            if (next < minimum)
                next = minimum;
            if (next > limit)
                next = limit;
            if (next == value)
                continue;
            XmScrollBarSetValues(bar, (int)next, size, increment > 0 ? increment : step_inc, page, True);
            return True;
        }
    }
    return False;
}

static Boolean
apply_smooth_scrollbar_step(Widget bar,
                            double notch_units,
                            double delta_v120,
                            double *carry_inout,
                            Boolean *saw_scrollable,
                            Boolean *at_boundary_out)
{
    XtEnum editable = True;
    Boolean mapped_when_managed = True;
    unsigned char direction = XmMAX_ON_BOTTOM;
    int value = 0, size = 0, increment = 0, page = 0;
    int minimum = 0, maximum = 0, eff_inc = 1;
    int64_t limit, step, next;
    double signed_v120, total, nearest;
    Boolean hit_bound = False;

    if (!bar || bar->core.being_destroyed || !XtIsManaged(bar) ||
        !XtIsSensitive(bar) || notch_units <= 0.0)
        return False;

    XtVaGetValues(bar, XmNminimum, &minimum, XmNmaximum, &maximum,
                  XmNprocessingDirection, &direction,
                  XmNeditable, &editable,
                  XtNmappedWhenManaged, &mapped_when_managed, NULL);
    if (!editable || !mapped_when_managed)
        return False;

    XmScrollBarGetValues(bar, &value, &size, &increment, &page);
    limit = (int64_t)maximum - size;
    if (limit <= minimum)
        return False;

    *saw_scrollable = True;
    signed_v120 = delta_v120;
    if (direction == XmMAX_ON_TOP || direction == XmMAX_ON_LEFT)
        signed_v120 = -signed_v120;

    if ((signed_v120 < 0.0 && value <= minimum) ||
        (signed_v120 > 0.0 && (int64_t)value >= limit))
        return False;

    total = (*carry_inout) + (signed_v120 / 120.0) * notch_units;
    nearest = round(total);
    if (fabs(total - nearest) < 1e-5)
        total = nearest;
    step = (int64_t)trunc(total);
    *carry_inout = total - (double)step;
    if (step == 0)
        return True;

    next = (int64_t)value + step;
    if (next <= minimum) {
        next = minimum;
        hit_bound = True;
    }
    if (next >= limit) {
        next = limit;
        hit_bound = True;
    }
    eff_inc = increment > 0 ? increment : (page > 0 ? (page / 10 > 0 ? page / 10 : 1) : 1);
    if (hit_bound) {
        *carry_inout = 0.0;
        *at_boundary_out = True;
    }
    if (next != value)
        XmScrollBarSetValues(bar, (int)next, size, eff_inc, page, True);
    return True;
}

Boolean
_XmSmoothScrollStep(Widget leaf,
                    Boolean horizontal,
                    double delta_v120,
                    double *carry_inout,
                    Boolean *at_boundary_out)
{
    double local_carry = 0.0;
    Boolean local_bound = False;
    Boolean saw_scrollable = False;
    double lines_per_notch = (double)_XmGetWheelScrollSpeed();
    double speed_mult = lines_per_notch / 3.0;
    Widget cur;

    if (!carry_inout)
        carry_inout = &local_carry;
    if (!at_boundary_out)
        at_boundary_out = &local_bound;
    *at_boundary_out = False;

    if (!leaf || leaf->core.being_destroyed || fabs(delta_v120) < 1e-6 ||
        !_XmModalInputAllowed(leaf))
        return False;

    for (cur = leaf; cur != NULL; cur = XtParent(cur)) {
        if (cur->core.being_destroyed)
            break;
        if (!XtIsSensitive(cur))
            continue;

        if (XmIsScrollBar(cur)) {
            unsigned char orient = XmVERTICAL;
            int val = 0, sz = 0, inc = 0, pg = 0;
            XtVaGetValues(cur, XmNorientation, &orient, NULL);
            if ((horizontal && orient == XmHORIZONTAL) ||
                (!horizontal && orient == XmVERTICAL)) {
                XmScrollBarGetValues(cur, &val, &sz, &inc, &pg);
                int step_inc = inc > 0 ? inc : (pg > 0 ? (pg / 10 > 0 ? pg / 10 : 1) : 1);
                if (apply_smooth_scrollbar_step(cur, lines_per_notch * (double)step_inc,
                                                delta_v120, carry_inout,
                                                &saw_scrollable, at_boundary_out))
                    return True;
            }
        }

        if (XtIsComposite(cur) && !XmIsScrolledWindow(cur)) {
            CompositeWidget cw = (CompositeWidget)cur;
            const char *target_sb = horizontal ? "DisplayHorzScrollBar"
                                               : "DisplayDtHelpVertScrollBar";
            Cardinal i;
            for (i = 0; i < cw->composite.num_children; ++i) {
                Widget ch = cw->composite.children[i];
                if (ch && !ch->core.being_destroyed && XmIsScrollBar(ch) &&
                    XtName(ch) && strcmp(XtName(ch), target_sb) == 0) {
                    int val = 0, sz = 0, inc = 0, pg = 0;
                    XmScrollBarGetValues(ch, &val, &sz, &inc, &pg);
                    int step_inc = inc > 0 ? inc : (horizontal ? 8 : 16);
                    if (apply_smooth_scrollbar_step(ch, lines_per_notch * (double)step_inc,
                                                    delta_v120, carry_inout,
                                                    &saw_scrollable, at_boundary_out))
                        return True;
                    break;
                }
            }
        }

        if (XmIsList(cur)) {
            Widget bar = NULL;
            XtVaGetValues(cur,
                          horizontal ? XmNhorizontalScrollBar : XmNverticalScrollBar,
                          &bar, NULL);
            if (bar) {
                int val = 0, sz = 0, inc = 0, pg = 0;
                XmScrollBarGetValues(bar, &val, &sz, &inc, &pg);
                int step_inc = inc > 0 ? inc : 1;
                if (horizontal && step_inc < 16)
                    step_inc = 16;
                if (apply_smooth_scrollbar_step(bar, lines_per_notch * (double)step_inc,
                                                delta_v120, carry_inout,
                                                &saw_scrollable, at_boundary_out))
                    return True;
            } else if (!horizontal) {
                int top_pos = 1, item_cnt = 0, vis_cnt = 0;
                XtVaGetValues(cur, XmNtopItemPosition, &top_pos,
                              XmNitemCount, &item_cnt,
                              XmNvisibleItemCount, &vis_cnt, NULL);
                int max_top = (item_cnt > vis_cnt && vis_cnt > 0)
                              ? (item_cnt - vis_cnt + 1) : 1;
                if (max_top > 1) {
                    saw_scrollable = True;
                    if (!((delta_v120 < 0.0 && top_pos <= 1) ||
                          (delta_v120 > 0.0 && top_pos >= max_top))) {
                        double total = (*carry_inout) + (delta_v120 / 120.0) * lines_per_notch;
                        double nearest = round(total);
                        if (fabs(total - nearest) < 1e-5)
                            total = nearest;
                        int step = (int)trunc(total);
                        *carry_inout = total - (double)step;
                        if (step != 0) {
                            int next = top_pos + step;
                            if (next <= 1) {
                                next = 1;
                                *at_boundary_out = True;
                                *carry_inout = 0.0;
                            }
                            if (next >= max_top) {
                                next = max_top;
                                *at_boundary_out = True;
                                *carry_inout = 0.0;
                            }
                            if (next != top_pos)
                                XmListSetPos(cur, next);
                        }
                        return True;
                    }
                }
            }
        }

        if (!horizontal && XmIsText(cur)) {
            int edit_mode = XmSINGLE_LINE_EDIT;
            XtVaGetValues(cur, XmNeditMode, &edit_mode, NULL);
            if (edit_mode == XmMULTI_LINE_EDIT) {
                Boolean skip_text = False;
                Widget p = XtParent(cur);
                if (p && XmIsScrolledWindow(p)) {
                    XmScrolledWindowWidget tsw = (XmScrolledWindowWidget)p;
                    Widget vbar = (Widget)tsw->swindow.vScrollBar;
                    if (vbar && !vbar->core.being_destroyed && XtIsManaged(vbar)) {
                        int bval = 0, bsz = 0, binc = 0, bpg = 0, bmin = 0, bmax = 0;
                        XtVaGetValues(vbar, XmNminimum, &bmin, XmNmaximum, &bmax, NULL);
                        XmScrollBarGetValues(vbar, &bval, &bsz, &binc, &bpg);
                        int64_t blim = (int64_t)bmax - bsz;
                        if (blim <= bmin) {
                            skip_text = True;
                        } else {
                            saw_scrollable = True;
                            if ((delta_v120 < 0.0 && bval <= bmin) ||
                                (delta_v120 > 0.0 && (int64_t)bval >= blim))
                                skip_text = True;
                        }
                    }
                }
                if (!skip_text) {
                    saw_scrollable = True;
                    double total = (*carry_inout) + (delta_v120 / 120.0) * lines_per_notch;
                    double nearest = round(total);
                    if (fabs(total - nearest) < 1e-5)
                        total = nearest;
                    int step = (int)trunc(total);
                    if (step == 0) {
                        *carry_inout = total;
                        return True;
                    }
                    XmTextPosition before = XmTextGetTopCharacter(cur);
                    XmTextScroll(cur, step);
                    XmTextPosition after = XmTextGetTopCharacter(cur);
                    if (after != before) {
                        *carry_inout = total - (double)step;
                        return True;
                    }
                    *carry_inout = 0.0;
                }
            }
        }

        if (!horizontal && XmIsTreeView(cur)) {
            saw_scrollable = True;
            Cardinal before = XmTreeViewGetTopRow(cur);
            if (!(delta_v120 < 0.0 && before == 0)) {
                double total = (*carry_inout) + (delta_v120 / 120.0) * lines_per_notch;
                double nearest = round(total);
                if (fabs(total - nearest) < 1e-5)
                    total = nearest;
                int step = (int)trunc(total);
                if (step == 0) {
                    *carry_inout = total;
                    return True;
                }
                int64_t cand = (int64_t)before + step;
                if (cand < 0)
                    cand = 0;
                XmTreeViewSetTopRow(cur, (Cardinal)cand);
                Cardinal after = XmTreeViewGetTopRow(cur);
                if (after != before) {
                    *carry_inout = total - (double)step;
                    if (cand == 0 || (step > 0 && (int64_t)after < cand)) {
                        *at_boundary_out = True;
                        *carry_inout = 0.0;
                    }
                    return True;
                }
                *carry_inout = 0.0;
            }
        }

        if (horizontal && XmIsText(cur)) {
            Widget p = XtParent(cur);
            if (p && XmIsScrolledWindow(p)) {
                XmScrolledWindowWidget tsw = (XmScrolledWindowWidget)p;
                Widget hbar = (Widget)tsw->swindow.hScrollBar;
                if (hbar && !hbar->core.being_destroyed && XtIsManaged(hbar)) {
                    int val = 0, sz = 0, inc = 0, pg = 0;
                    XmScrollBarGetValues(hbar, &val, &sz, &inc, &pg);
                    int step_inc = inc > 1 ? inc : 16;
                    if (apply_smooth_scrollbar_step(hbar, lines_per_notch * (double)step_inc,
                                                    delta_v120, carry_inout,
                                                    &saw_scrollable, at_boundary_out))
                        return True;
                }
            }
        }

        if (XmIsDataGrid(cur)) {
            Boolean dg_bound = False;
            if (_XmDataGridSmoothScrollStep(cur, horizontal, delta_v120,
                                            carry_inout, &dg_bound)) {
                if (dg_bound)
                    *at_boundary_out = True;
                return True;
            }
            if (dg_bound)
                saw_scrollable = True;
        }

        if (XmIsScrolledWindow(cur)) {
            XmScrolledWindowWidget sw = (XmScrolledWindowWidget)cur;
            Widget bar = (Widget)(horizontal ? sw->swindow.hScrollBar
                                             : sw->swindow.vScrollBar);
            if (bar) {
                int val = 0, sz = 0, inc = 0, pg = 0;
                XmScrollBarGetValues(bar, &val, &sz, &inc, &pg);
                int step_inc = inc > 0 ? inc : (pg > 0 ? (pg / 10 > 0 ? pg / 10 : 1) : 1);
                double notch_units = lines_per_notch * (double)step_inc;
                if (sw->swindow.ScrollPolicy == XmAUTOMATIC) {
                    double base_notch = 3.0 * (double)step_inc;
                    double cap = (pg > 0) ? ((pg / 4.0 > 56.0) ? (pg / 4.0) : 56.0) : 56.0;
                    if (cap > 96.0)
                        cap = 96.0;
                    if (base_notch > cap)
                        base_notch = cap;
                    else if (base_notch < 36.0)
                        base_notch = 56.0;
                    notch_units = base_notch * speed_mult;
                    if (notch_units < 10.0)
                        notch_units = 10.0;
                }
                if (apply_smooth_scrollbar_step(bar, notch_units,
                                                delta_v120, carry_inout,
                                                &saw_scrollable, at_boundary_out))
                    return True;
            }
        }

        if (XtIsShell(cur))
            break;
    }

    if (saw_scrollable) {
        *carry_inout = 0.0;
        *at_boundary_out = True;
        return True;
    }
    return False;
}

/* ---------- X11 XInput2 2.1+ Smooth-Scroll Valuator Engine ---------- */

#define XM_XI2_ALL_MASTER_DEVICES  1
#define XM_XI2_SCROLL_CLASS        3
#define XM_XI2_SCROLL_VERTICAL     1
#define XM_XI2_SCROLL_HORIZONTAL   2
#define XM_XI2_POINTER_EMULATED    (1 << 16)
#define XM_XI2_EV_DEVICE_CHANGED   1
#define XM_XI2_EV_BUTTON_PRESS     4
#define XM_XI2_EV_MOTION           6
#define XM_XI2_EV_ENTER            7
#define XM_XI2_EV_LEAVE            8

typedef struct {
    int type;
    int sourceid;
} XmXi2AnyClassInfo;

typedef struct {
    int type;
    int sourceid;
    int number;
    int scroll_type;
    double increment;
    int flags;
} XmXi2ScrollClassInfo;

typedef struct {
    int deviceid;
    char *name;
    int use;
    int attachment;
    Bool enabled;
    int num_classes;
    XmXi2AnyClassInfo **classes;
} XmXi2DeviceInfo;

typedef struct {
    int deviceid;
    int mask_len;
    unsigned char *mask;
} XmXi2EventMask;

typedef struct {
    int base;
    int latched;
    int locked;
    int effective;
} XmXi2ModifierState;

typedef struct {
    int mask_len;
    unsigned char *mask;
} XmXi2ButtonState;

typedef struct {
    int mask_len;
    unsigned char *mask;
    double *values;
} XmXi2ValuatorState;

typedef struct {
    int type;
    unsigned long serial;
    Bool send_event;
    Display *display;
    int extension;
    int evtype;
    Time time;
    int deviceid;
    int sourceid;
    int detail;
    Window root;
    Window event;
    Window child;
    double root_x;
    double root_y;
    double event_x;
    double event_y;
    int flags;
    XmXi2ButtonState buttons;
    XmXi2ValuatorState valuators;
    XmXi2ModifierState mods;
    XmXi2ModifierState group;
} XmXi2DeviceEvent;

typedef Status (*XmXiQueryVersionFn)(Display *, int *, int *);
typedef XmXi2DeviceInfo *(*XmXiQueryDeviceFn)(Display *, int, int *);
typedef void (*XmXiFreeDeviceInfoFn)(XmXi2DeviceInfo *);
typedef int (*XmXiSelectEventsFn)(Display *, Window, XmXi2EventMask *, int);

typedef struct {
    int deviceid;
    int val_num[2]; /* 0=vert, 1=horiz; -1 = absent */
    double increment[2];
    double last_val[2];
    Boolean has_last[2];
} XmXi2DevScroll;

typedef struct XmXi2DisplayState {
    Display *display;
    Display *xi_dpy;
    XtInputId xi_input_id;
    Widget xm_display;
    int xi_opcode;
    XtEventDispatchProc prev_generic_disp;
    XmXi2DevScroll devs[16];
    int dev_count;
    int xtest_dev_ids[8];
    int xtest_dev_count;
    Window last_emu_win;
    unsigned int last_emu_btn;
    uint64_t last_emu_ms;
    uint64_t last_smooth_motion_ms;
    Widget active_leaf;
    double carry[2];
    struct XmXi2DisplayState *next;
} XmXi2DisplayState;

static void *g_xi2_dl = NULL;
static Boolean g_xi2_dl_tried = False;
static XmXiQueryVersionFn g_pXIQueryVersion = NULL;
static XmXiQueryDeviceFn g_pXIQueryDevice = NULL;
static XmXiFreeDeviceInfoFn g_pXIFreeDeviceInfo = NULL;
static XmXiSelectEventsFn g_pXISelectEvents = NULL;
static XmXi2DisplayState *g_xi2_displays = NULL;

static uint64_t
xi2_mono_ms(void)
{
    struct timespec ts = {0, 0};
#ifdef CLOCK_MONOTONIC
    clock_gettime(CLOCK_MONOTONIC, &ts);
#endif
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
}

static Boolean
xi2_load_library_locked(void)
{
    if (!g_xi2_dl_tried) {
        g_xi2_dl_tried = True;
        g_pXIQueryVersion = (XmXiQueryVersionFn)dlsym(RTLD_DEFAULT, "XIQueryVersion");
        g_pXIQueryDevice = (XmXiQueryDeviceFn)dlsym(RTLD_DEFAULT, "XIQueryDevice");
        g_pXIFreeDeviceInfo = (XmXiFreeDeviceInfoFn)dlsym(RTLD_DEFAULT, "XIFreeDeviceInfo");
        g_pXISelectEvents = (XmXiSelectEventsFn)dlsym(RTLD_DEFAULT, "XISelectEvents");
        if (!(g_pXIQueryVersion && g_pXIQueryDevice && g_pXIFreeDeviceInfo && g_pXISelectEvents)) {
            g_xi2_dl = dlopen("libXi.so.6", RTLD_LAZY | RTLD_LOCAL);
            if (!g_xi2_dl)
                g_xi2_dl = dlopen("libXi.so", RTLD_LAZY | RTLD_LOCAL);
#ifdef __APPLE__
            if (!g_xi2_dl)
                g_xi2_dl = dlopen("libXi.6.dylib", RTLD_LAZY | RTLD_LOCAL);
            if (!g_xi2_dl)
                g_xi2_dl = dlopen("/opt/X11/lib/libXi.6.dylib", RTLD_LAZY | RTLD_LOCAL);
#endif
            if (g_xi2_dl) {
                g_pXIQueryVersion = (XmXiQueryVersionFn)dlsym(g_xi2_dl, "XIQueryVersion");
                g_pXIQueryDevice = (XmXiQueryDeviceFn)dlsym(g_xi2_dl, "XIQueryDevice");
                g_pXIFreeDeviceInfo = (XmXiFreeDeviceInfoFn)dlsym(g_xi2_dl, "XIFreeDeviceInfo");
                g_pXISelectEvents = (XmXiSelectEventsFn)dlsym(g_xi2_dl, "XISelectEvents");
            }
        }
    }
    return g_pXIQueryVersion && g_pXIQueryDevice && g_pXIFreeDeviceInfo && g_pXISelectEvents;
}

static XmXi2DisplayState *
xi2_find_display_locked(Display *dpy)
{
    XmXi2DisplayState *st;
    for (st = g_xi2_displays; st; st = st->next) {
        if (st->display == dpy)
            return st;
    }
    return NULL;
}

static int
xi2_ignore_xerror(Display *dpy, XErrorEvent *err)
{
    (void)dpy;
    (void)err;
    return 0;
}

static void
xi2_refresh_devices(XmXi2DisplayState *st)
{
    int ndevs = 0;
    XmXi2DeviceInfo *info;
    Display *qdpy = (st && st->xi_dpy) ? st->xi_dpy : (st ? st->display : NULL);
    if (!st || !qdpy || !g_pXIQueryDevice || !g_pXIFreeDeviceInfo)
        return;
    if (qdpy == st->xi_dpy) {
        XErrorHandler prev_eh = XSetErrorHandler(xi2_ignore_xerror);
        info = g_pXIQueryDevice(qdpy, 0 /* XIAllDevices */, &ndevs);
        XSetErrorHandler(prev_eh);
    } else {
        info = g_pXIQueryDevice(qdpy, 0 /* XIAllDevices */, &ndevs);
    }
    if (!info)
        return;

    st->dev_count = 0;
    st->xtest_dev_count = 0;
    for (int i = 0; i < ndevs; ++i) {
        if (info[i].name && strstr(info[i].name, "XTEST") != NULL &&
            st->xtest_dev_count < 8) {
            st->xtest_dev_ids[st->xtest_dev_count++] = info[i].deviceid;
        }
        if (st->dev_count >= 16)
            continue;
        int v_num = -1, h_num = -1;
        double v_inc = 0.0, h_inc = 0.0;
        for (int c = 0; c < info[i].num_classes; ++c) {
            XmXi2AnyClassInfo *any = info[i].classes[c];
            if (any && any->type == XM_XI2_SCROLL_CLASS) {
                XmXi2ScrollClassInfo *sc = (XmXi2ScrollClassInfo *)any;
                if (sc->number >= 0 && fabs(sc->increment) > 1e-6) {
                    if (sc->scroll_type == XM_XI2_SCROLL_VERTICAL) {
                        v_num = sc->number;
                        v_inc = sc->increment;
                    } else if (sc->scroll_type == XM_XI2_SCROLL_HORIZONTAL) {
                        h_num = sc->number;
                        h_inc = sc->increment;
                    }
                }
            }
        }
        if (v_num >= 0 || h_num >= 0) {
            XmXi2DevScroll *ds = &st->devs[st->dev_count++];
            memset(ds, 0, sizeof(*ds));
            ds->deviceid = info[i].deviceid;
            ds->val_num[0] = v_num;
            ds->val_num[1] = h_num;
            ds->increment[0] = v_inc;
            ds->increment[1] = h_inc;
        }
    }
    g_pXIFreeDeviceInfo(info);
}

static Widget
resolve_deepest_widget_at(Widget cur, int x, int y)
{
    if (!cur || cur->core.being_destroyed || !XtIsRealized(cur))
        return NULL;
    if (XtIsComposite(cur)) {
        CompositeWidget cw = (CompositeWidget)cur;
        for (Cardinal idx = cw->composite.num_children; idx > 0; --idx) {
            Widget ch = cw->composite.children[idx - 1u];
            if (!ch || ch->core.being_destroyed || !XtIsManaged(ch) || !XtIsWidget(ch) || !XtIsRealized(ch))
                continue;
            int cx = x - (int)ch->core.x - (int)ch->core.border_width;
            int cy = y - (int)ch->core.y - (int)ch->core.border_width;
            if (cx >= 0 && cy >= 0 && cx < (int)ch->core.width && cy < (int)ch->core.height) {
                Widget deeper = resolve_deepest_widget_at(ch, cx, cy);
                return deeper ? deeper : ch;
            }
        }
    }
    return cur;
}

Boolean
_XmDispatchSmoothScrollValuator(Widget shell,
                                double event_x,
                                double event_y,
                                unsigned int state,
                                double vert_v120,
                                double horiz_v120)
{
    Display *dpy;
    Widget leaf;
    Boolean handled = False;
    double local_carry[2] = {0.0, 0.0};
    double *carry_ptr = local_carry;

    if (!shell || shell->core.being_destroyed || !XtIsRealized(shell))
        return False;
    if ((state & (ControlMask | Mod1Mask | Mod4Mask)) != 0)
        return False;
    dpy = XtDisplay(shell);
    leaf = resolve_deepest_widget_at(shell, (int)lround(event_x), (int)lround(event_y));
    if (!leaf)
        return False;

    _XmProcessLock();
    XmXi2DisplayState *st = xi2_find_display_locked(dpy);
    if (st) {
        if (st->active_leaf != leaf) {
            st->active_leaf = leaf;
            st->carry[0] = 0.0;
            st->carry[1] = 0.0;
        }
        carry_ptr = st->carry;
    }
    _XmProcessUnlock();

    double eff_v = vert_v120;
    double eff_h = horiz_v120;
    if ((state & ShiftMask) != 0 && fabs(eff_v) > 1e-6 && fabs(eff_h) < 1e-6) {
        eff_h = eff_v;
        eff_v = 0.0;
    }

    if (fabs(eff_v) >= 0.05) {
        Boolean bnd = False;
        if (_XmSmoothScrollStep(leaf, False, eff_v, &carry_ptr[0], &bnd))
            handled = True;
    }
    if (fabs(eff_h) >= 0.05) {
        Boolean bnd = False;
        if (_XmSmoothScrollStep(leaf, True, eff_h, &carry_ptr[1], &bnd))
            handled = True;
    }
    return handled;
}

static Boolean
xi2_is_emulated_wheel_event(Display *dpy, const XEvent *event)
{
    Boolean matched = False;
    if (!dpy || !event || (event->type != ButtonPress && event->type != ButtonRelease))
        return False;
    if (event->xbutton.button < 4 || event->xbutton.button > 7)
        return False;
    _XmProcessLock();
    XmXi2DisplayState *st = xi2_find_display_locked(dpy);
    if (st && st->last_emu_ms != 0 && st->last_smooth_motion_ms != 0 &&
        (xi2_mono_ms() - st->last_emu_ms) <= 180ULL &&
        (xi2_mono_ms() - st->last_smooth_motion_ms) <= 250ULL &&
        st->last_emu_btn == event->xbutton.button) {
        matched = True;
    }
    _XmProcessUnlock();
    return matched;
}

static void
xi2_process_cookie_for_state(XmXi2DisplayState *st, Display *cookie_dpy, XGenericEventCookie *cookie)
{
    if (!st || !cookie_dpy || !cookie || cookie->extension != st->xi_opcode)
        return;

    Display *widget_dpy = st->display;
    Bool need_free = False;
    if (!cookie->data) {
        if (!XGetEventData(cookie_dpy, cookie))
            return;
        need_free = True;
    }

    int evtype = cookie->evtype;
    if (evtype == XM_XI2_EV_DEVICE_CHANGED) {
        _XmProcessLock();
        xi2_refresh_devices(st);
        _XmProcessUnlock();
    } else if (evtype == XM_XI2_EV_ENTER || evtype == XM_XI2_EV_LEAVE) {
        _XmProcessLock();
        for (int i = 0; i < st->dev_count; ++i) {
            st->devs[i].has_last[0] = False;
            st->devs[i].has_last[1] = False;
        }
        _XmProcessUnlock();
    } else if (evtype == XM_XI2_EV_BUTTON_PRESS && cookie->data) {
        const XmXi2DeviceEvent *de = (const XmXi2DeviceEvent *)cookie->data;
        if ((de->flags & XM_XI2_POINTER_EMULATED) != 0 && de->detail >= 4 && de->detail <= 7) {
            _XmProcessLock();
            st->last_emu_win = de->event;
            st->last_emu_btn = (unsigned int)de->detail;
            st->last_emu_ms = xi2_mono_ms();
            _XmProcessUnlock();
        }
    } else if (evtype == XM_XI2_EV_MOTION && cookie->data) {
        const XmXi2DeviceEvent *de = (const XmXi2DeviceEvent *)cookie->data;
        Boolean motion_emulated = ((de->flags & XM_XI2_POINTER_EMULATED) != 0);
        double dv120[2] = {0.0, 0.0};
        _XmProcessLock();
        for (int xi = 0; xi < st->xtest_dev_count; ++xi) {
            if (st->xtest_dev_ids[xi] == de->sourceid || st->xtest_dev_ids[xi] == de->deviceid) {
                motion_emulated = True;
                break;
            }
        }
        if (de->valuators.mask && de->valuators.values && de->valuators.mask_len > 0) {
            XmXi2DevScroll *ds = NULL;
            for (int i = 0; i < st->dev_count; ++i) {
                if (st->devs[i].deviceid == de->deviceid || st->devs[i].deviceid == de->sourceid) {
                    ds = &st->devs[i];
                    break;
                }
            }
            if (ds) {
                int max_bit = de->valuators.mask_len * 8;
                int v_idx = 0;
                for (int bit = 0; bit < max_bit; ++bit) {
                    if ((de->valuators.mask[bit >> 3] & (1u << (bit & 7))) == 0)
                        continue;
                    double cur_val = de->valuators.values[v_idx++];
                    for (int ax = 0; ax < 2; ++ax) {
                        if (ds->val_num[ax] == bit && fabs(ds->increment[ax]) > 1e-6) {
                            if (!motion_emulated && ds->has_last[ax]) {
                                double dval = cur_val - ds->last_val[ax];
                                if (fabs(dval) < fabs(ds->increment[ax]) * 64.0)
                                    dv120[ax] += (dval / ds->increment[ax]) * 120.0;
                            }
                            ds->last_val[ax] = cur_val;
                            ds->has_last[ax] = True;
                        }
                    }
                }
            }
        }
        if (fabs(dv120[0]) >= 0.05 || fabs(dv120[1]) >= 0.05)
            st->last_smooth_motion_ms = xi2_mono_ms();
        _XmProcessUnlock();

        if (fabs(dv120[0]) >= 0.05 || fabs(dv120[1]) >= 0.05) {
            Widget ev_w = XtWindowToWidget(widget_dpy, de->event);
            if (ev_w) {
                (void)_XmDispatchSmoothScrollValuator(
                    ev_w, de->event_x, de->event_y,
                    (unsigned int)de->mods.effective, dv120[0], dv120[1]);
            }
        }
    }

    if (need_free)
        XFreeEventData(cookie_dpy, cookie);
}

static Boolean
xm_xi2_generic_dispatcher(XEvent *event)
{
    if (!event || event->type != GenericEvent)
        return False;
    Display *dpy = event->xcookie.display;
    XtEventDispatchProc chain = NULL;

    _XmProcessLock();
    XmXi2DisplayState *st = xi2_find_display_locked(dpy);
    if (st)
        chain = st->prev_generic_disp;
    _XmProcessUnlock();

    if (!st || event->xcookie.extension != st->xi_opcode)
        return chain ? chain(event) : False;

    xi2_process_cookie_for_state(st, dpy, &event->xcookie);
    return chain ? chain(event) : True;
}

static void
xi2_observer_input_cb(XtPointer closure, int *source, XtInputId *id)
{
    (void)source;
    (void)id;
    XmXi2DisplayState *st = (XmXi2DisplayState *)closure;
    if (!st || !st->xi_dpy)
        return;
    for (;;) {
        XEvent ev;
        XErrorHandler prev_eh = XSetErrorHandler(xi2_ignore_xerror);
        int pending = XPending(st->xi_dpy);
        if (pending > 0)
            XNextEvent(st->xi_dpy, &ev);
        XSetErrorHandler(prev_eh);
        if (pending <= 0)
            break;
        if (ev.type == GenericEvent)
            xi2_process_cookie_for_state(st, st->xi_dpy, &ev.xcookie);
    }
}

void
_XmXi2AttachDisplay(Widget xm_display)
{
    Display *dpy;
    Display *xi_dpy = NULL;
    int xi_op = 0, ev_b = 0, err_b = 0;
    int maj = 2, min = 2;

    if (!xm_display)
        return;
    dpy = XtDisplay(xm_display);
    if (!dpy || XmWaylandIsActive(dpy))
        return;
    if (!XQueryExtension(dpy, "XInputExtension", &xi_op, &ev_b, &err_b))
        return;

    _XmProcessLock();
    if (xi2_find_display_locked(dpy) != NULL || !xi2_load_library_locked()) {
        _XmProcessUnlock();
        return;
    }
    _XmProcessUnlock();

    const char *dstr = XDisplayString(dpy);
    if (dstr && dstr[0])
        xi_dpy = XOpenDisplay(dstr);
    Display *query_dpy = xi_dpy ? xi_dpy : dpy;
    if (xi_dpy)
        (void)XQueryExtension(xi_dpy, "XInputExtension", &xi_op, &ev_b, &err_b);

    if (g_pXIQueryVersion(query_dpy, &maj, &min) != Success || maj < 2 || (maj == 2 && min < 1)) {
        if (xi_dpy)
            XCloseDisplay(xi_dpy);
        return;
    }

    XmXi2DisplayState *st = (XmXi2DisplayState *)XtCalloc(1, sizeof(*st));
    if (!st) {
        if (xi_dpy)
            XCloseDisplay(xi_dpy);
        return;
    }
    st->display = dpy;
    st->xi_dpy = xi_dpy;
    st->xm_display = xm_display;
    st->xi_opcode = xi_op;
    xi2_refresh_devices(st);

    if (xi_dpy) {
        unsigned char root_mask[2] = {0, 0};
        root_mask[XM_XI2_EV_DEVICE_CHANGED >> 3] |= (unsigned char)(1u << (XM_XI2_EV_DEVICE_CHANGED & 7));
        XmXi2EventMask em = {
            .deviceid = 0 /* XIAllDevices */,
            .mask_len = (int)sizeof(root_mask),
            .mask = root_mask,
        };
        (void)g_pXISelectEvents(xi_dpy, DefaultRootWindow(xi_dpy), &em, 1);
        XFlush(xi_dpy);
        XtAppContext app = XtWidgetToApplicationContext(xm_display);
        st->xi_input_id = XtAppAddInput(
            app, ConnectionNumber(xi_dpy), (XtPointer)XtInputReadMask,
            xi2_observer_input_cb, st);
    }

    _XmProcessLock();
    st->prev_generic_disp = XtSetEventDispatcher(dpy, GenericEvent, xm_xi2_generic_dispatcher);
    st->next = g_xi2_displays;
    g_xi2_displays = st;
    _XmProcessUnlock();
}

void
_XmXi2InstallShell(Widget shell)
{
    Display *dpy;
    Display *xi_dpy = NULL;
    if (!shell || shell->core.being_destroyed || !XtIsRealized(shell) || XtWindow(shell) == None)
        return;
    if (XmIsDragOverShell(shell))
        return;
    dpy = XtDisplay(shell);
    if (!dpy || XmWaylandIsActive(dpy))
        return;
    _XmProcessLock();
    XmXi2DisplayState *st = xi2_find_display_locked(dpy);
    if (st && st->xi_dpy && g_pXISelectEvents)
        xi_dpy = st->xi_dpy;
    _XmProcessUnlock();
    if (!xi_dpy)
        return;

    /* Synchronize the primary display connection so the X server processes
     * CreateWindow(XtWindow(shell)) before the separate XI2 observer connection
     * sends XISelectEvents for that window. Never XSync(xi_dpy) here: the
     * primary connection may hold XGrabServer (e.g. during drag-and-drop),
     * which would deadlock a round trip on xi_dpy, whereas XSync(dpy, False)
     * operates on the primary connection itself. Guard the observer calls
     * against any late BadWindow (e.g. rapid realize-and-destroy). */
    XSync(dpy, False);
    unsigned char mask_bits[2] = {0, 0};
    mask_bits[XM_XI2_EV_BUTTON_PRESS >> 3] |= (unsigned char)(1u << (XM_XI2_EV_BUTTON_PRESS & 7));
    mask_bits[XM_XI2_EV_MOTION >> 3]       |= (unsigned char)(1u << (XM_XI2_EV_MOTION & 7));
    mask_bits[XM_XI2_EV_ENTER >> 3]        |= (unsigned char)(1u << (XM_XI2_EV_ENTER & 7));
    mask_bits[XM_XI2_EV_LEAVE >> 3]        |= (unsigned char)(1u << (XM_XI2_EV_LEAVE & 7));
    XmXi2EventMask em = {
        .deviceid = XM_XI2_ALL_MASTER_DEVICES,
        .mask_len = (int)sizeof(mask_bits),
        .mask = mask_bits,
    };
    {
        XErrorHandler prev_eh = XSetErrorHandler(xi2_ignore_xerror);
        (void)g_pXISelectEvents(xi_dpy, XtWindow(shell), &em, 1);
        XFlush(xi_dpy);
        XSetErrorHandler(prev_eh);
    }
}

void
_XmXi2DetachDisplay(Display *display)
{
    XmXi2DisplayState *dead = NULL;
    if (!display)
        return;
    _XmProcessLock();
    XmXi2DisplayState **pp = &g_xi2_displays;
    while (*pp) {
        if ((*pp)->display == display) {
            dead = *pp;
            *pp = dead->next;
            (void)XtSetEventDispatcher(display, GenericEvent, dead->prev_generic_disp);
            break;
        }
        pp = &(*pp)->next;
    }
    _XmProcessUnlock();
    if (dead) {
        if (dead->xi_input_id)
            XtRemoveInput(dead->xi_input_id);
        if (dead->xi_dpy) {
            XErrorHandler prev_eh = XSetErrorHandler(xi2_ignore_xerror);
            XCloseDisplay(dead->xi_dpy);
            XSetErrorHandler(prev_eh);
        }
        XtFree((char *)dead);
    }
}

/************************************************************************
 *
 *  Destroy
 *	Clean up allocated resources when the widget is destroyed.
 *
 ************************************************************************/
static void
Destroy(
Widget wid )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) wid ;

    XtRemoveCallback(XtHooksOfDisplay(XtDisplay(wid)), XtNcreateHook,
                     WheelChildCreated, wid);
    if (sw->swindow.wheel_action_hook)
        XtRemoveActionHook(sw->swindow.wheel_action_hook);
    _XmProcessLock();
    if (g_wheel_press_snapshot.sw == sw)
        g_wheel_press_snapshot.sw = NULL;
    _XmProcessUnlock();
    CancelAutoDrag(sw);

    if (sw->swindow.scroll_frame_inited)
    {
        if (sw->swindow.scroll_frame_data->nav_list)
            XtFree((char*)sw->swindow.scroll_frame_data->nav_list);
        XtFree((char*)sw->swindow.scroll_frame_data);
    }

    if (sw->swindow.auto_drag_rects)
        XtFree((char*) sw->swindow.auto_drag_rects);
}


/************************************************************************
 *									*
 *  Resize								*
 *  Recompute the size of the scrolled window.				*
 *  Also update the auto Drag drop site rectangles                      *
 *  This function also clears the window and reexpose, so SetValues     *
 *  doesn't have to return True if it is going to resize.               *
 *									*
 ************************************************************************/
static void
Resize(
Widget wid )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) wid ;

    /* Application-defined variable layout (including MainWindow) has no
     * internal clip child. Only constant layout requires one. */
    if (sw->swindow.VisualPolicy != XmVARIABLE &&
        sw->swindow.ClipWindow == NULL)
	return;

    if (sw->swindow.VisualPolicy == XmVARIABLE)
        VariableLayout(sw);
    else
        ConstantLayout(sw);

    /* very expensive, redo that asap */
    if (XtIsRealized (wid))
    {
        XClearArea(XtDisplay(wid), XtWindow(wid), 0, 0,
            XtWidth(wid),XtHeight(wid), True);

    }

    if (sw->swindow.auto_drag_model == XmAUTO_DRAG_ENABLED)
    {
        UpdateAutoDrag(sw);
    }
}


/************************************************************************
 *									*
 * GetVariableSize - Figure out the size of the scrolledwindow based 	*
 *		on the current scrollbar + workwindow sizes.    	*
 *		non zero value for passed argument mean don't touch     *
 *									*
 ************************************************************************/
static void
GetVariableSize(
XmScrolledWindowWidget sw,
Dimension *pwidth,
Dimension *pheight)
{
    XmScrollBarWidget   hsb = sw->swindow.hScrollBar,
        vsb = sw->swindow.vScrollBar;
    Widget      w = sw->swindow.WorkWindow;
    Dimension       hsheight,vswidth;
    Dimension       hsbht = 0, vsbht = 0,
        shads = sw->manager.shadow_thickness * 2;

    if (ExistManaged(w))
    {
        if (ExistManaged((Widget) vsb))
        {
            vsbht = 2 * vsb->primitive.highlight_thickness;
            vswidth = scw_bounded_extent((long long)vsb->core.width +
                sw->swindow.pad + vsbht);
        } else vswidth = 0;

        if (ExistManaged((Widget) hsb))
        {
            hsbht = 2 * hsb->primitive.highlight_thickness;
            hsheight = scw_bounded_extent((long long)hsb->core.height +
                sw->swindow.pad + hsbht);
        } else hsheight = 0;

        if (!*pwidth)
            *pwidth = w->core.width + (2 * w->core.border_width) + vswidth +
                shads + hsbht + sw->swindow.XOffset + sw->swindow.WidthPad;
        if (!*pheight)
            *pheight = w->core.height + (2*w->core.border_width) + hsheight +
                shads + vsbht + sw->swindow.YOffset + sw->swindow.HeightPad;
    }
    else
    {
        if (!*pwidth) *pwidth = sw->core.width;
        if (!*pheight) *pheight = sw->core.height;
    }

    /* might still be null */
    if (!*pwidth) *pwidth = DEFAULT_SIZE ;
    if (!*pheight) *pheight = DEFAULT_SIZE ;

}


/************************************************************************
 *									*
 *  GeometryManager							*
 *									*
 ************************************************************************/
static XtGeometryResult
GeometryManager(
Widget w,
XtWidgetGeometry *request,
XtWidgetGeometry *reply )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget ) w->core.parent;
    XmScrollBarWidget hsb, vsb;
    XtGeometryResult  retval = XtGeometryNo;
    Dimension       newWidth,newHeight;
    int             parentWidth, parentHeight;
    Dimension       hsheight,vswidth;
    Dimension       hsbht, vsbht, bw, ht;
    XtWidgetGeometry  parent_request ;
    XmScrolledWindowConstraint swc = GetSWConstraint(w);

    CheckKids(sw);

    hsbht = vsbht = 0;
    reply->request_mode = 0;
    ht = sw->manager.shadow_thickness * 2;
    hsb = sw->swindow.hScrollBar;
    vsb = sw->swindow.vScrollBar;

    /* A thickness-only navigator request consumes content space in the
     * existing outer allocation. Both automatic and application-defined
     * scrollers must work when their parent refuses enlargement. Each layout
     * policy resizes its own clip/work area; query-only requests are inert. */
    if (((w == (Widget)vsb) &&
         (request->request_mode & ~XtCWQueryOnly) == CWWidth) ||
        ((w == (Widget)hsb) &&
         (request->request_mode & ~XtCWQueryOnly) == CWHeight)) {
        if ((IsWidth(request) && !request->width) ||
            (IsHeight(request) && !request->height)) return XtGeometryNo;
        if (!IsQueryOnly(request)) {
            XtWidgetProc resize;
            if (IsWidth(request)) w->core.width = request->width;
            if (IsHeight(request)) w->core.height = request->height;
            _XmProcessLock();
            resize = XtCoreProc(sw, resize);
            _XmProcessUnlock();
            (*resize)((Widget)sw);
        }
        return XtGeometryYes;
    }

    /****************
     *
     * Check the generic child: allow any position and size.
     * Application is responsible for proper geometry related to
     * scrollbars, clipwindow, etc. Application knows the layout
     * rules with margins, spacing, etc.
     * App also need to track the resize because generic children are
     * just ignored byt he SW.
     * Scrollbar requests that move or resize the sb in their allocated
     * area are treated as always yes, it's the appli responsabily
     * to not screw up the layout.
     * this doesn't handle multiple requests: both width and height for instance.
     ****************/
    if ((swc->child_type == XmGENERIC_CHILD) ||
        ((w  == (Widget) vsb) && (request->request_mode & CWY)) ||
        ((w  == (Widget) vsb) && (request->request_mode & CWHeight)) ||
        ((w  == (Widget) hsb) && (request->request_mode & CWX)) ||
        ((w  == (Widget) hsb) && (request->request_mode & CWWidth)))
    {
        if (!IsQueryOnly(request))
        {

            if (IsX(request)) w->core.x = request->x;
            if (IsY(request)) w->core.y = request->y;
            if (IsWidth(request)) w->core.width = request->width;
            if (IsHeight(request)) w->core.height = request->height;
            if (IsBorder(request)) w->core.border_width =
                    request->border_width;
        }
        return XtGeometryYes;
    }

    /****************
     *
     * Carry forward that ugly wart for scrolled primitives...
     *
     ****************/

    if (ExistManaged((Widget) vsb))
    {
        vsbht = 2 * vsb->primitive.highlight_thickness;
        if (ExistManaged(sw->swindow.WorkWindow)        &&
            XmIsPrimitive(sw->swindow.WorkWindow)           &&
            !(XmIsTraversable((Widget)sw->swindow.vScrollBar)))
            vsbht = 0;
        vswidth = scw_bounded_extent((long long)vsb->core.width +
	    sw->swindow.pad + vsbht);
    }
    else
        vswidth = 0;

    if (ExistManaged((Widget) hsb))
    {
        hsbht = 2 * hsb->primitive.highlight_thickness;
        if (ExistManaged(sw->swindow.WorkWindow)        &&
            XmIsPrimitive(sw->swindow.WorkWindow)           &&
            !(XmIsTraversable((Widget)sw->swindow.hScrollBar)))
            hsbht = 0;
        hsheight = scw_bounded_extent((long long)hsb->core.height +
	    sw->swindow.pad + hsbht);
    }
    else
        hsheight = 0;

    /****************
     *
     * Scrollbars
     ****************/

    /* we've allowed the other case before, deny this one */
    if ((w  == (Widget) vsb) && (request->request_mode & CWX))
        return( XtGeometryNo);
    if ((w  == (Widget) hsb) && (request->request_mode & CWY))
        return(XtGeometryNo);

    /* always deny borderwidth changes, too much work for nothing */
    if (((w  == (Widget) hsb) || (w  == (Widget) vsb)) &&
        (request->request_mode & CWBorderWidth))
        return(XtGeometryNo);                     /* border apply to both dimensions */

    if (((w == (Widget) hsb) && ((Dimension)w->core.y < sw->core.height)) ||
        ((w == (Widget) vsb) && ((Dimension)w->core.x < sw->core.width)))
    {
        /* Visible scrollbar request */

        /* we already eliminated the bad case */
        parentWidth = (int) sw->core.width;
        if(request->request_mode & CWWidth)
            parentWidth += (int) request->width - (int) w->core.width;
        parentHeight = (int) sw->core.height;
        if(request->request_mode & CWHeight)
            parentHeight += (int) request->height - (int) w->core.height;

        newWidth = (Dimension) ((parentWidth > 0) ? parentWidth : 0);
        newHeight = (Dimension) ((parentHeight > 0) ? parentHeight : 0);

        parent_request.request_mode = CWWidth | CWHeight;
        parent_request.width = newWidth ;
        parent_request.height = newHeight ;

        /* Stop here in the QueryOnly case */
        if (request->request_mode & XtCWQueryOnly)
        {
            parent_request.request_mode |= XtCWQueryOnly;
            return XtMakeGeometryRequest((Widget) sw, &parent_request, NULL);
        }

        /* else it's for real */
        retval = _XmMakeGeometryRequest((Widget) sw, &parent_request);

        if (retval == XtGeometryYes)
        {
            XtWidgetProc resize;

            /* update the child geometry fields */
            if (request->request_mode & CWBorderWidth)
                w->core.border_width = request->border_width;
            if (request->request_mode & CWWidth)
                w->core.width = request->width;
            if (request->request_mode & CWHeight)
                w->core.height = request->height;

            /* relayout moi - maybe need an instigator param here? */
            _XmProcessLock();
            resize = XtCoreProc(sw, resize);
            _XmProcessUnlock();
            (*resize) ((Widget) sw) ;
        }
        return(retval);

    }
    else if ((w == (Widget) hsb) || (w == (Widget) vsb))
    {
        /* Invisible scrollbar ok request */
        if (!(request->request_mode & XtCWQueryOnly))
        {
            if (request->request_mode & CWBorderWidth)
                w->core.border_width = request->border_width;
            if (request->request_mode & CWWidth)
                w->core.width = request->width;
            if (request->request_mode & CWHeight)
                w->core.height = request->height;
            if (request->request_mode & CWX)
                w->core.x = request->x;
            if (request->request_mode & CWY)
                w->core.y = request->y;
        }
        return XtGeometryYes;
    }

    /**********************
     *  ELSE IT COMES FROM THE WORKWINDOW
     **********************/

    /* APPLICATION_DEFINED: try to grow the SW */
    if (sw->swindow.VisualPolicy == XmVARIABLE)
    {

        if (request->request_mode & CWBorderWidth)
            bw = (request->border_width * 2);
        else
            bw = (w->core.border_width * 2);

        if(request->request_mode & CWWidth)
            newWidth = request->width + vswidth + ht + bw + hsbht
                + sw->swindow.XOffset + sw->swindow.WidthPad ;
        else
            newWidth = w->core.width + vswidth + ht + bw + hsbht
                + sw->swindow.XOffset + sw->swindow.WidthPad ;

        if(request->request_mode & CWHeight)
            newHeight = request->height + hsheight + ht + bw + vsbht
                + sw->swindow.YOffset + sw->swindow.HeightPad ;
        else
            newHeight = w->core.height + hsheight + ht + bw + vsbht
                + sw->swindow.YOffset + sw->swindow.HeightPad;

        parent_request.request_mode = CWWidth | CWHeight;
        parent_request.width = newWidth ;
        parent_request.height = newHeight ;

        /* Stop here in the QueryOnly case */
        if (request->request_mode & XtCWQueryOnly)
        {
            parent_request.request_mode |= XtCWQueryOnly;
            return XtMakeGeometryRequest((Widget) sw, &parent_request, NULL);
        }

        /* else it's for real */
        retval = _XmMakeGeometryRequest((Widget) sw, &parent_request);

#ifdef FIX_1474
        if (retval == XtGeometryNo && !(request->request_mode & CWWidth)) {
            parent_request.request_mode = CWHeight;
            retval = _XmMakeGeometryRequest((Widget) sw, &parent_request);
        }
#endif
        if (retval == XtGeometryYes)
        {
            XtWidgetProc resize;

            /* update the child geometry fields */
            if (request->request_mode & CWBorderWidth)
                w->core.border_width = request->border_width;
            if (request->request_mode & CWWidth)
                w->core.width = request->width;
            if (request->request_mode & CWHeight)
                w->core.height = request->height;

            /* relayout moi - maybe need an instigator param here ? */
            if (!XmIsMainWindow(sw))
            {
                _XmProcessLock();
                resize = XtCoreProc(sw, resize);
                _XmProcessUnlock();
                (*resize) ((Widget) sw);
            }
        }
        return(retval);
    }
    /* AUTOMATIC doesn't go thru here anymore, but use a trait */

    return XtGeometryNo;
}


/************************************************************************
 *
 *  UpdateOrigGeom trait method
 *
 *************************************<->***********************************/
static void
UpdateOrigGeom(Widget sf, Widget child, XtWidgetGeometry *geom)
{
    _XmSWNotifyGeoChange(sf, child, geom);
}


/************************************************************************
 *									*
 *  	_XmSWNotifyGeoChange	                                        *
 *        Used by the ClipWindow geometry manager.                      *
 *        could spare a trait method here, but that would add to the    *
 *        scrollFrame set, which has enough.                             *
 *									*
 ************************************************************************/
void
_XmSWNotifyGeoChange(
Widget sw,
Widget child,
XtWidgetGeometry *request)
{
    /* called from ClipW GM and ChangeManage */
    XtWidgetProc resize;

    if (child)
    {
        XmScrolledWindowConstraint swc = GetSWConstraint(child);
        /* child is the ClipWindow child */

        /* reset original/set child position */
        if (request->request_mode & CWX)
        {
            swc->orig_x = request->x ;
        }

        if (request->request_mode & CWY)
        {
            swc->orig_y = request->y ;
        }
    }

    /* Just call Layout, which does all the scrollbars management */

    if (XtIsRealized(sw))
    {
        _XmProcessLock();
        resize = XtCoreProc(sw, resize);
        _XmProcessUnlock();
        (*resize)(sw) ;
    }
}


/************************************************************************
 *									*
 *  ChangeManaged - called whenever there is a change in the managed	*
 *		    set.						*
 *									*
 ************************************************************************/
static void
ChangeManaged(
Widget wid )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) wid ;
    XtWidgetGeometry desired ;
    XtWidgetProc resize;

    if (sw->swindow.FromResize) return;

    CheckKids(sw);

    if (sw->swindow.VisualPolicy == XmVARIABLE)
    {
        /* the first time, only attemps to change non specified sizes */
        if (!XtIsRealized(wid))
        {
            desired.width = XtWidth(wid) ;        /* might be 0 */
            desired.height = XtHeight(wid) ;      /* might be 0 */
        }
        else
        {
            desired.width = 0 ;
            desired.height = 0 ;
        }

#ifdef FIX_1474
        GetVariableSize(sw, &desired.width, &desired.height);
        desired.request_mode = CWWidth;
        (void) _XmMakeGeometryRequest(wid, &desired);

        desired.request_mode = CWHeight;
        (void) _XmMakeGeometryRequest(wid, &desired);
#else
        GetVariableSize(sw, &desired.width, &desired.height);
        desired.request_mode = (CWWidth | CWHeight);
        (void) _XmMakeGeometryRequest(wid, &desired);
#endif
    }

    _XmProcessLock();
    resize = XtCoreProc(sw, resize);
    _XmProcessUnlock();
    (*resize) (wid) ;

    XmeNavigChangeManaged(wid);
}


/************************************************************************
 *									*
 *  QueryGeometry - Query proc for the scrolled window.			*
 *									*
 *  This routine will examine the geometry passed in an recalculate our	*
 *  width/height as follows:  if either the width or height is set, we	*
 *  take that as our new size, and figure out the other dimension to be	*
 *  the minimum size we need to be to display the entire child.  Note	*
 *  that this will only happen in auto mode, with as_needed display 	*
 *  policy.								*
 *									*
 ************************************************************************/
static XtGeometryResult
QueryGeometry(
Widget wid,
XtWidgetGeometry *request,
XtWidgetGeometry *ret )
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) wid ;
    Dimension          MyWidth, MyHeight, KidHeight, KidWidth;
    Widget         w;
    XmScrollBarWidget  hsb, vsb;
    Dimension          hsheight,vswidth;
    Dimension          hsbht, vsbht, ht;
    XtWidgetGeometry   desired, preferred;
    XtGeometryResult retval = XtGeometryYes;

    ret -> request_mode = 0;
    w = sw->swindow.WorkWindow;
    hsb = sw->swindow.hScrollBar;
    vsb = sw->swindow.vScrollBar;

    /****************
     *
     * If the request mode is zero, fill out out default height & width.
     *
     ****************/
    if (request->request_mode == 0)
    {
        if ((sw->swindow.VisualPolicy == XmCONSTANT) ||
            (!sw->swindow.WorkWindow))
        {
            ret->width = sw->core.width;
            ret->height = sw->core.height;
            ret->request_mode = (CWWidth | CWHeight);
            return (XtGeometryAlmost);
        }
        hsbht = vsbht = 0;
        ht = sw->manager.shadow_thickness * 2;

        desired.request_mode = 0;
        XtQueryGeometry(sw->swindow.WorkWindow, &desired, &preferred);

        KidWidth = preferred.width;
        KidHeight = preferred.height;
        if (ExistManaged((Widget) vsb))
        {
            vsbht = 2 * vsb->primitive.highlight_thickness;
            vswidth = vsb->core.width + sw->swindow.pad + vsbht;
        }
        else
            vswidth = 0;

        if (ExistManaged((Widget) hsb))
        {
            hsbht = 2 * hsb->primitive.highlight_thickness;
            hsheight = hsb->core.height + sw->swindow.pad + hsbht;
        }
        else
            hsheight = 0;

        if (ExistManaged(w))
        {
            ret->width = KidWidth + (2 * w->core.border_width) + vswidth +
                ht + hsbht + sw->swindow.XOffset + sw->swindow.WidthPad;
            ret->height = KidHeight  + (2 * w->core.border_width) + hsheight +
                ht + vsbht + sw->swindow.YOffset + sw->swindow.HeightPad;
        }
        else
        {
            ret->width = sw->core.width;
            ret->height = sw->core.height;
        }
        ret->request_mode = (CWWidth | CWHeight);
        return (XtGeometryAlmost);
    }

    /****************
     *
     * If app mode, or static scrollbars, or no visible kid,
     * accept the new size, and return our current size for any
     * missing dimension.
     *
     ****************/
    if ((sw->swindow.ScrollPolicy == XmAPPLICATION_DEFINED) ||
        (!ExistManaged(w)))
    {
        if (!(request -> request_mode & CWWidth))
        {
            ret->request_mode |= CWWidth;
            ret->width = sw->core.width;
            retval = XtGeometryAlmost;
        }
        if (!(request -> request_mode & CWHeight))
        {
            ret->request_mode |= CWHeight;
            ret->height = sw->core.height;
            retval = XtGeometryAlmost;
        }
        return(retval);
    }

    /****************
     *
     * Else look for the specified dimension, and set the other size so that we
     * just enclose the child.
     * If the new size would cause us to lose the scrollbar, figure
     * out the other dimension as well and return that, too.
     *
     ****************/

    hsbht = vsbht = 0;
    ht = sw->manager.shadow_thickness * 2;
    hsb = sw->swindow.hScrollBar;
    vsb = sw->swindow.vScrollBar;

    if ((request -> request_mode & CWWidth) &&
        (request -> request_mode & CWHeight)&&
        (sw->swindow.ScrollBarPolicy == XmAS_NEEDED))
    {
        ret->height = w->core.height + (2 * w->core.border_width) +
            ht + sw->swindow.YOffset + sw->swindow.HeightPad;
        ret->width = w->core.width + (2 * w->core.border_width) +
            ht + sw->swindow.XOffset + sw->swindow.WidthPad;
        ret->request_mode |= (CWWidth | CWHeight);
        return(XtGeometryAlmost);
    }

    if (request -> request_mode & CWHeight)
    {

        MyHeight = request->height - sw->swindow.YOffset -
            sw->swindow.HeightPad - ht;

        if (((w->core.height + (2 * w->core.border_width)) > MyHeight) ||
            (sw->swindow.ScrollBarPolicy == XmSTATIC))
        {
            vsbht = 2 * vsb->primitive.highlight_thickness;
            vswidth = vsb->core.width + sw->swindow.pad;
        }
        else
        {
            vswidth = 0;
            ret->request_mode |= CWHeight;
            ret->height = w->core.height + (2 * w->core.border_width) +
                ht + sw->swindow.YOffset + sw->swindow.HeightPad;
        }

        ret->request_mode |= CWWidth;
        ret->width = w->core.width + (2 * w->core.border_width) + vswidth +
            ht + vsbht + sw->swindow.XOffset + sw->swindow.WidthPad;
        retval = XtGeometryAlmost;
    }

    if (request -> request_mode & CWWidth)
    {
        MyWidth = request->width - sw->swindow.XOffset -
            sw->swindow.WidthPad - ht;

        if (((w->core.width + (2 * w->core.border_width)) > MyWidth) ||
            (sw->swindow.ScrollBarPolicy == XmSTATIC))
        {
            hsbht = 2 * hsb->primitive.highlight_thickness;
            hsheight = hsb->core.height + sw->swindow.pad;
        }
        else
        {
            hsheight = 0;
            ret->request_mode |= CWWidth;
            ret->width = w->core.width + (2 * w->core.border_width) +
                ht + sw->swindow.XOffset + sw->swindow.WidthPad;
        }

        ret->request_mode |= CWHeight;
        ret->height = w->core.height + (2 * w->core.border_width) + hsheight +
            ht + hsbht + sw->swindow.YOffset + sw->swindow.HeightPad;
        retval = XtGeometryAlmost;
    }

    return(retval);
}


/************************************************************************
 *									*
 *  SetValues								*
 *									*
 ************************************************************************/
/*ARGSUSED*/
static Boolean
SetValues(
Widget cw,
Widget rw,
Widget nw,
ArgList args,                                     /* unused */
Cardinal *num_args )                              /* unused */
{
    XmScrolledWindowWidget current = (XmScrolledWindowWidget) cw ;
    XmScrolledWindowWidget request = (XmScrolledWindowWidget) rw ;
    XmScrolledWindowWidget new_w = (XmScrolledWindowWidget) nw ;
    Boolean Flag = FALSE;

    /*******************
     * check validity first
     *******************/

    CheckKids(new_w);

    if(!XmRepTypeValidValue( XmRID_SCROLL_BAR_DISPLAY_POLICY,
        new_w->swindow.ScrollBarPolicy, (Widget) new_w))
    {
        new_w->swindow.ScrollBarPolicy = current->swindow.ScrollBarPolicy;
    }

    if (request->swindow.ScrollPolicy != current->swindow.ScrollPolicy)
    {
        XmeWarning( (Widget) new_w, SWMessage6);
        new_w->swindow.ScrollPolicy = current->swindow.ScrollPolicy;
    }

    if (request->swindow.VisualPolicy != current->swindow.VisualPolicy)
    {
        XmeWarning( (Widget) new_w, SWMessage7);
        new_w->swindow.VisualPolicy = current->swindow.VisualPolicy;
    }

    if ((new_w->swindow.VisualPolicy == XmVARIABLE) &&
        (request->swindow.ScrollBarPolicy == XmAS_NEEDED))
    {
        XmeWarning( (Widget) new_w, SWMessage8);
        new_w->swindow.ScrollBarPolicy = XmSTATIC;
    }

    if (new_w->swindow.ScrollPolicy == XmAUTOMATIC)
    {
        if (new_w->swindow.hScrollBar != current->swindow.hScrollBar)
        {
            XmeWarning( (Widget) new_w, SWMessage9);
            new_w->swindow.hScrollBar = current->swindow.hScrollBar;
        }
        if (new_w->swindow.vScrollBar != current->swindow.vScrollBar)
        {
            XmeWarning( (Widget) new_w, SWMessage9);
            new_w->swindow.vScrollBar = current->swindow.vScrollBar;
        }
    }

    if (new_w->swindow.ClipWindow != current->swindow.ClipWindow)
    {
        XmeWarning( (Widget) new_w, SWMessage10);
        new_w->swindow.ClipWindow = current->swindow.ClipWindow;
    }

    if(!XmRepTypeValidValue( XmRID_SCROLL_BAR_PLACEMENT,
        new_w->swindow.Placement, (Widget) new_w))
    {
        new_w->swindow.Placement = current->swindow.Placement;
    }

    /* In AUTOMATIC, we explicitly forbid changing the workArea,
       because the clipWindow reparenting can't be undone or done at this
       point.
       The only way to swicth between workArea is to destroy the current one,
       which would set it to NULL internally, and recreate it so
       that InsertChild takes it

    if (new_w->swindow.ScrollPolicy == XmAUTOMATIC) {
        if (new_w->swindow.WorkWindow != current->swindow.WorkWindow) {
        XmeWarning((Widget) new_w, SWMessage2);
        new_w->swindow.WorkWindow = current->swindow.WorkWindow;
    }
    }*/

    /*******************
     * then check if there needs to be a relayout of the internals
     * Here we choose not to grow or shrink the SW if one of those
     * change, we just relayout everything in the current boundaries.
     ********************/
    if ((new_w->swindow.WidthPad != current->swindow.WidthPad) ||
        (new_w->swindow.HeightPad != current->swindow.HeightPad) ||
        (new_w->manager.shadow_thickness!=current->manager.shadow_thickness)||
        (new_w->swindow.pad != current->swindow.pad) ||
        (new_w->swindow.Placement != current->swindow.Placement)  ||
        (new_w->swindow.ScrollBarPolicy != current->swindow.ScrollBarPolicy))
    {
        XtWidgetProc resize;

        new_w->swindow.XOffset = new_w->swindow.WidthPad;
        new_w->swindow.YOffset = new_w->swindow.HeightPad;
        /* relayout moi, resize will rexpose as well */
        _XmProcessLock();
        resize = XtCoreProc(new_w, resize);
        _XmProcessUnlock();
        (*resize)(nw) ;
    }

    /* the following can only happen in APP_DEFINED mode */
    if ((new_w->swindow.hScrollBar != current->swindow.hScrollBar)||
        (new_w->swindow.vScrollBar != current->swindow.vScrollBar)||
        (new_w->swindow.WorkWindow != current->swindow.WorkWindow))
    {

        /* set our core geometry to the needed size -
           no resizePolicy here...
           See comment in MainW.c for this realized check */
        if (XtIsRealized((Widget)new_w))
        {
            new_w->core.width = 0 ;
            new_w->core.height = 0 ;
            GetVariableSize(new_w, &new_w->core.width, &new_w->core.height);
        }
    }

    if (new_w->swindow.auto_drag_model != current->swindow.auto_drag_model)
    {

        if (new_w->swindow.auto_drag_model == XmAUTO_DRAG_ENABLED)
        {
            Arg s_args[5];
            Cardinal n ;

            /* moving from disable to enable, allocate the rects the
               first time thru */
            if (new_w->swindow.auto_drag_rects == NULL)
                new_w->swindow.auto_drag_rects =
                    XtCalloc(1, sizeof(AutoDragRectsRec));

            if (new_w->swindow.auto_drag_rects == NULL)
            {
                new_w->swindow.auto_drag_model = XmAUTO_DRAG_DISABLED;
                return False;
            }

            /* reinstall the D&D callback on the potential scrollbars */
            n = 0 ;
            XtSetArg(s_args[n], XmNdropProc, HandleDrop), n++ ;
            XtSetArg(s_args[n], XmNdragProc, HandleDrag), n++ ;
            XtSetArg(s_args[n], XmNnumImportTargets, 0), n++ ;
            XtSetArg(s_args[n], XmNimportTargets, NULL), n++ ;
            assert(n <= XtNumber(s_args));
            if (new_w->swindow.hScrollBar)
                XmDropSiteRegister((Widget)new_w->swindow.hScrollBar,
                    s_args, n);
            if (new_w->swindow.vScrollBar)
                XmDropSiteRegister((Widget)new_w->swindow.vScrollBar,
                    s_args, n);
        }
        else
        {
            Widget auto_drag_widget = NULL;
            AutoDragClosure *auto_drag_closure =
                (AutoDragClosure *)current->swindow.auto_drag_closure;

            if (auto_drag_closure != NULL)
                auto_drag_widget = auto_drag_closure->widget;
            /* XtSetValues evaluates this method on a prospective widget
               copy.  The timer and closure live on the current instance;
               retire them there before the new resource copy is committed. */
            CancelAutoDrag(current);
            new_w->swindow.auto_drag_timer = 0;
            new_w->swindow.auto_drag_closure = NULL;
            if (auto_drag_widget != NULL)
                XmDropSiteEndUpdate(auto_drag_widget);
            /* moving from enable to disable, unregister the d&d site
               but leave the drag_rect around */
            if (new_w->swindow.hScrollBar)
                XmDropSiteUnregister((Widget)new_w->swindow.hScrollBar);
            if (new_w->swindow.vScrollBar)
                XmDropSiteUnregister((Widget)new_w->swindow.vScrollBar);
        }
    }

    return (Flag);
}


/************************************************************************
 *
 *  Constraint Initialize
 *
 *************************************<->***********************************/
/*ARGSUSED*/
static void
ConstraintInitialize(
Widget rw,                                        /* unused */
Widget nw,
ArgList args,                                     /* unused */
Cardinal *num_args )                              /* unused */
{
    XmScrolledWindowConstraint swc;

    if (!XtIsRectObj (nw)) return;

    swc = GetSWConstraint(nw);

    if ((swc->child_type != (unsigned char) RESOURCE_DEFAULT) &&
        (!XmRepTypeValidValue(XmRID_SCROLLED_WINDOW_CHILD_TYPE,
        swc->child_type, nw)))
    {
        swc->child_type = (unsigned char) RESOURCE_DEFAULT;
    }

    /* for all children, get their original position.
       It actually only matter for clipped children, but quicker this way */
    swc->orig_x = nw->core.x ;
    swc->orig_y = nw->core.y ;
}


/***************************************
   No ConstraintSetValues.  Because of the reparenting to the clipwindow,
   it won't be called in all cases anyway. ClipWindow could get one,
   and here one as well, with the only benefit to reject wrong
   childType setting, not worth it IHMO. The tracking od the set position
   is done in the ClipWindow geometry manager for the clipped kid, which
   calls the notifygeochange API
 ***************************************/

/************************************************************************
 *
 *  ScrollFrame Init trait method
 *
 *************************************<->***********************************/
static void
ScrollFrameInit (
Widget sf,
XtCallbackProc moveCB,
Widget scrollable)
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) sf ;

    if (sw->swindow.scroll_frame_inited) return ;

    sw->swindow.scroll_frame_inited = True ;

    sw->swindow.scroll_frame_data = (XmScrollFrameData)
        XtMalloc(sizeof(XmScrollFrameDataRec));

    if (sw->swindow.scroll_frame_data == NULL) {
	sw->swindow.scroll_frame_inited = False;
	return;
    }

    sw->swindow.scroll_frame_data->num_nav_list = 0 ;
    sw->swindow.scroll_frame_data->nav_list = NULL ;
    sw->swindow.scroll_frame_data->num_nav_slots = 0 ;

    sw->swindow.scroll_frame_data->move_cb = moveCB ;
    sw->swindow.scroll_frame_data->scrollable = scrollable ;
}


/************************************************************************
 *
 *  GetInfo
 *	scrolledwindow is a 2 dimensional frame.
 *
 ************************************************************************/
static Boolean
GetInfo(
Widget sf,
Cardinal * dimension,
Widget ** nav_list,
Cardinal * num_nav_list)
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) sf ;

    if (dimension) *dimension = 2 ;               /* two dimensional frame */

    if (sw->swindow.scroll_frame_inited)
    {

        if (nav_list) *nav_list = sw->swindow.scroll_frame_data->nav_list ;
        if (num_nav_list)
            *num_nav_list = sw->swindow.scroll_frame_data->num_nav_list ;
    }

    return sw->swindow.scroll_frame_inited ;
}


/************************************************************************
 *
 *  AddNavigator trait method
 *
 *************************************<->***********************************/
static void
AddNavigator(
Widget sf,
Widget nav,
Mask dimMask)
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) sf ;

    /* check if already initialized scrollFrame */
    if (!sw->swindow.scroll_frame_inited)
    {
        XmScrollFrameTrait sf_trait = (XmScrollFrameTrait)
            XmeTraitGet((XtPointer) XtClass(sf), XmQTscrollFrame);

        /* not inited yet: it's a non ScrolledList/Text APP_DEFINED
           or AUTOMATIC scrolled window.
           Initialize now, when the first navigator is added.
           We cannot give any good move callback to install on the other
           navigators, so use NULL. In this case, we rely on the navigators
           to have their own callback prior to be added to the navigator list */
        sf_trait->init(sf, (XtCallbackProc) NULL, (Widget) NULL);
    }

    /* now scroll_frame_data is always valid */
    _XmSFAddNavigator(sf, nav, dimMask,  sw->swindow.scroll_frame_data);
}


/************************************************************************
 *
 *  RemoveNavigator trait method
 *
 *************************************<->***********************************/
static void
RemoveNavigator(
Widget sf,
Widget nav)
{
    XmScrolledWindowWidget sw = (XmScrolledWindowWidget) sf ;

    if (sw->swindow.scroll_frame_inited)
        _XmSFRemoveNavigator(sf, nav, sw->swindow.scroll_frame_data);
}


/************************************************************************
 *									*
 *  	_XmSWGetClipArea
 *        Used by the Traversal code.
 *         - widget specifies a child of the clipwindow.
 *	   - rect returns the area of the clip window (in root window
 *	     coordinates) where that child can appear.
 *	   - returns True is successful, otherwise False.
 *    (For a clip window with only one work window this will
 *     degenerate to the root bounds of the clip window itself)
 *
 ************************************************************************/

Boolean
_XmSWGetClipArea(Widget widget,
XRectangle *rect)
{
    XmClipWindowWidget clip = (XmClipWindowWidget) XtParent(widget);
    XmScrolledWindowWidget sw;
    Cardinal i ;
    Widget child ;
    XmScrolledWindowConstraint swc;
    Position root_x, root_y ;

    /* reality check */
    if (!clip || !XmIsClipWindow(clip)) return False ;
    sw = (XmScrolledWindowWidget) XtParent(clip);
    if (!sw) return False ;

    /* init with the clipwindow frame */
    rect->x = 0 ;
    rect->y = 0 ;
    rect->width = clip->core.width ;
    rect->height = clip->core.height ;

    /* loop thru the clip children, and for each partially scrollable
       babie, modify the returned rect. This assumes a WORK_AREA (all
       scrollable) kid is the target, some SCROLL_HOR or VERT sibling
       are obscuring it, and since we only return ONE rectangle, we
       special case the header (y=0) or the first column (x=0) child */
    for (i = 0; i < clip->composite.num_children; i++)
    {
        child = clip->composite.children[i];
        if (ExistManaged(child))
        {
            swc = GetSWConstraint(child);
            if (swc->child_type == XmSCROLL_HOR)
            {
                /* this one doesn't move vertically. If its y is 0
                   takes its height as the new y of our rectangle, if
                   its y is not 0, it becomes our rect height (everything
                   below its y is considered unaccessible) */
                if (child->core.y == 0)
                {
                    rect->y = child->core.height ;
                    rect->height -= child->core.height ;
                } else
                rect->height = child->core.y ;
            } else
            if (swc->child_type == XmSCROLL_HOR)
            {
                /* same thing for x */
                if (child->core.x == 0)
                {
                    rect->x = child->core.width ;
                    rect->width -= child->core.width ;
                } else
                rect->width = child->core.x ;
            }
        }
    }

    /* root coordinates is wanted. (Xt doesn't seem to allow for
       rect to be passed in and out at the same time) */
    XtTranslateCoords((Widget)clip, rect->x, rect->y,
        &root_x, &root_y);
    rect->x = root_x ;
    rect->y = root_y ;

    return True;
}


/************************************************************************
 *									*
 * Public API Functions							*
 *									*
 ************************************************************************/

/************************************************************************
 *									*
 * XmScrolledWindowSetAreas - set a new widget set.			*
 *		a NULL means: don't change the parameter        	*
 *        - deprecated in favor of SetValues, which it uses             *
 ************************************************************************/
void
XmScrolledWindowSetAreas(
Widget w,
Widget hscroll,
Widget vscroll,
Widget wregion )
{
    Arg args[5] ;
    Cardinal n;

    if (w == NULL)
        return;

    n = 0;
    if (hscroll)
    {
        XtSetArg (args[n], XmNhorizontalScrollBar, hscroll); n++;
    }
    if (vscroll)
    {
        XtSetArg (args[n], XmNverticalScrollBar, vscroll); n++;
    }
    if (wregion)
    {
        XtSetArg (args[n], XmNworkWindow, wregion); n++;
    }
    XtSetValues(w, args, n);
}


/************************************************************************
 *									*
 * XmCreateScrolledWindow - hokey interface to XtCreateWidget.		*
 *									*
 ************************************************************************/
Widget
XmCreateScrolledWindow(
Widget parent,
char *name,
ArgList args,
Cardinal argCount )
{

    return (XtCreateWidget(name, xmScrolledWindowWidgetClass,
        parent, args, argCount ));
}

Widget 
XmVaCreateScrolledWindow(
        Widget parent,
        char *name,
        ...)
{
    register Widget w;
    va_list var;
    int count;
    
    Va_start(var,name);
    count = XmeCountVaListSimple(var);
    va_end(var);

    
    Va_start(var, name);
    w = XmeVLCreateWidget(name, 
                         xmScrolledWindowWidgetClass,
                         parent, False, 
                         var, count);
    va_end(var);   
    return w;
}

Widget
XmVaCreateManagedScrolledWindow(
        Widget parent,
        char *name,
        ...)
{
    Widget w = NULL;
    va_list var;
    int count;
    
    Va_start(var, name);
    count = XmeCountVaListSimple(var);
    va_end(var);
    
    Va_start(var, name);
    w = XmeVLCreateWidget(name, 
                         xmScrolledWindowWidgetClass,
                         parent, True, 
                         var, count);
    va_end(var);   
    return w;
}

/***************************************************************************
  DESIGN NOTES:

  InsertChild takes care of setting the internal scrollbar or workarea
  fields to the last inserted child.

  The previous kid might still be hanging around in the managed child list
  if the application hasn't done something about it.

  In the regular case, one creates a SW, add kids and everything is fine.
  (and SetAreas or SetValues is a NoOp).
If the appli creates another kid as the workarea for instance
(same problem for another scrollbar in APP_DEFINED), it becomes the
current workarea and it is on top by default - no problem.
Now if the application switches the 2 workareas and reset the first one
as the current workarea using XtSetValues, who is responsible for
raising it on top (or lowering, or unmapping - the other) ?
I'd say SetValues deals with that situation using RaiseWidget.

When a child is deleted, if it is a current resource, the internal
field is NULLed, otherwise, it is just deleted from the child list.
(ChangeManaged is called for the relayout).

***************************************************************************/
