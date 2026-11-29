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
#ifndef _XmI_h
#define _XmI_h

#ifndef _XmNO_BC_INCL
#define _XmNO_BC_INCL
#endif

#include <stdio.h>
#include <limits.h>
#include <Xm/XmP.h>
#include <Xm/Appearance.h>
#include "XmStrDefsI.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FIX_345

#ifdef FIX_345
extern Boolean _init_modifiers;
extern unsigned int NumLockMask;
extern unsigned int ScrollLockMask;

void _XmInitModifiers (void);
#define _XmCheckInitModifiers() 						\
    { 									\
	if (_init_modifiers) 						\
	{ 								\
	    _XmInitModifiers(); 					\
	    _init_modifiers = FALSE; 					\
	}								\
    }
#endif

#ifndef DEBUG
# define assert(assert_exp)
#elif (defined(__STDC__) && !defined(UNIXCPP)) || defined(ANSICPP)
# define assert(assert_exp)						\
  (((assert_exp) ? (void) 0 :						\
    (void) (fprintf(stderr, "assert(%s) failed at line %d in %s\n",	\
                    #assert_exp, __LINE__, __FILE__), abort())))
#else
# define assert(assert_exp)						\
  (((assert_exp) ? 0 :							\
    (void) (fprintf(stderr, "assert(%s) failed at line %d in %s\n",	\
		    "assert_exp", __LINE__, __FILE__), abort())))
#endif


#define ASSIGN_MAX(a, b) 	((a) = ((a) > (b) ? (a) : (b)))
#define ASSIGN_MIN(a, b) 	((a) = ((a) < (b) ? (a) : (b)))

#ifndef MAX
#define MAX(x,y)	((x) > (y) ? (x) : (y))
#endif

#ifndef MIN
#define MIN(x,y)	((x) > (y) ? (y) : (x))
#endif

#ifndef ABS
#define ABS(x)		(((x) >= 0) ? (x) : -(x))
#endif

#define GMode(g)	    ((g)->request_mode)
#define IsX(g)		    (GMode (g) & CWX)
#define IsY(g)		    (GMode (g) & CWY)
#define IsWidth(g)	    (GMode (g) & CWWidth)
#define IsHeight(g)	    (GMode (g) & CWHeight)
#define IsBorder(g)	    (GMode (g) & CWBorderWidth)
#define IsWidthHeight(g)    (GMode (g) & (CWWidth | CWHeight))
#define IsQueryOnly(g)      (GMode (g) & XtCWQueryOnly)

#define XmStrlen(s)      ((s) ? strlen(s) : 0)


#define XmStackAlloc(size, stack_cache_array)	\
    ((((char*)(stack_cache_array) != NULL) &&	\
     ((size_t)(size) <= sizeof(stack_cache_array)))	\
     ?  (char *)(stack_cache_array)		\
     :  XtMalloc((unsigned)(size)))

#define XmStackFree(pointer, stack_cache_array) \
    if ((pointer) != ((char*)(stack_cache_array))) XtFree(pointer);


/******** _XmCreateImage ********/

#ifdef NO_XM_1_2_BC

/* The _XmCreateImage macro is used to create XImage with client
   specific data for the bit and byte order.
   We still have to do the following because XCreateImage
   will stuff here display specific data and we want 
   client specific values (i.e the bit orders we used for 
   creating the bitmap data in Motif) -- BUG 4262 */
/* Used in Motif 1.2 in DragIcon.c, MessageB.c, ReadImage.c and
   ImageCache.c */

#define _XmCreateImage(IMAGE, DISPLAY, DATA, WIDTH, HEIGHT, BYTE_ORDER) {\
    IMAGE = XCreateImage(DISPLAY,\
			 DefaultVisual(DISPLAY, DefaultScreen(DISPLAY)),\
			 1,\
			 XYBitmap,\
			 0,\
			 DATA,\
			 WIDTH, HEIGHT,\
			 8,\
			 (WIDTH+7) >> 3);\
    if (IMAGE != NULL) {\
      IMAGE->byte_order = BYTE_ORDER;\
      IMAGE->bitmap_unit = 8;\
      IMAGE->bitmap_bit_order = LSBFirst;\
    }\
}

#endif /* NO_XM_1_2_BC */


/****************************************************************
 *
 *  Macros for Right-to-left Layout
 *
 ****************************************************************/

#define GetLayout(w)     (_XmGetLayoutDirection((Widget)(w)))
#define LayoutM(w)       (XmIsManager(w) ? \
			  ((XmManagerWidget)w)->manager.string_direction : \
			  GetLayout(w))
#define LayoutP(w)       (XmIsPrimitive(w) ? \
			  XmPrim_layout_direction(((XmPrimitiveWidget)w)) :\
			  GetLayout(w))
#define LayoutG(w)       (XmIsGadget(w) ? \
			  ((XmGadget)w)->gadget.layout_direction : \
			  GetLayout(w))

