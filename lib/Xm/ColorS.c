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

/************************************************************
 *       INCLUDE FILES
 ************************************************************/
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <ctype.h>
#include <limits.h>
#include <stdint.h>

#include "ColorSP.h"

#include <Xm/Xm.h>
#include <Xm/VaSimpleP.h>

#include <Xm/ButtonBox.h>
#include <Xm/Scale.h>
#include <Xm/ScrolledW.h>
#include <Xm/List.h>
#include <Xm/RowColumn.h>
#include <Xm/ToggleB.h>
#include <Xm/Frame.h>
#include <Xm/Label.h>

#include <Xm/ExtP.h>
#include "XmI.h"

/************************************************************
 *       TYPEDEFS AND DEFINES
 ************************************************************/

#define SUPERCLASS ((WidgetClass) &xmManagerClassRec)

static Dimension
ColorSelectorDimension(long long value)
{
    if (value <= 0)
	return (Dimension)0;
    if (value > (long long)USHRT_MAX)
	return (Dimension)USHRT_MAX;
    return (Dimension)value;
}

static Position
ColorSelectorPosition(long long value)
{
    if (value < (long long)SHRT_MIN)
	return (Position)SHRT_MIN;
    if (value > (long long)SHRT_MAX)
	return (Position)SHRT_MAX;
    return (Position)value;
}

static uint64_t
ColorSelectorAddDimension(uint64_t total, uint64_t amount)
{
    if (total >= (uint64_t)USHRT_MAX ||
	amount > (uint64_t)USHRT_MAX - total)
	return (uint64_t)USHRT_MAX;
    return total + amount;
}

static int
ColorSelectorChannelValue(int value)
{
    if (value < 0)
	return 0;
    if (value > 255)
	return 255;
    return value;
}

static Boolean
ParseColorChannels(const char *line,
		   unsigned short *red,
		   unsigned short *green,
		   unsigned short *blue)
{
    const char *cursor = line;
    unsigned short *channels[3] = { red, green, blue };
    int i;

    if (line == NULL || red == NULL || green == NULL || blue == NULL)
	return False;
    for (i = 0; i < 3; ++i) {
	char *end;
	unsigned long value;

	errno = 0;
	value = strtoul(cursor, &end, 10);
	if (errno == ERANGE || end == cursor || value > USHRT_MAX)
	    return False;
	*channels[i] = (unsigned short)value;
	cursor = end;
	if (i != 2) {
	    if (!isspace((unsigned char)*cursor))
		return False;
	    while (isspace((unsigned char)*cursor))
		++cursor;
	}
    }
    return *cursor == '\0' || isspace((unsigned char)*cursor);
}

/************************************************************
 *       MACROS
 ************************************************************/

/************************************************************
 *       GLOBAL DECLARATIONS
 ************************************************************/

extern void 		XmeNavigChangeManaged(Widget);

/************************************************************
 *       STATIC FUNCTION DECLARATIONS
 ************************************************************/

static void ChangeManaged(Widget w);
static void ClassInitialize(void), Destroy(Widget), Resize(Widget);
static void ClassPartInitialize(WidgetClass w_class);
static void Initialize(Widget, Widget, ArgList, Cardinal *);
static Boolean SetValues(Widget, Widget, Widget, ArgList, Cardinal *);
static XtGeometryResult GeometryHandler(Widget, XtWidgetGeometry *, 
					XtWidgetGeometry *);
static XtGeometryResult QueryGeometry(Widget, XtWidgetGeometry *,
				      XtWidgetGeometry *);

static Boolean UpdateColorWindow(XmColorSelectorWidget, Boolean);
static Boolean color_name_changed(XmColorSelectorWidget, char *);
static Boolean FindColor(XmColorSelectorWidget, int *);
static Boolean CvtStringToColorMode(Display *, XrmValuePtr, Cardinal *,
				    XrmValuePtr, XrmValuePtr, XtPointer *);
static Boolean DefaultVisualDisplay(XmColorSelectorWidget, Pixel, XColor, char *);

static void CalcPreferredSize(XmColorSelectorWidget, Dimension *, Dimension *);
static void SelectColor(XmColorSelectorWidget);
static void slider_changed(Widget, XtPointer, XtPointer);
static void list_selected(Widget, XtPointer, XtPointer);
static void change_mode(Widget, XtPointer, XtPointer);
static void new_mode(XmColorSelectorWidget, XmColorMode);
static void compute_size(XmColorSelectorWidget);
static void read_rgb_file(XmColorSelectorWidget, ArgList, Cardinal, Boolean);
static void SetSliders(XmColorSelectorWidget);

static void CreateColorSliders(XmColorSelectorWidget, ArgList, Cardinal);
static void CreateSelectorRadio(XmColorSelectorWidget, ArgList, Cardinal);
static void CreateColorWindow(XmColorSelectorWidget, ArgList, Cardinal);
static ArgList ColorSelectorMergeArgLists(ArgList, Cardinal, ArgList,
					 Cardinal, Cardinal *);
static void NoPrivateColormaps(XmColorSelectorWidget, Pixel, XColor, char *);
static void PrivateColormaps(XmColorSelectorWidget, Pixel, XColor, char *);

#ifdef notdef
static void CreateTypes(XmColorSelectorWidget, Widget, ArgList, Cardinal);
#endif

static int CmpColors(const void *, const void *);
static char *find_name(char *);
static int GetVisual(XmColorSelectorWidget);

static void GetValues_XmNredSliderLabel ( Widget w, int n, XtArgVal *value) ;
static void GetValues_XmNgreenSliderLabel( Widget w, int n, XtArgVal *value) ;
static void GetValues_XmNblueSliderLabel( Widget w, int n, XtArgVal *value) ;
static void GetValues_XmNcolorListTogLabel( Widget w, int n, XtArgVal *value) ;
static void GetValues_XmNsliderTogLabel( Widget w, int n, XtArgVal *value) ;
static void GetValues_XmNnoCellError( Widget w, int n, XtArgVal *value) ;
static void GetValues_XmNfileReadError( Widget w, int n, XtArgVal *value) ;

/************************************************************
 *       STATIC DECLARATIONS
 ************************************************************/

static XtResource resources[] =
{
  {
    XmNcolorMode, XmCColorMode, XmRXmColorMode,
    sizeof(XmColorMode), XtOffsetOf(XmColorSelectorRec, cs.color_mode),
    XmRImmediate, (XtPointer) XmScaleMode
  },

  {
    XmNcolorName, XmCString, XmRString,
    sizeof(String), XtOffsetOf(XmColorSelectorRec, cs.color_name),
    XmRString, "White"
  },
#ifdef VMS    
  {
    XmNrgbFile, XmCString, XmRString,
    sizeof(String), XtOffsetOf(XmColorSelectorRec, cs.rgb_file),
    XmRString, (XtPointer) "sys$manager:decw$rgb.dat"
  },
#else
  {
    XmNrgbFile, XmCString, XmRString,
    sizeof(String), XtOffsetOf(XmColorSelectorRec, cs.rgb_file),
    XmRString, (XtPointer) "/usr/lib/X11/rgb.txt"
  },
#endif
  {
    XmNmarginWidth, XmCMargin, XmRHorizontalDimension,
    sizeof(Dimension), XtOffsetOf(XmColorSelectorRec, cs.margin_width),
    XmRImmediate, (XtPointer) 2
  },

  {
    XmNmarginHeight, XmCMargin, XmRVerticalDimension,
    sizeof(Dimension), XtOffsetOf(XmColorSelectorRec, cs.margin_height),
    XmRImmediate, (XtPointer) 2
  },

  {
    XmNredSliderLabel, XmCSliderLabel, XmRXmString,
    sizeof(XmString), XtOffsetOf(XmColorSelectorRec, cs.strings.slider_labels[0]),
    XmRString, (XtPointer) "Red"
  },

  {
    XmNgreenSliderLabel, XmCSliderLabel, XmRXmString,
    sizeof(XmString), XtOffsetOf(XmColorSelectorRec, cs.strings.slider_labels[1]),
    XmRString, (XtPointer) "Green"
  },

  {
    XmNblueSliderLabel, XmCSliderLabel, XmRXmString,
    sizeof(XmString), XtOffsetOf(XmColorSelectorRec, cs.strings.slider_labels[2]),
    XmRString, (XtPointer) "Blue"
  },

  {
    XmNcolorListTogLabel, XmCTogLabel, XmRXmString,
    sizeof(XmString), XtOffsetOf(XmColorSelectorRec, cs.strings.tog_labels[0]),
    XmRString, (XtPointer) "Color List"
  },

  {
    XmNsliderTogLabel, XmCTogLabel, XmRXmString,
    sizeof(XmString), XtOffsetOf(XmColorSelectorRec, cs.strings.tog_labels[1]),
    XmRString,(XtPointer)"Color Sliders"
  },

  {
    XmNnoCellError, XmCNoCellError, XmRXmString,
    sizeof(XmString), XtOffsetOf(XmColorSelectorRec, cs.strings.no_cell_error),
    XmRString, (XtPointer)"\n\nNo Color Cell Available!"
  },

  {
    XmNfileReadError, XmCFileReadError, XmRXmString,
    sizeof(XmString), XtOffsetOf(XmColorSelectorRec, cs.strings.file_read_error),
    XmRString, (XtPointer)"Could not read rgb.txt file:"
  }
};	

