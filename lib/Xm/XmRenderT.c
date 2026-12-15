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
/*
 * HISTORY
 */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#define FIX_1152

#ifdef REV_INFO
#ifndef lint
static char rcsid[] = "$TOG: XmRenderT.c /main/14 1998/10/26 20:14:42 samborn $"
#endif
#endif

#ifndef X_NOT_STDC_ENV
#include <stdlib.h>
#endif
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

#ifdef __cplusplus
extern "C" { /* some 'locale.h' do not have prototypes (sun) */
#endif
#include <X11/Xlocale.h>
#ifdef __cplusplus
} /* Close scope of 'extern "C"' declaration */
#endif /* __cplusplus */

#include <Xm/XmosP.h>		/* For ALLOCATE/DEALLOCATE_LOCAL */
#include <X11/IntrinsicP.h>
#include <X11/ShellP.h>
#include <X11/Xresource.h>
#include <X11/Xutil.h>
#include <Xm/Display.h>		/* For XmGetXmDisplay */
#include <Xm/DisplayP.h>	/* For direct access to callback fields */
#include "MessagesI.h"
#include "XmI.h"
#include "XmRenderTI.h"
#include "XmStringI.h"
#include "XmTabListI.h"
#ifdef USE_XFT
#include <X11/Xft/Xft.h>
/* Declared in <X11/Xlibint.h>, which is not included here: it turns on the
 * XTHREADS code paths of this file. */
extern int (*XESetCloseDisplay(Display *display, int extension,
			       int (*proc)(Display *display, XExtCodes *codes)))
    (Display *display, XExtCodes *codes);
#endif

/* Warning Messages */
#define NO_NULL_TAG_MSG			_XmMMsgXmRenderT_0000
#define NULL_DISPLAY_MSG      		_XmMMsgXmRenderT_0001
#define INVALID_TYPE_MSG      		_XmMMsgXmRenderT_0002
#define CONVERSION_FAILED_MSG 		_XmMMsgXmRenderT_0003
#define NULL_FONT_TYPE_MSG    		_XmMMsgXmRenderT_0004
#define NULL_LOAD_IMMEDIATE_MSG		_XmMMsgXmRenderT_0005

/* local macros */
#define GetHandle(type)		(type *)XtMalloc(sizeof(type))
#define FreeHandle(handle)	XtFree((char *)handle)
#define SetPtr(handle, ptr)	*(handle) = ptr
#define GetPtr(handle)		*(handle)
#define NameIsString(fontname) \
  (((fontname) != NULL) && ((fontname) != (String)XmAS_IS))
#define ListIsList(tablist) \
  (((tablist) != NULL) && \
   ((unsigned int)(unsigned long)(tablist) != XmAS_IS))

#define  FIX_1449
#define  FIX_1444
#define FIX_1451
/**********************************************************************
 *	      IMPORTANT NOTE: IMPLEMENTATION OF SHARING
 *
 *	Instances of XmRenderTable and XmRendition are shared via a
 *	reference counting mechanism. This comment provides a general
 *	overview of how this is done.
 *
 *	First, both rendertable and renditions are indirectly
 *	referenced via a handle mechanism.  See the GetHandle,
 *	FreeHandle, SetPtr and GetPtr macros above.  This allows
 *	either the handle to change without the underlying data
 * 	structure changing, or the underlying data structure to change
 *	without the handle changing. I will indicate below where this
 *	happens.
 *
 *	Second, the real data structure for rendertable and rendition
 *	contain a reference count.  This count is incremented on copy
 *	and decremented on free.  If a decrement produces a zero
 *	refcount, the actual memory is freed.  If an increment
 *	produces a zero refcount, then the refcount has overflowed.  The
 *	refcount is decremented, and new memory is allocated for a new
 *	copy. 
 *
 *	Finally, I have defined a terminology for the different types
 *	of "copying" that can done based on allocating a new handle or
 *	not and allocating a new data structure or not.  This probably
 *	conflicts with some other existing terminology, probably in
 *	object oriented programming.  Sorry about that.
 *
 *	Function:	Clone	Copy	Renew
 *			(Mutate)	(Update)
 *
 *	handle		new	new	old
 *	structure	new	inc	new
 *			(changed)	(changed)
 *
 *	(changed) indicates that the data in the new structure has
 *	been changed from the data in the old structure.
 *
 *	I will use these terms as a short hand in describing the
 *	functions below.
 **********************************************************************/


/********    Static Function Declarations    ********/

static void CopyInto(XmRendition toRend, 
		     XmRendition fromRend); 
static void MergeInto(XmRendition toRend, 
		     XmRendition fromRend); 
static XmRendition CloneRendition(XmRendition rend); 
static XmRendition CopyRendition(XmRendition rend); 
static XmRendition RenewRendition(XmRendition rend); 
static Boolean FreeRendition(XmRendition rend);
static void FreeTableBody(XmRenderTable table);
static void RenditionWarning(char *tag, char *type,
			     char *message, Display *dpy);
static void CleanupResources(XmRendition rend, Boolean copy);
static void ValidateTag(XmRendition rend,
			XmStringTag dflt);
static void ValidateAndLoadFont(XmRendition rend, Display *display);
static void SetRend(XmRendition to,
		    XmRendition from); 
static Boolean RendComplete(XmRendition rend);      
static void CopyFromArg(XtArgVal src,
			char *dst,
			unsigned int size);
static void CopyToArg(char *src,
		      XtArgVal *dst,
		      unsigned int size); 
static Cardinal GetNamesAndClasses(Widget w,
				   XrmNameList names,
				   XrmClassList classes); 
static XrmResourceList CompileResourceTable(XtResourceList resources,
					    Cardinal num_resources); 
static Boolean GetResources(XmRendition rend,
			    Display *dsp,
			    Widget wid,
			    String resname,
			    String resclass,
			    XmStringTag tag,
			    ArgList arglist,
			    Cardinal argcount);
static void SetDefault(XmRendition rend); 

/********    End Static Function Declarations    ********/

/* Resource List. */

/************************************************************************/
/* N.B.:  The SetDefault procedure has a hardcoded list of all the	*/
/*	common resources.  Be sure to update it when adding resources.	*/
/************************************************************************/

#define DEFAULT_loadModel		XmAS_IS
#define DEFAULT_tag			XmS
#define DEFAULT_fontName		(String)XmAS_IS
#define DEFAULT_fontType		(XmFontType)XmAS_IS
#define DEFAULT_font			(XtPointer)XmAS_IS
#define DEFAULT_tabs			(XmTabList)XmAS_IS
#define DEFAULT_background		XmUNSPECIFIED_PIXEL
#define DEFAULT_foreground		XmUNSPECIFIED_PIXEL
#define DEFAULT_underlineType		XmAS_IS
#define DEFAULT_strikethruType		XmAS_IS
#define DEFAULT_backgroundState		XmAS_IS
#define DEFAULT_foregroundState		XmAS_IS
#ifdef USE_XFT
#define DEFAULT_xftFont			(XtPointer)XmAS_IS
#define DEFAULT_fontStyle		(String)NULL
#define DEFAULT_fontFoundry		(String)NULL
#define DEFAULT_fontEncoding		(String)NULL
#define DEFAULT_fontSize		0
#endif

static XtResource _XmRenditionResources[] = {
  { 
    XmNtag, XmCTag, XmRString,
    sizeof(XmStringTag), XtOffsetOf(_XmRenditionRec, tag),
    XmRImmediate, (XtPointer) DEFAULT_tag
  },
  { 
    XmNfontName, XmCFontName, XmRString,
    sizeof(String), XtOffsetOf(_XmRenditionRec, fontName),
    XmRImmediate, (XtPointer) DEFAULT_fontName
  },
  { 
    XmNfontType, XmCFontType, XmRFontType,
    sizeof(XmFontType), XtOffsetOf(_XmRenditionRec, fontType),
    XmRImmediate, (XtPointer) DEFAULT_fontType
  },
  { 
    XmNfont, XmCFont, XmRFontStruct,
    sizeof(XtPointer), XtOffsetOf(_XmRenditionRec, font),
    XmRImmediate, (XtPointer) DEFAULT_font
  },
  { 
    XmNloadModel, XmCLoadModel, XmRLoadModel,
    sizeof(unsigned char), XtOffsetOf(_XmRenditionRec, loadModel),
    XmRImmediate, (XtPointer) DEFAULT_loadModel
  },
  { 
    XmNtabList, XmCTabList, XmRTabList,
    sizeof(XmTabList), XtOffsetOf(_XmRenditionRec, tabs),
    XmRImmediate, (XtPointer) DEFAULT_tabs
  },
#if USE_XFT
  {
    XmNxftFont, XmCXftFont, XmRPointer,
    sizeof (XtPointer), XtOffsetOf (_XmRenditionRec, xftFont),
    XmRImmediate, (XtPointer) DEFAULT_xftFont
  },
  {
    XmNrenditionBackground, XmCRenditionBackground, XmRRenditionPixel,
    sizeof (Pixel), XtOffsetOf (_XmRenditionRec, xftBackground.pixel),
    XmRImmediate, (XtPointer) DEFAULT_background
  },
  {
    XmNrenditionForeground, XmCRenditionForeground, XmRRenditionPixel,
    sizeof (Pixel), XtOffsetOf (_XmRenditionRec, xftForeground.pixel),
    XmRImmediate, (XtPointer) DEFAULT_foreground
  },
  {
    XmNfontStyle, XmCFontStyle, XmRString,
    sizeof(String), XtOffsetOf (_XmRenditionRec, fontStyle),
    XmRImmediate, (XtPointer) DEFAULT_fontStyle
  },
  {
    XmNfontFoundry, XmCFontFoundry, XmRString,
    sizeof(String), XtOffsetOf (_XmRenditionRec, fontFoundry),
    XmRImmediate, (XtPointer) DEFAULT_fontFoundry
  },
  {
    XmNfontEncoding, XmCFontEncoding, XmRString,
    sizeof(String), XtOffsetOf (_XmRenditionRec, fontEncoding),
    XmRImmediate, (XtPointer) DEFAULT_fontEncoding
  },
  {
    XmNfontSize, XmCFontSize, XmRInt,
    sizeof(int), XtOffsetOf (_XmRenditionRec, fontSize),
    XmRImmediate, (XtPointer) DEFAULT_fontSize
  },
#else
  {
    XmNrenditionBackground, XmCRenditionBackground, XmRRenditionPixel,
    sizeof (Pixel), XtOffsetOf (_XmRenditionRec, background),
    XmRImmediate, (XtPointer) DEFAULT_background
  },
  {
    XmNrenditionForeground, XmCRenditionForeground, XmRRenditionPixel,
    sizeof (Pixel), XtOffsetOf (_XmRenditionRec, foreground),
    XmRImmediate, (XtPointer) DEFAULT_foreground
  },
#endif
  { 
    XmNunderlineType, XmCUnderlineType, XmRLineType,
    sizeof(unsigned char), XtOffsetOf(_XmRenditionRec, underlineType),
    XmRImmediate, (XtPointer) DEFAULT_underlineType
  },
  { 
    XmNstrikethruType, XmCStrikethruType, XmRLineType,
    sizeof(unsigned char), XtOffsetOf(_XmRenditionRec, strikethruType),
    XmRImmediate, (XtPointer) DEFAULT_strikethruType
  },
  { 
    XmNforegroundState, XmCGroundState, XmRGroundState,
    sizeof(unsigned char), XtOffsetOf(_XmRenditionRec, foregroundState),
    XmRImmediate, (XtPointer) DEFAULT_foregroundState
  },
  { 
    XmNbackgroundState, XmCGroundState, XmRGroundState,
    sizeof(unsigned char), XtOffsetOf(_XmRenditionRec, backgroundState),
    XmRImmediate, (XtPointer) DEFAULT_backgroundState
  },
};
  
static XmConst Cardinal _XmNumRenditionResources = 
	XtNumber(_XmRenditionResources);

/* Searches up widget hierarchy, quarkifying ancestor names and */
/* classes. */
#define XM_RESOURCE_PATH_CAPACITY 100

static Cardinal
GetNamesAndClasses(Widget w, XrmNameList names, XrmClassList classes)
{
  Cardinal length, j;
  XrmQuark t;
  WidgetClass wc;

  /* Return null-terminated quark arrays, with length the number of
     quarks (not including NULL) */

  /* Reserve slots for the resource name, optional tag, and terminator. */
  for (length = 0;
       w != NULL && length < XM_RESOURCE_PATH_CAPACITY - 3;
       w = (Widget)w->core.parent)
    {
      names[length] = w->core.xrm_name;
      wc = XtClass(w);
      /* KLUDGE KLUDGE KLUDGE KLUDGE */
      if (w->core.parent == NULL && XtIsApplicationShell(w)) {
	classes[length] =
	  ((ApplicationShellWidget) w)->application.xrm_class;
      } else classes[length] = wc->core_class.xrm_class;
      length++;
    }
  /* They're in backwards order, flop them around */
  for (j = 0; j < length/2; j++)
    {
      t = names[j];
      names[j] = names[length-j-1];
      names[length-j-1] = t;
      t = classes[j];
      classes[j] = classes[length-j-1];
      classes[length-j-1] = t;
    }
  names[length] = NULLQUARK;
  classes[length] = NULLQUARK;
  return length;
}						  /* GetNamesAndClasses */

/* Converts resource list to quarkified list. */
static XrmResourceList
CompileResourceTable(XtResourceList resources,
		     Cardinal num_resources)
{
  Cardinal		count;
  XrmResourceList	table, tPtr;
  XtResourceList	rPtr;

  if (
#if SIZE_MAX <= UINT_MAX
      (size_t)num_resources > SIZE_MAX / sizeof(XrmResource) ||
#endif
      (size_t)num_resources > UINT_MAX / sizeof(XrmResource))
    return NULL;
  tPtr = table = (XrmResourceList)XtMalloc(
      (Cardinal)((size_t)num_resources * sizeof(XrmResource)));
  if (table == NULL)
    return NULL;
  rPtr = resources;
  
  for (count = 0; count < num_resources; count++, tPtr++, rPtr++)
    {
      tPtr->xrm_name 		= XrmPermStringToQuark(rPtr->resource_name);
      tPtr->xrm_class 		= XrmPermStringToQuark(rPtr->resource_class);
      tPtr->xrm_type 		= XrmPermStringToQuark(rPtr->resource_type);
      tPtr->xrm_size		= rPtr->resource_size;
      tPtr->xrm_offset		= rPtr->resource_offset;
      tPtr->xrm_default_type 	= XrmPermStringToQuark(rPtr->default_type);
      tPtr->xrm_default_addr	= rPtr->default_addr;
    }
  return(table);
}

/* Does resource database lookup for arglist, filling in defaults from */
/* resource list as necessary. */
static Boolean
GetResources(XmRendition rend,
	     Display *dsp,
	     Widget wid,
	     String resname,
	     String resclass,
	     XmStringTag tag,
	     ArgList arglist,
	     Cardinal argcount)
{
  XrmName		names[XM_RESOURCE_PATH_CAPACITY];
  XrmClass		classes[XM_RESOURCE_PATH_CAPACITY];
  Cardinal		length = 0;
  static XrmQuarkList	quarks = NULL;
  static Cardinal	num_quarks = 0;
  static Boolean	*found = NULL;
  int			i, j;
  static XrmResourceList	table = NULL;
  static XrmQuark	QString;
  static XrmQuark	Qfont;
  Arg			*arg;
  XrmName		argName;
  XrmResource		*res;
  XrmDatabase		db = NULL;
  XrmHashTable   	stackSearchList[100];
  XrmHashTable    	*searchList = stackSearchList;
  unsigned int    	searchListSize = 100;
  Boolean		got_one = False;
  XrmValue		value;
  XrmQuark		rawType;
  XrmValue		convValue;
  Boolean		have_value, copied;
#ifdef XTHREADS
  XtAppContext		app=NULL;

  if (wid)
	app = XtWidgetToApplicationContext(wid);
  else if (dsp)
	app = XtDisplayToApplicationContext(dsp);
  if (app) {
      _XmAppLock(app);
  }
  _XmProcessLock();
#endif
  /* Initialize quark cache */
  if (quarks == NULL)
    {
      quarks = (XrmQuark *)XtMalloc(_XmNumRenditionResources *
				    sizeof(XrmQuark));
      if (quarks == NULL)
		{
#ifdef XTHREADS
		  _XmProcessUnlock();
		  if (app) _XmAppUnlock(app);
#endif
		  return False;
		}
      num_quarks = _XmNumRenditionResources;
    }

  /* Initialize found */
  if (found == NULL)
    found = (Boolean *)XtMalloc(_XmNumRenditionResources * sizeof(Boolean));
  if (found == NULL)
    {
#ifdef XTHREADS
      _XmProcessUnlock();
      if (app) _XmAppUnlock(app);
#endif
      return False;
    }
  bzero(found, _XmNumRenditionResources * sizeof(Boolean));

  /* Compile names and classes. */
  if (wid != NULL)
    length = GetNamesAndClasses(wid, names, classes);
  
  names[length] = XrmStringToQuark(resname);
  classes[length] = XrmStringToQuark(resclass);
  length++;
  
  if (tag != NULL)
    {
      names[length] = XrmStringToQuark(tag);
      classes[length] = XrmPermStringToQuark(XmCRendition);
      length++;
    }      

  names[length] = NULLQUARK;
  classes[length] = NULLQUARK;

  /* Cache arglist */
  if (num_quarks < argcount)
    {
      XrmQuark *new_quarks;
      if (
#if SIZE_MAX <= UINT_MAX
	  (size_t)argcount > SIZE_MAX / sizeof(XrmQuark) ||
#endif
		  (size_t)argcount > UINT_MAX / sizeof(XrmQuark))
		{
#ifdef XTHREADS
		  _XmProcessUnlock();
		  if (app) _XmAppUnlock(app);
#endif
		  return False;
		}
      new_quarks = (XrmQuark *)XtRealloc((char *)quarks,
					  (Cardinal)((size_t)argcount *
						     sizeof(XrmQuark)));
      if (new_quarks == NULL)
		{
#ifdef XTHREADS
		  _XmProcessUnlock();
		  if (app) _XmAppUnlock(app);
#endif
		  return False;
		}
      quarks = new_quarks;
      num_quarks = argcount;
    }
  for (i = 0; (Cardinal)i < argcount; i++)
    quarks[i] = XrmStringToQuark(arglist[i].name);

  /* Compile resource description into XrmResourceList if not already done. */
  if (table == NULL)
    {
      table = CompileResourceTable(_XmRenditionResources,
				   _XmNumRenditionResources);
      if (table == NULL)
		{
#ifdef XTHREADS
		  _XmProcessUnlock();
		  if (app) _XmAppUnlock(app);
#endif
		  return False;
		}
      QString = XrmPermStringToQuark(XtCString);
      Qfont = XrmPermStringToQuark(XmNfont);
    }
  
  /* Set resources from arglist. */
  for (arg = arglist, i = 0; (Cardinal)i < argcount; arg++, i++)
    {
      argName = quarks[i];
      
      for (j = 0, res = table; (Cardinal)j < _XmNumRenditionResources; j++, res++)
	{
	  if (res->xrm_name == argName)
	    {
	      CopyFromArg((arg->value),
			  ((char *)GetPtr(rend) + res->xrm_offset),
			  res->xrm_size);
	      found[j] = TRUE;
	      break;
	    }
	}
    }
  
  /* DB query */
  /* Get database */
  if ((wid != NULL) || (dsp != NULL))
    {
      if (wid != NULL)
	db = XtScreenDatabase(XtScreenOfObject(wid));
      else db = XtScreenDatabase(DefaultScreenOfDisplay(dsp));

      /* Get searchlist */
      while (!XrmQGetSearchList(db, names, classes,
				searchList, searchListSize))
	{
	  unsigned int next_size;
	  XrmHashTable *new_search_list;
	  if (searchListSize > UINT_MAX / 2 ||
#if SIZE_MAX <= UINT_MAX
	      (size_t)searchListSize > SIZE_MAX /
		(2 * sizeof(XrmHashTable)) ||
#endif
	      (size_t)searchListSize > UINT_MAX /
		(2 * sizeof(XrmHashTable)))
	    goto resource_failure;
	  next_size = searchListSize * 2;
	  if (searchList == stackSearchList)
	    searchList = NULL;
	  new_search_list = (XrmHashTable *)XtRealloc((char*)searchList,
						 (Cardinal)((size_t)next_size *
							    sizeof(XrmHashTable)));
	  if (new_search_list == NULL)
	    goto resource_failure;
	  searchList = new_search_list;
	  searchListSize = next_size;
	}
    }
  
  /* Loop over table */
  for (j = 0, res = table; (Cardinal)j < _XmNumRenditionResources; j++, res++)
    {
      if (!found[j])
	{
	  copied = False;
	  have_value = False;
	  
	  if ((db != NULL) &&
#ifdef USE_XFT
	      !((res->xrm_name == Qfont) &&
		(_XmRendFontType(rend) == XmFONT_IS_XFT)) &&
#endif
	      (XrmQGetSearchResource(searchList, res->xrm_name,
				     res->xrm_class, &rawType, &value)))
	    {
	      /* convert if necessary */
	      if (rawType != res->xrm_type)
		{
		  if (wid != NULL)
		    {
		      convValue.size = res->xrm_size;
		      convValue.addr = (char *)GetPtr(rend) + res->xrm_offset;
		      /*
		       * Check for special font case.
		       * Depending upon the fontType resource, try to convert
		       * to a FontSet, else to a FontStruct.
		       */
		      if ((res->xrm_name == Qfont) &&
			  (_XmRendFontType(rend) == XmFONT_IS_FONTSET))
			  copied = have_value =
			     XtConvertAndStore(wid, 
					       XrmQuarkToString(rawType),
					       &value,
					       "FontSet",
					       &convValue);
		      else
			  copied = have_value =
			     XtConvertAndStore(wid, 
					       XrmQuarkToString(rawType),
					       &value,
					       XrmQuarkToString(res->xrm_type),
					       &convValue);
		    }
		  else have_value = False;
		} 
	      else have_value = True;
		  
	      /* Check for special font case */
	      if (have_value)
		{
		  if (res->xrm_name == Qfont)
		    {
		      _XmRendFontName(rend) = value.addr;
		      copied = True;
		    }
		}
	    }
	      
	  if (!got_one && have_value) got_one = True;

	  /* Set defaults */
	  if (!have_value)
	    {
	      CopyFromArg((XtArgVal)(res->xrm_default_addr),
			  ((char *)GetPtr(rend) + res->xrm_offset),
			  res->xrm_size);
	      copied = True;
	    }

	  /* Copy if needed */
	  if (!copied)
	    {
	      if (res->xrm_type == QString)
		*((String *)((char *)GetPtr(rend) + res->xrm_offset)) =
		  value.addr;
	      else if (value.addr != NULL)
		memcpy(((char *)GetPtr(rend) + res->xrm_offset),
		       value.addr, res->xrm_size);
	      else 
		bzero(((char *)GetPtr(rend) + res->xrm_offset), res->xrm_size);
	    }
	      
	}
    }
resource_failure:
  if (searchList != stackSearchList) XtFree((char *)searchList);

#ifdef XTHREADS
  _XmProcessUnlock();
  if (app) {
      _XmAppUnlock(app);
  }
#endif
  return(got_one);
}