#define LayoutIsRtoL(w)      \
  (XmDirectionMatchPartial(GetLayout(w), XmRIGHT_TO_LEFT, XmHORIZONTAL_MASK))
#define LayoutIsRtoLM(w)     \
  (XmDirectionMatchPartial(LayoutM(w), XmRIGHT_TO_LEFT, XmHORIZONTAL_MASK))
#define LayoutIsRtoLP(w)     \
  (XmDirectionMatchPartial(LayoutP(w), XmRIGHT_TO_LEFT, XmHORIZONTAL_MASK))
#define LayoutIsRtoLG(w)     \
  (XmDirectionMatchPartial(LayoutG(w), XmRIGHT_TO_LEFT, XmHORIZONTAL_MASK))


/********    Private Function Declarations for Direction.c    ********/

extern void _XmDirectionDefault(Widget widget,
  			        int offset,
  			        XrmValue *value );
extern void _XmFromLayoutDirection( 
                        Widget widget,
                        int offset,
                        XtArgVal *value) ;

extern XmImportOperator _XmToLayoutDirection( 
                        Widget widget,
                        int offset,
                        XtArgVal *value) ;
extern XmDirection _XmGetLayoutDirection(Widget w);


/********    Private Function Declarations for thickness  ********/
extern void _XmSetThickness( 
                        Widget widget,
                        int offset,
                        XrmValue *value) ;
extern void _XmSetThicknessDefault0( 
                        Widget widget,
                        int offset,
                        XrmValue *value) ;

/********    Private Function Declarations for Xm.c    ********/

extern void _XmReOrderResourceList( 
			WidgetClass widget_class,
			String res_name,
                        String insert_after) ;
extern void _XmSocorro( 
                        Widget w,
                        XEvent *event,
                        String *params,
                        Cardinal *num_params) ;
extern Boolean _XmParentProcess( 
                        Widget widget,
                        XmParentProcessData data) ;
extern void _XmClearShadowType( 
                        Widget w,
#if NeedWidePrototypes
                        int old_width,
                        int old_height,
                        int old_shadow_thickness,
                        int old_highlight_thickness) ;
#else
                        Dimension old_width,
                        Dimension old_height,
                        Dimension old_shadow_thickness,
                        Dimension old_highlight_thickness) ;
#endif /* NeedWidePrototypes */
#ifdef NO_XM_1_2_BC
extern void _XmDestroyParentCallback( 
                        Widget w,
                        XtPointer client_data,
                        XtPointer call_data) ;
#endif
extern Time _XmValidTimestamp(
			Widget w);
extern void _XmWarningMsg(Widget w,
                          char *type,
			  char *message,
			  char **params,
			  Cardinal num_params);
#if defined(__GNUC__) || defined(__clang__)
__attribute__((__format_arg__(2)))
#endif
extern const char *_XmMessageOrDefault(const char *candidate,
                                       const char *fallback);
extern size_t _XmExpandMessage(char *buffer,
			       size_t buffer_size,
			       const char *message,
			       const char * const *args,
			       Cardinal num_args);
extern Display *_XmGetDefaultDisplay(void);
extern Boolean _XmGetDpiScale(Display *display, double *scale);
extern int _XmParsePrintResolution(const char *text);
extern Boolean _XmGetGlobalDpiScale(Display *display, double *scale);
extern Boolean _XmGetWidgetDpiScale(Widget widget, double *scale);
extern Dimension _XmDpiDefaultDimension(Widget widget, Dimension baseline);
extern Dimension _XmDpiScaleDimension(double scale, Dimension baseline);

typedef void (*_XmScaleChangeProc)(Widget widget,
                                   double old_scale,
                                   double new_scale,
                                   XtPointer closure);
extern Boolean _XmRegisterScaleChange(Widget widget,
                                      _XmScaleChangeProc proc,
                                      XtPointer closure);
extern void _XmUnregisterScaleChange(Widget widget,
                                     _XmScaleChangeProc proc,
                                     XtPointer closure);