static XmSyntheticResource get_resources[] =
{
  {
    XmNmarginWidth, sizeof(Dimension),
    XtOffsetOf(XmColorSelectorRec, cs.margin_width),
    XmeFromHorizontalPixels, (XmImportProc) XmeToHorizontalPixels
  },

  {
    XmNmarginHeight, sizeof(Dimension),
    XtOffsetOf(XmColorSelectorRec, cs.margin_height),
    XmeFromVerticalPixels, (XmImportProc) XmeToVerticalPixels
  },

  {
    XmNredSliderLabel, sizeof(XmString),
    XtOffsetOf(XmColorSelectorRec, cs.strings.slider_labels[0]), 
    GetValues_XmNredSliderLabel, NULL
  },

  {
    XmNgreenSliderLabel, sizeof(XmString),
    XtOffsetOf(XmColorSelectorRec, cs.strings.slider_labels[1]),
    GetValues_XmNgreenSliderLabel, NULL
  },

  {
    XmNblueSliderLabel, sizeof(XmString),
    XtOffsetOf(XmColorSelectorRec, cs.strings.slider_labels[2]), 
    GetValues_XmNblueSliderLabel, NULL
  },

  {
    XmNcolorListTogLabel, sizeof(XmString),
    XtOffsetOf(XmColorSelectorRec, cs.strings.tog_labels[0]), 
    GetValues_XmNcolorListTogLabel, NULL
  },

  {
    XmNsliderTogLabel, sizeof(XmString),
    XtOffsetOf(XmColorSelectorRec, cs.strings.tog_labels[1]),
    GetValues_XmNsliderTogLabel, NULL
  },

  {
    XmNnoCellError, sizeof(XmString),
    XtOffsetOf(XmColorSelectorRec, cs.strings.no_cell_error),
    GetValues_XmNnoCellError, NULL
  },

  {
    XmNfileReadError, sizeof(XmString),
    XtOffsetOf(XmColorSelectorRec, cs.strings.file_read_error),
    GetValues_XmNfileReadError, NULL
  }
};

XmColorSelectorClassRec xmColorSelectorClassRec = {
  { /* core fields */
    /* superclass               */      SUPERCLASS,
    /* class_name               */      "XmColorSelector",
    /* widget_size              */      sizeof(XmColorSelectorRec),
    /* class_initialize         */      ClassInitialize,
    /* class_part_initialize    */      ClassPartInitialize,
    /* class_inited             */      False,
    /* initialize               */      Initialize,
    /* initialize_hook          */      NULL,
    /* realize                  */      XtInheritRealize,
    /* actions                  */      NULL,
    /* num_actions              */      (Cardinal)0,
    /* resources                */      (XtResource*)resources,
    /* num_resources            */      XtNumber(resources),
    /* xrm_class                */      NULLQUARK,
    /* compress_motion          */      True,
    /* compress_exposure        */      True,
    /* compress_enterleave      */      True,
    /* visible_interest         */      False,
   /* destroy                  */      Destroy,
    /* resize                   */      Resize,
    /* expose                   */      NULL,
    /* set_values               */      SetValues,
    /* set_values_hook          */      NULL,
    /* set_values_almost        */      XtInheritSetValuesAlmost,
    /* get_values_hook          */      NULL,
    /* accept_focus             */      NULL,
    /* version                  */      XtVersion,
    /* callback_private         */      NULL,
    /* tm_table                 */      XtInheritTranslations,
    /* query_geometry           */      (XtGeometryHandler) QueryGeometry,
    /* display_accelerator      */      XtInheritDisplayAccelerator,
    /* extension                */      NULL,
  },
  {            /* composite_class fields */
    /* geometry_manager   	*/      GeometryHandler,
    /* change_managed     	*/      ChangeManaged,
    /* insert_child       	*/      XtInheritInsertChild,
    /* delete_child       	*/      XtInheritDeleteChild,
    /* extension          	*/      NULL,
  },
  {            /* constraint_class fields */
   /* resource list        	*/ 	NULL,
   /* num resources        	*/ 	0,
   /* constraint size      	*/ 	sizeof(XmColorSelectorConstraintRec),
   /* destroy proc         	*/ 	NULL,
   /* init proc            	*/ 	NULL,
   /* set values proc      	*/ 	NULL,
   /* extension            	*/ 	NULL,
  },
  {            /* manager_class fields */
   /* default translations   	*/      XtInheritTranslations,
   /* syn_resources          	*/      get_resources,
   /* num_syn_resources      	*/      XtNumber(get_resources),
   /* syn_cont_resources     	*/      NULL,
   /* num_syn_cont_resources 	*/      0,
   /* parent_process         	*/      NULL,
   /* extension              	*/      NULL,
  },
  {	      /* color_selector_class fields */
    /* mumble 		  	*/	NULL,
  }
};

WidgetClass xmColorSelectorWidgetClass = (WidgetClass)&xmColorSelectorClassRec;

/************************************************************
 *       STATIC CODE
 ************************************************************/

/*      Function Name: ClassInitialize
 *      Description:   Called to initialize class specific information.
 *      Arguments:     widget_class - the widget class.
 *      Returns:       none.
 */

static void 
ClassInitialize(void)
{
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((__unused__))
#endif
    XmColorSelectorClassRec *wc = &xmColorSelectorClassRec;

    XtSetTypeConverter(XmRString, XmRXmColorMode,
		       CvtStringToColorMode,
		       NULL, (Cardinal) 0, XtCacheAll, NULL);
}

/*
 * ClassPartInitialize sets up the fast subclassing for the widget.
 */
static void 
#ifdef _NO_PROTO
ClassPartInitialize(w_class)
        WidgetClass w_class ;
#else
ClassPartInitialize(WidgetClass w_class)
#endif /* _NO_PROTO */
{
    _XmFastSubclassInit (w_class, XmCOLORSELECTOR_BIT);
}



/*      Function Name: Initialize
 *      Description:   Called to initialize information specific
 *                     to this widget.
 *      Arguments:     request - what was originally requested.
 *                     set - what will be created (our superclasses have
 *                           already mucked with this)
 *                     args, num_args - The arguments passed to
 *                                      the creation call.
 *      Returns:       none.
 */

/* ARGSUSED */
static void 
Initialize(Widget request, Widget set, ArgList args, Cardinal *num_args)
{
    XmColorSelectorWidget	csw = (XmColorSelectorWidget)set;
    Dimension			width, height;
    String 			temp;
    char			message_buffer[BUFSIZ];
    ArgList 			f_args;
    Cardinal 			f_num_args;
    Widget			button;

    if (request == NULL || set == NULL || num_args == NULL ||
        (*num_args != 0 && args == NULL) ||
	!XtIsSubclass(set, xmColorSelectorWidgetClass))
	return;

    _XmFilterArgs(args, *num_args, xm_std_filter, &f_args, &f_num_args);

    /*
     * Initialize important values.
     */
    
    XmColorS_good_cell(csw) = False;

    temp = XmColorS_color_name(csw);
    XmColorS_color_name(csw) = NULL;
    XmColorS_list(csw) = NULL;

    CreateColorSliders(csw, f_args, f_num_args);
    CreateSelectorRadio(csw, f_args, f_num_args);
    CreateColorWindow(csw, f_args, f_num_args);

    XmColorS_rgb_file(csw) = XtNewString(XmColorS_rgb_file(csw));
    XmColorS_colors(csw) = NULL;
    read_rgb_file(csw, f_args, f_num_args, True);

    if (!color_name_changed(csw, temp)) {
        snprintf(message_buffer, BUFSIZ, XmNunparsableColorMsg, temp);
	XmeWarning((Widget)set, message_buffer);

	(void) color_name_changed(csw, "White");
    }

    slider_changed(NULL, (XtPointer) csw, NULL);

    CalcPreferredSize(csw, &width, &height);
    
    if ( csw->core.width < 1 )
	csw->core.width = width;

    if ( csw->core.height < 1 )
	csw->core.height = height;

    new_mode(csw, XmColorS_color_mode(csw));
    button = XmColorS_chose_mode(csw)[XmColorS_color_mode(csw)];
    if (button != NULL)
	XmToggleButtonSetState(button, True, False);

    XtFree((XtPointer) f_args);

    {
    int i;
    XmString replacement;
    for( i = 0; i < 3; i++ )
	{
	replacement = XmStringCopy(XmColorS_strings(csw).slider_labels[i]);
	if (replacement != NULL)
	    XmColorS_strings(csw).slider_labels[i] = replacement;
	}
    for (i = 0; i< XmColorSelector_NUM_TOGGLES; i++) 
	{
	replacement = XmStringCopy(XmColorS_strings(csw).tog_labels[i]);
	if (replacement != NULL)
	    XmColorS_strings(csw).tog_labels[i] = replacement;
	}
    replacement = XmStringCopy(XmColorS_strings(csw).file_read_error);
    if (replacement != NULL)
	XmColorS_strings(csw).file_read_error = replacement;
    replacement = XmStringCopy(XmColorS_strings(csw).no_cell_error);
    if (replacement != NULL)
	XmColorS_strings(csw).no_cell_error = replacement;
    }

}

/*      Function Name: Destroy
 *      Description:   Called to destroy this widget.
 *      Arguments:     w - Color Selector Widget to destroy.
 *      Returns:       none.
 */

