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
 * 
 */
/*
 * HISTORY
 */
/* $XConsortium: LabelI.h /main/5 1995/07/13 17:31:52 drk $ */
#ifndef _XmLabelI_h
#define _XmLabelI_h

#include <Xm/LabelP.h>
#include <Xm/MenuT.h>

#ifdef __cplusplus
extern "C" {
#endif


/********    Private Function Declarations    ********/

/* clear_background is False when the caller has painted the label surface. */
extern void _XmRedisplayLabel(Widget, XEvent *, Region, Boolean clear_background);

extern void _XmCalcLabelDimensions(Widget wid) ;
extern void _XmLabelCloneMenuSavvy(WidgetClass, XmMenuSavvyTrait);
extern char* _XmCBNameActivate(void);
extern char* _XmCBNameValueChanged(void);
extern void _XmLabelCalcTextRect(Widget wid) ;

/* Default item padding for buttons in menu bars, pulldowns and popups.
 * Returns the classic 2-pixel margin outside menus; logical values are
 * scaled to the widget's DPI. */
extern Dimension _XmMenuItemDefaultMargin(Widget w, Boolean vertical);
extern void _XmMenuItemMarginWidthDefault(Widget w, int offset, XrmValue *value);
extern void _XmMenuItemMarginHeightDefault(Widget w, int offset, XrmValue *value);
/* Menu pane metrics: accelerator gap, toggle indicator and spacing, and the
 * classic space around menu separators, all scaled to the widget's DPI. */
extern Dimension _XmLabelAccPad(Widget w);
extern Dimension _XmMenuToggleIndicatorDim(Widget w, Dimension line_height);
extern void _XmMenuToggleSpacingDefault(Widget w, int offset, XrmValue *value);
extern Dimension _XmMenuSeparatorPadding(Widget w);


/********    End Private Function Declarations    ********/


#ifdef __cplusplus
}  /* Close scope of 'extern "C"' declaration which encloses file. */
#endif

#endif /* _XmLabelI_h */
/* DON'T ADD ANYTHING AFTER THIS #endif */