extern Boolean _XmScaleChangeInProgress(Display *display);
extern Boolean _XmApplyScaleChange(Display *display,
                                   double old_scale,
                                   double new_scale);
extern Boolean _XmApplyScaleChangeForWidget(Widget root,
                                            double old_scale,
                                            double new_scale);
extern void _XmScaleRelayoutWidget(Widget widget,
                                   double old_scale,
                                   double new_scale,
                                   XtPointer closure);
extern void _XmInitializeAppearance(void);
extern void _XmAppearanceInstallLiveWatch(Widget shell);
extern XmRenderTable _XmAppearanceCreateRenderTable(Widget widget,
    unsigned char role, double scale);
extern void _XmDropDownRefreshGeometry(Widget);
extern void _XmFontSelectorRefreshPreview(Widget);
extern void _XmSegmentedControlRefreshGeometry(Widget);
extern void _XmAppearanceNoteFontDefault(Widget widget, Widget provider,
                                         unsigned char kind);
extern unsigned char _XmValidateAppearanceRole(Widget widget,
    unsigned char role, unsigned char fallback);
extern Boolean _XmRegisterAppearanceChange(Widget widget,
                                            ArgList args,
                                            Cardinal num_args);
extern Boolean _XmApplyAppearanceChange(Display *display,
                                        XmAppearanceProfile old_profile,
                                        XmAppearanceProfile new_profile,
                                        XmAppearanceDensity density);
extern Boolean _XmAppearanceDefersLayout(Display *display);
extern Boolean _XmAppearanceDefersChildPropagation(Display *display);
extern XmAppearanceProfile _XmAppearanceGeometryProfile(Display *display);
extern XmAppearanceDensity _XmAppearanceGeometryDensity(Display *display);
extern Boolean _XmNotebookDrawTabBorder(Widget child);
/* Values owned by the toggle; rendering does not change interaction state. */
typedef struct {
    int x, y, edge, inset;
    unsigned char state, type, indicator;
    Boolean visible, fill, armed;
    Pixel background, foreground, border, select, unselect;
} XmAppearanceToggle;
extern Boolean _XmAppearanceOwnsResource(Widget, const char *);
extern Boolean _XmAppearanceInGeometryTransaction(Display *);
extern Boolean _XmAppearanceDimensionConstrained(Widget, unsigned int);
extern Boolean _XmContainerDrawDisclosure(Widget);
extern void _XmContainerRefreshGeometry(Widget);
extern void _XmScaleRefreshGeometry(Widget);
extern void _XmPanedWindowRefreshGeometry(Widget);
extern void _XmPanedRefreshGeometry(Widget);
extern void _XmIconBoxRefreshGeometry(Widget);
extern void _XmButtonBoxRefreshGeometry(Widget);
extern void _XmColorSelectorRefreshGeometry(Widget);
extern void _XmHierarchyRefreshGeometry(Widget);
extern void _XmOutlineRefreshGeometry(Widget);
extern Pixel _XmAppearanceCascadeSelection(Widget, Pixel fallback);
extern Pixel _XmAppearanceButtonFacePixel(Widget widget, Pixel fill);
extern Boolean _XmAppearanceDrawButton(Widget widget, Pixel fill,
    Boolean emphasized, Boolean paint_background);
extern Boolean _XmAppearanceDrawFieldFrame(Widget widget);
/* Explicit rectangles support arrows embedded in composite controls. */
extern Boolean _XmAppearanceDrawArrowRegion(Widget widget,
    int x, int y, int width, int height, Dimension shadow,
    unsigned char direction, Boolean pressed, Boolean sensitive);
extern Boolean _XmAppearanceDrawArrowButton(Widget widget,
    unsigned char direction, Boolean pressed);
extern void _XmAppearanceInsetArrow(Widget widget, Position *x, Position *y,
                                     Dimension *width, Dimension *height);
extern Dimension _XmAppearanceArrowExtent(Widget widget,
    XmAppearanceProfile profile, XmAppearanceDensity density,
    Dimension highlight, Dimension shadow);
extern XtGeometryResult _XmArrowButtonQueryGeometry(Widget widget,
    XtWidgetGeometry *request, XtWidgetGeometry *reply);
extern Boolean _XmAppearanceDrawToggle(Widget widget,
                                       const XmAppearanceToggle *toggle);