/* ARGSUSED */
static void	
Destroy(Widget w)
{
    XmColorSelectorWidget	csw = (XmColorSelectorWidget)w;

    if (XmColorS_good_cell(csw)) {
    	XFreeColors(XtDisplay(csw), csw->core.colormap,
		    &XmColorS_color_pixel(csw), 1, 0);
    }

    XtFree((char*) XmColorS_colors(csw));
    XtFree((char*) XmColorS_color_name(csw));
    XtFree((char*) XmColorS_rgb_file(csw));

    {
    int i;
    for( i = 0; i < 3; i++ ) 
    	XmStringFree(XmColorS_strings(csw).slider_labels[i]);
    for (i = 0; i< XmColorSelector_NUM_TOGGLES; i++) 
	XmStringFree(XmColorS_strings(csw).tog_labels[i]);
    XmStringFree(XmColorS_strings(csw).file_read_error);
    XmStringFree(XmColorS_strings(csw).no_cell_error); 
    }
}

/*      Function Name: Resize
 *      Description:   Called when this widget has been resized.
 *      Arguments:     w - Color Selector Widget to realize.
 *      Returns:       none.
 */

/* ARGSUSED */
static void	
Resize(Widget w)
{
    compute_size((XmColorSelectorWidget)w);
}

static Boolean AreDiff(char *s1, char *s2)
{
	if (s1 && !s2)	return True;
	if (s2 && !s1)	return True;
	if (!s1 && !s2)	return False;
	/* they exist; now safe to do strcmp */
	return strcmp(s1, s2) != 0;
}

/*      Function Name: SetValues
 *      Description:   Called when some widget data needs to be modified on-
 *                     the-fly.
 *      Arguments:     current - the current (old) widget values.
 *                     request - before superclassed have changed things.
 *                     set - what will acutally be the new values.
 *                     args, num_args - the arguments in the list.
 *      Returns:       none
 */

/* ARGSUSED */
static Boolean 
SetValues(Widget current, Widget request, Widget set, 
	  ArgList args, Cardinal *num_args)
{
    XmColorSelectorWidget	csw = (XmColorSelectorWidget)set;
    XmColorSelectorWidget	curr = (XmColorSelectorWidget)current;
    String rgb_file_copy;
    String color_name_copy;
    Boolean rgb_file_changed;

    if (current == NULL || request == NULL || set == NULL ||
	 num_args == NULL || (*num_args != 0 && args == NULL) ||
	 !XtIsSubclass(current, xmColorSelectorWidgetClass) ||
	 !XtIsSubclass(request, xmColorSelectorWidgetClass) ||
	 !XtIsSubclass(set, xmColorSelectorWidgetClass))
	return False;

    /*
     * Pass argument list through to all children.
     */
    
    {
	ArgList f_args;
	Cardinal f_num_args;

	_XmFilterArgs(args, *num_args, xm_std_filter, &f_args, &f_num_args);
	_XmSetValuesOnChildren(set, f_args, f_num_args);
	XtFree((XtPointer) f_args);
    }
    
    if (XmColorS_color_mode(curr) != XmColorS_color_mode(csw))
    {
	new_mode(csw, XmColorS_color_mode(csw));
	if (XmColorS_chose_mode(csw)[XmColorS_color_mode(csw)] != NULL)
	    XmToggleButtonSetState(
		XmColorS_chose_mode(csw)[XmColorS_color_mode(csw)], True, True);
    }

    /* 
    ** Don't compare pointers; they are allocated, so passing the same file
    ** in twice will trip this expensive function unless we compare the 
    ** values of the strings (when they exist)
    */
    if (XmColorS_rgb_file(curr) != XmColorS_rgb_file(csw))
    {
	rgb_file_changed = AreDiff(XmColorS_rgb_file(curr),
				   XmColorS_rgb_file(csw));
	rgb_file_copy = XmColorS_rgb_file(csw) != NULL
	    ? XtNewString(XmColorS_rgb_file(csw)) : NULL;
	if (XmColorS_rgb_file(csw) == NULL || rgb_file_copy != NULL)
	{
	    XtFree((char*) XmColorS_rgb_file(curr));
	    XmColorS_rgb_file(csw) = rgb_file_copy;
	    if (rgb_file_changed)
		read_rgb_file(csw, NULL, 0, False);
	}
	else
	    XmColorS_rgb_file(csw) = XmColorS_rgb_file(curr);
    }

    if ((XmColorS_margin_height(curr) != XmColorS_margin_height(csw)) ||
	(XmColorS_margin_width(curr) != XmColorS_margin_width(csw)))
    {
	compute_size(csw);
    }

    if (XmColorS_color_name(curr) != XmColorS_color_name(csw))
    {
	String		oldValue;	/* old color name, will free. */
	String		newValue;	/* new color name, allocate   */
	char            string_buffer[BUFSIZ];
	
	oldValue = XmColorS_color_name(curr);
	newValue = XmColorS_color_name(csw);
	
	if (!streq(newValue, oldValue)) 
	{
	    /*
	     * Color name changed will automatically free the old 
	     * value on success...
	     */

	    XmColorS_color_name(csw) = oldValue; /* so it free's the right thing. */
	    if (!color_name_changed(csw, newValue)) {
		snprintf(string_buffer, BUFSIZ, XmNunparsableColorMsg, newValue);
		XmeWarning(set, string_buffer);

		XmColorS_color_name(csw) = oldValue;
	    }
	}
	else {
	    color_name_copy = newValue != NULL ? XtNewString(newValue) : NULL;
	    if (newValue == NULL || color_name_copy != NULL)
	    {
		XtFree(oldValue);
		XmColorS_color_name(csw) = color_name_copy;
	    }
	    else
		XmColorS_color_name(csw) = oldValue;
	}
    }

    {
    int i;
    XmString replacement;
    for( i = 0; i < 3; i++ )
	{
    	if (XmColorS_strings(curr).slider_labels[i] != XmColorS_strings(csw).slider_labels[i])
		{
		replacement = XmStringCopy(XmColorS_strings(csw).slider_labels[i]);
		if (replacement != NULL) {
		    XmStringFree(XmColorS_strings(curr).slider_labels[i]);
		    XmColorS_strings(csw).slider_labels[i] = replacement;
		    if (XmColorS_sliders(csw)[i] != NULL)
			XtVaSetValues(XmColorS_sliders(csw)[i], XmNtitleString,
				      XmColorS_strings(csw).slider_labels[i], NULL);
		} else {
		    XmColorS_strings(csw).slider_labels[i] =
			XmColorS_strings(curr).slider_labels[i];
		}
		}
	}
    for (i = 0; i< XmColorSelector_NUM_TOGGLES; i++) 
	{
	if (XmColorS_strings(curr).tog_labels[i] != XmColorS_strings(csw).tog_labels[i])
		{
		replacement = XmStringCopy(XmColorS_strings(csw).tog_labels[i]);
		if (replacement != NULL) {
		    XmStringFree(XmColorS_strings(curr).tog_labels[i]);
		    XmColorS_strings(csw).tog_labels[i] = replacement;
		    if (XmColorS_chose_mode(csw)[i] != NULL)
			XtVaSetValues(XmColorS_chose_mode(csw)[i], XmNlabelString,
				      XmColorS_strings(csw).tog_labels[i], NULL);
		} else {
		    XmColorS_strings(csw).tog_labels[i] =
			XmColorS_strings(curr).tog_labels[i];
		}
		}
	}

	if (XmColorS_strings(curr).file_read_error != XmColorS_strings(csw).file_read_error)
	{
		replacement = XmStringCopy(XmColorS_strings(csw).file_read_error);
		if (replacement != NULL) {
		    XmStringFree(XmColorS_strings(curr).file_read_error);
		    XmColorS_strings(csw).file_read_error = replacement;
		} else {
		    XmColorS_strings(csw).file_read_error =
			XmColorS_strings(curr).file_read_error;
		}
	}
	if (XmColorS_strings(curr).no_cell_error != XmColorS_strings(csw).no_cell_error)
	{
		replacement = XmStringCopy(XmColorS_strings(csw).no_cell_error);
		if (replacement != NULL) {
		    XmStringFree(XmColorS_strings(curr).no_cell_error);
		    XmColorS_strings(csw).no_cell_error = replacement;
		} else {
		    XmColorS_strings(csw).no_cell_error =
			XmColorS_strings(curr).no_cell_error;
		}
	}
    }

    return FALSE;
}

/*      Function Name: GeometryHandler
 *      Description:   handles request from children for size changes.
 *      Arguments:     child - the child to change.
 *                     request - desired geometry of child.
 *                     result - what will be allowed if almost.
 *      Returns:       status.
 */

/* ARGSUSED */
static XtGeometryResult
GeometryHandler(Widget w, XtWidgetGeometry *request, XtWidgetGeometry *result)
{
    return(XtGeometryNo);
}

/*	Function Name: QueryGeometry
 *	Description:   Called when my parent wants to know what size
 *                     I would like to be.
 *	Arguments:     w - the widget to check.
 *                     indended - constriants imposed by the parent.
 *                     preferred - what I would like.
 *	Returns:       See Xt Manual.
 */
    
static XtGeometryResult 
QueryGeometry(Widget w,XtWidgetGeometry *intended, XtWidgetGeometry *preferred)
{
    CalcPreferredSize((XmColorSelectorWidget) w, 
		      &(preferred->width), &(preferred->height));

    return(_XmHWQuery(w, intended, preferred));
}

/*	Function Name: ChangeManaged
 *	Description: Called when a management change happens.
 *	Arguments: w - the csw widget.
 *	Returns: none
 */