/* Sets all resources to defaults from resource list. */
static void
SetDefault(XmRendition rend)
{
  /* A more robust implementation of this routine would to to loop
   * over _XmRenditionResources and use CopyFromArg to reset values
   * in rend, but to improve performance we use direct assignments. 
   */

  if (rend == NULL) return;

#ifdef	USE_XFT
  /* Scratch merges may borrow fonts; only release independently owned refs. */
  if (_XmRendOwnsXftFont(rend) && _XmRendXftFont(rend))
    XftFontClose(_XmRendDisplay(rend), _XmRendXftFont(rend));
  if (_XmRendPattern(rend)) FcPatternDestroy(_XmRendPattern(rend));
  _XmRendOwnsXftFont(rend) = False;
  memset (&(_XmRendXftFG(rend)), 0, sizeof (XftColor));
  memset (&(_XmRendXftBG(rend)), 0, sizeof (XftColor));
#endif

  /* Leave _XmRendFontOnly unchanged.	 */
  /* Leave _XmRendRefcount unchanged.	 */
  _XmRendLoadModel(rend)      = DEFAULT_loadModel;
  _XmRendTag(rend)	      = DEFAULT_tag;
  _XmRendFontName(rend)	      = DEFAULT_fontName;
  _XmRendFontType(rend)	      = DEFAULT_fontType;
  _XmRendFont(rend)	      = DEFAULT_font;
  /* Leave _XmRendDisplay unchanged.	 */
  /* Leave _XmRendGC unchanged.		 */
  /* Leave _XmRendTags unchanged.	 */
  /* Leave _XmRendCount unchanged.	 */
  /* Leave _XmRendHadEnds unchanged.	 */
  _XmRendTabs(rend)	      = DEFAULT_tabs;
  _XmRendBG(rend)	      = DEFAULT_background;
  _XmRendFG(rend)	      = DEFAULT_foreground;
  _XmRendUnderlineType(rend)  = DEFAULT_underlineType;
  _XmRendStrikethruType(rend) = DEFAULT_strikethruType;
  _XmRendBGState(rend)	      = DEFAULT_backgroundState;
  _XmRendFGState(rend)	      = DEFAULT_foregroundState;

#ifdef	USE_XFT
  _XmRendXftFG (rend).color.alpha = 0xFFFF; /*TODO: it is really needed? (yura)*/
  _XmRendXftBG (rend).color.alpha = 0xFFFF; /*TODO: it is really needed? (yura)*/
  _XmRendXftFont(rend) = DEFAULT_xftFont;
  _XmRendPattern(rend) = NULL;
  _XmRendFontStyle(rend) = DEFAULT_fontStyle;
  _XmRendFontFoundry(rend) = DEFAULT_fontFoundry;
  _XmRendFontEncoding(rend) = DEFAULT_fontEncoding;
  _XmRendFontSize(rend) = DEFAULT_fontSize;
  _XmRendPixelSize(rend) = 0;
  _XmRendFontSlant(rend) = 0;
  _XmRendFontSpacing(rend) = 0;
  _XmRendFontWeight(rend) = 0;
  _XmRendXftDpi(rend) = 0.0;
#endif
}

/* Extern function to pick out display from rendertable. */
Display *
_XmRenderTableDisplay(XmRenderTable table)
{
  return(_XmRTDisplay(table));
}

/* Find a rendition in table with matching tag.  Call callback if not */
/* found and callback available.  Fail if need_font is true and */
/* rendition found does not provide font. */
XmRendition
_XmRenderTableFindRendition(XmRenderTable table, 
			    XmStringTag tag,
#if NeedWidePrototypes
			    int cached_tag,
			    int need_font,
			    int call,
#else
			    Boolean cached_tag,
			    Boolean need_font,
			    Boolean call,
#endif /* NeedWidePrototypes */
			    short *index)
{
  int				i;
  XmRendition			rend;
  Boolean			hit = FALSE;
  XmDisplayCallbackStruct	cb;
  XmDisplay			dsp;
  XmRenderTable			copy;
  
  if ((table == NULL) || (tag == NULL)) return(NULL);
  

  for (;;) /* May have to try twice */
    {  
      for (i = 0; i < _XmRTCount(table); i++)
	{
	  rend = _XmRTRenditions(table)[i];
      
	  if (_XmRendTag(rend) != NULL &&
	      ((cached_tag) ?
	       (_XmRendTag(rend) == tag) :
	       (strcmp(_XmRendTag(rend), tag) == 0)))
	    {
	      hit = TRUE;
	  
	      if ((_XmRendFont(rend) == NULL) && (_XmRendXftFont (rend) == NULL) &&
		  NameIsString(_XmRendFontName(rend)))
		{
		  if (_XmRendLoadModel(rend) == XmLOAD_DEFERRED)
		    _XmRendLoadModel(rend) = XmLOAD_IMMEDIATE;

		  ValidateAndLoadFont(rend, _XmRendDisplay(rend));
	      
		  if (need_font && (_XmRendFont(rend) == NULL &&
                      _XmRendXftFont(rend) == NULL))
		    break;
		}
	  
	      if (index != NULL) *index = i;
	      return(rend);
	    }
	}

      /* Are we done? */
      if (hit || !call) break;
      
      call = FALSE;

      /* Call callback */
      if (_XmRTDisplay(table) != NULL)
	{
	  dsp = (XmDisplay) XmGetXmDisplay(_XmRTDisplay(table));
	  
	  /* CR 7964: XtHasCallbacks is surprisingly expensive, */
	  /*	so we use a conservative approximation here. */
	  if (dsp && dsp->display.noRenditionCallback)
	    {
	      copy = XmRenderTableCopy(table, NULL, 0);
	  
	      cb.reason = XmCR_NO_RENDITION;
	      cb.event = NULL;
	      cb.render_table = copy;
	      cb.tag = tag;
      
	      XtCallCallbackList((Widget)dsp, 
				 dsp->display.noRenditionCallback, 
				 &cb);

	      if (cb.render_table && cb.render_table != copy)
		{
		  /* Callback mutated table.  Update table with */
		  /* substitution and search again. */

		  FreeTableBody(table);

		  SetPtr(table, GetPtr(cb.render_table));
		  FreeHandle(cb.render_table);
		}
              else {
                if (cb.render_table == copy) XmRenderTableFree(copy);
                break;
              }
	    }
	  else break;
	}
      else break;
    } 
  
  /* Didn't find it. */
  if (index != NULL) *index = -1;
  return(NULL);
}

/* If to has resource unset and from has it set, set in to. */
static void
SetRend(XmRendition to,
	XmRendition from)
{
  if (NameIsString(_XmRendFontName(from)) &&
      !NameIsString(_XmRendFontName(to)))
    _XmRendFontName(to) = _XmRendFontName(from);
  if ((_XmRendFontType(from) != XmAS_IS) &&
      (_XmRendFontType(to) == XmAS_IS))
    _XmRendFontType(to) = _XmRendFontType(from);
  if ((_XmRendLoadModel(from) != XmAS_IS) &&
      (_XmRendLoadModel(to) == XmAS_IS))
    _XmRendLoadModel(to) = _XmRendLoadModel(from);
  if ((_XmRendFont(from) != NULL) &&
      ((unsigned int)(unsigned long)_XmRendFont(to) == XmAS_IS))
    _XmRendFont(to) = _XmRendFont(from);
  if (ListIsList(_XmRendTabs(from)) &&
      !ListIsList(_XmRendTabs(to)))
    _XmRendTabs(to) = _XmRendTabs(from);
#if USE_XFT
  if ((_XmRendFG(from) != XmUNSPECIFIED_PIXEL) &&
      (_XmRendFG(to) == XmUNSPECIFIED_PIXEL))
    {
      _XmRendFG(to) = _XmRendFG(from);
      _XmRendXftFG(to) = _XmXftGetXftColor(_XmRendDisplay(to),
	  DefaultColormapOfScreen(DefaultScreenOfDisplay(_XmRendDisplay(to))),
	  _XmRendFG(to));
    }
  if ((_XmRendBG(from) != XmUNSPECIFIED_PIXEL) &&
      (_XmRendBG(to) == XmUNSPECIFIED_PIXEL))
    {
      _XmRendBG(to) = _XmRendBG (from);
      _XmRendXftBG(to) = _XmXftGetXftColor(_XmRendDisplay(to),
	  DefaultColormapOfScreen(DefaultScreenOfDisplay(_XmRendDisplay(to))),
	  _XmRendBG(to));
    }
  if ((_XmRendXftFont (from) != NULL) &&
      ((unsigned int) (unsigned long) _XmRendXftFont (to) == XmAS_IS))
    {
      _XmRendXftFont(to) = _XmRendXftFont(from);
      _XmRendDisplay(to) = _XmRendDisplay(from);
      _XmRendOwnsXftFont(to) = False; /* SetRend is a borrowed scratch merge. */
    }
  if ((_XmRendFontStyle (from) != NULL) && _XmRendFontStyle (to) == NULL)
    _XmRendFontStyle (to) = _XmRendFontStyle (from);
  if ((_XmRendFontFoundry (from) != NULL) && _XmRendFontFoundry (to) == NULL)
    _XmRendFontFoundry (to) = _XmRendFontFoundry (from);
  if ((_XmRendFontEncoding (from) != NULL) && _XmRendFontEncoding (to) == NULL)
    _XmRendFontEncoding (to) = _XmRendFontEncoding (from);
  if (_XmRendFontSize (to) == 0)
    _XmRendFontSize (to) = _XmRendFontSize (from);
#else
  if ((_XmRendFG(from) != XmUNSPECIFIED_PIXEL) &&
      (_XmRendFG(to) == XmUNSPECIFIED_PIXEL))
    _XmRendFG(to) = _XmRendFG (from);
  if ((_XmRendBG(from) != XmUNSPECIFIED_PIXEL) &&
      (_XmRendBG(to) == XmUNSPECIFIED_PIXEL))
    _XmRendBG(to) = _XmRendBG (from);
#endif
  if ((_XmRendUnderlineType(from) != XmAS_IS) &&
      (_XmRendUnderlineType(to) == XmAS_IS))
    _XmRendUnderlineType(to) = _XmRendUnderlineType(from);
  if ((_XmRendStrikethruType(from) != XmAS_IS) &&
      (_XmRendStrikethruType(to) == XmAS_IS))
    _XmRendStrikethruType(to) = _XmRendStrikethruType(from);
}

/* Check that all resources are not default values. */
static Boolean
RendComplete(XmRendition rend)      
{
  return(((unsigned int)(unsigned long)_XmRendFontName(rend) != XmAS_IS) &&
	 (_XmRendFontType(rend) != XmAS_IS) &&
	 (_XmRendLoadModel(rend) != XmAS_IS) &&
	 (
	  ((unsigned int) (unsigned long) _XmRendFont (rend) != XmAS_IS)
#ifdef USE_XFT
            || ((unsigned int) (unsigned long) _XmRendXftFont (rend) != XmAS_IS)
#endif
         ) &&
	 ((unsigned int)(unsigned long)_XmRendTabs(rend) != XmAS_IS) &&
	 (_XmRendFG(rend) != XmUNSPECIFIED_PIXEL) &&
	 (_XmRendBG(rend) != XmUNSPECIFIED_PIXEL) &&
	 (_XmRendUnderlineType(rend) != XmAS_IS) &&
	 (_XmRendStrikethruType(rend) != XmAS_IS));
}

/* Search rt for all renditions matching tags, successively merging */
/* resource values in scr rendition. */
/*ARGSUSED*/
XmRendition
_XmRenditionMerge(Display *d,	/* unused */
		  XmRendition *scr,
		  XmRendition base_rend,
		  XmRenderTable rt,
		  XmStringTag base_tag,
		  XmStringTag *tags,
#if NeedWidePrototypes
		  unsigned int tag_count,
		  unsigned int copy
#else			
		  unsigned short tag_count,
		  Boolean copy
#endif /* NeedWidePrototypes */
		  )
{
  XmRendition 	rend, tmp;
  unsigned int	i;
  
  if (tag_count != 0 && tags == NULL)
    return NULL;

  if (scr == NULL)
    {
      rend = XmRenditionCreate(NULL, XmS, NULL, 0); /* Create new */
    }
  else
    {
      rend = *scr;
      if (copy)
	{
	  if (NameIsString(_XmRendFontName(rend)))
	    XtFree(_XmRendFontName(rend));
	  if (ListIsList(_XmRendTabs(rend)))
	    XmTabListFree(_XmRendTabs(rend));
	}
      SetDefault(rend);			  /* Reset state */
    }

  for (i = tag_count; i != 0; --i)
    {
      tmp = _XmRenderTableFindRendition(rt, tags[i - 1], TRUE, FALSE, TRUE, NULL);
      if (tmp == NULL) continue;
      
      SetRend(rend, tmp);
      if (RendComplete(rend)) break;
    }

  if (!RendComplete(rend))
    {
      short index;
      
      _XmRenderTableFindFallback(rt, base_tag, TRUE, &index, &tmp);
      if (tmp != NULL) SetRend(rend, tmp);
    }

  if (base_rend != NULL) 
    {
      SetRend(rend, base_rend);
  
      if (_XmRendFGState(base_rend) == XmFORCE_COLOR)
#if USE_XFT
	_XmRendXftFG(rend) = _XmRendXftFG(base_rend);
#else
	_XmRendFG(rend) = _XmRendFG(base_rend);
#endif
  
      if (_XmRendBGState(base_rend) == XmFORCE_COLOR)
	_XmRendBG(rend) = _XmRendBG(base_rend);
    }
  	
  CleanupResources(rend, copy);
  
  return(rend);
}


/****************
 * If the cached_tag flag is true, _XmRenderTableFindFallback assumes that the
 *   tag pointer is a pointer out of the (local) tag cache.
 *   Since XmRenditionCreate also uses tag pointers out of this cache,
 *   a string compare is avoided by simply comparing pointer values.
 ****************/
extern Boolean 
_XmRenderTableFindFallback(
        XmRenderTable rendertable,
        XmStringTag tag,
#if NeedWidePrototypes
        int cached_tag,
#else
        Boolean cached_tag,
#endif /* NeedWidePrototypes */
        short *indx,
	XmRendition *rend_ptr )
{   
  XmStringTag     search_cset = NULL;
  
  *indx = -1 ;

  if ((rendertable != NULL) && (_XmRTCount(rendertable) == 0))
    {
      *rend_ptr = NULL;
      return(FALSE);
    }
  
  if (rendertable != NULL)
    {   
      if (tag != NULL)
	{
	  if (cached_tag)			  /* No XmSTRING_DEFAULT_CHARSET */
	    {   
	      *rend_ptr = (XmRendition)
		_XmRenderTableFindRendition(rendertable, tag, TRUE, TRUE, FALSE,
					    indx);
	      if (*rend_ptr != NULL) return(TRUE);
	    }
	  else
	    {   
	      XmStringTag       curtag; 

	      if ((strcmp(tag, XmSTRING_DEFAULT_CHARSET) == 0))
		curtag = _XmStringGetCurrentCharset();
	      else curtag = tag;

	      *rend_ptr = (XmRendition)
		_XmRenderTableFindRendition(rendertable, curtag, FALSE, TRUE, FALSE,
					    indx);
	  
	      if (*rend_ptr != NULL) return(TRUE);
	    } 
      
	  /* Didn't find a match.  See if tag is one of the defaults
	     and search for the other. */
	  if (_XmStringIsCurrentCharset(tag))
	    {
	      search_cset = XmFONTLIST_DEFAULT_TAG;

	      *rend_ptr = (XmRendition)
		_XmRenderTableFindRendition(rendertable, search_cset, TRUE, 
					    TRUE, FALSE, indx);
	  
	      if (*rend_ptr != NULL) return(TRUE);
	    }
	  else if ((tag == XmFONTLIST_DEFAULT_TAG) ||
		   (strcmp(tag, XmFONTLIST_DEFAULT_TAG) == 0))
	    {
	      search_cset = _XmStringGetCurrentCharset();
	
	      *rend_ptr = (XmRendition)
		_XmRenderTableFindRendition(rendertable, search_cset, FALSE, 
					    TRUE, FALSE, indx);
	  
	      if (*rend_ptr != NULL) return(TRUE);
	    }
	}
        
      /* Otherwise pick up first font(set) if tag a default value. */
      if ((tag == NULL) ||
	  (tag == XmFONTLIST_DEFAULT_TAG) ||
	  (strcmp(tag, XmFONTLIST_DEFAULT_TAG) == 0) ||
	  _XmStringIsCurrentCharset(tag))
	return(_XmRenderTableFindFirstFont(rendertable, indx, rend_ptr));
    }
  *rend_ptr = NULL; 
  *indx = -1;
  return(FALSE);
}

extern Boolean
_XmRenderTableFindFirstFont(XmRenderTable rendertable,
			    short *indx,
			    XmRendition *rend_ptr)
{
  int i, f_idx = -1, fs_idx = -1;
#ifdef USE_XFT
  int xft_idx = -1;
#endif

  for (i = _XmRTCount(rendertable) - 1; i >= 0; i--)
    {
      *rend_ptr = _XmRTRenditions(rendertable)[i];

      if (_XmRendFont(*rend_ptr) != NULL)
      {
	if (_XmRendFontType(*rend_ptr) == XmFONT_IS_FONT) f_idx = i;
	else if (_XmRendFontType(*rend_ptr) == XmFONT_IS_FONTSET) fs_idx = i;
      }
#ifdef USE_XFT
      if (_XmRendXftFont(*rend_ptr) != NULL)
      {
        if (_XmRendFontType(*rend_ptr) == XmFONT_IS_XFT) xft_idx = i;
      }
#endif
  }
#ifdef USE_XFT
  if (xft_idx >= 0)
    {
      *rend_ptr = _XmRTRenditions (rendertable)[xft_idx];
      *indx = xft_idx;
    }
  else
#endif
  if (fs_idx >= 0)
    {
      *rend_ptr = _XmRTRenditions(rendertable)[fs_idx];
      *indx = fs_idx;
    }
  else if (f_idx >= 0)
    {
      *rend_ptr = _XmRTRenditions(rendertable)[f_idx];
      *indx = f_idx;
    }
  else
    {
      *rend_ptr = NULL;
      *indx = -1;
      return(FALSE);
    }

  return(TRUE); 
}