extern Boolean _XmAppearanceSetHovered(Widget widget, Boolean hovered);
extern Boolean _XmAppearanceIsHovered(Widget widget);
extern Pixel _XmAppearanceHoverSurfacePixel(Widget widget, Pixel base);
extern void _XmSetFocusModalityKeyboard(Widget widget, Boolean is_keyboard);
extern Boolean _XmFocusHighlightVisible(Widget widget);
extern Boolean _XmForwardWheelEvent(Widget from_widget, XEvent *event);
extern void _XmSetWheelScrollSpeed(int lines_per_notch);
extern int _XmGetWheelScrollSpeed(void);
extern Boolean _XmSmoothScrollStep(Widget leaf,
                                   Boolean horizontal,
                                   double delta_v120,
                                   double *carry_inout,
                                   Boolean *at_boundary_out);
extern Boolean _XmDataGridSmoothScrollStep(Widget widget,
                                           Boolean horizontal,
                                           double delta_v120,
                                           double *carry_inout,
                                           Boolean *at_boundary_out);
extern void _XmXi2AttachDisplay(Widget xm_display);
extern void _XmXi2DetachDisplay(Display *display);
extern void _XmXi2InstallShell(Widget shell);
extern Boolean _XmDispatchSmoothScrollValuator(Widget shell,
                                               double event_x,
                                               double event_y,
                                               unsigned int state,
                                               double vert_v120,
                                               double horiz_v120);

extern void _XmAppearanceInheritFont(Widget child, Widget owner);
extern void _XmAppearanceInheritForeground(Widget child, Widget owner);
extern Boolean _XmAppearanceResetDefaultFont(Widget child, Widget provider,
                                              unsigned char kind);
extern Boolean _XmApplyAppearanceScale(Display *display, Widget root);
extern void _XmAppearanceDefaultColors(Widget parent, Pixel *background,
    Pixel *foreground, Pixel *top_shadow, Pixel *bottom_shadow, Pixel *highlight);
extern void _XmAppearanceInitializeDisplay(Widget xm_display);
extern void _XmDestroyAppearanceDisplay(Display *display);
extern Boolean _XmIsISO10646(Display *dpy,
                             XFontStruct *font);
extern XChar2b* _XmUtf8ToUcs2(char *draw_text,
                              size_t seg_len,
			      size_t *ret_str_len);

/********    End Private Function Declarations    ********/

/********    Conditionally defined macros for thread_safe Motif ******/
#if defined(XTHREADS) && defined(XUSE_MTSAFE_API)

# if defined(__GNUC__) || defined(__clang__)
#  define _XmWidgetToAppContext(w) \
        __attribute__((__unused__)) XtAppContext app = XtWidgetToApplicationContext(w)
#  define _XmDisplayToAppContext(d) \
        __attribute__((__unused__)) XtAppContext app = XtDisplayToApplicationContext(d)
# else
#  define _XmWidgetToAppContext(w) \
        XtAppContext app = XtWidgetToApplicationContext(w)
#  define _XmDisplayToAppContext(d) \
        XtAppContext app = XtDisplayToApplicationContext(d)
# endif

# define _XmAppLock(app)	XtAppLock(app)
# define _XmAppUnlock(app)	XtAppUnlock(app)
# define _XmProcessLock()	XtProcessLock()
# define _XmProcessUnlock()	XtProcessUnlock()

/* Remove use of _XtProcessLock when Xt provides API to query its MT-status */
extern void (*_XtProcessLock)(void);
# define _XmIsThreadInitialized() (_XtProcessLock)

#else

# define _XmWidgetToAppContext(w)
# define _XmDisplayToAppContext(d)
# define _XmAppLock(app)
# define _XmAppUnlock(app)
# define _XmProcessLock()
# define _XmProcessUnlock()
# define _XmIsThreadInitialized()	(FALSE)

#endif /* XTHREADS && XUSE_MTSAFE_API */


#ifdef __cplusplus
}  /* Close scope of 'extern "C"' declaration which encloses file. */
#endif

extern Boolean _XmSegmentedControlUsesModern(Widget);
extern Boolean _XmSegmentedControlDraw(Widget);

#define FIX_1396

#ifdef FIX_1381
extern Pixel _XmAssignInsensitiveColor(Widget w);
#endif

#define FIX_1375
#define FIX_1395
#define FIX_1388
#define FIX_1398
#define FIX_1402
#define FIX_1445
#define FIX_1474
#define FIX_1501
#define FIX_1521
#define FIX_1505

#endif /* _XmI_h */
/* DON'T ADD ANYTHING AFTER THIS #endif */