static void
ChangeManaged(Widget w)
{
    compute_size((XmColorSelectorWidget) w);

    XmeNavigChangeManaged(w);
}

/************************************************************
 * Type Converters.
 ************************************************************/

/*      Function Name: 	CvtStringToColorMode
 *      Description:   	Converts a string to a ColorMode
 *      Arguments:     	dpy - the X Display.
 *                     	args, num_args - *** NOT USED ***
 *                     	from - contains the string to convert.
 *                     	to - contains the converted node state.
 *                      junk - *** NOT USED *** .
 *      Returns:       	
 */

/* ARGSUSED */
static Boolean
CvtStringToColorMode(Display *dpy, XrmValuePtr args, Cardinal *num_args,
		     XrmValuePtr from, XrmValuePtr to, XtPointer * junk)
{
    static XmColorMode	mode;
    char		lowerName[BUFSIZ];

    XmCopyISOLatin1LoweredN(lowerName, sizeof(lowerName), (char *)from->addr);
    
    if (streq(lowerName, "listmode"))
	mode = XmListMode;
    else if (streq(lowerName, "scalemode"))
	mode = XmScaleMode;
    else {
        XtDisplayStringConversionWarning(dpy, from->addr, XmRXmColorMode);
        return(False);          /* Conversion failed. */
    }

    to->size = sizeof(XmColorMode);
    if ( to->addr == NULL ) {
        to->addr = (XtPointer)&mode;
        return(True);
    }
    else if ( to->size >= sizeof(XmColorMode) ) {
	XmColorMode *state = (XmColorMode *) to->addr;
	
	*state = mode;
	return(True);
    }

    return(False);
}

/************************************************************
 *      LOCAL CODE
 ************************************************************/

/*	Function Name: CalcPreferredSize
 *	Description: Calculates the size this widget would prefer to be.
 *	Arguments: csw - the color selector widget.
 *  RETURNED       width, height - preferred size of the color selector.
 *	Returns: none.
 */

static void 
CalcPreferredSize(XmColorSelectorWidget csw, 
		  Dimension *width, Dimension *height)
{
    XtWidgetGeometry geo;
    Widget *childP;
	uint64_t preferred_width = 0, preferred_height = 0;
	
    ForAllChildren(csw, childP) {	
	uint64_t child_width, child_height;

	if (*childP == XmColorS_bb(csw))
	    continue;

	(void)XtQueryGeometry(*childP, NULL, &geo);
	
	child_width = (uint64_t)geo.width + 2 * (uint64_t)geo.border_width;
	if (child_width > preferred_width)
	    preferred_width = child_width > (uint64_t)USHRT_MAX ?
		(uint64_t)USHRT_MAX : child_width;
	
	child_height = (uint64_t)geo.height + 2 * (uint64_t)geo.border_width;
	if (XmColorS_color_window(csw) != NULL &&
	    *childP == XtParent(XmColorS_color_window(csw)) )
	    continue;
	else if ( *childP == XmColorS_scrolled_list(csw) )	
	    preferred_height = ColorSelectorAddDimension(preferred_height,
		child_height + child_height / 3);
	else
	    preferred_height = ColorSelectorAddDimension(preferred_height,
		child_height);

	preferred_height = ColorSelectorAddDimension(preferred_height,
	    (uint64_t)XmColorS_margin_height(csw));
    }

    preferred_width = ColorSelectorAddDimension(preferred_width,
	2 * (uint64_t)XmColorS_margin_width(csw));
    preferred_height = ColorSelectorAddDimension(preferred_height,
	2 * (uint64_t)XmColorS_margin_height(csw));
    *width = ColorSelectorDimension((long long)preferred_width);
    *height = ColorSelectorDimension((long long)preferred_height);
}

/*      Function Name: 	color_name_changed
 *      Description:   	Change in the color name string.
 *      Arguments:     	csw - the color selector widget.
 *                     	name - the color name.
 *      Returns:       	True if successful
 */

/* ARGSUSED */
static Boolean
color_name_changed(XmColorSelectorWidget csw, char *name)
{
    String old_val = XmColorS_color_name(csw);
    String replacement;

    if ( name == NULL ) {
	XmColorS_color_name(csw) = NULL;
	XtFree((XtPointer) old_val);
	return(True);
    }

    replacement = XtNewString(name);
    if (replacement == NULL)
	return(False);

    XmColorS_color_name(csw) = replacement;

    if (!UpdateColorWindow(csw, True)) {
	XtFree((XtPointer) XmColorS_color_name(csw));
	XmColorS_color_name(csw) = old_val;
	return(False);
    }
    
    SetSliders(csw);
    SelectColor(csw);
    XtFree((XtPointer) old_val);
    return(True);
}

/*	Function Name: SetSliders
 *	Description: Sets the values in the color sliders.
 *	Arguments: csw - the color selector widget.
 *	Returns: none
 */

static void
SetSliders(XmColorSelectorWidget csw)
{
    static Arg args[] = {
	{ XmNvalue, (XtArgVal) NULL },
    };

    if (XmColorS_sliders(csw)[0] != NULL) {
	args[0].value = (XtArgVal) XmColorS_slider_red(csw);
	XtSetValues(XmColorS_sliders(csw)[0], args, XtNumber(args));
	}

    if (XmColorS_sliders(csw)[1] != NULL) {
	args[0].value = (XtArgVal) XmColorS_slider_green(csw);
	XtSetValues(XmColorS_sliders(csw)[1], args, XtNumber(args));
	}

    if (XmColorS_sliders(csw)[2] != NULL) {
	args[0].value = (XtArgVal) XmColorS_slider_blue(csw);
	XtSetValues(XmColorS_sliders(csw)[2], args, XtNumber(args));
	}
}

/*	Function Name: SelectColor
 *	Description: Selects the color in the list that corrosponds
 *                   to the current values of the RGB sliders.
 *	Arguments: csw - the color selector widget.
 *	Returns: none.
 */

static void 
SelectColor(XmColorSelectorWidget csw)
{
    int color_num;

    if (XmColorS_list(csw) == NULL)
	return;

    if (FindColor(csw, &color_num)) {
	XmListSelectPos(XmColorS_list(csw), color_num + 1, False);
	XmListSetBottomPos(XmColorS_list(csw), color_num + 1);
    }
    else
	XmListDeselectAllItems(XmColorS_list(csw));
}


/*	Function Name:	EndsInDigits
 *	Description:	Determines if a string ends in a digit
 *	Returns:	True if it does
 */

static int
EndsInDigits(char *str)
{
    register char *c;

    if (str == NULL || *str == '\0')
	return False;

    c = str;
    while(*c != '\0') c++;	/* advance to end of string marker */
    c--;			/* back to the last character */
	if(isascii((unsigned char)*c) && isdigit((unsigned char)*c))
	return True;
    
    return False;
}

/*	Function Name: FindColor
 *	Description: Finds the index into the colors array associated with
 *                   the current slider values.  Attempts to find the slot
 *		     with a the best matching name.
 *	Arguments: csw - The color selector widget.
 * RETURNED        color_num - The color index that was found. 
 *	Returns: True if color was found, false otherwise.
 *
 * NOTE: if False is returned then color_num has an undefined value.
 */

static Boolean
FindColor(XmColorSelectorWidget csw, int *color_num)
{
    register ColorInfo *ptr;
    register int i, red, green, blue;
    
    /*
     * Obtain the color settings from the ColorSelector
     * data structure
     */
    red = XmColorS_slider_red(csw);
    green = XmColorS_slider_green(csw);
    blue = XmColorS_slider_blue(csw);
    ptr = XmColorS_colors(csw);
    
    /*
     * Flag for finding color value
     */
    *color_num = -1;
    
    /*
     * Find color within the exisiting colormap assigned to
     * ColorSelector
     */
    for (i = 0; i < XmColorS_num_colors(csw); i++, ptr++) 
    {
	if ((ptr->red == red) && (ptr->green == green) && (ptr->blue == blue))
	{
	    if( *color_num < 0 ) 
		*color_num = i;
	    
	    /* Only change the selected color if it is better in some way */
	    if(XmColorS_color_name(csw)) {
		if(XmColorS_color_name(csw)[0] == '#')
		    *color_num = i;

		if(streq(XmColorS_color_name(csw), ptr->name) ||
		   streq(XmColorS_color_name(csw), ptr->no_space_lower_name)) 
		{	
		    *color_num = i;
		    return(True);
		}	
	    }
	    if(! EndsInDigits(ptr->name)) {
	        *color_num = i;
		return(True);
	    }
	}
    }

    return(*color_num >= 0);
}

/*      Function Name: 	slider_changed
 *      Description:   	One of the sliders was pressed
 *      Arguments:     	w - the slider widget.
 *                     	csw - the color selector.
 *                     	scale - the scale widget callback struct.
 *      Returns:       	none.
 */

/* ARGSUSED */
static void
slider_changed(Widget w, XtPointer csw_ptr, XtPointer scale_ptr)
{
    XmColorSelectorWidget csw = (XmColorSelectorWidget) csw_ptr;
    XmScaleCallbackStruct *scale = (XmScaleCallbackStruct *) scale_ptr;

    if (scale_ptr != NULL) {	/* Set a new value. */
	if (w == XmColorS_sliders(csw)[0])
	    XmColorS_slider_red(csw) = ColorSelectorChannelValue(scale->value);
	else if(w == XmColorS_sliders(csw)[1])
	    XmColorS_slider_green(csw) = ColorSelectorChannelValue(scale->value);
	else if(w == XmColorS_sliders(csw)[2])
	    XmColorS_slider_blue(csw) = ColorSelectorChannelValue(scale->value);
    }

    UpdateColorWindow(csw, False);
}