/* Put value of every resource in fromRend into toRend, copying where */
/* necessary. */
static void
CopyInto(XmRendition toRend,
	 XmRendition fromRend)
{
  _XmRendTag(toRend) = _XmStringCacheTag(_XmRendTag(fromRend),
					 XmSTRING_TAG_STRLEN);
  /* CR 7890 - the fontName might be XmAS_IS here - if so, we
   ** obviously don't want to do an XtNewString (implicit strcpy)
   */
  if (!NameIsString(_XmRendFontName(fromRend)))
    _XmRendFontName(toRend) = NULL;
  else
    _XmRendFontName(toRend) = XtNewString(_XmRendFontName(fromRend));
  _XmRendFontType(toRend) = _XmRendFontType(fromRend);
  _XmRendLoadModel(toRend) = _XmRendLoadModel(fromRend);
  _XmRendFont(toRend) = _XmRendFont(fromRend);
  _XmRendDisplay(toRend) = _XmRendDisplay(fromRend);
  
  if (!ListIsList(_XmRendTabs(fromRend)))
    _XmRendTabs(toRend) = NULL;
  else
    _XmRendTabs(toRend) = XmTabListCopy(_XmRendTabs(fromRend), 0, 0);
#if USE_XFT
  if (toRend != fromRend) {
    _XmRendXftFont(toRend) = _XmRendXftFont(fromRend)
        ? XftFontCopy(_XmRendDisplay(fromRend), _XmRendXftFont(fromRend))
        : NULL;
    _XmRendPattern(toRend) = _XmRendPattern(fromRend)
        ? FcPatternDuplicate(_XmRendPattern(fromRend)) : NULL;
    _XmRendOwnsXftFont(toRend) = _XmRendXftFont(toRend) != NULL;
  }
  _XmRendXftBG (toRend) = _XmRendXftBG (fromRend);
  _XmRendXftFG (toRend) = _XmRendXftFG (fromRend);
  _XmRendFontStyle (toRend) = _XmRendFontStyle (fromRend);
  _XmRendFontFoundry (toRend) = _XmRendFontFoundry (fromRend);
  _XmRendFontEncoding (toRend) = _XmRendFontEncoding (fromRend);
  _XmRendFontSize (toRend) = _XmRendFontSize (fromRend);
  _XmRendPixelSize(toRend) = _XmRendPixelSize(fromRend);
  _XmRendFontSlant(toRend) = _XmRendFontSlant(fromRend);
  _XmRendFontSpacing(toRend) = _XmRendFontSpacing(fromRend);
  _XmRendFontWeight(toRend) = _XmRendFontWeight(fromRend);
  _XmRendXftDpi(toRend) = _XmRendXftDpi(fromRend);
#else
  _XmRendBG (toRend) = _XmRendBG (fromRend);
  _XmRendFG (toRend) = _XmRendFG (fromRend);
#endif
  _XmRendUnderlineType(toRend) = _XmRendUnderlineType(fromRend);
  _XmRendStrikethruType(toRend) = _XmRendStrikethruType(fromRend);
  _XmRendBGState(toRend) = _XmRendBGState(fromRend);
  _XmRendFGState(toRend) = _XmRendFGState(fromRend);
}

/* As above, except only change resources in toRend that are default. */
static void
MergeInto(XmRendition toRend,
	 XmRendition fromRend)
{
  _XmRendTag(toRend) = _XmStringCacheTag(_XmRendTag(fromRend),
					 XmSTRING_TAG_STRLEN);
  if ((_XmRendFontName(toRend) == NULL) &&
      NameIsString(_XmRendFontName(fromRend)))
    _XmRendFontName(toRend) = XtNewString(_XmRendFontName(fromRend));
  if (_XmRendFontType(toRend) == XmAS_IS)
    _XmRendFontType(toRend) = _XmRendFontType(fromRend);
  if (_XmRendLoadModel(toRend) == XmAS_IS)
    _XmRendLoadModel(toRend) = _XmRendLoadModel(fromRend);
  if (_XmRendFont(toRend) == NULL)
    _XmRendFont(toRend) = _XmRendFont(fromRend);
  
  if (!ListIsList(_XmRendTabs(toRend)) && 
      ListIsList(_XmRendTabs(fromRend)))
    _XmRendTabs(toRend) = XmTabListCopy(_XmRendTabs(fromRend), 0, 0);
#if USE_XFT
  if (_XmRendXftFont(toRend) == NULL && _XmRendXftFont(fromRend)) {
    _XmRendDisplay(toRend) = _XmRendDisplay(fromRend);
    _XmRendXftFont(toRend) = XftFontCopy(_XmRendDisplay(fromRend),
                                      _XmRendXftFont(fromRend));
    _XmRendOwnsXftFont(toRend) = _XmRendXftFont(toRend) != NULL;
    if (_XmRendPattern(toRend)) FcPatternDestroy(_XmRendPattern(toRend));
    _XmRendPattern(toRend) = _XmRendPattern(fromRend)
        ? FcPatternDuplicate(_XmRendPattern(fromRend)) : NULL;
  }
  if (_XmRendBG(toRend) == XmUNSPECIFIED_PIXEL)
    _XmRendXftBG(toRend) = _XmRendXftBG(fromRend);
  if (_XmRendFG(toRend) == XmUNSPECIFIED_PIXEL)
    _XmRendXftFG(toRend) = _XmRendXftFG(fromRend);
  if (_XmRendFontStyle(toRend) == NULL)
    _XmRendFontStyle(toRend) = _XmRendFontStyle(fromRend);
  if (_XmRendFontFoundry(toRend) == NULL)
    _XmRendFontFoundry(toRend) = _XmRendFontFoundry(fromRend);
  if (_XmRendFontEncoding(toRend) == NULL)
    _XmRendFontEncoding(toRend) = _XmRendFontEncoding(fromRend);
  if (_XmRendFontSize(toRend) == 0)
    _XmRendFontSize(toRend) = _XmRendFontSize(fromRend);
  if (_XmRendXftDpi(toRend) <= 0.0)
    _XmRendXftDpi(toRend) = _XmRendXftDpi(fromRend);
#else
  if (_XmRendBG(toRend) == XmUNSPECIFIED_PIXEL)
    _XmRendBG(toRend) = _XmRendBG (fromRend);
  if (_XmRendFG(toRend) == XmUNSPECIFIED_PIXEL)
    _XmRendFG(toRend) = _XmRendFG (fromRend);
#endif
  if (_XmRendUnderlineType(toRend) == XmAS_IS)
    _XmRendUnderlineType(toRend) = _XmRendUnderlineType(fromRend);
  if (_XmRendStrikethruType(toRend) == XmAS_IS)
    _XmRendStrikethruType(toRend) = _XmRendStrikethruType(fromRend);
}

/* Make a Clone--new handle and new data structure--of a rendition. */
static XmRendition
CloneRendition(XmRendition rend)
{
  _XmRendition 	copy;
  XmRendition	copy_handle;
  
  if (rend == NULL) return(NULL);
  
  copy = (_XmRendition)XtMalloc(sizeof(_XmRenditionRec));
  if (copy == NULL)
    return(NULL);
  bzero((char*)copy, sizeof(_XmRenditionRec));
  copy_handle = GetHandle(_XmRendition);
  if (copy_handle == NULL) {
    XtFree((char *)copy);
    return(NULL);
  }
  SetPtr(copy_handle, copy);
  
  _XmRendFontOnly(copy_handle) = FALSE;
  _XmRendRefcount(copy_handle) = 1;
  
  CopyInto(copy_handle, rend);
  return(copy_handle);
}

/* Set the old handle to point to a new data structure. */
static XmRendition
RenewRendition(XmRendition rend)
{
  _XmRendition copy;
  
  if (rend == NULL) return(NULL);
  
  copy = (_XmRendition)XtMalloc(sizeof(_XmRenditionRec));
  if (copy == NULL)
    return(NULL);
  memcpy((char *)copy, (char *)GetPtr(rend), sizeof(_XmRenditionRec));
  SetPtr(rend, copy);
  
  _XmRendFontOnly(rend) = FALSE;
  _XmRendRefcount(rend) = 1;
#ifdef USE_XFT
  /* Renew detaches a shared record. Its independently freed resources need
   * their own references even when only a non-font resource is updated. */
  if (_XmRendXftFont(rend))
    _XmRendXftFont(rend) = XftFontCopy(_XmRendDisplay(rend), _XmRendXftFont(rend));
  if (_XmRendPattern(rend))
    _XmRendPattern(rend) = FcPatternDuplicate(_XmRendPattern(rend));
  _XmRendOwnsXftFont(rend) = _XmRendXftFont(rend) != NULL;
#endif
  
  return(rend);
}

/* Allocate a new handle which points to the old data structure with */
/* an incremented refcount. */
static XmRendition
CopyRendition(XmRendition rend)
{
  XmRendition	copy;
  
  if (rend == NULL) return(NULL);

  if (_XmRendRefcountInc(rend) == 0)
    {
      _XmRendRefcountDec(rend);
      return(CloneRendition(rend));
    }
  else 
    {
      copy = GetHandle(_XmRendition);
      if (copy == NULL) {
	_XmRendRefcountDec(rend);
	return(NULL);
      }
      SetPtr(copy, GetPtr(rend));
      return(copy);
    }
}

/* Make a copy of a rendition, *including* the "scratch" info (tags,
 * GC, hadEnds).
 * Shared indicates whether or not this is a shared copy.
 */
XmRendition
_XmRenditionCopy(XmRendition rend,
		 Boolean shared)
{
  XmRendition toRend;
  int i;

  if (rend == NULL) return(NULL);

  if (shared) toRend = CopyRendition(rend);
  else toRend = CloneRendition(rend);
  if (toRend == NULL)
    return(NULL);

  /* If we had to clone, copy the 'scratch' info. */
  if (*toRend != *rend)
    {
      _XmRendGC(toRend) = _XmRendGC(rend);
      _XmRendTagCount(toRend) = _XmRendTagCount(rend);
      _XmRendHadEnds(toRend) = _XmRendHadEnds(rend);
      if (_XmRendTagCount(rend) != 0 &&
          ((size_t)_XmRendTagCount(rend) >
               SIZE_MAX / sizeof(XmStringTag) ||
           (size_t)_XmRendTagCount(rend) >
               UINT_MAX / sizeof(XmStringTag))) {
        FreeRendition(toRend);
        FreeHandle(toRend);
        return(NULL);
      }
      _XmRendTags(toRend) = _XmRendTagCount(rend)
          ? (XmStringTag *)XtMalloc(
                (Cardinal)(sizeof(XmStringTag) *
                           (size_t)_XmRendTagCount(rend)))
          : NULL;
      if (_XmRendTagCount(rend) != 0 && _XmRendTags(toRend) == NULL) {
	FreeRendition(toRend);
	FreeHandle(toRend);
	return(NULL);
      }
      for (i = 0; (unsigned int)i < _XmRendTagCount(rend); i++)
	_XmRendTags(toRend)[i] = _XmRendTags(rend)[i];
    }
  
  return(toRend);
}

/* Creates new rendertable, adding any new renditions. */
/* Mutate rendertable.  Copy renditions. */
XmRenderTable
XmRenderTableAddRenditions(XmRenderTable oldtable, 
			   XmRendition *renditions,
			   Cardinal rendition_count,
			   XmMergeMode merge_mode)
{
  int			i, j, next;
  int			count = rendition_count;
  XmRendition		rend, match, copy;
  _XmRenderTable	table;
  XmRenderTable		newtable, tmptable = NULL;
  XmRenderTable		source_table;
  Boolean		*matches;
  short			idx;
#if defined(__GNUC__) || defined(__clang__)
  __attribute__((__unused__))
#endif
  XtAppContext		app=NULL;

  if ((renditions == NULL) || (rendition_count == 0) ||
      (rendition_count > USHRT_MAX) ||
      (rendition_count > INT_MAX))
    return(oldtable);

  for (i = 0; (Cardinal)i < rendition_count; i++)
    if (renditions[i] == NULL)
      return(oldtable);

#ifdef XTHREADS
  if (_XmRendDisplay(renditions[0]))
	app = XtDisplayToApplicationContext(_XmRendDisplay(renditions[0]));
  if (app) {
     _XmAppLock(app);
  }
  else {
     _XmProcessLock();
  }
#endif
  if (oldtable == NULL)
    {
      if ((rendition_count > RENDITIONS_IN_STRUCT) &&
          (
#if SIZE_MAX <= UINT_MAX
           (size_t)(rendition_count - RENDITIONS_IN_STRUCT) >
           (SIZE_MAX - sizeof(_XmRenderTableRec)) / sizeof(XmRendition) ||
#endif
           sizeof(_XmRenderTableRec) +
           (size_t)(rendition_count - RENDITIONS_IN_STRUCT) * sizeof(XmRendition) >
           UINT_MAX))
	goto unlock_return;
      /* Malloc new table */
      table = 
	(_XmRenderTable)XtMalloc(sizeof(_XmRenderTableRec) +
				(sizeof(XmRendition) *
				 (rendition_count -
				  RENDITIONS_IN_STRUCT)));
	  if (table == NULL)
	    goto unlock_return;
      oldtable = GetHandle(_XmRenderTable);
	  if (oldtable == NULL) {
	    XtFree((char *)table);
	    goto unlock_return;
	  }
      SetPtr(oldtable, table);

      _XmRTCount(oldtable) = rendition_count;
      _XmRTDisplay(oldtable) = NULL;
      _XmRTRefcount(oldtable) = 1;
      
      /* Copy renditions */
      for (i = 0; (Cardinal)i < rendition_count; i++)
	{
	  _XmRTRenditions(oldtable)[i] = CopyRendition(renditions[i]);
	  if (_XmRTRenditions(oldtable)[i] == NULL)
	    goto initial_copy_failed;
	  if (_XmRTDisplay(oldtable) == NULL)
	    _XmRTDisplay(oldtable) = _XmRendDisplay(renditions[i]);
	}
    }
  else
    {
      if (rendition_count > USHRT_MAX
#if SIZE_MAX < USHRT_MAX
	  || (size_t)rendition_count > SIZE_MAX / sizeof(Boolean)
#endif
	  )
	goto unlock_return;
      matches =
	(Boolean *)ALLOCATE_LOCAL(rendition_count * sizeof(Boolean));
      if (matches == NULL)
	goto unlock_return;
      bzero(matches, rendition_count * sizeof(Boolean));
      
      /* May have to copy table if shared. */
      if (_XmRTRefcount(oldtable) > 1)
	{
	  if (_XmRTCount(oldtable) > RENDITIONS_IN_STRUCT &&
	      ((size_t)(_XmRTCount(oldtable) - RENDITIONS_IN_STRUCT) >
	       (SIZE_MAX - sizeof(_XmRenderTableRec)) / sizeof(XmRendition) ||
	       sizeof(_XmRenderTableRec) +
	       (size_t)(_XmRTCount(oldtable) - RENDITIONS_IN_STRUCT) * sizeof(XmRendition) >
	       UINT_MAX))
	    goto merge_abort;
	  /* Allocate new table */
	  table = (_XmRenderTable)
	    XtMalloc(sizeof(_XmRenderTableRec) +
		     (sizeof(XmRendition) *
		      (_XmRTCount(oldtable) > RENDITIONS_IN_STRUCT
                ? _XmRTCount(oldtable) - RENDITIONS_IN_STRUCT : 0)));
	  if (table == NULL)
	    goto merge_abort;

	  newtable = GetHandle(_XmRenderTable);
	  if (newtable == NULL) {
	    XtFree((char *)table);
	    goto merge_abort;
	  }
	  SetPtr(newtable, table);

	  _XmRTDisplay(newtable) = _XmRTDisplay(oldtable);
	  _XmRTRefcount(newtable) = 1;

	  /* Each table body owns its entry handles independently. */
	  for (i = 0; i < _XmRTCount(oldtable); i++)
	    {
	      _XmRTRenditions(newtable)[i] = CopyRendition(_XmRTRenditions(oldtable)[i]);
	      if (_XmRTRenditions(newtable)[i] == NULL) {
		while (i > 0) {
		  --i;
		  FreeRendition(_XmRTRenditions(newtable)[i]);
		  FreeHandle(_XmRTRenditions(newtable)[i]);
		}
		XtFree((char *)GetPtr(newtable));
		FreeHandle(newtable);
		goto merge_abort;
	      }
	    }

	  _XmRTCount(newtable) = _XmRTCount(oldtable);
	  _XmRTRefcountDec(oldtable);

	  /* Free at end so we don't get same memory from malloc. */
	  tmptable = oldtable;
	  oldtable = newtable;
	}
      
      /* Merge matching renditions */
      for (i = 0; (Cardinal)i < rendition_count; i++)
	{
	  rend = renditions[i];
	  
	  match =
	    _XmRenderTableFindRendition(oldtable, _XmRendTag(rend),
					TRUE, FALSE, FALSE, &idx);
	  if ((match != NULL) && (merge_mode != XmDUPLICATE))
	    {
	      /* Merge renditions. */
	      switch (merge_mode)
		{
		case XmMERGE_REPLACE:
		  copy = CopyRendition(rend);
		  if (copy == NULL)
		    break;
		  FreeRendition(match);
                  FreeHandle(match);
		  _XmRTRenditions(oldtable)[idx] = copy;
		  break;
		  
		case XmSKIP:
		  break;
		  
		case XmMERGE_OLD:
		  if (_XmRendRefcount(match) > 1) 
		    {
                      XmRendition previous = match;
		      copy = CloneRendition(previous);
		      if (copy == NULL)
			break;
                      FreeRendition(previous);
                      FreeHandle(previous);
		      match = copy;
		      _XmRTRenditions(oldtable)[idx] = match;
		    }		      
		  MergeInto(match, rend);
		  break;
		  
		case XmMERGE_NEW:
		  copy = CloneRendition(rend);
		  if (copy == NULL)
		    break;
		  MergeInto(copy, match);
		  _XmRTRenditions(oldtable)[idx] = copy;
		  FreeRendition(match);
                  FreeHandle(match);
		  break;
		  
		default:
		  printf("NYI");
		  break;
		}

	      matches[i] = TRUE;
	      --count;
	    }
	}
      
      if (count > 0)				  /* Allocate new table */
	{
	  source_table = oldtable;
	  if ((unsigned int)count > USHRT_MAX ||
	      _XmRTCount(oldtable) > USHRT_MAX - (unsigned int)count ||
	      _XmRTCount(oldtable) > UINT_MAX - (unsigned int)count ||
	      (size_t)_XmRTCount(oldtable) > SIZE_MAX - (size_t)count ||
	      (_XmRTCount(oldtable) + (unsigned int)count > RENDITIONS_IN_STRUCT &&
	       (
#if SIZE_MAX <= UINT_MAX
	        (size_t)(_XmRTCount(oldtable) + (unsigned int)count - RENDITIONS_IN_STRUCT) >
	        (SIZE_MAX - sizeof(_XmRenderTableRec)) / sizeof(XmRendition) ||
#endif
	        sizeof(_XmRenderTableRec) +
	        (size_t)(_XmRTCount(oldtable) + (unsigned int)count - RENDITIONS_IN_STRUCT) * sizeof(XmRendition) >
	        UINT_MAX)))
	    goto append_abort;
	  table = (_XmRenderTable)
	    XtMalloc(sizeof(_XmRenderTableRec) +
		     (sizeof(XmRendition) *
		      (_XmRTCount(oldtable) + count - RENDITIONS_IN_STRUCT)));
	  if (table == NULL)
	    goto append_abort;
	  newtable = GetHandle(_XmRenderTable);
	  if (newtable == NULL) {
	    XtFree((char *)table);
	    goto append_abort;
	  }
	  SetPtr(newtable, table);

	  _XmRTDisplay(newtable) = _XmRTDisplay(oldtable);
	  _XmRTRefcount(newtable) = 1;
      
	  /* Move old Renditions. */
	  for (i = 0; i < _XmRTCount(oldtable); i++)
	    _XmRTRenditions(newtable)[i] = _XmRTRenditions(oldtable)[i];

	  /* Copy new renditions. */
	  next = _XmRTCount(oldtable);
      
	  for (i = 0; (Cardinal)i < rendition_count; i++)
	    {
	      if (!matches[i])
		{
		  _XmRTRenditions(newtable)[next] =
		    CopyRendition(renditions[i]);
		  if (_XmRTRenditions(newtable)[next] == NULL)
		    goto append_copy_failed;
		  if (_XmRTDisplay(newtable) == NULL)
		    _XmRTDisplay(newtable) = _XmRTDisplay(oldtable);
		  ++next;
		}
	    }
	    
	  _XmRTCount(newtable) = _XmRTCount(oldtable) + count;
	  
	  /* Deallocate oldtable */
	  XtFree((char *)GetPtr(oldtable));
	  FreeHandle(oldtable);
	}
      /* Otherwise just return newhandle to oldtable */
      else					  
	{
	  table = GetPtr(oldtable);
	  newtable = GetHandle(_XmRenderTable);
	  SetPtr(newtable, table);
	  FreeHandle(oldtable);
	}
      
      DEALLOCATE_LOCAL((char *)matches);

      oldtable = newtable;
    }

  if (tmptable != NULL) FreeHandle(tmptable);
  goto unlock_return;

append_copy_failed:
  while (next > _XmRTCount(source_table)) {
    --next;
    FreeRendition(_XmRTRenditions(newtable)[next]);
    FreeHandle(_XmRTRenditions(newtable)[next]);
  }
  XtFree((char *)GetPtr(newtable));
  FreeHandle(newtable);

append_abort:
  if (tmptable != NULL) {
    oldtable = tmptable;
    tmptable = NULL;
  }
  else {
    oldtable = source_table;
  }
  DEALLOCATE_LOCAL((char *)matches);
  goto unlock_return;

merge_abort:
  DEALLOCATE_LOCAL((char *)matches);
  goto unlock_return;

initial_copy_failed:
  for (j = 0; j <= i; ++j) {
    if (_XmRTRenditions(oldtable)[j] != NULL) {
      FreeRendition(_XmRTRenditions(oldtable)[j]);
      FreeHandle(_XmRTRenditions(oldtable)[j]);
    }
  }
  XtFree((char *)GetPtr(oldtable));
  FreeHandle(oldtable);
  oldtable = NULL;
unlock_return:
#ifdef XTHREADS
  if (app) {
      _XmAppUnlock(app);
  }
  else {
      _XmProcessUnlock();
  }
#endif
  return(oldtable);
}

/* Remove matching renditions. */
/* Mutates oldtable, decrements removed renditions. */
XmRenderTable
XmRenderTableRemoveRenditions(XmRenderTable oldtable,
			      XmStringTag *tags,
			      int tag_count)
{
  XmRenderTable ret_val;
  int i;

  if (oldtable == NULL || tags == NULL || tag_count <= 0)
	return oldtable;

  for (i = 0; i < tag_count; i++)
	if (tags[i] == NULL)
	  return oldtable;

#ifdef XTHREADS
  XtAppContext  app=NULL;

  if (_XmRTDisplay(oldtable))
	app = XtDisplayToApplicationContext(_XmRTDisplay(oldtable));
  if (app) {
    _XmAppLock(app);
  }
  else {
    _XmProcessLock();
  }
#endif
  ret_val = _XmRenderTableRemoveRenditions(oldtable, tags,tag_count,
				FALSE, XmFONT_IS_FONT, NULL);
#ifdef XTHREADS
  if (app) {
     _XmAppUnlock(app);
  }
  else {
     _XmProcessUnlock();
  }
#endif
  return ret_val;
}

/* Remove matching renditions. */
/* Mutates oldtable, decrements removed renditions. */
/* If chk_font TRUE, checks that font and type also match. */
XmRenderTable
_XmRenderTableRemoveRenditions(XmRenderTable oldtable,
			       XmStringTag *tags,
			       int tag_count,
#if NeedWidePrototypes
			       int chk_font,
#else
			       Boolean chk_font,
#endif /* NeedWidePrototypes */
			       XmFontType type,
			       XtPointer font)
{
  int			i, j;
  int			count;
  _XmRenderTable	table;
  XmRenderTable		newtable = NULL;

  if ((oldtable == NULL) || (tags == NULL) || (tag_count <= 0))
    return(oldtable);

  for (j = 0; j < tag_count; j++)
    if (tags[j] == NULL)
      return(oldtable);
  
  count = 0;
  
  if (_XmRTRefcount(oldtable) > 1)
    {
      /* Allocate new table */
      table = (_XmRenderTable)
	XtMalloc(sizeof(_XmRenderTableRec) +
		 (sizeof(XmRendition) *
		  (_XmRTCount(oldtable) > RENDITIONS_IN_STRUCT
                ? _XmRTCount(oldtable) - RENDITIONS_IN_STRUCT : 0)));

      if (table == NULL)
	return(oldtable);

      newtable = GetHandle(_XmRenderTable);
      if (newtable == NULL) {
	XtFree((char *)table);
	return(oldtable);
      }
      SetPtr(newtable, table);

      _XmRTDisplay(newtable) = _XmRTDisplay(oldtable);
      _XmRTRefcount(newtable) = 1;

      /* Detach entry handles as well as the shared table body. */
      for (i = 0; i < _XmRTCount(oldtable); i++)
	{
	  _XmRTRenditions(newtable)[i] = CopyRendition(_XmRTRenditions(oldtable)[i]);
	  if (_XmRTRenditions(newtable)[i] == NULL) {
	    while (i > 0) {
	      --i;
	      FreeRendition(_XmRTRenditions(newtable)[i]);
	      FreeHandle(_XmRTRenditions(newtable)[i]);
	    }
	    XtFree((char *)GetPtr(newtable));
	    FreeHandle(newtable);
	    return(oldtable);
	  }
	}
      _XmRTCount(newtable) = _XmRTCount(oldtable);
      
      if (_XmRTRefcountDec(oldtable) == 0)
	XtFree((char *)GetPtr(oldtable));
      FreeHandle(oldtable);
      
      oldtable = newtable;
    }
  /* Iterate over renditions */
  for (i = 0; i < _XmRTCount(oldtable); i++)
    {
      /* Match against tags */
      for (j = 0; j < tag_count; j++)
	{
	  if ((_XmRendTag(_XmRTRenditions(oldtable)[i]) != NULL) &&
	      (strcmp(_XmRendTag(_XmRTRenditions(oldtable)[i]),
		      tags[j]) == 0) &&
	      (!chk_font ||
	       ((font == _XmRendFont(_XmRTRenditions(oldtable)[i])) &&
		(type == _XmRendFontType(_XmRTRenditions(oldtable)[i])))))
	    {
              FreeRendition(_XmRTRenditions(oldtable)[i]);
              FreeHandle(_XmRTRenditions(oldtable)[i]);
	      _XmRTRenditions(oldtable)[i] = NULL;
	      break;
	    }
	}
      if (_XmRTRenditions(oldtable)[i] != NULL) 
	{
	  if (count != i)
	    _XmRTRenditions(oldtable)[count] = _XmRTRenditions(oldtable)[i];

	  count++;
	}
    }
  if (count == 0)
    /* No renditions left. Return NULL. */
    {
      XmRenderTableFree(oldtable);
      return(NULL);
    }
  else if (count < _XmRTCount(oldtable))
    {
      /* Realloc table */
      if (newtable == NULL) {
	newtable = GetHandle(_XmRenderTable);
	if (newtable == NULL)
	  return(oldtable);
	table = (_XmRenderTable)XtRealloc((char *)*oldtable,
					  sizeof(_XmRenderTableRec) +
					  (sizeof(XmRendition) *
					   (count - RENDITIONS_IN_STRUCT)));
	if (table == NULL) {
	  FreeHandle(newtable);
	  newtable = NULL;
	  return(oldtable);
	}
	FreeHandle(oldtable);
      }
      else {
	table = (_XmRenderTable)XtRealloc((char *)*oldtable,
					  sizeof(_XmRenderTableRec) +
					  (sizeof(XmRendition) *
					   (count - RENDITIONS_IN_STRUCT)));
	if (table == NULL)
	  return(oldtable);
      }
      SetPtr(newtable, table);

      _XmRTCount(newtable) = count;
  
      return(newtable);
    }
  return(oldtable);
}

static void
CopyFromArg(XtArgVal src, char *dst, unsigned int size)
{
  if (size > sizeof(XtArgVal))
    memcpy((char *)dst, (char *)src, (size_t)size);
  else {
    union {
      long	longval;
#ifdef FIX_1152
      int	intval;
#endif
      short	shortval;
      char	charval;
      char*	charptr;
      XtPointer	ptr;
    } u;
    char *p = (char*)&u;
    if      (size == sizeof(long))	    u.longval = (long)src;
#ifdef FIX_1152
    else if (size == sizeof(int))	    u.intval = (int) src;
#endif
    else if (size == sizeof(short))	    u.shortval = (short)src;
    else if (size == sizeof(char))	    u.charval = (char)src;
    else if (size == sizeof(XtPointer))	    u.ptr = (XtPointer)src;
    else if (size == sizeof(char*))	    u.charptr = (char*)src;
    else				    p = (char*)&src;

    memcpy((char *)dst, p, (size_t)size);
  }
} /* CopyFromArg */

static void
CopyToArg(char *src, XtArgVal *dst, unsigned int size)
{
  if ((void *)(*dst) == NULL) {
    /* old GetValues semantics (storing directly into arglists) are bad,
     * but preserve for compatibility as long as arglist contains NULL.
     */
    if	    (size == sizeof(long))	   *dst = (XtArgVal)*(long*)src;
#ifdef FIX_1152
    else if (size == sizeof(int))	   *dst = (XtArgVal)*(int*)src;
#endif
    else if (size == sizeof(short))    *dst = (XtArgVal)*(short*)src;
    else if (size == sizeof(char))	   *dst = (XtArgVal)*(char*)src;
    else if (size == sizeof(XtPointer)) *dst = (XtArgVal)*(XtPointer*)src;
    else if (size == sizeof(char*))    *dst = (XtArgVal)*(char**)src;
    else if (size == sizeof(XtArgVal)) *dst = *(XtArgVal*)src;
    else memcpy((char*)dst, (char*)src, (size_t)size);
  }
  else {
    /* proper GetValues semantics: argval is pointer to destination */
    if	(size == sizeof(long))	   *((long*)*dst) = *(long*)src;
#ifdef FIX_1152
    else if (size == sizeof(int))	*((int*)*dst) = *(int*)src;
#endif
    else if (size == sizeof(short))    *((short*)*dst) = *(short*)src;
    else if (size == sizeof(char))	   *((char*)*dst) = *(char*)src;
    else if (size == sizeof(XtPointer)) *((XtPointer*)*dst) = *(XtPointer*)src;
    else if (size == sizeof(char*))    *((char**)*dst) = *(char**)src;
    else if (size == sizeof(XtArgVal)) *((XtArgVal*)*dst)= *(XtArgVal*)src;
    else memcpy((char *)*dst, (char *)src, (size_t)size);
  }
} /* CopyToArg */

/* Copies renditions matching tags to a new table. */
/* If all renditions copied then duplicate rendertable, duplicate */
/* renditions.  Otherwise, mutate rendertable, duplicate renditions. */
XmRenderTable
XmRenderTableCopy(XmRenderTable table, XmStringTag *tags, int tag_count)
{
  XmRenderTable result = NULL;
  _XmRenderTable body;
  int index, count;
  Cardinal capacity;
#if defined(__GNUC__) || defined(__clang__)
  __attribute__((__unused__))
#endif
  XtAppContext app = NULL;
  if (!table) return NULL;
#ifdef XTHREADS
  if (_XmRTDisplay(table)) app = XtDisplayToApplicationContext(_XmRTDisplay(table));
  if (app) _XmAppLock(app);
  else _XmProcessLock();
#endif
  if (!tags && _XmRTRefcountInc(table) != 0) {
    /* The shared body owns its entry handles once, independent of how many
     * public table handles point at it. */
    result = GetHandle(_XmRenderTable);
    if (result == NULL) {
      _XmRTRefcountDec(table);
      goto unlock_return;
    }
    SetPtr(result, GetPtr(table));
  } else {
    if (!tags) _XmRTRefcountDec(table); /* Undo overflow before detaching. */
    capacity = tags ? (tag_count > 0 ? tag_count : 0) : _XmRTCount(table);
    if (capacity > USHRT_MAX)
      goto unlock_return;
    if ((capacity > RENDITIONS_IN_STRUCT) &&
        (
#if SIZE_MAX <= UINT_MAX
         (size_t)(capacity - RENDITIONS_IN_STRUCT) >
         (SIZE_MAX - sizeof(_XmRenderTableRec)) / sizeof(XmRendition) ||
#endif
         sizeof(_XmRenderTableRec) +
         (size_t)(capacity - RENDITIONS_IN_STRUCT) * sizeof(XmRendition) >
         UINT_MAX))
      goto unlock_return;
    body = (_XmRenderTable)XtMalloc(sizeof(_XmRenderTableRec) +
        sizeof(XmRendition) * (capacity > RENDITIONS_IN_STRUCT
            ? capacity - RENDITIONS_IN_STRUCT : 0));
    if (body == NULL)
      goto unlock_return;
    result = GetHandle(_XmRenderTable);
    if (result == NULL) {
      XtFree((char *)body);
      goto unlock_return;
    }
    SetPtr(result, body);
    _XmRTRefcount(result) = 1;
    _XmRTDisplay(result) = _XmRTDisplay(table);
    count = 0;
    if (tags) {
      for (index = 0; index < tag_count; ++index) {
        XmRendition match = _XmRenderTableFindRendition(table, tags[index],
                                                         FALSE, FALSE, FALSE,
                                                         NULL);
        if (match) {
          match = CopyRendition(match);
          if (match == NULL)
            goto copy_failed;
          _XmRTRenditions(result)[count++] = match;
        }
      }
    } else {
      for (index = 0; index < _XmRTCount(table); ++index) {
        XmRendition match = CopyRendition(_XmRTRenditions(table)[index]);
        if (match == NULL)
          goto copy_failed;
        _XmRTRenditions(result)[count++] = match;
      }
    }
    _XmRTCount(result) = count;
  }
  goto unlock_return;

copy_failed:
  while (count > 0) {
    --count;
    FreeRendition(_XmRTRenditions(result)[count]);
    FreeHandle(_XmRTRenditions(result)[count]);
  }
  XtFree((char *)GetPtr(result));
  FreeHandle(result);
  result = NULL;

unlock_return:
#ifdef XTHREADS
  if (app) _XmAppUnlock(app);
  else _XmProcessUnlock();
#endif
  return result;
}

Boolean
_XmRenderTableHasXft(XmRenderTable table)
{
#ifdef USE_XFT
  unsigned short index;
  if (table == NULL)
    return False;
  for (index = 0; index < _XmRTCount(table); ++index) {
    XmRendition rend = _XmRTRenditions(table)[index];
    if (rend != NULL && _XmRendFontType(rend) == XmFONT_IS_XFT)
      return True;
  }
#else
  (void)table;
#endif
  return False;
}

Boolean
_XmRenderTableNeedsXftDpi(XmRenderTable table, double dpi)
{
#ifdef USE_XFT
  unsigned short index;
  if (table == NULL || !isfinite(dpi) || dpi <= 0.0)
    return False;
  for (index = 0; index < _XmRTCount(table); ++index) {
    XmRendition rend = _XmRTRenditions(table)[index];
    double cur_dpi;
    if (rend == NULL || _XmRendFontType(rend) != XmFONT_IS_XFT)
      continue;
    if (!NameIsString(_XmRendFontName(rend)))
      continue;
    if (_XmRendPixelSize(rend) != 0 && _XmRendFontSize(rend) == 0)
      continue;
    cur_dpi = _XmRendXftDpi(rend);
    if (!(cur_dpi > 0.0 && isfinite(cur_dpi))) {
      double pat_dpi = 0.0;
      if (_XmRendPattern(rend) != NULL &&
          FcPatternGetDouble(_XmRendPattern(rend), FC_DPI, 0, &pat_dpi) == FcResultMatch &&
          isfinite(pat_dpi) && pat_dpi > 0.0)
        cur_dpi = pat_dpi;
      else
        cur_dpi = 96.0;
    }
    if (fabs(cur_dpi - dpi) > 0.01)
      return True;
  }
#else
  (void)table;
  (void)dpi;
#endif
  return False;
}

XmRenderTable
_XmRenderTableCloneForDpi(XmRenderTable table, Display *display, double dpi)
{
  XmRenderTable result = NULL;
  _XmRenderTable body;
  unsigned short index, count = 0;
  Cardinal capacity;
  Display *effective_display;
#if defined(__GNUC__) || defined(__clang__)
  __attribute__((__unused__))
#endif
  XtAppContext app = NULL;

  if (table == NULL || !isfinite(dpi) || dpi <= 0.0)
    return NULL;
  effective_display = display != NULL ? display : _XmRTDisplay(table);
#ifdef XTHREADS
  if (effective_display != NULL)
    app = XtDisplayToApplicationContext(effective_display);
  if (app) _XmAppLock(app);
  else _XmProcessLock();
#endif
  capacity = _XmRTCount(table);
  if (capacity > USHRT_MAX)
    goto clone_unlock;
  if ((capacity > RENDITIONS_IN_STRUCT) &&
      (
#if SIZE_MAX <= UINT_MAX
       (size_t)(capacity - RENDITIONS_IN_STRUCT) >
       (SIZE_MAX - sizeof(_XmRenderTableRec)) / sizeof(XmRendition) ||
#endif
       sizeof(_XmRenderTableRec) +
       (size_t)(capacity - RENDITIONS_IN_STRUCT) * sizeof(XmRendition) >
       UINT_MAX))
    goto clone_unlock;
  body = (_XmRenderTable)XtMalloc(sizeof(_XmRenderTableRec) +
      sizeof(XmRendition) * (capacity > RENDITIONS_IN_STRUCT
          ? capacity - RENDITIONS_IN_STRUCT : 0));
  if (body == NULL)
    goto clone_unlock;
  bzero((char *)body, sizeof(_XmRenderTableRec));
  result = GetHandle(_XmRenderTable);
  if (result == NULL) {
    XtFree((char *)body);
    goto clone_unlock;
  }
  SetPtr(result, body);
  _XmRTRefcount(result) = 1;
  _XmRTMark(result) = 0;
  _XmRTDisplay(result) = effective_display;

  for (index = 0; index < _XmRTCount(table); ++index) {
    XmRendition src = _XmRTRenditions(table)[index];
    XmRendition entry = NULL;
    if (src == NULL) {
      _XmRTRenditions(result)[count++] = NULL;
      continue;
    }
#ifdef USE_XFT
    if (_XmRendFontType(src) == XmFONT_IS_XFT &&
        NameIsString(_XmRendFontName(src)) &&
        !(_XmRendPixelSize(src) != 0 && _XmRendFontSize(src) == 0)) {
      Display *dpy = effective_display != NULL ? effective_display : _XmRendDisplay(src);
      entry = CloneRendition(src);
      if (entry == NULL)
        goto clone_failed;
      if (_XmRendOwnsXftFont(entry) && _XmRendXftFont(entry) != NULL) {
        XftFontClose(_XmRendDisplay(entry), _XmRendXftFont(entry));
      }
      _XmRendXftFont(entry) = NULL;
      _XmRendOwnsXftFont(entry) = False;
      if (_XmRendPattern(entry) != NULL) {
        FcPatternDestroy(_XmRendPattern(entry));
        _XmRendPattern(entry) = NULL;
      }
      _XmRendDisplay(entry) = dpy;
      _XmRendXftDpi(entry) = dpi;
      if (_XmRendLoadModel(entry) != XmLOAD_DEFERRED) {
        if (dpy == NULL) {
          FreeRendition(entry);
          FreeHandle(entry);
          goto clone_failed;
        }
        ValidateAndLoadFont(entry, dpy);
        if (_XmRendXftFont(entry) == NULL) {
          FreeRendition(entry);
          FreeHandle(entry);
          goto clone_failed;
        }
      }
      _XmRTRenditions(result)[count++] = entry;
      continue;
    }
#endif
    entry = CopyRendition(src);
    if (entry == NULL)
      goto clone_failed;
    _XmRTRenditions(result)[count++] = entry;
  }
  _XmRTCount(result) = count;
  goto clone_unlock;

clone_failed:
  while (count > 0) {
    --count;
    if (_XmRTRenditions(result)[count] != NULL) {
      FreeRendition(_XmRTRenditions(result)[count]);
      FreeHandle(_XmRTRenditions(result)[count]);
    }
  }
  XtFree((char *)GetPtr(result));
  FreeHandle(result);
  result = NULL;

clone_unlock:
#ifdef XTHREADS
  if (app) _XmAppUnlock(app);
  else _XmProcessUnlock();
#endif
  return result;
}

/* One body owns each entry handle, while rendition bodies can be shared with
 * independently returned rendition handles or another table body's entries. */
static void
FreeTableBody(XmRenderTable table)
{
  int index;
  if (_XmRTRefcountDec(table) != 0) return;
  for (index = 0; index < _XmRTCount(table); ++index) {
    XmRendition entry = _XmRTRenditions(table)[index];
    if (entry) {
      FreeRendition(entry);
      FreeHandle(entry);
    }
  }
  XtFree((char *)GetPtr(table));
}

void
XmRenderTableFree(XmRenderTable table)
{
  if (!table) return;
  _XmProcessLock();
  FreeTableBody(table);
  FreeHandle(table);
  _XmProcessUnlock();
}

/* Get list of tags of all renditions in table. */
int
XmRenderTableGetTags(XmRenderTable table, 
		     XmStringTag **tag_list)
{
	XmStringTag *tags = NULL;
	Cardinal i, tag_count;
	int ret_val = 0;
#if defined(__GNUC__) || defined(__clang__)
  __attribute__((__unused__))
#endif
  XtAppContext          app = NULL;

	if (tag_list == NULL)
	  return(0);

	*tag_list = NULL;
	if (table == NULL)
	  return(0);

#ifdef XTHREADS
	if (_XmRTDisplay(table)) {
	  app = XtDisplayToApplicationContext(_XmRTDisplay(table));
	  _XmAppLock(app);
	} else {
	  _XmProcessLock();
	}
#endif
	tag_count = _XmRTCount(table);
	if (
#if SIZE_MAX <= UINT_MAX
	    (size_t)tag_count > SIZE_MAX / sizeof(*tags) ||
#endif
	    (size_t)tag_count > UINT_MAX / sizeof(*tags) ||
	    tag_count > INT_MAX)
	  goto done;

	if (tag_count != 0)
    {
	  tags = (XmStringTag *)XtMalloc((size_t)tag_count * sizeof(*tags));
	  if (tags == NULL)
	    goto done;

	  for (i = 0; i < tag_count; i++)
	    {
	      if (_XmRTRenditions(table)[i] == NULL ||
		  _XmRendTag(_XmRTRenditions(table)[i]) == NULL)
		{
		  while (i != 0)
		    XtFree(tags[--i]);
		  XtFree((char *)tags);
		  tags = NULL;
		  goto done;
		}
	      tags[i] = XtNewString(_XmRendTag(_XmRTRenditions(table)[i]));
	      if (tags[i] == NULL)
		{
		  while (i != 0)
		    XtFree(tags[--i]);
		  XtFree((char *)tags);
		  tags = NULL;
		  goto done;
		}
	    }
    }

  *tag_list = tags;
  ret_val = (int)tag_count;

done:
#ifdef XTHREADS
	if (app)
	  _XmAppUnlock(app);
	else
	  _XmProcessUnlock();
#endif
  return ret_val;
}