/*	Function Name: UpdateColorWindow
 *	Description: Updates the color window display.
 *	Arguments: csw - the color selector widget.
 *                 use_name - if TRUE then use the color name to update.
 *                            if FALSE then use the color sliders to update.
 *	Returns: True if successful
 */

static Boolean
UpdateColorWindow(XmColorSelectorWidget csw, Boolean use_name)
{
    int index;
    XColor color;
    Pixel foreground;
    char buf[XmColorSelector_COLOR_NAME_SIZE], new_label[BUFSIZ];
    char *new_name;

    if (!use_name) /* Update color names */
    {	
	char	*freeMe;
	int red, green, blue;
	freeMe = XmColorS_color_name(csw);
	red = ColorSelectorChannelValue(XmColorS_slider_red(csw));
	green = ColorSelectorChannelValue(XmColorS_slider_green(csw));
	blue = ColorSelectorChannelValue(XmColorS_slider_blue(csw));
	XmColorS_slider_red(csw) = red;
	XmColorS_slider_green(csw) = green;
	XmColorS_slider_blue(csw) = blue;
	(void) snprintf(buf, sizeof(buf), "#%02x%02x%02x", red, green, blue);

	if (FindColor(csw, &index)) 
	{
	    new_name = XtNewString(XmColorS_colors(csw)[index].name);
	    if (new_name == NULL)
		return(False);
	    XmColorS_color_name(csw) = new_name;
	    snprintf(new_label, sizeof(new_label), "%s (%s)",
		     XmColorS_color_name(csw), buf);
	}	
	else 	
	{	
	    new_name = XtNewString(buf);
	    if (new_name == NULL)
		return(False);
	    XmColorS_color_name(csw) = new_name;
	    snprintf(new_label, sizeof(new_label), "%s", buf);
	}

	XtFree((XtPointer)freeMe );
	color.red = (unsigned short)(red * 256);
	color.green = (unsigned short)(green * 256);
	color.blue = (unsigned short)(blue * 256);
    }
    else /* Update color slider */
    {
	if(XParseColor(XtDisplay(csw), csw->core.colormap,
		       XmColorS_color_name(csw), &color) == 0)
	{	
	    return(False);	
	}

	XmColorS_slider_red(csw) = color.red / 256;
	XmColorS_slider_green(csw) = color.green / 256;
	XmColorS_slider_blue(csw) = color.blue / 256;

	/*
	 * Attempt to replace a name that begins with a # with a real color
	 * name.
	 */

	if ((XmColorS_color_name(csw)[0] == '#') && FindColor(csw, &index)) 
	{
	    new_name = XtNewString(XmColorS_colors(csw)[index].name);
	    if (new_name == NULL)
		return(False);
	    XtFree(XmColorS_color_name(csw));
	    XmColorS_color_name(csw) = new_name;
	}
	(void) snprintf(buf, sizeof(buf), "#%02x%02x%02x",
			color.red/256, color.green/256, color.blue/256);
	snprintf(new_label, sizeof(new_label), "%s (%s)",
		 XmColorS_color_name(csw), buf);
    }

    {
	long test = (long) color.red;
	test += (long) color.green;
	test += (long) color.blue;

	if (test/3 > 0x7000)
	{
	    foreground = BlackPixelOfScreen(XtScreen((Widget) csw));
	}
	else
	{
	    foreground = WhitePixelOfScreen(XtScreen((Widget) csw));
	}
    }

    /*
     * Check on the default visual
     */
    if (DefaultVisualDisplay(csw, foreground, color, (char *)new_label)) 
    {
	return True;
    } else 
    {
	return False;
    }    
}


/*      Function Name: 	list_selected
 *      Description:   	One of the list widgets was selected.
 *      Arguments:     	w - the slider widget.
 *                     	csw - the color selector.
 *                     	list - the list widget callback struct.
 *      Returns:       	none.
 */