/* Returns copy of matching rendition. */
XmRendition
XmRenderTableGetRendition(XmRenderTable table,
			  XmStringTag tag)
{
  XmRendition ret_val;
#if defined(__GNUC__) || defined(__clang__)
  __attribute__((__unused__))
#endif
  XtAppContext app = NULL;

  if (table == NULL)
	return(NULL);

#ifdef XTHREADS
  if (_XmRTDisplay(table)) {
    app = XtDisplayToApplicationContext(_XmRTDisplay(table));
    _XmAppLock(app);
  }
  else {
    _XmProcessLock();
  }
#endif
  ret_val = CopyRendition(_XmRenderTableFindRendition(table, tag,
			FALSE, FALSE, FALSE, NULL));
#ifdef XTHREADS
  if (app)
    _XmAppUnlock(app);
  else
    _XmProcessUnlock();
#endif
  return ret_val;
}

/* Returns array of copies of matching renditions. */
XmRendition *
XmRenderTableGetRenditions(XmRenderTable table,
			   char **tags,
			   Cardinal tag_count)
{
  XmRendition	rend, *rends;
  Cardinal	i, count;
  Boolean	copy_failed = False;
#if defined(__GNUC__) || defined(__clang__)
  __attribute__((__unused__))
#endif
  XtAppContext  app = NULL;

  rends = NULL;

  if ((table == NULL) || (tags == NULL) || (tag_count == 0))
      return(NULL);
 
#ifdef XTHREADS
  if (_XmRTDisplay(table))
  {
     app = XtDisplayToApplicationContext(_XmRTDisplay(table));
     _XmAppLock(app);
  }
  else
  {
     _XmProcessLock();
  }
#endif
	if (
#if SIZE_MAX <= UINT_MAX
	    (size_t)tag_count > SIZE_MAX / sizeof(*rends) ||
#endif
	    tag_count > UINT_MAX / sizeof(*rends))
	    goto unlock_return;

	rends = (XmRendition *)XtMalloc((size_t)tag_count * sizeof(*rends));
	if (rends == NULL)
	    goto unlock_return;
	memset(rends, 0, (size_t)tag_count * sizeof(*rends));
  
  count = 0;
  for (i = 0; i < tag_count; i++)
    {
      rend = _XmRenderTableFindRendition(table, tags[i],
					 FALSE, FALSE, FALSE, NULL);
      if (rend != NULL)
	{
	  rends[i] = CopyRendition(rend);
	  if (rends[i] == NULL)
	    {
	      copy_failed = True;
	      break;
	    }
	  count++;
	}
    }

	if (count == 0 || copy_failed)
	{
	    if (copy_failed)
	    {
		for (i = 0; i < tag_count; i++)
		    if (rends[i] != NULL)
			{
			    FreeRendition(rends[i]);
			    FreeHandle(rends[i]);
			}
	    }
	    XtFree((char *)rends);
	    rends = NULL;
	}

unlock_return:
#ifdef XTHREADS
  if (app) {
     _XmAppUnlock(app);
  }
  else {
     _XmProcessUnlock();
  }
#endif
  return(rends);
}

/* Wrapper for calling XtWarning functions. */
static void
RenditionWarning(char *tag,
		 char *type,
		 char *message,
     		 Display *dpy)
{
  char *params[1];
  Cardinal num_params = 1 ;
  Display *d;

  /* the MotifWarningHandler installed in VendorS.c knows about
     this convention */
  params[0] = XME_WARNING;

  if (dpy)
     d = dpy;
  else
     d = _XmGetDefaultDisplay();
  if (d)
    XtAppWarningMsg (XtDisplayToApplicationContext(d),
		     tag ? tag : "XmRendition", type, "XmRendition",
		     message, params, &num_params);
  else XtWarning(message);
}

/* Replace XmAS_IS and copy as necessary. */
static void
CleanupResources(XmRendition rend,
		 Boolean copy)
{
  if ((unsigned int)(unsigned long)_XmRendFont(rend) == XmAS_IS) 
    _XmRendFont(rend) = NULL;
  else if (_XmRendFontType(rend) == XmAS_IS)
    _XmRendFontType(rend) = XmFONT_IS_FONT;

#ifdef USE_XFT
  if ((unsigned int)(unsigned long)_XmRendXftFont(rend) == XmAS_IS)
    _XmRendXftFont(rend) = NULL;
  if (copy && _XmRendXftFont(rend) && !_XmRendOwnsXftFont(rend)) {
    _XmRendXftFont(rend) = XftFontCopy(_XmRendDisplay(rend), _XmRendXftFont(rend));
    _XmRendOwnsXftFont(rend) = True;
  }
#endif

  if ((_XmRendFontName(rend) == NULL) ||
      ((unsigned int)(unsigned long)_XmRendFontName(rend) == XmAS_IS) ||
      (strcmp(_XmRendFontName(rend), XmSXmAS_IS) == 0))
    _XmRendFontName(rend) = NULL;
  else if (copy)
    _XmRendFontName(rend) = XtNewString(_XmRendFontName(rend));
  
  if ((unsigned int)(unsigned long)_XmRendTabs(rend) == XmAS_IS)
    _XmRendTabs(rend) = NULL;
  else if (copy)
    _XmRendTabs(rend) = XmTabListCopy(_XmRendTabs(rend), 0, 0);
}


/* Emit warning and set default if tag is NULL. */
static void
ValidateTag(XmRendition rend,
	    XmStringTag dflt)
{
  if (_XmRendTag(rend) == NULL)
    {
      RenditionWarning(_XmRendTag(rend), "NO_NULL_TAG",
	NO_NULL_TAG_MSG, _XmRendDisplay(rend));
      _XmRendTag(rend) = _XmStringCacheTag(dflt, XmSTRING_TAG_STRLEN);
    }
}

/* Make sure all the font related resources make sense together and */
/* then load the font specified by fontName if necessary. */
static void
ValidateAndLoadFont(XmRendition rend, Display *display)
{
  XrmString 		locale;
  XtPointer 		font = NULL;
  XrmValue         	args[2];
  Cardinal         	num_args = 0;
  XrmValue         	fromVal;
  XrmValue         	toVal;
  Boolean		result = False;

  _XmRendDisplay(rend) = display;
  
  if (_XmRendLoadModel(rend) != XmLOAD_DEFERRED)
    {
      XmDisplay			dsp = NULL;
      XmDisplayCallbackStruct	cb;

      if ((_XmRendFont(rend) == NULL) &&
#ifdef USE_XFT
          (_XmRendXftFont (rend) == NULL) &&
#endif
	  (_XmRendFontName(rend) != NULL))
	{
	  if (_XmRendFontType(rend) != XmAS_IS)
	    {
	      if (display == NULL)
		{
		  RenditionWarning(_XmRendTag(rend), "NULL_DISPLAY",
				   NULL_DISPLAY_MSG, NULL);
		  return;
		}
	      
	      args[0].addr = (XPointer) &display;
	      args[0].size = sizeof(Display*);
	      num_args++;

	      fromVal.addr = _XmRendFontName(rend);
	      fromVal.size = strlen(_XmRendFontName(rend));

	      toVal.addr = (XPointer) &font;
	      toVal.size = sizeof (XtPointer);

	      switch (_XmRendFontType(rend))
		{
		case XmFONT_IS_FONT:
		  result = 
		    XtCallConverter(display, XtCvtStringToFontStruct,
				    args, num_args, &fromVal, &toVal, NULL);
		  break;
		case XmFONT_IS_FONTSET:
		  locale = 
		    XrmQuarkToString(XrmStringToQuark(setlocale(LC_ALL, NULL)));
		  args[1].addr = (XPointer) &locale;
		  args[1].size = sizeof(XrmString);
		  num_args++;

		  result = XtCallConverter (display, XtCvtStringToFontSet, args,
					    num_args, &fromVal, &toVal, NULL);
		  break;
#ifdef USE_XFT
		case XmFONT_IS_XFT:
		  {
		    FcResult res;
		    FcPattern *p;
		    
                    if (_XmRendPattern(rend)) FcPatternDestroy(_XmRendPattern(rend));
		    _XmRendPattern(rend) = FcPatternCreate();
                    if (!_XmRendPattern(rend)) break;
		    if (_XmRendFontName(rend))
		      FcPatternAddString(_XmRendPattern(rend), FC_FAMILY,
		                         (XftChar8 *)_XmRendFontName(rend));
		    if (_XmRendFontFoundry(rend))
		      FcPatternAddString(_XmRendPattern(rend), FC_FOUNDRY,
		                         (XftChar8 *)_XmRendFontFoundry(rend));
		    if (_XmRendFontEncoding(rend))
		      FcPatternAddString(_XmRendPattern(rend), XFT_ENCODING,
		                         (XftChar8 *)_XmRendFontEncoding(rend));
		    if (_XmRendFontStyle(rend))
		      FcPatternAddString(_XmRendPattern(rend), FC_STYLE,
		                         (XftChar8 *)_XmRendFontStyle(rend));
		    if (_XmRendFontSize(rend))
		      FcPatternAddInteger(_XmRendPattern(rend), FC_SIZE,
		                         _XmRendFontSize(rend));
		    if (_XmRendPixelSize(rend))
		      FcPatternAddInteger(_XmRendPattern(rend), FC_PIXEL_SIZE,
		                         _XmRendPixelSize(rend));
		    if (_XmRendFontSlant(rend))
		      FcPatternAddInteger(_XmRendPattern(rend), FC_SLANT,
		                         _XmRendFontSlant(rend));
		    if (_XmRendFontWeight(rend))
		      FcPatternAddInteger(_XmRendPattern(rend), FC_WEIGHT,
		                         _XmRendFontWeight(rend));
		    if (_XmRendFontSpacing(rend))
		      FcPatternAddInteger(_XmRendPattern(rend), FC_SPACING,
		                         _XmRendFontSpacing(rend));
		    {
		      double dpi = _XmRendXftDpi(rend);
		      if (!(dpi > 0.0 && isfinite(dpi))) {
		        double scale = 1.0;
		        if (display != NULL && _XmGetDpiScale(display, &scale) &&
		            isfinite(scale) && scale > 0.0)
		          dpi = 96.0 * scale;
		        else
		          dpi = 96.0;
		      }
		      FcPatternAddDouble(_XmRendPattern(rend), FC_DPI, dpi);
		      _XmRendXftDpi(rend) = dpi;
		    }
                    /* Xft already shares fonts through display-owned references.
                     * A process-global rendition cache would pin each record
                     * forever and could reuse a font on a different Display. */
                    p = XftFontMatch(display, DefaultScreen(display),
                                     _XmRendPattern(rend), &res);
                    if (p) {
                      _XmRendXftFont(rend) = XftFontOpenPattern(display, p);
                      _XmRendOwnsXftFont(rend) = _XmRendXftFont(rend) != NULL;
                      if (!_XmRendXftFont(rend)) FcPatternDestroy(p);
                    }
		  }
		  result = _XmRendXftFont(rend) != NULL;
		  break;
#endif
		default:
		  RenditionWarning(_XmRendTag(rend), "INVALID_TYPE",
				   INVALID_TYPE_MSG,
				   _XmRendDisplay(rend));
		  break;
		}

	      /* NoFontCallback. */
	      if (!result)
		{
		  if (display != NULL) 
		    {
		      dsp = (XmDisplay) XmGetXmDisplay(display);
		      cb.reason = XmCR_NO_FONT;
		      cb.event = NULL;
		      cb.rendition = rend;
		      cb.font_name = _XmRendFontName(rend);
      
		      /* We must know for sure whether there are any */
		      /* callbacks, so we have to use XtHasCallbacks. */
		      if (XtHasCallbacks((Widget)dsp, XmNnoFontCallback) ==
			  XtCallbackHasSome)
			{
			  XtCallCallbackList((Widget)dsp,
					     dsp->display.noFontCallback, 
					     &cb);
			  return;
			}
		    }
	  
		  RenditionWarning(_XmRendTag(rend), "CONVERSION_FAILED",
				   CONVERSION_FAILED_MSG,
				   _XmRendDisplay(rend));
		}
	      else
		{
#ifdef USE_XFT
		  if (_XmRendFontType(rend) != XmFONT_IS_XFT)
#endif
		    _XmRendFont(rend) = font;
		}
	    }
	  else
	    {
	      RenditionWarning(_XmRendTag(rend), "NULL_FONT_TYPE",
			       NULL_FONT_TYPE_MSG,
				_XmRendDisplay(rend));
	    }
	}
      else if ((_XmRendLoadModel(rend) == XmLOAD_IMMEDIATE) &&
	       (_XmRendFont(rend) == NULL) &&
#ifdef USE_XFT
	       (_XmRendXftFont (rend) == NULL) &&
#endif
	       (_XmRendFontName(rend) == NULL))
	{
	  RenditionWarning(_XmRendTag(rend), "NULL_LOAD_IMMEDIATE",
			   NULL_LOAD_IMMEDIATE_MSG,
			   _XmRendDisplay(rend));
	}
    }
}

/* Create new rendition. */
XmRendition
XmRenditionCreate(Widget widget,
		  XmStringTag tag,
		  ArgList arglist,
		  Cardinal argcount)
{
  XmRendition  ret_val;
  XtAppContext app=NULL;

  /* If cannot applock, assume its an internal call (from
   *	fontlist code, etc.) and already process locked.
   */
  if (widget)
	app = XtWidgetToApplicationContext(widget);
  if (app) {
	_XmAppLock(app);
  }
  else {
	_XmProcessLock();
  }
  ret_val = _XmRenditionCreate(NULL, widget, XmS, XmCRenderTable,
			    tag, arglist, argcount, NULL);
  if (app) {
	_XmAppUnlock(app);
  }
  else {
	_XmProcessUnlock();
  }

  return ret_val;
}

/* Internal function.  Called from XmRenditionCreate, resource */
/* converter, and Mrm create function. */
XmRendition
_XmRenditionCreate(Display *display,
		   Widget widget,
		   String resname,
		   String resclass,
		   XmStringTag tag,
		   ArgList arglist,
		   Cardinal argcount,
		   Boolean *in_db)
{
  XmRendition	rend;
  _XmRendition	rend_int;
  Boolean 	result;
  
  if ((display == NULL) && (widget != NULL))
    display = XtDisplayOfObject(widget);

 if ((tag != NULL) &&
     (tag != XmFONTLIST_DEFAULT_TAG) &&
     (strcmp(tag, XmSTRING_DEFAULT_CHARSET) == 0))
   tag = _XmStringGetCurrentCharset();

  /* Allocate rendition. */
  rend_int = (_XmRendition)XtMalloc(sizeof(_XmRenditionRec));
  if (rend_int == NULL)
    return(NULL);
  bzero((char*)rend_int, sizeof(_XmRenditionRec));
  rend = GetHandle(_XmRendition);
  if (rend == NULL) {
    XtFree((char *)rend_int);
    return(NULL);
  }
  SetPtr(rend, rend_int);
  
  _XmRendRefcount(rend) = 1;
  
  /* For now, FontOnly renditions aren't implemented. */
  _XmRendFontOnly(rend) = FALSE;

  /* X resource DB query */
  result =
    GetResources(rend, display, widget, resname, resclass, tag,
		 arglist, argcount);
  
  if (in_db != NULL) *in_db = result;
  
  if (tag == NULL)
    {
      if (result == FALSE)
	{
	  XtFree((char *)rend_int);
	  FreeHandle(rend);
	  return(NULL);
	}
      else tag = _MOTIF_DEFAULT_LOCALE;
    }
  
  _XmRendTag(rend) = _XmStringCacheTag(tag, XmSTRING_TAG_STRLEN);
  
  /* Cleanup and validate resources. */

  _XmRendDisplay(rend) = display;
  CleanupResources(rend, TRUE);

  ValidateTag(rend, XmS);

#ifdef USE_XFT
  {
    double scale = 0.0;
    if (widget != NULL && _XmGetWidgetDpiScale(widget, &scale) &&
        isfinite(scale) && scale > 0.0)
      _XmRendXftDpi(rend) = 96.0 * scale;
    else if (display != NULL && _XmGetDpiScale(display, &scale) &&
             isfinite(scale) && scale > 0.0)
      _XmRendXftDpi(rend) = 96.0 * scale;
  }
#endif

  ValidateAndLoadFont(rend, display);

  return(rend);
}

/* Mrm create function for rendertables. */
/*ARGSUSED*/
Widget
_XmCreateRenderTable(Widget parent,
		     String name, /* unused */
		     ArgList arglist, /* unused */
		     Cardinal argcount)	/* unused */
{
  XmRenderTable 	newtable;
  _XmRenderTable	table;

  if (parent == NULL)
    return((Widget)NULL);
  
  /* Malloc new table */
  table = (_XmRenderTable)XtMalloc(sizeof(_XmRenderTableRec));
  if (table == NULL)
    return((Widget)NULL);
  newtable = GetHandle(_XmRenderTable);
  if (newtable == NULL) {
    XtFree((char *)table);
    return((Widget)NULL);
  }
  SetPtr(newtable, table);
  _XmRTCount(newtable) = 0;
  _XmRTRefcount(newtable) = 1;
  _XmRTDisplay(newtable) = XtDisplay(parent);
  
  return((Widget)newtable);
}

/* Mrm create function for renditions. */
Widget
_XmCreateRendition(Widget parent,
		   String name,
		   ArgList arglist,
		   Cardinal argcount)
{
  XmRenderTable		rt = (XmRenderTable)parent;
  _XmRenderTable	table;
  XmRendition		rend, copy;
  size_t		required_count;

  if (rt == NULL || GetPtr(rt) == NULL)
    return((Widget)NULL);
  
  table = GetPtr(rt);
  
  rend = _XmRenditionCreate(_XmRTDisplay(rt), NULL, XmS, XmCRenderTable,
			    name, arglist, argcount, NULL);
  if (rend == NULL)
    return((Widget)NULL);

  required_count = (size_t)_XmRTCount(rt) + 1;
  if (required_count > USHRT_MAX ||
      ((required_count > RENDITIONS_IN_STRUCT) &&
       (required_count - RENDITIONS_IN_STRUCT >
        (SIZE_MAX - sizeof(_XmRenderTableRec)) / sizeof(XmRendition)))) {
    FreeRendition(rend);
    FreeHandle(rend);
    return((Widget)NULL);
  }
  
  /* Ignore repeats */
  if (_XmRenderTableFindRendition(rt, _XmRendTag(rend),
				  TRUE, FALSE, FALSE, NULL) 
      != NULL)
    {
      FreeRendition(rend);
      FreeHandle(rend);
      return((Widget)NULL);
    }
  
  table = (_XmRenderTable)
    XtRealloc((char *)table,
	      sizeof(_XmRenderTableRec) +
	      (sizeof(XmRendition) *
	       ((_XmRTCount(rt) + 1) - RENDITIONS_IN_STRUCT)));
  if (table == NULL) {
    FreeRendition(rend);
    FreeHandle(rend);
    return((Widget)NULL);
  }
  SetPtr(rt, table);

  /* Copy new rendition. */
  copy = CopyRendition(rend);
  if (copy == NULL) {
    FreeRendition(rend);
    FreeHandle(rend);
    return((Widget)NULL);
  }
  _XmRTRenditions(rt)[_XmRTCount(rt)] = copy;
  _XmRTCount(rt)++;

  return((Widget)rend);
}

/* Free data structure and any copied values. */
/* TRUE return -> freed.  FALSE -> just decremented. */
static Boolean
FreeRendition(XmRendition rendition)
{
  if (rendition == NULL) return(FALSE);
  
  if (_XmRendRefcountDec(rendition) == 0)
    {
      /* CR 7890 - the fontName might be XmAS_IS here */
      if (NameIsString(_XmRendFontName(rendition)))
	XtFree(_XmRendFontName(rendition));
      if (ListIsList(_XmRendTabs(rendition)))
	XmTabListFree(_XmRendTabs(rendition));
      if (_XmRendTagCount(rendition) != 0)
	XtFree((char *)_XmRendTags(rendition));
#ifdef USE_XFT
      if (_XmRendOwnsXftFont(rendition) && _XmRendXftFont(rendition))
        {
          XftFontClose(_XmRendDisplay(rendition),
              _XmRendXftFont(rendition));
          _XmRendXftFont(rendition) = NULL;
        }
      if (_XmRendPattern(rendition))
        {
          FcPatternDestroy(_XmRendPattern(rendition));
          _XmRendPattern(rendition) = NULL;
        }
#endif
  
      XtFree((char *)GetPtr(rendition));
      return(TRUE);
    }
  return(FALSE);
}

void
XmRenditionFree(XmRendition rendition)
{
  if (rendition == NULL) return;

  _XmProcessLock();
  FreeRendition(rendition);
  FreeHandle(rendition);
  _XmProcessUnlock();
}

/* Get resource values from rendition. */
void
XmRenditionRetrieve(XmRendition rendition,
		    ArgList arglist,
		    Cardinal argcount)
{
  int			i, j;
  Arg			*arg;
  XtResource		*res;
  char			*as_is = (char *)XmAS_IS;
  
  if (rendition == NULL) return;

  _XmProcessLock();
  /* Get resources */
  for (i = 0; (Cardinal)i < argcount; i++)
    {
      arg = &(arglist[i]);
      
      for (j = 0; (Cardinal)j < _XmNumRenditionResources; j++)
	{
	  res = &(_XmRenditionResources[j]);

	  if (strcmp(res->resource_name, arg->name) == 0)
	    {
	      /* CR 7890: Font hook - if there's a fontName but the 
	      ** font hasn't been fetched yet, now's a good time to 
	      ** get it - if the caller wants to use the font to, say, 
	      ** compute font metrics for layout (as CSText does), it won't
	      ** like to get NULL back
	      */
	      if (strcmp(res->resource_name, XmNfont) == 0)
		{
		  if ((_XmRendFont(rendition) == NULL) &&
#ifdef USE_XFT
		      (_XmRendXftFont (rendition) == NULL) &&
#endif
		      (_XmRendFontName(rendition) != NULL))
		    {
		      if (_XmRendLoadModel(rendition) == XmLOAD_DEFERRED)
			_XmRendLoadModel(rendition) = XmLOAD_IMMEDIATE;
		      ValidateAndLoadFont(rendition, _XmRendDisplay(rendition));
		    }
		  if (_XmRendFont (rendition) == NULL
#ifdef USE_XFT
		      && _XmRendXftFont (rendition) == NULL
#endif
		     )
		    CopyToArg((char*)&as_is, &(arg->value), sizeof(char*));
		  else CopyToArg(((char *)GetPtr(rendition) + 
				  res->resource_offset),
				 &(arg->value),
				 res->resource_size);
		}
	      else if (((strcmp(res->resource_name, XmNfontName) == 0) &&
		       (_XmRendFontName(rendition) == NULL)) ||
		       ((strcmp(res->resource_name, XmNtabList) == 0) &&
		       (_XmRendTabs(rendition) == NULL)))
		CopyToArg((char*)&as_is, &(arg->value), sizeof(char*));
	      else CopyToArg(((char *)GetPtr(rendition) + res->resource_offset),
			     &(arg->value),
			     res->resource_size);
	      break;
	    }
	}
    }
    _XmProcessUnlock();
}

/* Set resources in rendition. */
/* Renew rendition if necessary, then update resources. */
void
XmRenditionUpdate(XmRendition rendition,
		  ArgList arglist,
		  Cardinal argcount)
{
  XmStringTag	oldtag;
  char		*oldname;
  XtPointer	oldfont;
  XmTabList	oldtabs;
#ifdef USE_XFT
  XftFont *old_xft;
  Boolean old_xft_owned, xft_config_changed = False, explicit_xft = False;
  Boolean explicit_core_font = False;
#endif
  int		i, j;
  XtResource	*res;
  Arg		*arg;
  Display	*display = _XmGetDefaultDisplay();
  Boolean	can_free;
#if defined(__GNUC__) || defined(__clang__)
  __attribute__((__unused__))
#endif
  XtAppContext	app = NULL;
  
  if (rendition == NULL) return;
  
#ifdef XTHREADS
  if (_XmRendDisplay(rendition))
  {
     app = XtDisplayToApplicationContext(_XmRendDisplay(rendition));
     _XmAppLock(app);
  }
#endif
  if (_XmRendDisplay(rendition)) display = _XmRendDisplay(rendition);
  /* Save old values to check for dependencies and free memory. */
  oldtag = _XmRendTag(rendition);
  oldname = _XmRendFontName(rendition);
  oldfont = _XmRendFont(rendition);
  oldtabs = _XmRendTabs(rendition);
  can_free = TRUE;
  
  /* New memory if needed. */
  if (_XmRendRefcount(rendition) > 1)
    {
      _XmRendRefcountDec(rendition);
      if (RenewRendition(rendition) == NULL)
	{
	  /* Keep the shared body attached to this handle when copy-on-write
	   * cannot allocate a private rendition. */
	  _XmRendRefcountInc(rendition);
	  goto update_done;
	}
      can_free = FALSE;
    }
      
#ifdef USE_XFT
  old_xft = _XmRendXftFont(rendition);
  old_xft_owned = _XmRendOwnsXftFont(rendition);
#endif
  for (i = 0; (Cardinal)i < argcount; i++)
    {
      arg = &(arglist[i]);
      
      for (j = 0; (Cardinal)j < _XmNumRenditionResources; j++)
	{
	  res = &(_XmRenditionResources[j]);

	  if (strcmp(res->resource_name, arg->name) == 0)
	    {
#ifdef USE_XFT
              if (!strcmp(arg->name, XmNxftFont)) explicit_xft = True;
              if (!strcmp(arg->name, XmNfont)) explicit_core_font = True;
              if (!strcmp(arg->name, XmNfontName) ||
                  !strcmp(arg->name, XmNfontType) ||
                  !strcmp(arg->name, XmNfontStyle) ||
                  !strcmp(arg->name, XmNfontFoundry) ||
                  !strcmp(arg->name, XmNfontEncoding) ||
                  !strcmp(arg->name, XmNfontSize))
                xft_config_changed = True;
#endif
	      CopyFromArg((arg->value),
			  ((char *)GetPtr(rendition) + res->resource_offset),
			  res->resource_size);
	      break;
	    }
	}
    }
  
#ifdef USE_XFT
  /* Core fonts are converter-owned, but a stale pointer must not prevent a
   * newly selected Xft font (or another core font) from being loaded. */
  if ((xft_config_changed || explicit_xft) && !explicit_core_font)
    _XmRendFont(rendition) = NULL;
  if (xft_config_changed && !explicit_xft) {
    _XmRendXftFont(rendition) = NULL;
    _XmRendOwnsXftFont(rendition) = False;
    if (old_xft_owned && old_xft)
      XftFontClose(_XmRendDisplay(rendition), old_xft);
    if (_XmRendPattern(rendition)) {
      FcPatternDestroy(_XmRendPattern(rendition));
      _XmRendPattern(rendition) = NULL;
    }
  } else if (_XmRendXftFont(rendition) != old_xft) {
    XftFont *replacement = _XmRendXftFont(rendition);
    if ((unsigned long)replacement == XmAS_IS) replacement = NULL;
    _XmRendXftFont(rendition) = replacement
        ? XftFontCopy(_XmRendDisplay(rendition), replacement) : NULL;
    _XmRendOwnsXftFont(rendition) = replacement != NULL;
    if (old_xft_owned && old_xft)
      XftFontClose(_XmRendDisplay(rendition), old_xft);
    if (_XmRendPattern(rendition)) {
      FcPatternDestroy(_XmRendPattern(rendition));
      _XmRendPattern(rendition) = NULL;
    }
  }
#endif
  CopyInto(rendition, rendition);

  /** Validate resources **/

  /* CR 7890 - handle cases of fontName == NULL and fontName == XmAS_IS */

  /* If fontName changed but not font, NULL font so it's updated. 
   ** (first make sure we won't crash on the strcmp) */

  if (NameIsString(oldname) && NameIsString(_XmRendFontName(rendition)))    {
    if (strcmp(oldname, _XmRendFontName(rendition)) != 0)
      {
	if (oldfont == _XmRendFont(rendition))
	  _XmRendFont(rendition) = NULL;
      }
    if (can_free) XtFree(oldname);
  }
  /* Also handle the case where we started with a NULL fontName and
   ** had a real fontName specified */
  else if ((oldname == NULL) && NameIsString(_XmRendFontName(rendition)))
    {
      if (oldfont != NULL)
	_XmRendFont(rendition) = NULL;
    }

  if (_XmRendFont(rendition) == (XtPointer)XmAS_IS)
    _XmRendFont(rendition) = NULL;

  if ((oldtabs != _XmRendTabs(rendition)) && can_free) XmTabListFree(oldtabs);
  
  ValidateTag(rendition, oldtag);
  
  ValidateAndLoadFont(rendition, display);
update_done:
#ifdef XTHREADS
  if (app) {
     _XmAppUnlock(app);
  }
#endif
}

/*****************************************************************************/
/* XmRenderTableCvtToProp takes a rendertable and converts it to             */
/* an ascii string in the following format:				     */
/* tag : char*								     */
/* font : either fontid (integer) or [ fontid, fontid ... fontid ] or -1     */
/* tablist : [ tab1, ... tabn ] or -1					     */
/* background : pixel or -1						     */
/* foreground : pixel or -1						     */
/* underlineType : integer (from enum in Xm.h ) or -1			     */
/* strikethruType : integer (from enum in Xm.h ) or -1			     */
/* 									     */
/* example:								     */
/* "tag, font, tablist, background, foreground, underlineType, 		     */
/*  strikethruType\n							     */
/* bold, 10000031, -1, -1, -1, -1, -1\n					     */
/* underline, 10000029, -1, -1, -1, -1, -1\n				     */
/* default, 10000029, [ 1.234 1 0 0, 2.43 2 0 2], 1, 2, 0, 0\n		     */
/* japanese, [10000029, 10000030], -1, -1, -1, -1, -1"			     */
/* 									     */
/* The first line gives a complete list of the attributes by name.	     */
/* on the destination side,  attributes which are not understood	     */
/* or are outdated can be ignored.  The conversion of each rendition	     */
/* passes a single "line" which contains the fields in order.		     */
/*****************************************************************************/

/* Note that this MUST be in the same order as the output conversion
   below!! */
static XmConst char *CVTproperties[] = {
  XmNtag,
  XmNfont,
  XmNtabList,
  XmNbackground,
  XmNforeground,
  XmNunderlineType,
  XmNstrikethruType,
  NULL,
  };

/* Use this macro to encapsulate the code that extends the output
   buffer as needed */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((__format__(__printf__, 3, 4)))
#endif
static Boolean
XmRenderFormat(char *buffer, size_t buffer_size, const char *format, ...)
{
  va_list ap;
  int length;

  va_start(ap, format);
  length = vsnprintf(buffer, buffer_size, format, ap);
  va_end(ap);
  return length >= 0 && (size_t)length < buffer_size;
}

#define CVTaddString(dest, src, srcsize) do {\
   size_t required = (size_t)chars_used + (size_t)(srcsize) + 1;\
   size_t new_size = (size_t)allocated_size;\
   char *new_buffer;\
   if (required < (size_t)chars_used) {\
     XtFree(buffer);\
     _XmAppUnlock(app);\
     return 0;\
   }\
   while (new_size < required) {\
     if (new_size > SIZE_MAX / 2) {\
       XtFree(buffer);\
       _XmAppUnlock(app);\
       return 0;\
     }\
     new_size *= 2;\
   }\
   if (new_size > UINT_MAX) {\
     XtFree(buffer);\
     _XmAppUnlock(app);\
     return 0;\
   }\
   if (new_size != (size_t)allocated_size) {\
     new_buffer = (char *)XtRealloc(buffer, (Cardinal)new_size);\
     if (new_buffer == NULL) {\
       XtFree(buffer);\
       _XmAppUnlock(app);\
       return 0;\
     }\
     buffer = new_buffer;\
     allocated_size = new_size;\
   }\
   memcpy(buffer + chars_used, src, (size_t)(srcsize) + 1);\
   chars_used += (size_t)(srcsize);\
 } while (0)

/*ARGSUSED*/
unsigned int
XmRenderTableCvtToProp(Widget widget, /* unused */
		       XmRenderTable table,
		       char **prop_return)
{
  int i;
  size_t allocated_size = 256;
  size_t chars_used = 0, size;
  char *buffer;
  char *str;
  XmRendition rendition;

  if (widget == NULL || table == NULL || prop_return == NULL)
    return 0;
  *prop_return = NULL;

  _XmWidgetToAppContext(widget);

  _XmAppLock(app);
  buffer = XtMalloc(allocated_size);
  if (buffer == NULL) {
    _XmAppUnlock(app);
    return 0;
  }

  /* Build the property header in the checked output buffer.  Keeping it in
     a fixed shared array made future property additions a buffer-overflow
     hazard and forced unrelated conversions to share mutable state. */
  buffer[0] = '\0';
  for (i = 0; CVTproperties[i] != NULL; i++) {
    size = strlen(CVTproperties[i]);
    CVTaddString(buffer, CVTproperties[i], size);
    CVTaddString(buffer, ",", 1);
  }
  CVTaddString(buffer, "\n", 1);

  /* Now iterate over the list of renditions */
  for(i = 0; i < _XmRTCount(table); i++) {
    char temp[2048];

    rendition = _XmRTRenditions(table)[i];
    if (rendition == NULL || _XmRendTag(rendition) == NULL)
      {
        XtFree(buffer);
        _XmAppUnlock(app);
        return 0;
      }
    if (!XmRenderFormat(temp, sizeof(temp), "\"%s\", ",
                        _XmRendTag(rendition))) {
      XtFree(buffer);
      _XmAppUnlock(app);
      return 0;
    }
    size = strlen(temp);
    CVTaddString(buffer, temp, size);

    if (_XmRendFontType(rendition) == XmAS_IS)
      str = "-1, ";
    else {
      if (_XmRendFontName(rendition) == NULL) {
        XtFree(buffer);
        _XmAppUnlock(app);
        return 0;
      }
      if (!XmRenderFormat(temp, sizeof(temp), "%d \"%s\" %d,",
                          _XmRendFontType(rendition),
                          _XmRendFontName(rendition),
                          _XmRendLoadModel(rendition))) {
        XtFree(buffer);
        _XmAppUnlock(app);
        return 0;
      }
      str = temp;
    }
    size = strlen(str);
    CVTaddString(buffer, str, size);

    if ((unsigned int)(unsigned long)_XmRendTabs(rendition) == XmAS_IS ||
	_XmRendTabs(rendition) == NULL)
      str = "-1, ";
    else {
      _XmTab tab;
      _XmTabList tlist;
      int number;
      strcpy(temp, "[ ");
      tlist = (_XmTabList) _XmRendTabs(rendition);
      number = tlist -> count;
      tab = (_XmTab) tlist -> start;

      char temp2[2048];
      while(number > 0) {
        if (!XmRenderFormat(temp2, sizeof(temp2), "%s", temp) ||
            !XmRenderFormat(temp, sizeof(temp), "%s %f %d %d %d, ",
                            temp2, tab -> value, tab -> units,
                            tab -> alignment, tab -> offsetModel)) {
          XtFree(buffer);
          _XmAppUnlock(app);
          return 0;
        }
        tab = (_XmTab) tab -> next;
        number--;
      }
      if (!XmRenderFormat(temp2, sizeof(temp2), "%s", temp) ||
          !XmRenderFormat(temp, sizeof(temp), "%s ], ", temp2)) {
        XtFree(buffer);
        _XmAppUnlock(app);
        return 0;
      }
      str = temp;
    }
    size = strlen(str);
    CVTaddString(buffer, str, size);

    if (_XmRendBG(rendition) == XmAS_IS)
      str = "-1, ";
    else {
      if (!XmRenderFormat(temp, sizeof(temp), "%ld, ",
                          _XmRendBG(rendition))) {
        XtFree(buffer);
        _XmAppUnlock(app);
        return 0;
      }
      str = temp;
    }
    size = strlen(str);
    CVTaddString(buffer, str, size);

    if (_XmRendFG(rendition) == XmAS_IS)
      str = "-1, ";
    else {
      if (!XmRenderFormat(temp, sizeof(temp), "%ld, ",
                          _XmRendFG(rendition))) {
        XtFree(buffer);
        _XmAppUnlock(app);
        return 0;
      }
      str = temp;
    }
    size = strlen(str);
    CVTaddString(buffer, str, size);

    if (_XmRendUnderlineType(rendition) == XmAS_IS)
      str = "-1, ";
    else {
      if (!XmRenderFormat(temp, sizeof(temp), "%d, ",
                          _XmRendUnderlineType(rendition))) {
        XtFree(buffer);
        _XmAppUnlock(app);
        return 0;
      }
      str = temp;
    }
    size = strlen(str);
    CVTaddString(buffer, str, size);

    if (_XmRendStrikethruType(rendition) == XmAS_IS)
      str = "-1, ";
    else {
      if (!XmRenderFormat(temp, sizeof(temp), "%d, ",
                          _XmRendStrikethruType(rendition))) {
        XtFree(buffer);
        _XmAppUnlock(app);
        return 0;
      }
      str = temp;
    }
    size = strlen(str);
    CVTaddString(buffer, str, size);
    CVTaddString(buffer, "\n", 1);
  }

  /* Return the converted rendertable string */
  *prop_return = buffer;

  _XmAppUnlock(app);
  /* chars_used is always the size - the NULL terminator */
  if (chars_used >= UINT_MAX) {
    XtFree(buffer);
    *prop_return = NULL;
    return 0;
  }
  return((unsigned int)(chars_used + 1));
}

typedef enum {   T_NL, T_INT, T_FLOAT, T_SEP, 
		 T_OPEN, T_CLOSE, T_STR, T_EOF } TokenType;

typedef struct _TokenRec {
  TokenType	type;
  int		integer;
  float		real;
  char		*string;
} TokenRec, *Token;


static Token
ReadToken(char *string, int *position, Token reusetoken)
{
  Token new_token = reusetoken;
  int pos = *position;
  int count;

  /* Skip whitespace but not newlines */
  while (isspace((unsigned char)string[pos]) && ! (string[pos] == '\n'))
    {
      if (pos == INT_MAX)
	{
	  new_token -> type = T_EOF;
	  *position = pos;
	  return new_token;
	}
      pos++;
    }

  /* Select token type */
  switch(string[pos]) {
  case '\0':
    new_token -> type = T_EOF;
    break;
  case '\n': 
    new_token -> type = T_NL;
    if (pos == INT_MAX)
      {
	new_token -> type = T_EOF;
	*position = pos;
	return new_token;
      }
    pos++;
    break;
  case ',':
    new_token -> type = T_SEP;
    if (pos == INT_MAX)
      {
	new_token -> type = T_EOF;
	*position = pos;
	return new_token;
      }
    pos++;
    break;
  case '[':
    new_token -> type = T_OPEN;
    pos++;
    break;
  case ']':
    new_token -> type = T_CLOSE;
    pos++;
    break;
  case '"': /* String result */
    {
    Boolean closed;
    int end_offset;
    count = 1;
    while (1)
      {
	if (count > INT_MAX - pos)
	  {
	    new_token -> type = T_EOF;
	    *position = pos;
	    return new_token;
	  }
	if (string[pos + count] == '"' || string[pos + count] == '\0')
	  break;
	if (count == INT_MAX)
	  {
	    new_token -> type = T_EOF;
	    *position = pos;
	    return new_token;
	  }
	count++; /* Scan for end of string */
      }
    closed = (string[pos + count] == '"');
    end_offset = count;
    new_token -> type = T_STR;
    count -= 1;
    if (count > 0) {
      if ((size_t)count >= UINT_MAX) {
        new_token -> type = T_EOF;
        *position = pos;
        return new_token;
      }
      new_token -> string = (char*) XtMalloc((Cardinal)count + 1);
      if (new_token -> string == NULL) {
        new_token -> type = T_EOF;
        *position = pos;
        return new_token;
      }
      strncpy(new_token -> string, &string[pos + 1], count);
      new_token -> string[count] = 0; /* Null terminate */
    }
    else
      {
      new_token -> string = XtNewString("");
      if (new_token -> string == NULL) {
        new_token -> type = T_EOF;
        *position = pos;
        return new_token;
      }
      }
    if (end_offset > INT_MAX - pos ||
	(closed && end_offset == INT_MAX - pos))
      {
	new_token -> type = T_EOF;
	*position = pos;
	return new_token;
      }
    pos += closed ? end_offset + 1 : end_offset;
    break;
    }
  default:
    if (isalpha((unsigned char)string[pos])) /* String result */
      {
	int count;
	for(count = 0; ; )
	  {
	    if (count > INT_MAX - pos ||
		!isalpha((unsigned char)string[pos + count]))
	      break;
	    if (count == INT_MAX)
	      {
		new_token -> type = T_EOF;
		*position = pos;
		return new_token;
	      }
	    count++;
	  }
	  ;
	pos += count;
	new_token -> type = T_STR;
	if ((size_t)count >= UINT_MAX) {
	  new_token -> type = T_EOF;
	  *position = pos;
	  return new_token;
	}
	new_token -> string = (char *)XtMalloc((Cardinal)count + 1);
	if (new_token -> string == NULL) {
	  new_token -> type = T_EOF;
	  *position = pos;
	  return new_token;
	}
	memcpy(new_token -> string, string + pos - count, count);
	new_token -> string[count] = '\0';
      }
    else
      {
	/* start converting a float number.  If it is exactly integer
	   then we return an int,  otherwise return a float */
	double result;
	int intresult;
	char *newpos;
	errno = 0;
	result=strtod(&(string[pos]), &newpos);
	if (newpos == &string[pos]) {
	  new_token -> type = T_STR;
	  new_token -> string = (char *)XtMalloc(2);
	  if (new_token -> string == NULL) {
	    new_token -> type = T_EOF;
	    *position = pos;
	    return new_token;
	  }
	  new_token -> string[0] = string[pos++];
	  new_token -> string[1] = '\0';
	  break;
	}
	if (errno == ERANGE || !isfinite(result)) {
	  /* Do not publish underflowed, overflowed, NaN, or infinite values as
	     render-table floats.  Consume one character and lex the remainder. */
	  new_token -> type = T_STR;
	  new_token -> string = (char *)XtMalloc(2);
	  if (new_token -> string == NULL) {
	    new_token -> type = T_EOF;
	    *position = pos;
	    return new_token;
	  }
	  new_token -> string[0] = string[pos++];
	  new_token -> string[1] = '\0';
	  break;
	}
	pos = newpos - string;
	if (result >= (double)INT_MIN && result <= (double)INT_MAX &&
	    floor(result) == result) /* Integer result */
	  {
	    intresult = (int) result;
	    new_token -> type = T_INT;
	    new_token -> integer = intresult;
	  }
	else
	  {
	    new_token -> type = T_FLOAT;
	    new_token -> real = (float) result;
	  }
      }
  }

  *position = pos;
  return(new_token);
}

#ifdef	USE_XFT
static struct _XmXftDrawCacheStruct {
	Display	*display;
	Window	window;
	XftDraw	*draw;
} *_XmXftDrawCache = NULL;
static int _XmXftDrawCacheSize = 0;