/* ARGSUSED */
static void
list_selected(Widget w, XtPointer csw_ptr, XtPointer list_ptr)
{
  XmColorSelectorWidget csw = (XmColorSelectorWidget) csw_ptr;
  XmListCallbackStruct *list = (XmListCallbackStruct *) list_ptr;
  String replacement;

  replacement = XmStringUnparse(list->item,
      NULL, XmCHARSET_TEXT, XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
  if (replacement == NULL)
    return;
  (void) color_name_changed(csw, replacement);
  XtFree(replacement);
  
/* deprecated
  XmStringGetLtoR(list->item, XmFONTLIST_DEFAULT_TAG, 
		  &(XmColorS_color_name(csw))); 
*/

}

/*      Function Name: 	change_mode
 *      Description:   	One of the change mode buttons was pressed.
 *      Arguments:     	w - the slider widget.
 *                     	csw_ptr - the color selector.
 *                     	tp - the toggle widget callback struct.
 *      Returns:       	none.
 */

/* ARGSUSED */
static void
change_mode(Widget w, XtPointer csw_ptr, XtPointer tp)
{
  if (w == NULL || csw_ptr == NULL || tp == NULL)
	return;
  XmColorSelectorWidget csw = (XmColorSelectorWidget) csw_ptr;
  XmToggleButtonCallbackStruct *toggle = (XmToggleButtonCallbackStruct *) tp;
  
  /*
   * Ignore unsets.
   */
  
  if (toggle->reason == XmCR_VALUE_CHANGED && toggle->set) {
    /*
     * Change the mode if it is different.
     */
    
    if ((w == XmColorS_chose_mode(csw)[XmListMode]) && 
	(XmColorS_color_mode(csw) != XmListMode))
      {
	new_mode(csw, XmListMode);
      }
    else if ((w == XmColorS_chose_mode(csw)[XmScaleMode]) && 
	     (XmColorS_color_mode(csw) != XmScaleMode))
      {
	new_mode(csw, XmScaleMode);
      }
  }
}

/*      Function Name: 	new_mode
 *      Description:   	mode has changed
 *      Arguments: 	csw - the color selector.
 *                      mode - the new mode.
 *      Returns:       	none.
 */

/* ARGSUSED */
static void
new_mode(XmColorSelectorWidget csw, XmColorMode mode)
{
  if (mode != XmListMode && mode != XmScaleMode)
	mode = XmScaleMode;
  XmColorS_color_mode(csw) = mode;
  
  if (mode == XmScaleMode) {
    SetSliders(csw);
    
    if (XmColorS_scrolled_list(csw) != NULL)
	XtUnmanageChild(XmColorS_scrolled_list(csw));
    if (XmColorS_bb(csw) != NULL)
	XtManageChild(XmColorS_bb(csw));
  }
  else {
      SelectColor(csw);	/* Select the current color in the list. */

      if (XmColorS_bb(csw) != NULL)
	  XtUnmanageChild(XmColorS_bb(csw));
      if (XmColorS_scrolled_list(csw) != NULL)
	  XtManageChild(XmColorS_scrolled_list(csw));
  }
}

/*      Function Name: 	compute_size
 *      Description:   	Do all the size and position computing.
 *      Arguments: 	csw - the color selector.
 *      Returns:       	none.
 */

/* ARGSUSED */
static void
compute_size(XmColorSelectorWidget csw)
{
    XtWidgetGeometry	input, radio_geom, color_geom;
    int			width, height;
    Position		x,y;			/* positions		*/
    Dimension		layout_width, layout_height;

    if (XmColorS_bb(csw) == NULL ||
	XmColorS_scrolled_list(csw) == NULL ||
	XmColorS_chose_radio(csw) == NULL ||
	XmColorS_color_window(csw) == NULL)
	return;

    /*
     * First size and place the button box and scrolled list.
     */
    
    y = ColorSelectorPosition((long long)XmColorS_margin_height(csw));
    x = ColorSelectorPosition((long long)XmColorS_margin_width(csw));
    width = (int)csw->core.width -
	(2 * (int)XmColorS_margin_width(csw));
    if (width < 0)
	width = 0;

    layout_width = ColorSelectorDimension((long long)width);
    input.width = layout_width;
    input.request_mode = CWWidth;

    (void) XtQueryGeometry(XmColorS_chose_radio(csw), NULL, &radio_geom);
    (void) XtQueryGeometry(XmColorS_color_window(csw), &input, &color_geom);
	
    height = (int)csw->core.height -
	(4 * (int)XmColorS_margin_height(csw)) -
	((int)radio_geom.height + 2 * (int)radio_geom.border_width);
    if (height < 0)
	height = 0;

    /*
     * Leave space for the margins and make the color area 1/3 the height
     * of the scrolled list and button box.
     */

    color_geom.height = ColorSelectorDimension((long long)height / 4);
    height -= (int)color_geom.height;
    if (color_geom.height > 2 * color_geom.border_width)
	color_geom.height = ColorSelectorDimension(
	    (long long)color_geom.height - 2 * (long long)color_geom.border_width);
    else
	color_geom.height = 0;

    layout_height = ColorSelectorDimension((long long)height);
    _XmConfigureWidget(XmColorS_bb(csw), x, y, layout_width, layout_height, 0);
    _XmConfigureWidget(XmColorS_scrolled_list(csw), x, y, layout_width,
			layout_height, 0);
    
    y = ColorSelectorPosition((long long)y + (long long)layout_height +
	(long long)XmColorS_margin_height(csw));
    
    /*
     * Place the radio box.
     */
    
    if ( radio_geom.width < csw->core.width )
	x = ColorSelectorPosition(((long long)csw->core.width -
				   (long long)radio_geom.width) / 2);
    else
	x = ColorSelectorPosition((long long)XmColorS_margin_width(csw));

    _XmConfigureWidget(XmColorS_chose_radio(csw), x, y, radio_geom.width, 
		       radio_geom.height, radio_geom.border_width);

    y = ColorSelectorPosition((long long)y + (long long)radio_geom.height +
	(long long)XmColorS_margin_height(csw));
    
    /*
     * Lastly, place the color window
     */

    if (XmColorS_color_window(csw) != NULL)
	    _XmConfigureWidget(XtParent(XmColorS_color_window(csw)),
			       ColorSelectorPosition((long long)XmColorS_margin_width(csw)), y,
			       layout_width, color_geom.height, color_geom.border_width);
}

/*      Function Name: 	read_rgb_file
 *      Description:   	Read in all the color names and add them to the list.
 *      Arguments: 	csw - the color selector.
 *                      cargs, cnum_args - a filtered arg list that was
 *                                       passed to create the color selector.
 *      Returns:       	none.
 */

static ArgList
ColorSelectorMergeArgLists(ArgList local_args, Cardinal num_local_args,
			   ArgList supplied_args, Cardinal num_supplied_args,
			   Cardinal *merged_num_args)
{
    if (num_local_args > (Cardinal)(~(Cardinal)0) - num_supplied_args)
	return(NULL);

    *merged_num_args = num_local_args + num_supplied_args;
    return XtMergeArgLists(local_args, num_local_args,
			   supplied_args, num_supplied_args);
}

/* ARGSUSED */
static void
read_rgb_file(XmColorSelectorWidget csw, ArgList cargs, Cardinal cnum_args, Boolean initial)
{
    FILE *file;
    char buf[BUFSIZ];
    char string_buffer[BUFSIZ];
    char warning_source[256];
    char warning_name[256];
    char *color_name;
    ColorInfo * color_info = NULL;
    register int i;
    Arg	*margs, args[20];
    Cardinal merged_num_args;
 
    /*
     * Create new list if needed, or delete any old list items.
     */ 
    if (XmColorS_list(csw) == NULL) 
    {
	i = 0;
	XtSetArg(args[i], XmNlistSizePolicy, XmCONSTANT); i++;
	XtSetArg(args[i], XmNvisibleItemCount, 15); i++;
	margs = ColorSelectorMergeArgLists(args, (Cardinal)i, cargs, cnum_args,
					   &merged_num_args);
	if (margs == NULL)
	    return;
	XmColorS_list(csw) = XmCreateScrolledList((Widget) csw, "list", 
					    margs, merged_num_args);
	if (XmColorS_list(csw) == NULL)
	{
	    XtFree((XtPointer) margs);
	    return;
	}

	XtManageChild(XmColorS_list(csw));
	XmColorS_scrolled_list(csw) = XtParent(XmColorS_list(csw));

	if (XmColorS_color_mode(csw) != XmListMode &&
	    XmColorS_scrolled_list(csw) != NULL)
	{
	    /* Hide the scrolled list until it need be visible... */
	    XtUnmanageChild(XmColorS_scrolled_list(csw));
	}

	XtFree((XtPointer) margs);
    }
    else
    {
	XmListDeleteAllItems(XmColorS_list(csw));
    }

    /* 
    ** Because of the internal functioning of the XmList, it is better to
    ** zero out the selected item list rather than to let the item currently
    ** selected be re-selected by the XmList when the new list of colors is
    ** assigned. As is, the XmList iteratively searches through the list of
    ** selected items for each item added. Resetting the selectedItem list to
    ** NULL/0 ensures that we don't have O(n*m) XmStringCompare operations
    ** done when setting the new list below.
    ** Also, resetting the list saves us in the case in which the rgb_file
    ** is invalid or doesn't contain this selected string.
    */
    XtVaSetValues(XmColorS_list(csw),
	XmNselectedItems, NULL, XmNselectedItemCount, 0, NULL);

    /*
     * Read in all the colornames.
     */
    if ((file = fopen(XmColorS_rgb_file(csw), "r")) != NULL) {
	register int alloc, count;
	size_t len;
	register char *name;
	Boolean allocation_failed = False;

	alloc = count = 0;

    	while(fgets(buf, BUFSIZ, file)) {
	    /*
	     * Skip any comment lines in the file
	     */
	    if ( buf[0] == '!' ) continue;
	    /* num_colors is a signed short, so retain only what it can represent. */
	    if (count >= SHRT_MAX)
		break;
	    
	    if (count >= alloc) {
		if (0 == alloc)
			alloc = 755;	/* rather than stat the file and determine a good value to use, just use enough for X11R5, X11R6, and OpenWindows3 */
		else
			{
#define ALLOC_INC 	20
			if (alloc > INT_MAX - ALLOC_INC) {
				allocation_failed = True;
				break;
			}
			alloc += ALLOC_INC;
			}
		if ((size_t)alloc > SIZE_MAX / sizeof(*color_info) ||
		    (size_t)alloc > UINT_MAX / sizeof(*color_info)) {
		    allocation_failed = True;
		    break;
		}
		{
		    Cardinal allocation_size = (Cardinal)(sizeof(*color_info) *
			(size_t)alloc);
		    ColorInfo *new_info = (ColorInfo *)XtRealloc(
			(XtPointer) color_info, allocation_size);
		    if (new_info == NULL) {
			allocation_failed = True;
			break;
		    }
		    color_info = new_info;
		}
	    }

	    if (!ParseColorChannels(buf, &(color_info[count].red),
			&(color_info[count].green), &(color_info[count].blue)))
		continue;

	    if ((color_name = find_name(buf)) == NULL)
		continue;

	    len = strlen(color_name);
	    if (len >= XmColorSelector_COLOR_NAME_SIZE) {
		color_name[XmColorSelector_COLOR_NAME_SIZE - 1] = '\0';
		len = XmColorSelector_COLOR_NAME_SIZE - 1;
	(void) snprintf(warning_source, sizeof(warning_source), "%.255s", buf);
	(void) snprintf(warning_name, sizeof(warning_name), "%.255s", color_name);
		snprintf(string_buffer, BUFSIZ,
		 XmNcolorNameTooLongMsg, warning_source, warning_name);
		XmeWarning((Widget)csw, string_buffer);
	    }

	    name = color_info[count].no_space_lower_name;
	    for (size_t name_index = 0; name_index < len; name_index++) {
		register char c = color_name[name_index];

		/*
		 * Copy in all characters that are ascii and non-spaces.
		 */
		if (!isascii((unsigned char)c))
		    continue;
		if (!isspace((unsigned char)c))
		    *name++ = (char)tolower((unsigned char)c);
	    }
	    *name = '\0';

	    name = color_info[count].name;
	    color_name[0] = (char)toupper((unsigned char)color_name[0]);
	    for (size_t name_index = 0; name_index < len; name_index++) {
		register char c = color_name[name_index];

		/*
		 * Capitalize all characters after a space.
		 */

		if (!isascii((unsigned char)c))
		    continue;
		if (isspace((unsigned char)c) && ((name_index + 1) < len)) {
		    color_name[name_index + 1] =
			(char)toupper((unsigned char)color_name[name_index + 1]);
		}

		*name++ = c;
	    }
	    *name = '\0';

	    count++;
	}
	fclose(file);
	if (allocation_failed) {
	    XtFree((char *)color_info);
	    return;
	}
	    
	qsort(color_info, (size_t)count, sizeof(ColorInfo), CmpColors);

	/*
	 * Remove duplicates.
	 */
	i = 0;
	while (i < (count - 1)) {
	    if (streq(color_info[i].no_space_lower_name,
		      color_info[i + 1].no_space_lower_name))
	    {
		register int j;
		register ColorInfo *ptr;

		ptr = color_info + i;
		j = i;

		/*
		 * This makes sure that the one with the space is
		 * left in place in favor of the one without.
		 */
		if (strchr(ptr->name, ' ') != NULL) {
		    j++;
		    ptr++;
		}

		while ( ++j < count) {
		    ptr[0] = ptr[1];
		    ptr++;
		}

		count--;	/*Something has been removed, decrement count*/
	    }
	    else
		i++;
	}

	{
		XmString *strs;
		if ((size_t)count > SIZE_MAX / sizeof(*strs) ||
		    (size_t)count > UINT_MAX / sizeof(*strs)) {
		    XtFree((char *)color_info);
		    return;
		}
		strs = (XmString*)XtMalloc((Cardinal)(sizeof(*strs) *
			(size_t)count));
		if (strs == NULL && count != 0) {
		    XtFree((char *)color_info);
		    return;
		}
		for (i = 0; i < count; i++) 
			strs[i] = XmStringCreateLocalized(color_info[i].name);
		XtVaSetValues(XmColorS_list(csw),
			XmNitems, strs,
			XmNitemCount, count, 
			NULL);
		for (i = 0; i < count; i++) 
			XmStringFree(strs[i]);
	        XtFree((char*)strs);
	}

	XtFree((char*)XmColorS_colors(csw));
	XmColorS_colors(csw) = color_info;
	XmColorS_num_colors(csw) = (short)count;

	/* It would be better if we had cached the current index number so
	** we could just reset the list to the string corresponding to that 
	** value, but instead wind up going through FindColor to reestablish
	** the selected string
	*/
	if (!initial)
		SelectColor(csw);
    }
    else {
	XmString 	str;

	XmListAddItem(XmColorS_list(csw), XmColorS_strings(csw).file_read_error, 0);

	str = XmStringCreateLocalized(XmColorS_rgb_file(csw));
	XmListAddItem(XmColorS_list(csw), str, 0);
	XmStringFree(str);

	XtFree((char*)XmColorS_colors(csw));
	XmColorS_colors(csw) = NULL;
	XmColorS_num_colors(csw) = 0;
    }

    XtAddCallback(XmColorS_list(csw), XmNsingleSelectionCallback,
		  list_selected, csw);	
    XtAddCallback(XmColorS_list(csw), XmNbrowseSelectionCallback,
		  list_selected, csw);	
}

/*	Function Name: CmpColors
 *	Description: Compares two colors.
 *	Arguments: ptr_1, ptr_2 - two colors too compare.
 *	Returns: none
 */

static int
CmpColors(const void * ptr_1, const void * ptr_2) 
{
    ColorInfo *color1, *color2;

    color1 = (ColorInfo *) ptr_1;
    color2 = (ColorInfo *) ptr_2;

    return(strcmp(color1->no_space_lower_name, color2->no_space_lower_name));
}

/*      Function Name: 	find_name
 *      Description:   	Go through the buffer for looking for the name 
 *			of a color string.  
 *      Arguments: 	buffer - list of color names.
 *      Returns:       	pointer in the buffer where the string begins.
 */

static char*
find_name(char *buffer)
{
    register char *curr, *temp;	/* current pointer */

    for (curr = buffer; curr != NULL && *curr != '\0'; curr++) {
	/*
	 * Look for first non number, non space or tab.
	 */
    
	if (isascii((unsigned char)*curr) &&
	    (isdigit((unsigned char)*curr) || isspace((unsigned char)*curr)))
	    continue;

	temp = (char *) strchr(curr, '\n');
	if (temp != NULL)
	    *temp = '\0';

	return(curr);
    }
    return(NULL);
}

/*      Function Name: 	CreateColorSliders
 *      Description:   	creates a button with three sliders (Red, Green, Blue).
 *      Arguments: 	csw - the color selector widget.
 *                      cargs, cnum_args - a filtered arg list that was
 *                                       passed to create the color selector.
 *      Returns:       	none.
 */

/* ARGSUSED */
static void
CreateColorSliders(XmColorSelectorWidget csw, 
		   ArgList cargs, Cardinal cnum_args)
{
    register int i;
    Cardinal	num_args, title, merged_num_args;
    Arg		*margs, args[10];
    
    num_args = 0;
    XtSetArg(args[num_args], XmNborderWidth, 0); num_args++;
    XtSetArg(args[num_args], XmNorientation, XmVERTICAL); num_args++;
    XtSetArg(args[num_args], XmNfillOption, XmFillMinor); num_args++;
    margs = ColorSelectorMergeArgLists(args, num_args, cargs, cnum_args,
					   &merged_num_args);
    if (margs == NULL)
	return;
    XmColorS_bb(csw) = XtCreateManagedWidget("buttonBox", xmButtonBoxWidgetClass, 
				       (Widget) csw,
			       margs, merged_num_args);
    XtFree((XtPointer) margs);

    if (XmColorS_bb(csw) == NULL)
	return;

    num_args = 0;
    XtSetArg(args[num_args], XmNmaximum, 255); num_args++;
    XtSetArg(args[num_args], XmNorientation, XmHORIZONTAL); num_args++;
    XtSetArg(args[num_args], XmNshowValue, True); num_args++;
    XtSetArg(args[num_args], XmNprocessingDirection, XmMAX_ON_RIGHT);
    num_args++;
    XtSetArg(args[num_args], XmNtitleString, NULL); title = num_args++;

    margs = ColorSelectorMergeArgLists(args, num_args, cargs, cnum_args,
					   &merged_num_args);

    if (margs == NULL)
	return;

    for( i = 0; i < 3; i++ ) {
	margs[title].value = (XtArgVal) XmColorS_strings(csw).slider_labels[i];
	XmColorS_sliders(csw)[i] = XtCreateManagedWidget("scale", 
						   xmScaleWidgetClass,
						   XmColorS_bb(csw), margs,
						   merged_num_args);

	if (XmColorS_sliders(csw)[i] == NULL)
	    continue;

	XtAddCallback(XmColorS_sliders(csw)[i], XmNdragCallback,
		      slider_changed, csw);
	XtAddCallback(XmColorS_sliders(csw)[i], XmNvalueChangedCallback, 
		      slider_changed, csw);
    }
    XtFree((XtPointer) margs);
}

/*      Function Name: 	CreateSelectorRadio
 *      Description:   	creates a radio box with two toggles for selector
 *			type.
 *      Arguments: 	csw - the color selector widget.
 *                      cargs, cnum_args - a filtered arg list that was
 *                                       passed to create the color selector.
 *      Returns:       	none.
 */

/* ARGSUSED */
static void
CreateSelectorRadio(XmColorSelectorWidget csw, 
		    ArgList cargs, Cardinal cnum_args)
{
    Widget w;
    Cardinal	i, label, merged_num_args;
    Arg		*margs, args[5];
    int count;
    static String names[] = { "colorListToggle", "colorSlidersToggle" };
    
    i = 0;
    XtSetArg(args[i], XmNradioBehavior, True); i++;
    XtSetArg(args[i], XmNpacking, XmPACK_COLUMN); i++;
    XtSetArg(args[i], XmNnumColumns, 2); i++;
    margs = ColorSelectorMergeArgLists(args, i, cargs, cnum_args,
					   &merged_num_args);
    if (margs == NULL)
	return;
    w = XtCreateManagedWidget("radioBox", xmRowColumnWidgetClass,
			      (Widget) csw, margs, merged_num_args);
    XmColorS_chose_radio(csw) = w;
    XtFree((XtPointer) margs);    

    if (w == NULL)
	return;

    i = 0;
    XtSetArg(args[i], XmNlabelString, NULL); label = i++;
    margs = ColorSelectorMergeArgLists(args, i, cargs, cnum_args,
					   &merged_num_args);

    if (margs == NULL)
	return;

    for (count = 0; count < XmColorSelector_NUM_TOGGLES; count++) {
	margs[label].value = (XtArgVal) XmColorS_strings(csw).tog_labels[count];

	w = XtCreateManagedWidget(names[count], xmToggleButtonWidgetClass,
				  XmColorS_chose_radio(csw), margs, merged_num_args);
	XmColorS_chose_mode(csw)[count] = w;

	if (w != NULL)
	    XtAddCallback(w, XmNvalueChangedCallback, change_mode, csw);
    }

    XtFree((XtPointer) margs);    
}

/*      Function Name: 	CreateColorWindow
 *      Description:   	creates a label in a frame to display the 
 *			currently selected color.
 *      Arguments: 	csw - the color selector widget.
 *                      cargs, cnum_args - a filtered arg list that was
 *                                       passed to create the color selector.
 *      Returns:       	none.
 */

/* ARGSUSED */
static void
CreateColorWindow(XmColorSelectorWidget csw,ArgList cargs, Cardinal cnum_args)
{
    Widget fr;
    Arg *margs, args[10];
    Cardinal n, merged_num_args;

    fr = XtCreateManagedWidget("colorFrame", xmFrameWidgetClass,
			       (Widget) csw, cargs, cnum_args);

    if (fr == NULL)
	return;

    n = 0;
    XtSetArg(args[n], XmNrecomputeSize, False); n++;
    margs = ColorSelectorMergeArgLists(args, n, cargs, cnum_args,
					   &merged_num_args);
    if (margs == NULL)
	return;
    XmColorS_color_window(csw) = XtCreateManagedWidget("colorWindow", 
						       xmLabelWidgetClass, 
					       fr, margs, merged_num_args);
    XtFree((XtPointer) margs);    
}

/* ARGSUSED */
static void GetValues_XmNredSliderLabel ( Widget w, int n, XtArgVal *value) 
{
    if (w == NULL || value == NULL || !XtIsSubclass(w, xmColorSelectorWidgetClass) ||
	XmColorS_strings(w).slider_labels[0] == NULL) {
        if (value != NULL) *value = (XtArgVal) NULL;
        return;
    }
    (*value) = (XtArgVal) XmStringCopy(XmColorS_strings(w).slider_labels[0]);
}
/* ARGSUSED */
static void GetValues_XmNgreenSliderLabel( Widget w, int n, XtArgVal *value) 
{
    if (w == NULL || value == NULL || !XtIsSubclass(w, xmColorSelectorWidgetClass) ||
	XmColorS_strings(w).slider_labels[1] == NULL) {
        if (value != NULL) *value = (XtArgVal) NULL;
        return;
    }
    (*value) = (XtArgVal) XmStringCopy(XmColorS_strings(w).slider_labels[1]);
}
/* ARGSUSED */
static void GetValues_XmNblueSliderLabel( Widget w, int n, XtArgVal *value) 
{
    if (w == NULL || value == NULL || !XtIsSubclass(w, xmColorSelectorWidgetClass) ||
	XmColorS_strings(w).slider_labels[2] == NULL) {
        if (value != NULL) *value = (XtArgVal) NULL;
        return;
    }
    (*value) = (XtArgVal) XmStringCopy(XmColorS_strings(w).slider_labels[2]);
}
/* ARGSUSED */
static void GetValues_XmNcolorListTogLabel( Widget w, int n, XtArgVal *value) 
{
    if (w == NULL || value == NULL || !XtIsSubclass(w, xmColorSelectorWidgetClass) ||
	XmColorS_strings(w).tog_labels[0] == NULL) {
        if (value != NULL) *value = (XtArgVal) NULL;
        return;
    }
    (*value) = (XtArgVal) XmStringCopy(XmColorS_strings(w).tog_labels[0]);
}
/* ARGSUSED */
static void GetValues_XmNsliderTogLabel( Widget w, int n, XtArgVal *value) 
{
    if (w == NULL || value == NULL || !XtIsSubclass(w, xmColorSelectorWidgetClass) ||
	XmColorS_strings(w).tog_labels[1] == NULL) {
        if (value != NULL) *value = (XtArgVal) NULL;
        return;
    }
    (*value) = (XtArgVal) XmStringCopy(XmColorS_strings(w).tog_labels[1]);
}
/* ARGSUSED */
static void GetValues_XmNnoCellError( Widget w, int n, XtArgVal *value) 
{
    if (w == NULL || value == NULL || !XtIsSubclass(w, xmColorSelectorWidgetClass) ||
	XmColorS_strings(w).no_cell_error == NULL) {
        if (value != NULL) *value = (XtArgVal) NULL;
        return;
    }
    (*value) = (XtArgVal) XmStringCopy(XmColorS_strings(w).no_cell_error);
}
/* ARGSUSED */
static void GetValues_XmNfileReadError( Widget w, int n, XtArgVal *value) 
{
    if (w == NULL || value == NULL || !XtIsSubclass(w, xmColorSelectorWidgetClass) ||
	XmColorS_strings(w).file_read_error == NULL) {
        if (value != NULL) *value = (XtArgVal) NULL;
        return;
    }
    (*value) = (XtArgVal) XmStringCopy(XmColorS_strings(w).file_read_error);
}

/*      Function Name: 	GetVisual
 *      Description:   	Gets the defaults visual of the screen
 *      Arguments: 	csw - the color selector widget.
 *      Returns:       	Visual id.
 */

/* ARGSUSED */
static int
GetVisual(XmColorSelectorWidget csw)
{
    Visual * vis;
    int visual;
    
    vis = DefaultVisual(XtDisplay(csw), XDefaultScreen(XtDisplay(csw)));
    visual = vis->class;
    
    return visual;
}

/*      Function Name: 	NoPrivateColormaps
 *      Description:   	Determines the color to be used.
 *      Arguments: 	csw - the color selector widget.
 *			foreground - default color for the ColorSelector.
 *			color - Current color attributes.
 *			str - label for the ColorSelector.
 *      Returns:       	None.
 */

/* ARGSUSED */
static void
NoPrivateColormaps(XmColorSelectorWidget csw, Pixel foreground, 
		     XColor color, char *str)
{
    Arg args[5];
    XmString xm_str;    
    Cardinal num_args;

    xm_str = XmStringCreateLocalized(str);
    num_args = 0;
    
    if (!XmColorS_good_cell(csw)) 
    {
	if(XAllocColor(XtDisplay(csw), csw->core.colormap, &color) )
	{	
	    XmColorS_color_pixel(csw) = color.pixel;
	    XmColorS_good_cell(csw) = True;
	}	
    } else {
	if (XAllocColor(XtDisplay(csw), csw->core.colormap, &color) )
	{	
	    XmColorS_color_pixel(csw) = color.pixel;
	    XmColorS_good_cell(csw) = True;
	} 
	else 
	{
	    XmString out;
	    out = XmStringConcatAndFree(xm_str, XmColorS_strings(csw).no_cell_error);
	    xm_str = out;    
	}
    }
    
    if (XmColorS_good_cell(csw)) 
    {
	color.flags = DoRed | DoGreen | DoBlue;
	color.pixel = XmColorS_color_pixel(csw);
	XtSetArg(args[num_args], XmNforeground, foreground); num_args++;
	XtSetArg(args[num_args], XmNbackground, XmColorS_color_pixel(csw)); 
	num_args++;
	if (XmColorS_color_window(csw) != NULL)
	    XtSetValues(XmColorS_color_window(csw), args, num_args);
    }

    if (XmColorS_color_window(csw) != NULL) {
	XtSetArg(args[num_args], XmNlabelString, xm_str); num_args++;
	XtSetValues(XmColorS_color_window(csw), args, num_args);
    }
    XmStringFree(xm_str);
}

/*      Function Name: 	DoPrivateColormaps
 *      Description:   	Determines the color to be used.
 *      Arguments: 	csw - the color selector widget.
 *			foreground - default color for the ColorSelector.
 *			color - Current color attributes.
 *			str - label for the ColorSelector.
 *      Returns:       	None.
 */

/* ARGSUSED */
static void
PrivateColormaps(XmColorSelectorWidget csw, Pixel foreground, XColor color, char *str)
{
    Arg args[5];
    XmString xm_str;    
    Cardinal num_args;

    xm_str = XmStringCreateLocalized(str);
    num_args = 0;

    if (!XmColorS_good_cell(csw)) {
        if(XAllocColorCells(XtDisplay(csw), csw->core.colormap,
                            0, 0, 0, &(XmColorS_color_pixel(csw)), 1))
        {	
            XmColorS_good_cell(csw) = True;
        }
        else {
            XmString out;

	    out = XmStringConcatAndFree(xm_str, XmColorS_strings(csw).no_cell_error);
            xm_str = out;
        }
    }

    if (XmColorS_good_cell(csw)) {
        color.flags = DoRed | DoGreen | DoBlue;
        color.pixel = XmColorS_color_pixel(csw);
        XStoreColor(XtDisplay((Widget) csw), csw->core.colormap, &color);
        XtSetArg(args[num_args], XmNforeground, foreground); num_args++;
        XtSetArg(args[num_args], XmNbackground, XmColorS_color_pixel(csw));
        num_args++;
    }

    if (XmColorS_color_window(csw) != NULL) {
	XtSetArg(args[num_args], XmNlabelString, xm_str); num_args++;
	XtSetValues(XmColorS_color_window(csw), args, num_args);
    }
    XmStringFree(xm_str);
}

/*
 *      Function Name: 	DefaultVisualDisplay
 *      Description:   	Determines the default visual and allocates
 *			the color depending upon the visual classes
 *      Arguments: 	csw - the color selector widget.
 *			foreground - default color for the ColorSelector.
 *			color - Current color attributes.
 *			str - label for the ColorSelector.
 *      Returns:       	Returns true on a valid visual class.
 *			False otherwise.
 */

/* ARGSUSED */
static Boolean
DefaultVisualDisplay(XmColorSelectorWidget csw, Pixel foreground, XColor color, char *str)
{
    int visual = 0;
    visual = GetVisual(csw);
    
    /*
     * Obtain a valid color cell. In case, if one not available
     */
    if ( visual == StaticColor || visual == TrueColor || \
	 visual == StaticGray ) 
    {	
	NoPrivateColormaps(csw, foreground, color, str);
	return True;
    } else if ( visual == PseudoColor || visual == DirectColor || \
		visual == GrayScale ) 
    {		
	PrivateColormaps(csw, foreground, color, str);
	return True;
    } else 
    {
	return False;
    }
}

/************************************************************
 *
 *  Public functions.
 *
 ************************************************************/

/*	Function Name: XmCreateColorSelector
 *	Description: Creation Routine for UIL and ADA.
 *	Arguments: parent - the parent widget.
 *                 name - the name of the widget.
 *                 args, num_args - the number and list of args.
 *	Returns: The created widget.
 */

Widget
XmCreateColorSelector(Widget parent, String name,
		      ArgList args, Cardinal num_args)
{
    return(XtCreateWidget(name, xmColorSelectorWidgetClass,
			  parent, args, num_args));
}

Widget 
XmVaCreateColorSelector(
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
                         xmColorSelectorWidgetClass,
                         parent, False, 
                         var, count);
    va_end(var);   
    return w;
}

Widget
XmVaCreateManagedColorSelector(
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
                         xmColorSelectorWidgetClass,
                         parent, True, 
                         var, count);
    va_end(var);   
    return w;
}

void
_XmColorSelectorRefreshGeometry(Widget w)
{
    XmColorSelectorWidget csw = (XmColorSelectorWidget)w;
    Dimension pref_w = 0, pref_h = 0;
    Dimension req_w, req_h;

    if (csw == NULL || !XtIsSubclass(w, xmColorSelectorWidgetClass))
        return;

    CalcPreferredSize(csw, &pref_w, &pref_h);
    if (pref_w == 0) pref_w = 1;
    if (pref_h == 0) pref_h = 1;

    req_w = _XmAppearanceDimensionConstrained(w, 0u) ? w->core.width : pref_w;
    req_h = _XmAppearanceDimensionConstrained(w, 1u) ? w->core.height : pref_h;
    if (req_w != w->core.width || req_h != w->core.height)
        (void)XtMakeResizeRequest(w, req_w, req_h, NULL, NULL);

    compute_size(csw);
    if (XtIsRealized(w))
        XClearArea(XtDisplay(w), XtWindow(w), 0, 0, 0, 0, True);
}