#ifndef FIX_1444
static XErrorHandler           oldErrorHandler;
static int xft_error;

static int 
_XmXftErrorHandler(
        Display *display,
        XErrorEvent *error )
{
   (void) fprintf(stderr,
   "Ignoring Xlib error: error code %d request code %d\n",
   error->error_code,
   error->request_code) ;
   xft_error = BadWindow;

    /* No exit! - but keep lint happy */

    return 0 ;
}
#endif

XftDraw *
_XmXftDrawCreate(Display *display, Window window)
{
	XftDraw			*draw;
#ifndef FIX_1444
	XWindowAttributes	wa;
#endif
	int			i;

	if (display == NULL || window == None)
		return NULL;

	for (i=0; i<_XmXftDrawCacheSize; i++) {
		if (_XmXftDrawCache[i].display == display &&
		    _XmXftDrawCache[i].window == window) {
			return _XmXftDrawCache[i].draw;
		}
	}

#ifdef FIX_1444
	{
		Window root = None;
		int x, y;
		unsigned int width, height, border, depth;
		Bool geometry_ok;
		XVisualInfo vtemplate;
		XVisualInfo *visuals = NULL;
		int nvisuals = 0;
		int screen = DefaultScreen(display);
		int drawable_screen = screen;
		Visual *visual;
		Colormap colormap;

		/* XftDrawCreate() must use a visual compatible with the drawable.
		 * In particular, depth-one pixmaps are bitmap drawables even when
		 * XftDrawCreate(default visual, ...) appears to succeed lazily. */
		geometry_ok = XGetGeometry(display, window, &root, &x, &y, &width,
		                           &height, &border, &depth);
		if (geometry_ok) {
			for (drawable_screen = 0;
			     drawable_screen < ScreenCount(display);
			     ++drawable_screen)
				if (root == RootWindow(display, drawable_screen))
					break;
			if (drawable_screen >= ScreenCount(display))
				drawable_screen = screen;
		}
		visual = DefaultVisual(display, drawable_screen);
		colormap = DefaultColormap(display, drawable_screen);
		if (geometry_ok && depth == 1)
			draw = XftDrawCreateBitmap(display, window);
		else {
			/* This helper accepts both windows and pixmaps; root is not a
			 * reliable discriminator, so never issue a window-only query here. */
			if (geometry_ok && depth != (unsigned int)DefaultDepth(display, drawable_screen)) {
				vtemplate.depth = (int)depth;
				vtemplate.screen = drawable_screen;
				visuals = XGetVisualInfo(display,
				                         VisualScreenMask | VisualDepthMask,
				                         &vtemplate,
				                         &nvisuals);
				if (visuals != NULL && nvisuals > 0)
					visual = visuals[0].visual;
			}
			draw = XftDrawCreate(display, window, visual, colormap);
		}
		if (visuals != NULL)
			XFree((char *)visuals);
	}
#else
	oldErrorHandler = XSetErrorHandler (_XmXftErrorHandler);	
	xft_error = 0;
	XGetWindowAttributes(display, window, &wa);
	XSetErrorHandler(oldErrorHandler);
	if (xft_error != BadWindow) {
	    draw = XftDrawCreate(display, window,
	        DefaultVisual(display, DefaultScreen(display)),
	        DefaultColormap(display, DefaultScreen(display)));
	} else {
            draw = XftDrawCreateBitmap(display, window);
        }
#endif
	/* Failed Xft creation must not poison the cache with a null entry; a
	 * later call may succeed after the drawable or display state changes. */
	if (draw == NULL)
		return NULL;
	/* Store it in the cache. Look for an empty slot first */
	for (i=0; i<_XmXftDrawCacheSize; i++)
		if (_XmXftDrawCache[i].display == NULL) {
			_XmXftDrawCache[i].display = display;
			_XmXftDrawCache[i].draw = draw;
			_XmXftDrawCache[i].window = window;
			return draw;
		}
	i = _XmXftDrawCacheSize;	/* Next free index */
	{
	    int new_size;
	    struct _XmXftDrawCacheStruct *new_cache;
	    if (_XmXftDrawCacheSize > (INT_MAX - 8) / 2 ||
		(size_t)(_XmXftDrawCacheSize * 2 + 8) >
		SIZE_MAX / sizeof(*new_cache) ||
		(size_t)(_XmXftDrawCacheSize * 2 + 8) >
		UINT_MAX / sizeof(*new_cache)) {
		XftDrawDestroy(draw);
		return NULL;
	    }
	    new_size = _XmXftDrawCacheSize * 2 + 8;
	    new_cache = (struct _XmXftDrawCacheStruct *)XtRealloc(
		(char *)_XmXftDrawCache,
		(size_t)new_size * sizeof(*new_cache));
	    if (new_cache == NULL) {
		XftDrawDestroy(draw);
		return NULL;
	    }
	    _XmXftDrawCache = new_cache;
	    _XmXftDrawCacheSize = new_size;
	}
	memset(_XmXftDrawCache + i, 0, (_XmXftDrawCacheSize - i) * sizeof(*_XmXftDrawCache));

	_XmXftDrawCache[i].display = display;
	_XmXftDrawCache[i].draw = draw;
	_XmXftDrawCache[i].window = window;
	
	return draw;
}

void
_XmXftDrawDestroy(Display *display, Window window, XftDraw *draw)
{
    int i;
    (void)draw;

    for (i=0; i<_XmXftDrawCacheSize; i++)
	if (_XmXftDrawCache[i].display == display &&
	    _XmXftDrawCache[i].window == window) {
	        XftDraw *cached_draw = _XmXftDrawCache[i].draw;
	        _XmXftDrawCache[i].display = NULL;
	        _XmXftDrawCache[i].draw = NULL;
	        _XmXftDrawCache[i].window = None;
	        if (cached_draw != NULL)
	            XftDrawDestroy(cached_draw);
	        return;
        }
    XmeWarning(NULL, "_XmXftDrawDestroy() this should not happen\n");
}

void
_XmXftDrawEvict(Display *display, Window window)
{
    int i;

    for (i = 0; i < _XmXftDrawCacheSize; ++i)
	if (_XmXftDrawCache[i].display == display &&
	    _XmXftDrawCache[i].window == window) {
	    XftDraw *cached_draw = _XmXftDrawCache[i].draw;
	    _XmXftDrawCache[i].display = NULL;
	    _XmXftDrawCache[i].draw = NULL;
	    _XmXftDrawCache[i].window = None;
	    if (cached_draw != NULL)
		XftDrawDestroy(cached_draw);
	    return;
	}
}

#define XFT_FALLBACK_CACHE_SIZE 32

typedef struct _XftFallbackEntry {
  double pixel_size;
  double dpi;
  int weight;
  int slant;
  XftFont *font;
  unsigned long lru;
} XftFallbackEntry;

typedef struct _XftFallbackTable {
  struct _XftFallbackTable *next;
  Display *display;
  unsigned long lru_clock;
  XftFallbackEntry entries[XFT_FALLBACK_CACHE_SIZE];
} XftFallbackTable;

static XftFallbackTable *xft_fallback_tables = NULL; /* process lock */

static Boolean
XftDoubleNear(double a, double b)
{
  double diff = a - b;
  return diff >= -0.01 && diff <= 0.01;
}

static int
XftFallbackTableClose(Display *display, XExtCodes *codes)
{
  XftFallbackTable **link, *table = NULL;
  int i;

  (void) codes;
  _XmProcessLock();
  for (link = &xft_fallback_tables; (table = *link) != NULL; link = &table->next)
    if (table->display == display)
      {
	*link = table->next;
	break;
      }
  _XmProcessUnlock();

  if (table != NULL)
    {
      for (i = 0; i < XFT_FALLBACK_CACHE_SIZE; ++i)
	if (table->entries[i].font != NULL)
	  XftFontClose(display, table->entries[i].font);
      XtFree((char *) table);
    }
  return 0;
}

/* The caller holds the process lock. */
static XftFallbackTable *
XftFallbackTableFor(Display *display, Boolean create)
{
  XftFallbackTable *table;
  XExtCodes *codes;

  for (table = xft_fallback_tables; table != NULL; table = table->next)
    if (table->display == display)
      return table;
  if (!create)
    return NULL;

  codes = XAddExtension(display);
  if (codes == NULL)
    return NULL;
  table = (XftFallbackTable *) XtCalloc(1, sizeof(XftFallbackTable));
  if (table == NULL)
    return NULL;
  table->display = display;
  (void) XESetCloseDisplay(display, codes->extension, XftFallbackTableClose);
  table->next = xft_fallback_tables;
  xft_fallback_tables = table;
  return table;
}

static void
XftPrimaryStyleKey(XftFont *primary, double *pixel_size, double *dpi,
		   int *weight, int *slant)
{
  *pixel_size = 12.0;
  *dpi = 96.0;
  *weight = FC_WEIGHT_REGULAR;
  *slant = FC_SLANT_ROMAN;
  if (primary == NULL || primary->pattern == NULL)
    return;
  (void) FcPatternGetDouble(primary->pattern, FC_PIXEL_SIZE, 0, pixel_size);
  (void) FcPatternGetDouble(primary->pattern, FC_DPI, 0, dpi);
  (void) FcPatternGetInteger(primary->pattern, FC_WEIGHT, 0, weight);
  (void) FcPatternGetInteger(primary->pattern, FC_SLANT, 0, slant);
}

static XftFont *
XftFindFallbackFont(Display *display, XftFont *primary, FcChar32 ucs4)
{
  double pixel_size, dpi, size_val;
  int weight, slant, int_val;
  FcBool bool_val;
  XftFallbackTable *table;
  XftFont *found = NULL;
  XftFont *evicted = NULL;
  FcPattern *pat = NULL;
  FcPattern *match = NULL;
  FcCharSet *cs = NULL;
  FcResult result;
  int i, slot;
  unsigned long oldest;

  if (display == NULL || primary == NULL || primary->pattern == NULL)
    return primary;

  XftPrimaryStyleKey(primary, &pixel_size, &dpi, &weight, &slant);

  /* Fast lookup in per-display fallback cache. */
  _XmProcessLock();
  table = XftFallbackTableFor(display, False);
  if (table != NULL)
    {
      for (i = 0; i < XFT_FALLBACK_CACHE_SIZE; ++i)
	{
	  XftFallbackEntry *e = &table->entries[i];
	  if (e->font != NULL &&
	      e->weight == weight &&
	      e->slant == slant &&
	      XftDoubleNear(e->pixel_size, pixel_size) &&
	      XftDoubleNear(e->dpi, dpi) &&
	      XftCharExists(display, e->font, ucs4))
	    {
	      e->lru = ++table->lru_clock;
	      found = e->font;
	      break;
	    }
	}
    }
  _XmProcessUnlock();
  if (found != NULL)
    return found;

  /* Resolve via Fontconfig outside the process lock. */
  pat = FcPatternCreate();
  cs = FcCharSetCreate();
  if (pat == NULL || cs == NULL)
    {
      if (cs != NULL) FcCharSetDestroy(cs);
      if (pat != NULL) FcPatternDestroy(pat);
      return primary;
    }

  FcCharSetAddChar(cs, ucs4);
  FcPatternAddCharSet(pat, FC_CHARSET, cs);
  if (FcPatternGetDouble(primary->pattern, FC_PIXEL_SIZE, 0, &size_val) == FcResultMatch)
    FcPatternAddDouble(pat, FC_PIXEL_SIZE, size_val);
  else if (FcPatternGetDouble(primary->pattern, FC_SIZE, 0, &size_val) == FcResultMatch)
    FcPatternAddDouble(pat, FC_SIZE, size_val);
  if (FcPatternGetDouble(primary->pattern, FC_DPI, 0, &size_val) == FcResultMatch)
    FcPatternAddDouble(pat, FC_DPI, size_val);
  FcPatternAddInteger(pat, FC_WEIGHT, weight);
  FcPatternAddInteger(pat, FC_SLANT, slant);
  if (FcPatternGetBool(primary->pattern, FC_ANTIALIAS, 0, &bool_val) == FcResultMatch)
    FcPatternAddBool(pat, FC_ANTIALIAS, bool_val);
  if (FcPatternGetBool(primary->pattern, FC_HINTING, 0, &bool_val) == FcResultMatch)
    FcPatternAddBool(pat, FC_HINTING, bool_val);
  if (FcPatternGetInteger(primary->pattern, FC_HINT_STYLE, 0, &int_val) == FcResultMatch)
    FcPatternAddInteger(pat, FC_HINT_STYLE, int_val);
  if (FcPatternGetInteger(primary->pattern, FC_RGBA, 0, &int_val) == FcResultMatch)
    FcPatternAddInteger(pat, FC_RGBA, int_val);

  FcConfigSubstitute(NULL, pat, FcMatchPattern);
  FcDefaultSubstitute(pat);
  match = FcFontMatch(NULL, pat, &result);
  FcCharSetDestroy(cs);
  FcPatternDestroy(pat);

  if (match == NULL)
    return primary;

  found = XftFontOpenPattern(display, match);
  if (found == NULL)
    {
      FcPatternDestroy(match);
      return primary;
    }

  if (!XftCharExists(display, found, ucs4))
    {
      XftFontClose(display, found);
      return primary;
    }

  _XmProcessLock();
  table = XftFallbackTableFor(display, True);
  if (table != NULL)
    {
      /* Avoid duplicate cache slots if another thread just inserted one. */
      for (i = 0; i < XFT_FALLBACK_CACHE_SIZE; ++i)
	{
	  XftFallbackEntry *e = &table->entries[i];
	  if (e->font != NULL &&
	      e->weight == weight &&
	      e->slant == slant &&
	      XftDoubleNear(e->pixel_size, pixel_size) &&
	      XftDoubleNear(e->dpi, dpi) &&
	      XftCharExists(display, e->font, ucs4))
	    {
	      e->lru = ++table->lru_clock;
	      evicted = found;
	      found = e->font;
	      goto done_insert;
	    }
	}

      slot = 0;
      oldest = ULONG_MAX;
      for (i = 0; i < XFT_FALLBACK_CACHE_SIZE; ++i)
	{
	  if (table->entries[i].font == NULL)
	    {
	      slot = i;
	      break;
	    }
	  if (table->entries[i].lru < oldest)
	    {
	      oldest = table->entries[i].lru;
	      slot = i;
	    }
	}
      evicted = table->entries[slot].font;
      table->entries[slot].pixel_size = pixel_size;
      table->entries[slot].dpi = dpi;
      table->entries[slot].weight = weight;
      table->entries[slot].slant = slant;
      table->entries[slot].font = found;
      table->entries[slot].lru = ++table->lru_clock;
    }
  else
    {
      evicted = found;
      found = primary;
    }
done_insert:
  _XmProcessUnlock();

  if (evicted != NULL)
    XftFontClose(display, evicted);
  return found;
}

static Boolean
XftUtf8NeedsFallback(Display *display, XftFont *font, const FcChar8 *s, int len)
{
  int i, n;
  FcChar32 ucs4;
  Boolean non_ascii = False;

  if (display == NULL || font == NULL || s == NULL || len <= 0)
    return False;
  for (i = 0; i < len; ++i)
    if (s[i] >= 0x80)
      {
	non_ascii = True;
	break;
      }
  if (!non_ascii)
    return False;

  for (i = 0; i < len; )
    {
      n = FcUtf8ToUcs4(s + i, &ucs4, len - i);
      if (n <= 0)
	{
	  i += 1;
	  continue;
	}
      if (ucs4 >= 0x80 && !XftCharExists(display, font, ucs4))
	return True;
      i += n;
    }
  return False;
}

void
_XmXftTextExtentsUtf8(Display *display, XftFont *font,
		      const FcChar8 *s, int len, XGlyphInfo *extents)
{
  int off = 0;
  int total_xOff = 0;
  int min_x = 0, max_x = 0, min_y = 0, max_y = 0;
  Boolean have_box = False;

  if (extents == NULL)
    return;
  memset(extents, 0, sizeof(*extents));
  if (display == NULL || font == NULL || s == NULL || len <= 0)
    return;

  if (!XftUtf8NeedsFallback(display, font, s, len))
    {
      XftTextExtentsUtf8(display, font, s, len, extents);
      return;
    }

  while (off < len)
    {
      FcChar32 ucs4 = 0;
      int n = FcUtf8ToUcs4(s + off, &ucs4, len - off);
      int step = (n > 0) ? n : 1;
      XftFont *run_font = (n > 0 && ucs4 >= 0x80 && !XftCharExists(display, font, ucs4))
			    ? XftFindFallbackFont(display, font, ucs4)
			    : font;
      int run_start = off;
      int run_end = off + step;

      while (run_end < len)
	{
	  FcChar32 next_u = 0;
	  int next_n = FcUtf8ToUcs4(s + run_end, &next_u, len - run_end);
	  int next_step = (next_n > 0) ? next_n : 1;
	  XftFont *next_font = (next_n > 0 && next_u >= 0x80 && !XftCharExists(display, font, next_u))
				 ? XftFindFallbackFont(display, font, next_u)
				 : font;
	  if (next_font != run_font)
	    break;
	  run_end += next_step;
	}

      {
	XGlyphInfo run_ext;
	int bx0, bx1, by0, by1;

	XftTextExtentsUtf8(display, run_font, s + run_start, run_end - run_start, &run_ext);
	bx0 = total_xOff - run_ext.x;
	bx1 = bx0 + run_ext.width;
	by0 = -run_ext.y;
	by1 = by0 + run_ext.height;
	if (!have_box)
	  {
	    min_x = bx0; max_x = bx1;
	    min_y = by0; max_y = by1;
	    have_box = True;
	  }
	else
	  {
	    if (bx0 < min_x) min_x = bx0;
	    if (bx1 > max_x) max_x = bx1;
	    if (by0 < min_y) min_y = by0;
	    if (by1 > max_y) max_y = by1;
	  }
	total_xOff += run_ext.xOff;
      }

      off = run_end;
    }

  if (have_box)
    {
      extents->x = (short)(-min_x);
      extents->y = (short)(-min_y);
      extents->width = (unsigned short)(max_x > min_x ? max_x - min_x : 0);
      extents->height = (unsigned short)(max_y > min_y ? max_y - min_y : 0);
    }
  extents->xOff = (short)total_xOff;
  extents->yOff = 0;
}

void
_XmXftDrawStringUtf8(Display *display, XftDraw *draw, const XftColor *color,
		     XftFont *font, int x, int y,
		     const FcChar8 *s, int len)
{
  int off = 0;
  int cur_x = x;

  if (display == NULL || draw == NULL || color == NULL || font == NULL ||
      s == NULL || len <= 0)
    return;

  if (!XftUtf8NeedsFallback(display, font, s, len))
    {
      XftDrawStringUtf8(draw, color, font, x, y, (const XftChar8 *)s, len);
      return;
    }

  while (off < len)
    {
      FcChar32 ucs4 = 0;
      int n = FcUtf8ToUcs4(s + off, &ucs4, len - off);
      int step = (n > 0) ? n : 1;
      XftFont *run_font = (n > 0 && ucs4 >= 0x80 && !XftCharExists(display, font, ucs4))
			    ? XftFindFallbackFont(display, font, ucs4)
			    : font;
      int run_start = off;
      int run_end = off + step;

      while (run_end < len)
	{
	  FcChar32 next_u = 0;
	  int next_n = FcUtf8ToUcs4(s + run_end, &next_u, len - run_end);
	  int next_step = (next_n > 0) ? next_n : 1;
	  XftFont *next_font = (next_n > 0 && next_u >= 0x80 && !XftCharExists(display, font, next_u))
				 ? XftFindFallbackFont(display, font, next_u)
				 : font;
	  if (next_font != run_font)
	    break;
	  run_end += next_step;
	}

      XftDrawStringUtf8(draw, color, run_font, cur_x, y,
			(const XftChar8 *)(s + run_start), run_end - run_start);
      if (run_end < len)
	{
	  XGlyphInfo run_ext;
	  XftTextExtentsUtf8(display, run_font, s + run_start, run_end - run_start, &run_ext);
	  cur_x += run_ext.xOff;
	}

      off = run_end;
    }
}

void
_XmXftDrawString2(Display *display, Window window, GC gc, XftFont *font, int bpc,
#if NeedWidePrototypes
                int x, int y,
#else
                Position x, Position y,
#endif
                char *s, int len)
{
    XftDraw	*draw = _XmXftDrawCreate(display, window);
    XGCValues gc_val;
    XftColor xftcol;

    if (draw == NULL)
	return;
    
    if (!XGetGCValues(display, gc, GCForeground, &gc_val))
	return;

    xftcol = _XmXftGetXftColor(display,
        DefaultColormap(display, DefaultScreen(display)), gc_val.foreground);

    switch (bpc)
    {
	case 1:
		_XmXftDrawStringUtf8(display, draw, &xftcol, font,
			x, y, (const FcChar8 *)s, len);
		break;
	case 2:
		XftDrawString16(draw, &xftcol, font,
			x, y, (XftChar16 *)s, len);
		break;
	case 4:
		XftDrawString32(draw, &xftcol, font,
			x, y, (XftChar32 *)s, len);
		break;
	default:
		XmeWarning(NULL, "_XmXftDrawString(unsupported bpc)\n");
    }
}

void
_XmXftDrawString(Display *display, Window window, XmRendition rend, int bpc,
#if NeedWidePrototypes
                int x, int y,
#else
                Position x, Position y,
#endif
                char *s, int len,
#if NeedWidePrototypes
		int image
#else
		Boolean image
#endif
		)
{
    XftDraw	*draw = _XmXftDrawCreate(display, window);
    XftColor    fg_color = _XmRendXftFG(rend);

    if (draw == NULL)
	return;

    if (image)
    {
        XftColor bg_color = _XmRendXftBG(rend);
	XGlyphInfo ext;
	ext.xOff = 0;
	
	switch (bpc)
	{
	    case 1:
	        _XmXftTextExtentsUtf8(display, _XmRendXftFont(rend),
		                (const FcChar8*)s, len, &ext);
		break;
	    case 2:
	        XftTextExtents16(display, _XmRendXftFont(rend),
		                 (FcChar16*)s, len, &ext);
		break;
	    case 4:
	        XftTextExtents32(display, _XmRendXftFont(rend),
		                 (FcChar32*)s, len, &ext);
		break;
	}
	
	if (_XmRendBG(rend) == XmUNSPECIFIED_PIXEL)
	{
	    XGCValues gc_val;
	    XColor xcol;

	    XGetGCValues(display, _XmRendGC(rend), GCBackground, &gc_val);
	    xcol.pixel = gc_val.background;
            XQueryColor(display, DefaultColormapOfScreen(
                  DefaultScreenOfDisplay(display)), &xcol);
	    bg_color.pixel = xcol.pixel;
	    bg_color.color.red = xcol.red;
	    bg_color.color.green = xcol.green;
	    bg_color.color.blue = xcol.blue;
	    bg_color.color.alpha = 0xFFFF;
	}
#ifdef FIX_1451
        XftDrawRect(draw, &bg_color, x, y - _XmRendXftFont(rend)->ascent,
	            ext.xOff,
		    _XmRendXftFont(rend)->ascent +
		    _XmRendXftFont(rend)->descent);
#else
        XftDrawRect(draw, &bg_color, x - 10, y - _XmRendXftFont(rend)->ascent - 10,
	            ext.xOff +20,
		    _XmRendXftFont(rend)->ascent +
		    _XmRendXftFont(rend)->descent + 20);
#endif
    }

    if (_XmRendFG(rend) == XmUNSPECIFIED_PIXEL)
    {
        XGCValues gc_val;
	XColor xcol;
	XGetGCValues(display, _XmRendGC(rend), GCForeground, &gc_val);
	xcol.pixel = gc_val.foreground;
        XQueryColor(display, DefaultColormapOfScreen(
              DefaultScreenOfDisplay(display)), &xcol);
	fg_color.pixel = xcol.pixel;
	fg_color.color.red = xcol.red;
	fg_color.color.green = xcol.green;
	fg_color.color.blue = xcol.blue;
	fg_color.color.alpha = 0xFFFF;
    }

    switch (bpc)
    {
	case 1:
		_XmXftDrawStringUtf8(display, draw, &fg_color, _XmRendXftFont(rend),
			x, y, (const FcChar8 *)s, len);
		break;
	case 2:
		XftDrawString16(draw, &fg_color, _XmRendXftFont(rend),
			x, y, (XftChar16 *)s, len);
		break;
	case 4:
		XftDrawString32(draw, &fg_color, _XmRendXftFont(rend),
			x, y, (XftChar32 *)s, len);
		break;
	default:
		XmeWarning(NULL, "_XmXftDrawString(unsupported bpc)\n");
    }
}

void
_XmXftSetClipRectangles(Display *display, Window window, Position x, Position y, XRectangle *rects, int n)
{
	XftDraw	*d = _XmXftDrawCreate(display, window);
	if (d == NULL)
		return;

	XftDrawSetClipRectangles(d, x, y, rects, n);
}

/*
 * The Xft colour cache.
 *
 * Xft draws with RGB values, and turning a pixel into one takes a server round
 * trip (XQueryColor).  The answers are kept per display, and the key is the
 * colormap together with the pixel: the same pixel names different colours in
 * different colormaps, and a cache that outlives its display would hand the
 * colours of one server to the next connection that happens to reuse a pixel.
 *
 *  - Each display has its own table of XFT_COLOR_CACHE_SIZE entries, replaced
 *    in turn when it is full, so the memory is bounded.
 *  - The table is released when the display is closed (a close-display hook
 *    registered with Xlib the first time the display is cached).
 *  - Only colormaps whose contents cannot change are cached: the default
 *    colormap of a screen whose default visual is TrueColor, StaticColor or
 *    StaticGray.  The cells of any other colormap can be rewritten by any
 *    client, so those are queried each time.
 *  - The list of tables is protected by the process lock; the round trip to
 *    the server is made outside it.
 */
#define XFT_COLOR_CACHE_SIZE 128

typedef struct _XftColorEntry {
  Colormap colormap;
  Pixel pixel;
  XftColor color;
  Boolean valid;
} XftColorEntry;

typedef struct _XftColorTable {
  struct _XftColorTable *next;
  Display *display;
  unsigned int next_victim;
  XftColorEntry entries[XFT_COLOR_CACHE_SIZE];
} XftColorTable;

static XftColorTable *xft_color_tables = NULL;	/* process lock */

static int
XftColorTableClose(Display *display, XExtCodes *codes)
{
  XftColorTable **link, *table;

  (void) codes;
  _XmProcessLock();
  for (link = &xft_color_tables; (table = *link) != NULL; link = &table->next)
    if (table->display == display)
      {
	*link = table->next;
	XtFree((char *) table);
	break;
      }
  _XmProcessUnlock();
  return 0;
}

/* The caller holds the process lock. */
static XftColorTable *
XftColorTableFor(Display *display, Boolean create)
{
  XftColorTable *table;
  XExtCodes *codes;

  for (table = xft_color_tables; table != NULL; table = table->next)
    if (table->display == display)
      return table;
  if (!create)
    return NULL;

  codes = XAddExtension(display);
  if (codes == NULL)
    return NULL;
  table = (XftColorTable *) XtCalloc(1, sizeof(XftColorTable));
  if (table == NULL)
    return NULL;
  table->display = display;
  (void) XESetCloseDisplay(display, codes->extension, XftColorTableClose);
  table->next = xft_color_tables;
  xft_color_tables = table;
  return table;
}

/* True for a colormap whose cells no client can change. */
static Boolean
XftColormapIsImmutable(Display *display, Colormap colormap)
{
  int screen;

  for (screen = 0; screen < ScreenCount(display); ++screen)
    if (DefaultColormap(display, screen) == colormap)
      {
	int visual_class = DefaultVisual(display, screen)->class;

	return visual_class == TrueColor || visual_class == StaticColor ||
	  visual_class == StaticGray;
      }
  return False;
}

XftColor
_XmXftGetXftColor(Display *display, Colormap colormap, Pixel color)
{
  XftColor xftcol = {0, {0, 0, 0, 0xFFFF}};
  XColor xcol;
  XftColorTable *table;
  Boolean cacheable = XftColormapIsImmutable(display, colormap);
  unsigned int i;

  if (cacheable)
    {
      _XmProcessLock();
      table = XftColorTableFor(display, False);
      if (table != NULL)
	for (i = 0; i < XFT_COLOR_CACHE_SIZE; ++i)
	  if (table->entries[i].valid && table->entries[i].pixel == color &&
	      table->entries[i].colormap == colormap)
	    {
	      xftcol = table->entries[i].color;
	      _XmProcessUnlock();
	      return xftcol;
	    }
      _XmProcessUnlock();
    }

  /* A failed request leaves the colour black. */
  memset(&xcol, 0, sizeof(xcol));
  xcol.pixel = color;
  XQueryColor(display, colormap, &xcol);
  xftcol.pixel = color;
  xftcol.color.red = xcol.red;
  xftcol.color.green = xcol.green;
  xftcol.color.blue = xcol.blue;
  xftcol.color.alpha = 0xFFFF;

  if (cacheable)
    {
      _XmProcessLock();
      table = XftColorTableFor(display, True);
      if (table != NULL)
	{
	  XftColorEntry *entry;

	  /* Another thread may have stored it while the server answered. */
	  for (i = 0; i < XFT_COLOR_CACHE_SIZE; ++i)
	    if (table->entries[i].valid && table->entries[i].pixel == color &&
		table->entries[i].colormap == colormap)
	      break;
	  if (i == XFT_COLOR_CACHE_SIZE)
	    {
	      entry = &table->entries[table->next_victim];
	      table->next_victim = (table->next_victim + 1) % XFT_COLOR_CACHE_SIZE;
	      entry->colormap = colormap;
	      entry->pixel = color;
	      entry->color = xftcol;
	      entry->valid = True;
	    }
	}
      _XmProcessUnlock();
    }
  return xftcol;
}

/* The number of colours cached for a display; with NULL, for all displays. */
unsigned int
_XmXftColorCacheCount(Display *display)
{
  XftColorTable *table;
  unsigned int count = 0, i;

  _XmProcessLock();
  for (table = xft_color_tables; table != NULL; table = table->next)
    if (display == NULL || table->display == display)
      for (i = 0; i < XFT_COLOR_CACHE_SIZE; ++i)
	if (table->entries[i].valid)
	  count++;
  _XmProcessUnlock();
  return count;
}

/* XmNcolumns uses em-space, then numeral zero, then maximum advance. */
int _XmXftFontColumnWidth(Widget widget, XtPointer value)
{
    XftFont *font = (XftFont *)value;
    const FcChar32 candidates[] = {0x2003, '0'};
    size_t i;
    for (i = 0; i < sizeof(candidates) / sizeof(candidates[0]); ++i) {
        XGlyphInfo extent;
        if (!XftCharExists(XtDisplay(widget), font, candidates[i])) continue;
        XftTextExtents32(XtDisplay(widget), font, &candidates[i], 1, &extent);
        if (extent.xOff > 0) return extent.xOff;
    }
    return font->max_advance_width > 0 ? font->max_advance_width : 1;
}

#endif

/*ARGSUSED*/
XmRenderTable
XmRenderTableCvtFromProp(Widget w, 
			 char *prop,
			 unsigned int len) /* unused */
{
  TokenRec reusetoken;
  XmRenderTable new_rt;
  XmRendition rendition;
  XmRendition *rarray;
  int rarray_count, rarray_max;
  /* These must both be big enough for the number of passed parameters */
  char *items[20];
  char *name;
  char *prop_copy;
  Arg args[20];
  /* This must be big enough to hold all the strings returned by
     readtoken */
  char *freelater[5];
  int scanpointer, j, count, freecount, i;
  Token token;

  if (w == NULL || prop == NULL || len > (unsigned int)INT_MAX)
    return NULL;
  _XmWidgetToAppContext(w);

  _XmAppLock(app);
  new_rt = NULL;
  prop_copy = (char *)XtMalloc((Cardinal)len + 1);
  if (prop_copy == NULL) {
    _XmAppUnlock(app);
    return NULL;
  }
  memcpy(prop_copy, prop, len);
  prop_copy[len] = '\0';
  scanpointer = 0;
  rarray_max = 10;
  rarray_count = 0;
  rarray = (XmRendition *) XtMalloc(sizeof(XmRendition) * rarray_max);
  if (rarray == NULL) {
    XtFree(prop_copy);
    _XmAppUnlock(app);
    return NULL;
  }
  name = "";

  for(j = 0; j < 20; j++) items[j] = NULL;
  /* Read the list of items */
  for(j = 0; j < 20; ) {
    token = ReadToken(prop_copy, &scanpointer, &reusetoken);
    if (token -> type == T_NL || token -> type == T_EOF) break;
    if (token -> type == T_STR) {
      items[j] = token -> string;
      j++;
    }
  }
  
  j = -1;
  count = 0;
  freecount = 0;
  while(True) {
    token = ReadToken(prop_copy, &scanpointer, &reusetoken);
    /* We skip the separators */
    while(token -> type == T_SEP)
      token = ReadToken(prop_copy, &scanpointer, &reusetoken);
    if (token -> type == T_EOF) goto finish;

    j++; /* Go to next item in items array */
	if (j >= (int)(sizeof(items) / sizeof(items[0])))
	  goto error;
	  
    if (items[j] == NULL) {
      /* End of line processing.  Scan for NewLine */
      while(token -> type != T_NL &&
	    token -> type != T_EOF)
        token = ReadToken(prop_copy, &scanpointer, &reusetoken);
      /* Store rendition */
      rendition = XmRenditionCreate(w, name, args, count);
      if (rendition == NULL)
	goto error;
      name = "";
      count = 0;
      /* Reset index into namelist */
      j = -1;
      /* Free temp strings returned by ReadToken */
      for(i = 0; i < freecount; i++) XtFree(freelater[i]);
      freecount = 0;
      /* Record rendition in array */
      if (rarray_count >= rarray_max) {
	/* Extend array if necessary */
	int new_max;
	XmRendition *new_array;
	if (rarray_max > INT_MAX - 10 ||
	    (size_t)(rarray_max + 10) > SIZE_MAX / sizeof(XmRendition) ||
	    (size_t)(rarray_max + 10) > (size_t)UINT_MAX / sizeof(XmRendition)) {
	  XmRenditionFree(rendition);
	  goto error;
	}
	new_max = rarray_max + 10;
	new_array = (XmRendition *)XtRealloc(
	    (char *)rarray, sizeof(XmRendition) * (size_t)new_max);
	if (new_array == NULL) {
	  XmRenditionFree(rendition);
	  goto error;
	}
	rarray = new_array;
	rarray_max = new_max;
      }
      rarray[rarray_count] = rendition;
      rarray_count++;
      if (token -> type == T_EOF) goto finish;
    } else if (strcmp(items[j], XmNtag) == 0) {
      /* Next item should be a string with the name of the new
	 rendition to create */
      if (token -> type == T_STR) {
	name = token -> string;
	if (freecount >= (int)(sizeof(freelater) / sizeof(freelater[0]))) {
	  XtFree(token -> string);
	  goto error;
	}
	freelater[freecount] = token -> string; freecount++;
      } else {
	goto error;
      }
    } else if (strcmp(items[j], XmNfont) == 0) {
      /* If the next item is a number then we have a font
	 id,  otherwise we are reading in a fontset */
      if (token -> type != T_INT) goto error;
      if (token -> integer != -1) { /* AS IS */ 
	if (count >= (int)(sizeof(args) / sizeof(args[0]))) goto error;
	XtSetArg(args[count], XmNfontType, token -> integer); count++;
    token = ReadToken(prop_copy, &scanpointer, &reusetoken);
	if (token -> type != T_STR) goto error;
	if (count >= (int)(sizeof(args) / sizeof(args[0]))) {
	  XtFree(token -> string);
	  goto error;
	}
	XtSetArg(args[count], XmNfontName, token -> string); count++;
	if (freecount >= (int)(sizeof(freelater) / sizeof(freelater[0]))) {
	  XtFree(token -> string);
	  goto error;
	}
	freelater[freecount] = token -> string; freecount++;
    token = ReadToken(prop_copy, &scanpointer, &reusetoken);
	if (token -> type != T_INT) goto error;
	if (count >= (int)(sizeof(args) / sizeof(args[0]))) goto error;
	XtSetArg(args[count], XmNloadModel, token -> integer); count++;
      }
    } else if (strcmp(items[j], XmNtabList) == 0) {
      /* This starts with an OPEN then a number of
	 FLOAT INT INT INT then CLOSE and SEP */
      if (token -> type == T_INT) { /* Should be AS IS */
	if (token -> integer != -1) goto error;
      } else if (token -> type == T_OPEN) {
	float value;
	int units, align;
	XmOffsetModel model;
	XmTabList tablist;
	XmTab tabs[1];

	tablist = NULL;
    token = ReadToken(prop_copy, &scanpointer, &reusetoken);
	while(token -> type != T_CLOSE) {
	  if (token -> type == T_EOF || token -> type == T_NL)
	    goto error;
	  if (token -> type != T_FLOAT &&
	      token -> type != T_INT) goto error;
	  if (token -> type == T_FLOAT)
	    value = token -> real;
	  else
	    value = (float) token -> integer;
      token = ReadToken(prop_copy, &scanpointer, &reusetoken);
	  if (token -> type != T_INT) goto error;
	  units = token -> integer;
      token = ReadToken(prop_copy, &scanpointer, &reusetoken);
	  if (token -> type != T_INT) goto error;
	  align = token -> integer;
      token = ReadToken(prop_copy, &scanpointer, &reusetoken);
	  if (token -> type != T_INT) goto error;
	  model = (XmOffsetModel) token -> integer;
	  tabs[0] = XmTabCreate(value, units, model, align, NULL);
	  tablist = XmTabListInsertTabs(tablist, tabs, 1, 1000);
	  XtFree((char*) tabs[0]);
	  /* Go to next separator to skip unknown future values */
	  while(token -> type != T_SEP) {
	    if (token -> type == T_EOF || token -> type == T_NL)
	      goto error;
        token = ReadToken(prop_copy, &scanpointer, &reusetoken);
	  }
	  if (token -> type == T_SEP)
        token = ReadToken(prop_copy, &scanpointer, &reusetoken);
	}
	if (count >= (int)(sizeof(args) / sizeof(args[0]))) {
	  XmTabListFree(tablist);
	  goto error;
	}
	XtSetArg(args[count], XmNtabList, tablist); count++;
      } else 
	goto error;
    } else if (strcmp(items[j], XmNbackground) == 0) {
      if (token -> type != T_INT) goto error;
      if (token -> integer != -1) {
	if (count >= (int)(sizeof(args) / sizeof(args[0]))) goto error;
	XtSetArg(args[count], XmNrenditionBackground, token -> integer); count++;
      }
    } else if (strcmp(items[j], XmNforeground) == 0) {
      if (token -> type != T_INT) goto error;
      if (token -> integer != -1) {
	if (count >= (int)(sizeof(args) / sizeof(args[0]))) goto error;
	XtSetArg(args[count], XmNrenditionForeground, token -> integer); count++;
      }
    } else if (strcmp(items[j], XmNunderlineType) == 0) {
      if (token -> type != T_INT) goto error;
      if (token -> integer != -1) {
	if (count >= (int)(sizeof(args) / sizeof(args[0]))) goto error;
	XtSetArg(args[count], XmNunderlineType, token -> integer); count++;
      }
    } else if (strcmp(items[j], XmNstrikethruType) == 0) {
      if (token -> type != T_INT) goto error;
      if (token -> integer != -1) {
	if (count >= (int)(sizeof(args) / sizeof(args[0]))) goto error;
	XtSetArg(args[count], XmNstrikethruType, token -> integer); count++;
      }
    }
  }

 finish:
  new_rt = XmRenderTableAddRenditions(new_rt, rarray, rarray_count, XmMERGE_REPLACE);
  for (i = 0; i < rarray_count; i++) XmRenditionFree(rarray[i]);
  XtFree((char *)rarray);
  XtFree(prop_copy);
  _XmAppUnlock(app);
  return(new_rt);

 error:
  /* Free temp strings returned by ReadToken */
  for(i = 0; i < freecount; i++) XtFree((char*) freelater[i]);
  freecount = 0;
  goto finish;
}

void
XmRenderTableGetDefaultFontExtents(XmRenderTable rendertable,
                                    int *height,
				    int *ascent,
				    int *descent)
{
    XmStringTag	    tag = XmFONTLIST_DEFAULT_TAG;
    XmRendition     rend;
    Boolean         success;
    short           indx;
    int             h,a,d;

    if (rendertable == NULL) {
        if (height) *height = 0;
        if (ascent) *ascent = 0;
        if (descent) *descent = 0;
        return;
    }
  
#ifdef XTHREADS
  XtAppContext	       app=NULL;

  if ( _XmRTDisplay(rendertable) )
    app = XtDisplayToApplicationContext(_XmRTDisplay(rendertable));

  if (app)
    _XmAppLock(app);
  else
    _XmProcessLock();
#endif

    a = d = h = 0;
    /* Get default rendition */
    success = _XmRenderTableFindFallback(rendertable, tag, FALSE, &indx, &rend);

    /* For backward compatibility we must try to return something for */
    /* any non-null charset, not just XmFONTLIST_DEFAULT_TAG. */
    if (rendertable && tag && !success)
      success = _XmRenderTableFindFirstFont(rendertable, &indx, &rend);

    if (success) {
        /* Find font height */
        switch (_XmRendFontType(rend)) {
            case XmFONT_IS_FONT:
                if (_XmRendFont(rend)) {
                    a = ((XFontStruct*)_XmRendFont(rend))->ascent;
                    d = ((XFontStruct*)_XmRendFont(rend))->descent;
                    h = a + d;
                }
                break;
            case XmFONT_IS_FONTSET:
                if (_XmRendFont(rend)) {
                    XFontStruct **font_struct_list;
                    char **font_name_list;

                    if (XFontsOfFontSet((XFontSet)_XmRendFont(rend),
                                &font_struct_list, &font_name_list)) {
                        a = font_struct_list[0]->ascent;
                        d = font_struct_list[0]->descent;
                        h = a + d;
                    }
                }
                break;
#ifdef USE_XFT
                case XmFONT_IS_XFT:
                    if (_XmRendXftFont(rend)) {
                        a = _XmRendXftFont(rend)->ascent;
                        d = _XmRendXftFont(rend)->descent;
                        h = a + d;
                    }
                    break;
#endif
        }
    }

#ifdef XTHREADS
  if (app)
    _XmAppUnlock(app);
  else
    _XmProcessUnlock();
#endif

  if (ascent) *ascent = a;
  if (descent) *descent = d;
  if (height) *height = h;
}
