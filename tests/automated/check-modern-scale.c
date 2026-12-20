/* Scale-specific paint and the underlying value/interaction contract. */
#include <X11/IntrinsicP.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <Xm/XmAll.h>
#include <Xm/ScaleP.h>
#include <Xm/ScrollBarP.h>
#include <Xm/Appearance.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c); exit(1); } } while(0)
static unsigned cases,callbacks;
static int observer_token;
static void observed(Widget w,XtPointer closure,XtPointer call) {
    CHECK(XmIsScrollBar(w));CHECK(closure==&observer_token);CHECK(call);
}

static void changed(Widget w,XtPointer c,XtPointer v) {(void)w;(void)c;CHECK(v);++callbacks;}
static unsigned mutation_first,mutation_second,mutation_third;
static int mutation_tokens[3];
static void mutation_last(Widget w,XtPointer c,XtPointer v) {
    (void)w;CHECK(c==&mutation_tokens[2]);CHECK(v);++mutation_third;
}
static void mutation_next(Widget w,XtPointer c,XtPointer v) {
    (void)w;CHECK(c==&mutation_tokens[1]);CHECK(v);++mutation_second;
}
static void mutation_start(Widget w,XtPointer c,XtPointer v) {
    CHECK(c==&mutation_tokens[0]);CHECK(v);++mutation_first;
    if(mutation_first==1) {
        XtRemoveCallback(w,XmNvalueChangedCallback,mutation_next,&mutation_tokens[1]);
        XtAddCallback(w,XmNvalueChangedCallback,mutation_last,&mutation_tokens[2]);
    }
}
static void drain(XtAppContext a,Display *d) {XSync(d,False);while(XtAppPending(a))XtAppProcessEvent(a,XtIMAll);XSync(d,False);}
static Widget scrollbar(Widget scale) {WidgetList children;Cardinal count;XtVaGetValues(scale,XmNchildren,&children,XmNnumChildren,&count,NULL);for(Cardinal i=0;i<count;++i)if(XmIsScrollBar(children[i]))return children[i];return NULL;}
static void pixels(Widget w,Boolean reverse,Boolean horizontal) {
    XmScrollBarWidget s=(XmScrollBarWidget)w;
    int x=s->scrollBar.slider_area_x,y=s->scrollBar.slider_area_y;
    int width=s->scrollBar.slider_area_width,height=s->scrollBar.slider_area_height;
    int sw=s->scrollBar.slider_width,sh=s->scrollBar.slider_height;
    int cx=s->scrollBar.slider_x+sw/2,cy=s->scrollBar.slider_y+sh/2;
    int first=horizontal?x+sw/2:y+sh/2,last=horizontal?x+width-sw+sw/2:y+height-sh+sh/2;
    XImage *im=XGetImage(XtDisplay(w),XtWindow(w),0,0,XtWidth(w),XtHeight(w),AllPlanes,ZPixmap);CHECK(im);
    Pixel accent=XtIsSensitive(w)?s->primitive.highlight_color:s->primitive.top_shadow_color;
    int mid=horizontal?cx:cy,a=(first+mid)/2,b=(last+mid)/2;
    CHECK(XGetPixel(im,horizontal?a:x+width/2,horizontal?y+height/2:a)==(reverse?s->primitive.top_shadow_color:accent));
    CHECK(XGetPixel(im,horizontal?b:x+width/2,horizontal?y+height/2:b)==(reverse?accent:s->primitive.top_shadow_color));
    CHECK(XGetPixel(im,cx,cy)==s->core.background_pixel);
    CHECK(XGetPixel(im,x,y)==s->scrollBar.trough_color);
    {
        int min_span = sw < sh ? sw : sh;
        int diam = min_span;
        if (diam > 0) {
            /* Verify top/bottom (or left/right) outer ring pixels are unclipped. */
            int ring_lo = horizontal ? (s->scrollBar.slider_y + (sh - diam) / 2)
                                     : (s->scrollBar.slider_x + (sw - diam) / 2);
            if (diam > 16) {
                /* DPI-scaled 16 px nominal diameter: scan outward from center for accent ring. */
                int lo_hit = -1, hi_hit = -1;
                int area_lo = horizontal ? y : x;
                int area_hi = horizontal ? (y + height) : (x + width);
                for (int pos = area_lo; pos < area_hi; ++pos) {
                    Pixel px = XGetPixel(im, horizontal ? cx : pos, horizontal ? pos : cy);
                    if (px == accent) {
                        if (lo_hit < 0) lo_hit = pos;
                        hi_hit = pos;
                    }
                }
                CHECK(lo_hit > area_lo && hi_hit < area_hi - 1);
            }
            (void)ring_lo;
        }
    }
    XDestroyImage(im);++cases;
}
static Pixel center_pixel(Widget w) {
    XmScrollBarWidget s=(XmScrollBarWidget)w;
    XSync(XtDisplay(w),False);
    XImage *im=XGetImage(XtDisplay(w),XtWindow(w),
        s->scrollBar.slider_x+s->scrollBar.slider_width/2,
        s->scrollBar.slider_y+s->scrollBar.slider_height/2,1,1,AllPlanes,ZPixmap);
    CHECK(im);Pixel result=XGetPixel(im,0,0);XDestroyImage(im);return result;
}
static void pointer(Widget w,const char *action,int type,int x,int y) {
    XEvent e={0};Position rx,ry;XtTranslateCoords(w,x,y,&rx,&ry);
    e.xbutton.type=type;e.xbutton.display=XtDisplay(w);e.xbutton.window=XtWindow(w);
    e.xbutton.button=Button1;e.xbutton.x=x;e.xbutton.y=y;e.xbutton.x_root=rx;e.xbutton.y_root=ry;e.xbutton.same_screen=True;
    XtCallActionProc(w,action,&e,NULL,0);
}
static void check_scale_value_readout(Widget scale, const char *label) {
    XmScaleWidget sw = (XmScaleWidget)scale;
    Widget sb = scrollbar(scale);
    Dimension w = 0, h = 0, sb_w = 0, sb_h = 0;
    Position sb_x = 0, sb_y = 0;
    Pixel bg = 0;
    XImage *img;
    unsigned ink_val = 0, ink_ghost = 0;
    CHECK(sb != NULL && XtIsRealized(scale));
    XtVaGetValues(scale, XmNwidth, &w, XmNheight, &h, XmNbackground, &bg, NULL);
    XtVaGetValues(sb, XmNx, &sb_x, XmNy, &sb_y, XmNwidth, &sb_w, XmNheight, &sb_h, NULL);
    Position vx = sw->scale.show_value_x;
    Position vy = sw->scale.show_value_y;
    Dimension vw = sw->scale.show_value_width;
    Dimension vh = sw->scale.show_value_height;
    int overlap_x = (vx < sb_x + (int)sb_w) && (sb_x < vx + (int)vw);
    int overlap_y = (vy < sb_y + (int)sb_h) && (sb_y < vy + (int)vh);
    if (vw == 0 || vh == 0 || (overlap_x && overlap_y)) {
        fprintf(stderr, "FAIL scale value %s: size=%ux%u sb=(%d,%d %ux%u) val=(%d,%d %ux%u)\n",
                label, w, h, sb_x, sb_y, sb_w, sb_h, vx, vy, vw, vh);
        exit(1);
    }
    img = XGetImage(XtDisplay(scale), XtWindow(scale), 0, 0, w, h, AllPlanes, ZPixmap);
    CHECK(img != NULL);
    for (int py = 0; py < (int)h; ++py) {
        for (int px = 0; px < (int)w; ++px) {
            if (px >= sb_x && px < sb_x + (int)sb_w && py >= sb_y && py < sb_y + (int)sb_h)
                continue;
            if (XGetPixel(img, px, py) != bg) {
                /* Allow 1px ascent/baseline tolerance around show_value box for Xft/core metrics. */
                if (px >= vx - 1 && px <= vx + (int)vw && py >= vy - 2 && py <= vy + (int)vh + 1)
                    ++ink_val;
                else
                    ++ink_ghost;
            }
        }
    }
    XDestroyImage(img);
    if (ink_val == 0 || ink_ghost != 0) {
        fprintf(stderr, "FAIL scale value pixels %s: ink_val=%u ink_ghost=%u val=(%d,%d %ux%u) sb=(%d,%d %ux%u)\n",
                label, ink_val, ink_ghost, vx, vy, vw, vh, sb_x, sb_y, sb_w, sb_h);
        exit(1);
    }
    ++cases;
}
int main(int argc,char **argv) {
    XtAppContext app;Display *d;double scales[]={1,1.5,2};
    setlocale(LC_ALL, "C.UTF-8");
    XtSetLanguageProc(NULL, NULL, NULL);
    XtToolkitInitialize();app=XtCreateApplicationContext();d=XtOpenDisplay(app,NULL,"scaleVisual","ScaleVisual",NULL,0,&argc,argv);CHECK(d);
    for(int scale=0;scale<3;++scale)for(int dark=0;dark<2;++dark)for(int horizontal=0;horizontal<2;++horizontal)for(int reverse=0;reverse<2;++reverse) {
        CHECK(XmSetDisplayScaleOverride(d,scales[scale]));CHECK(XmApplyAppearanceProfile(d,XmAPPEARANCE_CLASSIC));
        Widget shell=XtAppCreateShell("scaleVisual","ScaleVisual",applicationShellWidgetClass,d,NULL,0);
        Widget board=XtVaCreateManagedWidget("board",xmBulletinBoardWidgetClass,shell,XmNwidth,600,XmNheight,600,NULL);
        Widget scale_w=XtVaCreateManagedWidget("scale",xmScaleWidgetClass,board,XmNminimum,0,XmNmaximum,100,XmNvalue,50,
            XmNorientation,horizontal?XmHORIZONTAL:XmVERTICAL,
            XmNprocessingDirection,horizontal?(reverse?XmMAX_ON_LEFT:XmMAX_ON_RIGHT):(reverse?XmMAX_ON_TOP:XmMAX_ON_BOTTOM),
            XmNscaleWidth,horizontal?300:40,XmNscaleHeight,horizontal?40:300,NULL);
        Widget natural=XtVaCreateManagedWidget("natural",xmScaleWidgetClass,board,XmNx,320,NULL);
        Widget explicit_w=XtVaCreateManagedWidget("explicit",xmScaleWidgetClass,board,XmNx,350,XmNsliderMark,XmROUND_MARK,XmNshadowThickness,3,NULL);
        Widget thermo=XtVaCreateManagedWidget("thermo",xmScaleWidgetClass,board,XmNx,450,XmNslidingMode,XmTHERMOMETER,XmNeditable,True,NULL);
        unsigned char classic_mark,thermo_mark,mark;Dimension shadow;
        XtVaGetValues(scale_w,XmNsliderMark,&classic_mark,NULL);XtVaGetValues(thermo,XmNsliderMark,&thermo_mark,NULL);
        XtAddCallback(scale_w,XmNvalueChangedCallback,changed,NULL);XtRealizeWidget(shell);drain(app,d);
        CHECK(XmApplyAppearanceProfile(d,dark?XmAPPEARANCE_MODERN_DARK:XmAPPEARANCE_MODERN_LIGHT));drain(app,d);
        Widget w=scrollbar(scale_w);CHECK(w);XmScrollBarWidget s=(XmScrollBarWidget)w;
        /* Scale already installs its value callback; accessibility adds another
         * observer in real applications. Exercise that compiled-list shape. */
        XtAddCallback(w,XmNvalueChangedCallback,observed,&observer_token);

        XtVaGetValues(scale_w,XmNsliderMark,&mark,XmNshadowThickness,&shadow,NULL);CHECK(mark==XmNONE && shadow==0);
        XtVaGetValues(explicit_w,XmNsliderMark,&mark,XmNshadowThickness,&shadow,NULL);CHECK(mark==XmROUND_MARK && shadow==3);
        XtVaGetValues(thermo,XmNsliderMark,&mark,NULL);CHECK(mark==thermo_mark);
        Widget fresh=XtVaCreateManagedWidget("fresh",xmScaleWidgetClass,board,XmNx,300,NULL);
        drain(app,d);
        CHECK(XtWidth(natural)==XtWidth(fresh) && XtHeight(natural)==XtHeight(fresh));
        Widget natural_bar=scrollbar(natural);CHECK(natural_bar);
        CHECK(XtWidth(natural_bar)>=(Dimension)(24*scales[scale]));
        CHECK(s->scrollBar.slider_mark==XmNONE);pixels(w,reverse,horizontal);
        for(int v=20;v<=80;v+=60){XmScaleSetValue(scale_w,v);drain(app,d);pixels(w,reverse,horizontal);}
        XmScaleSetValue(scale_w,50);drain(app,d);
        int old,value;XmScaleGetValue(scale_w,&old);callbacks=0;
        int cx=s->scrollBar.slider_x+s->scrollBar.slider_width/2,cy=s->scrollBar.slider_y+s->scrollBar.slider_height/2;
        pointer(w,"Select",ButtonPress,cx,cy);
        CHECK(s->scrollBar.sliding_on && center_pixel(w)==s->primitive.highlight_color);
        XClearArea(d,XtWindow(w),0,0,0,0,True);drain(app,d);
        CHECK(center_pixel(w)==s->primitive.highlight_color);
        pointer(w,"Moved",MotionNotify,cx+(horizontal?20:0),cy+(horizontal?0:20));
        CHECK(center_pixel(w)==s->primitive.highlight_color);
        CHECK(horizontal?s->scrollBar.slider_x+s->scrollBar.slider_width/2==cx+20:
                         s->scrollBar.slider_y+s->scrollBar.slider_height/2==cy+20);
        /* Both movement directions must paint before release/expose can repair it. */
        pointer(w,"Moved",MotionNotify,cx-(horizontal?20:0),cy-(horizontal?0:20));
        CHECK(center_pixel(w)==s->primitive.highlight_color);
        CHECK(horizontal?s->scrollBar.slider_x+s->scrollBar.slider_width/2==cx-20:
                         s->scrollBar.slider_y+s->scrollBar.slider_height/2==cy-20);
        pointer(w,"Release",ButtonRelease,cx-(horizontal?20:0),cy-(horizontal?0:20));drain(app,d);
        XmScaleGetValue(scale_w,&value);CHECK(value!=old && callbacks==1);pixels(w,reverse,horizontal);
        XEvent key={0};String parameter=horizontal?"left":"up";key.xkey.type=KeyPress;key.xkey.display=d;key.xkey.window=XtWindow(w);
        old=value;XtCallActionProc(w,"IncrementUpOrLeft",&key,&parameter,1);drain(app,d);XmScaleGetValue(scale_w,&value);CHECK(value!=old);pixels(w,reverse,horizontal);
        XSetInputFocus(d,XtWindow(shell),RevertToParent,CurrentTime);drain(app,d);
        CHECK(XmProcessTraversal(w,XmTRAVERSE_CURRENT));drain(app,d);
        CHECK(s->primitive.highlighted);
        XImage *focused=XGetImage(d,XtWindow(w),0,0,1,1,AllPlanes,ZPixmap);CHECK(focused);
        CHECK(XGetPixel(focused,0,0)==s->primitive.highlight_color);XDestroyImage(focused);
        pixels(w,reverse,horizontal);
        XtSetSensitive(scale_w,False);drain(app,d);pixels(w,reverse,horizontal);
        XtSetSensitive(scale_w,True);drain(app,d);
        cx=s->scrollBar.slider_x+s->scrollBar.slider_width/2;
        cy=s->scrollBar.slider_y+s->scrollBar.slider_height/2;
        pointer(w,"Select",ButtonPress,cx,cy);CHECK(s->scrollBar.sliding_on);
        XtSetSensitive(scale_w,False);drain(app,d);
        CHECK(!s->scrollBar.sliding_on && !(s->scrollBar.flags & KEYBOARD_GRABBED));
        XtSetSensitive(scale_w,True);drain(app,d);pixels(w,reverse,horizontal);
        callbacks=0;pointer(w,"Release",ButtonRelease,cx,cy);CHECK(callbacks==0);
        CHECK(!(s->scrollBar.add_flags & INTERACTION_ACTIVE));
        /* Read-only changes must also end an armed drag without a late callback. */
        pointer(w,"Select",ButtonPress,cx,cy);CHECK(s->scrollBar.sliding_on);
        XtVaSetValues(scale_w,XmNeditable,False,NULL);drain(app,d);
        CHECK(!s->scrollBar.sliding_on && !s->scrollBar.timer);
        CHECK(!(s->scrollBar.add_flags & INTERACTION_ACTIVE));
        XtVaSetValues(scale_w,XmNeditable,True,NULL);drain(app,d);
        callbacks=0;pointer(w,"Release",ButtonRelease,cx,cy);CHECK(callbacks==0);
        /* Escape restores the start value, even if no keyboard grab is held. */
        XmScaleGetValue(scale_w,&old);
        pointer(w,"Select",ButtonPress,cx,cy);
        XtUngrabKeyboard(w,CurrentTime);s->scrollBar.flags &= ~KEYBOARD_GRABBED;
        pointer(w,"Moved",MotionNotify,cx+(horizontal?20:0),cy+(horizontal?0:20));
        pointer(w,"CancelDrag",KeyPress,cx,cy);drain(app,d);
        XmScaleGetValue(scale_w,&value);CHECK(value==old);
        CHECK(!s->scrollBar.sliding_on && !(s->scrollBar.add_flags & INTERACTION_ACTIVE));
        pixels(w,reverse,horizontal);
        callbacks=0;pointer(w,"Release",ButtonRelease,cx,cy);CHECK(callbacks==0);
        /* Native tick gadgets remain within the allocated scale. */
        XmScaleSetTicks(scale_w,25,1,0,8,4,0);drain(app,d);
        WidgetList tick_children;Cardinal tick_count;
        XtVaGetValues(scale_w,XmNchildren,&tick_children,XmNnumChildren,&tick_count,NULL);
        unsigned ticks=0;int tick_first=100000,tick_last=-1;
        for(Cardinal k=0;k<tick_count;++k) if(XmIsSeparatorGadget(tick_children[k])) {
            Widget tick=tick_children[k];++ticks;
            int middle=horizontal?XtX(tick)+XtWidth(tick)/2:XtY(tick)+XtHeight(tick)/2;
            if(middle<tick_first)tick_first=middle;
            if(middle>tick_last)tick_last=middle;

            CHECK(XtX(tick)>=0 && XtY(tick)>=0);
            CHECK(XtX(tick)+XtWidth(tick)<=XtWidth(scale_w));
            CHECK(XtY(tick)+XtHeight(tick)<=XtHeight(scale_w));
        }
        int lead=horizontal?XtX(w)+s->scrollBar.slider_area_x+s->scrollBar.slider_width/2:
                            XtY(w)+s->scrollBar.slider_area_y+s->scrollBar.slider_height/2;
        int trail=horizontal?XtX(w)+s->scrollBar.slider_area_x+s->scrollBar.slider_area_width-s->scrollBar.slider_width+s->scrollBar.slider_width/2:
                             XtY(w)+s->scrollBar.slider_area_y+s->scrollBar.slider_area_height-s->scrollBar.slider_height+s->scrollBar.slider_height/2;
        if(abs(tick_first-lead)>1 || abs(tick_last-trail)>1)
            fprintf(stderr,"ticks scale=%g horizontal=%d actual=%d,%d expected=%d,%d\n",scales[scale],horizontal,tick_first,tick_last,lead,trail);
        CHECK(abs(tick_first-lead)<=1 && abs(tick_last-trail)<=1);
        CHECK(ticks==9);pixels(w,reverse,horizontal);

        CHECK(XmApplyAppearanceProfile(d,XmAPPEARANCE_CLASSIC));drain(app,d);XtVaGetValues(scale_w,XmNsliderMark,&mark,NULL);CHECK(mark==classic_mark);
        XtDestroyWidget(shell);drain(app,d);
    }
    CHECK(XmApplyAppearanceProfile(d,XmAPPEARANCE_MODERN_LIGHT));
    CHECK(XmSetDisplayScaleOverride(d,1.5));
    Widget dpi_shell=XtAppCreateShell("scaleDpi","ScaleDpi",applicationShellWidgetClass,d,NULL,0);
    Widget dpi_board=XtVaCreateManagedWidget("board",xmBulletinBoardWidgetClass,dpi_shell,XmNwidth,600,XmNheight,600,NULL);
    XFontStruct *font=XLoadQueryFont(d,"fixed");CHECK(font);
    XmFontList fonts=XmFontListCreate(font,XmFONTLIST_DEFAULT_TAG);CHECK(fonts);
    Widget dpi_scale=XtVaCreateManagedWidget("natural",xmScaleWidgetClass,dpi_board,XmNfontList,fonts,NULL);
    Widget fixed_scale=XtVaCreateManagedWidget("fixed",xmScaleWidgetClass,dpi_board,XmNx,300,XmNfontList,fonts,
        XmNwidth,117,XmNheight,231,XmNscaleWidth,27,XmNscaleHeight,173,NULL);
    Widget mutation=XtVaCreateManagedWidget("mutation",xmScrollBarWidgetClass,dpi_board,
        XmNx,450,XmNvalue,0,XmNmaximum,100,XmNsliderSize,10,NULL);
    XtAddCallback(mutation,XmNvalueChangedCallback,mutation_start,&mutation_tokens[0]);
    XtAddCallback(mutation,XmNvalueChangedCallback,mutation_next,&mutation_tokens[1]);
    XmFontListFree(fonts);XtRealizeWidget(dpi_shell);drain(app,d);
    XmScrollBarSetValues(mutation,10,10,1,10,True);
    CHECK(mutation_first==1 && mutation_second==1 && mutation_third==0);
    XmScrollBarSetValues(mutation,20,10,1,10,True);
    CHECK(mutation_first==2 && mutation_second==1 && mutation_third==1);

    CHECK(XmSetDisplayScaleOverride(d,2));drain(app,d);
    CHECK(XtWidth(scrollbar(dpi_scale))>=48);
    CHECK(XtWidth(fixed_scale)==117 && XtHeight(fixed_scale)==231);
    for(unsigned i=0;i<3;++i) {
        double factor=(double[]){1,1.5,2}[i];
        CHECK(XmSetDisplayScaleOverride(d,factor));drain(app,d);
        CHECK(XtWidth(scrollbar(dpi_scale))>=(Dimension)(24*factor));
        CHECK(XtWidth(fixed_scale)==117 && XtHeight(fixed_scale)==231);
    }
    Dimension locked_width=XtWidth(dpi_scale);
    XtVaSetValues(dpi_scale,XmNwidth,locked_width,NULL);
    CHECK(XmSetDisplayScaleOverride(d,1));drain(app,d);CHECK(XtWidth(dpi_scale)==locked_width);
    for(unsigned size=1;size<=16;++size) {
        XtResizeWidget(dpi_scale,size,size,0);drain(app,d);
        Widget tiny_bar=scrollbar(dpi_scale);CHECK(tiny_bar);
        XClearArea(d,XtWindow(tiny_bar),0,0,0,0,True);drain(app,d);
        XmScaleSetValue(dpi_scale,size*5);drain(app,d);
        ++cases;
    }
    XtDestroyWidget(dpi_shell);drain(app,d);XFreeFont(d,font);

    /* Exercise horizontal, vertical (LTR/RTL), NEAR_SLIDER/NEAR_BORDER, and
     * XmFONT_IS_FONTSET value readouts across slider moves without overlap,
     * ghost pixels, or null font_struct dereference in core-font builds. */
    {
        CHECK(XmSetDisplayScaleOverride(d, 1.0));
        CHECK(XmApplyAppearanceProfile(d, XmAPPEARANCE_MODERN_LIGHT));
        Widget vshell = XtAppCreateShell("scaleValues", "ScaleValues",
                                         applicationShellWidgetClass, d, NULL, 0);
        Widget vrc = XtVaCreateManagedWidget("vrc", xmRowColumnWidgetClass, vshell,
                                             XmNorientation, XmHORIZONTAL,
                                             XmNspacing, 16, NULL);
        Arg rargs[2];
        XtSetArg(rargs[0], XmNfontName, "-*-helvetica-bold-r-normal--18-*-*-*-*-*-*-*,fixed,*");
        XtSetArg(rargs[1], XmNfontType, XmFONT_IS_FONTSET);
        XmRendition rend = XmRenditionCreate(vshell, XmFONTLIST_DEFAULT_TAG, rargs, 2);
        CHECK(rend != NULL);
        XmRenderTable fs_rt = XmRenderTableAddRenditions(NULL, &rend, 1, XmMERGE_NEW);
        XmRenditionFree(rend);
        CHECK(fs_rt != NULL);

        Widget h_slider = XtVaCreateManagedWidget("h_slider", xmScaleWidgetClass, vrc,
            XmNorientation, XmHORIZONTAL, XmNshowValue, XmNEAR_SLIDER,
            XmNminimum, 0, XmNmaximum, 1000, XmNdecimalPoints, 1, XmNvalue, 517,
            XmNscaleWidth, 200, NULL);
        Widget h_border = XtVaCreateManagedWidget("h_border", xmScaleWidgetClass, vrc,
            XmNorientation, XmHORIZONTAL, XmNshowValue, XmNEAR_BORDER,
            XmNminimum, 0, XmNmaximum, 1000, XmNdecimalPoints, 1, XmNvalue, 517,
            XmNscaleWidth, 200, NULL);
        Widget v_slider = XtVaCreateManagedWidget("v_slider", xmScaleWidgetClass, vrc,
            XmNorientation, XmVERTICAL, XmNshowValue, XmNEAR_SLIDER,
            XmNminimum, 0, XmNmaximum, 1000, XmNdecimalPoints, 1, XmNvalue, 517,
            XmNscaleHeight, 200, NULL);
        Widget v_border = XtVaCreateManagedWidget("v_border", xmScaleWidgetClass, vrc,
            XmNorientation, XmVERTICAL, XmNshowValue, XmNEAR_BORDER,
            XmNminimum, 0, XmNmaximum, 1000, XmNdecimalPoints, 1, XmNvalue, 517,
            XmNscaleHeight, 200, NULL);
        Widget h_fs = XtVaCreateManagedWidget("h_fs", xmScaleWidgetClass, vrc,
            XmNorientation, XmHORIZONTAL, XmNshowValue, XmNEAR_SLIDER,
            XmNrenderTable, fs_rt, XmNminimum, 0, XmNmaximum, 1000,
            XmNdecimalPoints, 1, XmNvalue, 517, XmNscaleWidth, 220, NULL);
        Widget v_fs = XtVaCreateManagedWidget("v_fs", xmScaleWidgetClass, vrc,
            XmNorientation, XmVERTICAL, XmNshowValue, XmNEAR_SLIDER,
            XmNrenderTable, fs_rt, XmNminimum, 0, XmNmaximum, 1000,
            XmNdecimalPoints, 1, XmNvalue, 517, XmNscaleHeight, 220, NULL);
        Widget v_rtl = XtVaCreateManagedWidget("v_rtl", xmScaleWidgetClass, vrc,
            XmNorientation, XmVERTICAL, XmNshowValue, XmNEAR_SLIDER,
            XmNlayoutDirection, XmRIGHT_TO_LEFT, XmNrenderTable, fs_rt,
            XmNminimum, 0, XmNmaximum, 1000, XmNdecimalPoints, 1, XmNvalue, 517,
            XmNscaleHeight, 220, NULL);

        XtRealizeWidget(vshell);
        drain(app, d);
        check_scale_value_readout(h_slider, "h_slider@517");
        check_scale_value_readout(h_border, "h_border@517");
        check_scale_value_readout(v_slider, "v_slider@517");
        check_scale_value_readout(v_border, "v_border@517");
        check_scale_value_readout(h_fs, "h_fontset@517");
        check_scale_value_readout(v_fs, "v_fontset@517");
        check_scale_value_readout(v_rtl, "v_rtl_fontset@517");

        XmScaleSetValue(h_slider, 123);
        XmScaleSetValue(v_slider, 123);
        XmScaleSetValue(h_fs, 888);
        XmScaleSetValue(v_fs, 111);
        XmScaleSetValue(v_rtl, 999);
        drain(app, d);
        check_scale_value_readout(h_slider, "h_slider@123");
        check_scale_value_readout(v_slider, "v_slider@123");
        check_scale_value_readout(h_fs, "h_fontset@888");
        check_scale_value_readout(v_fs, "v_fontset@111");
        check_scale_value_readout(v_rtl, "v_rtl_fontset@999");

        XmRenderTableFree(fs_rt);
        XtDestroyWidget(vshell);
        drain(app, d);
    }

    /* Verify XmColorObj modern surface harmonization and XmForm geometry refresh
     * for XmScale, standalone XmScrollBar, and List-backed XmScrolledWindow in a
     * fresh process before _XmColorObjClassInitialize caches screen state. */
    XtCloseDisplay(d);
    XtDestroyApplicationContext(app);
    {
        pid_t pid = fork();
        CHECK(pid >= 0);
        if (pid == 0) {
            Display *srv = XOpenDisplay(NULL);
            CHECK(srv != NULL);
            Colormap scmap = DefaultColormap(srv, DefaultScreen(srv));
            Window cowner = XCreateSimpleWindow(srv, DefaultRootWindow(srv),
                                                0, 0, 1, 1, 0, 0, 0);
            Atom a_pset = XInternAtom(srv, "SDT Pixel Set", False);
            Atom a_cust = XInternAtom(srv, "Customize Data:0", False);
            static const char *const slot_hex[8][5] = {
                {"#eda864", "#ffffff", "#f8dec4", "#9b5b1c", "#ca8f55"},
                {"#999999", "#ffffff", "#d2d2d2", "#4d4d4d", "#828282"},
                {"#8998ab", "#ffffff", "#cadef5", "#444c56", "#748191"},
                {"#6b7080", "#ffffff", "#bbc0cf", "#363840", "#5b5f6d"},
                {"#c4b2a8", "#000000", "#eae2dd", "#66574f", "#a7978f"},
                {"#458196", "#ffffff", "#a5cad7", "#203c46", "#3b6e80"},
                {"#b7878d", "#ffffff", "#e3cfd1", "#624044", "#9c7378"},
                {"#9db0c5", "#000000", "#dce4ec", "#4d5b6a", "#8596a7"}
            };
            char blob[1400];
            char *p = blob;
            memcpy(p, "1_", 2);
            p += 2;
            for (int i = 0; i < 8; ++i) {
                XColor cols[5], exact;
                for (int c = 0; c < 5; ++c)
                    CHECK(XAllocNamedColor(srv, scmap, slot_hex[i][c], &cols[c], &exact));
                int n = snprintf(p, (size_t)(blob + sizeof(blob) - p),
                                 "%lx_%lx_%lx_%lx_%lx_",
                                 (unsigned long)cols[0].pixel,
                                 (unsigned long)cols[1].pixel,
                                 (unsigned long)cols[2].pixel,
                                 (unsigned long)cols[3].pixel,
                                 (unsigned long)cols[4].pixel);
                CHECK(n > 0);
                p += n;
            }
            *p++ = '1';
            XChangeProperty(srv, cowner, a_pset, XA_STRING, 8, PropModeReplace,
                            (const unsigned char *)blob, (int)(p - blob));
            XSetSelectionOwner(srv, a_cust, cowner, CurrentTime);
            XSync(srv, False);

            XtToolkitInitialize();
            XtAppContext capp = XtCreateApplicationContext();
            int co_argc = 1;
            char *co_argv[] = { argv[0], NULL };
            Display *cdpy = XtOpenDisplay(capp, NULL, "scaleColorObj", "ScaleColorObj",
                                          NULL, 0, &co_argc, co_argv);
            CHECK(cdpy != NULL);
            Widget cshell = XtAppCreateShell("scaleColorObj", "ScaleColorObj",
                                             applicationShellWidgetClass,
                                             cdpy, NULL, 0);
            Widget cform = XtVaCreateManagedWidget("cform", xmFormWidgetClass, cshell,
                                                   XmNwidth, 400, XmNheight, 320, NULL);
            Widget cscale = XtVaCreateManagedWidget(
                "cscale", xmScaleWidgetClass, cform,
                XmNorientation, XmHORIZONTAL,
                XmNhighlightThickness, 1,
                XmNshadowThickness, 0,
                XmNvalue, 68,
                XmNtopAttachment, XmATTACH_FORM,
                XmNtopOffset, 8,
                XmNleftAttachment, XmATTACH_FORM,
                XmNrightAttachment, XmATTACH_FORM,
                NULL);
            Widget dt_scale = XtVaCreateManagedWidget(
                "dtScale", xmScaleWidgetClass, cform,
                XmNorientation, XmHORIZONTAL,
                XmNhighlightThickness, 2,
                XmNvalue, 50,
                XmNtopAttachment, XmATTACH_WIDGET,
                XmNtopWidget, cscale,
                XmNtopOffset, 8,
                XmNleftAttachment, XmATTACH_FORM,
                XmNrightAttachment, XmATTACH_FORM,
                NULL);
            Widget standalone_sb = XtVaCreateManagedWidget(
                "standaloneSB", xmScrollBarWidgetClass, cform,
                XmNorientation, XmHORIZONTAL,
                XmNtopAttachment, XmATTACH_WIDGET,
                XmNtopWidget, dt_scale,
                XmNtopOffset, 8,
                XmNleftAttachment, XmATTACH_FORM,
                XmNrightAttachment, XmATTACH_FORM,
                NULL);
            Widget ctf = XtVaCreateManagedWidget(
                "ctf", xmTextFieldWidgetClass, cform,
                XmNtopAttachment, XmATTACH_WIDGET,
                XmNtopWidget, standalone_sb,
                XmNtopOffset, 8,
                XmNleftAttachment, XmATTACH_FORM,
                NULL);
            Widget clist = XmCreateScrolledList(cform, "clist", NULL, 0);
            XtVaSetValues(XtParent(clist),
                          XmNtopAttachment, XmATTACH_WIDGET,
                          XmNtopWidget, ctf,
                          XmNtopOffset, 8,
                          XmNleftAttachment, XmATTACH_FORM,
                          XmNrightAttachment, XmATTACH_FORM,
                          XmNbottomAttachment, XmATTACH_FORM,
                          NULL);
            XtManageChild(clist);
            XtRealizeWidget(cshell);
            drain(capp, cdpy);

            /* Verify ColorObj actually bound non-fallback CDE palette pixels. */
            Pixel init_form_bg = 0;
            XtVaGetValues(cform, XmNbackground, &init_form_bg, NULL);
            XColor qc = { .pixel = init_form_bg };
            XQueryColor(cdpy, DefaultColormap(cdpy, DefaultScreen(cdpy)), &qc);
            CHECK((qc.red >> 8) == 0xc4 || (qc.red >> 8) == 0x45);

            /* Even when highlightThickness=1 and shadowThickness=0 were already set
             * in classic mode, switching to modern_light must refresh Scale height
             * from classic (17) to modern (26) via _XmScaleRefreshGeometry. */
            CHECK(XtHeight(cscale) == 17);
            for (int dark_mode = 0; dark_mode < 2; ++dark_mode) {
                CHECK(XmApplyAppearanceProfile(
                    cdpy, dark_mode ? XmAPPEARANCE_MODERN_DARK
                                    : XmAPPEARANCE_MODERN_LIGHT));
                drain(capp, cdpy);

                Widget fresh_co = XtVaCreateManagedWidget(
                    "freshCo", xmScaleWidgetClass, cform,
                    XmNorientation, XmHORIZONTAL,
                    XmNvalue, 42,
                    XmNleftAttachment, XmATTACH_FORM,
                    XmNrightAttachment, XmATTACH_FORM,
                    XmNtopAttachment, XmATTACH_FORM,
                    XmNtopOffset, 180,
                    NULL);
                drain(capp, cdpy);

                CHECK(XtHeight(cscale) >= 26);
                CHECK(XtHeight(dt_scale) >= 28);
                CHECK(XtHeight(fresh_co) >= 26);

                Pixel surf_bg = 0, tf_bg = 0, list_bg = 0;
                XtVaGetValues(cform, XmNbackground, &surf_bg, NULL);
                XtVaGetValues(ctf, XmNbackground, &tf_bg, NULL);
                XtVaGetValues(clist, XmNbackground, &list_bg, NULL);
                CHECK(surf_bg != tf_bg);

                Widget scales_to_check[3] = {cscale, dt_scale, fresh_co};
                for (int k = 0; k < 3; ++k) {
                    Widget sb_k = scrollbar(scales_to_check[k]);
                    CHECK(sb_k != NULL);
                    XmScrollBarWidget sbw_k = (XmScrollBarWidget)sb_k;
                    Pixel sc_bg = 0, sb_bg = 0, sb_trough = 0;
                    XtVaGetValues(scales_to_check[k], XmNbackground, &sc_bg, NULL);
                    XtVaGetValues(sb_k, XmNbackground, &sb_bg,
                                  XmNtroughColor, &sb_trough, NULL);
                    CHECK(sc_bg == surf_bg);
                    CHECK(sb_bg == surf_bg);
                    CHECK(sb_trough == surf_bg);
                    CHECK(sbw_k->primitive.shadow_thickness == 0);
                    pixels(sb_k, False, True);
                }

                Pixel ssb_bg = 0, ssb_trough = 0;
                XtVaGetValues(standalone_sb, XmNbackground, &ssb_bg,
                              XmNtroughColor, &ssb_trough, NULL);
                CHECK(ssb_bg == surf_bg);
                CHECK(ssb_trough == surf_bg);

                Widget list_vbar = NULL;
                XtVaGetValues(XtParent(clist), XmNverticalScrollBar, &list_vbar, NULL);
                if (list_vbar != NULL) {
                    Pixel lv_bg = 0, lv_trough = 0;
                    XtVaGetValues(list_vbar, XmNbackground, &lv_bg,
                                  XmNtroughColor, &lv_trough, NULL);
                    CHECK(lv_bg == list_bg);
                    CHECK(lv_trough == list_bg);
                }

                XtDestroyWidget(fresh_co);
                drain(capp, cdpy);
            }

            CHECK(XmApplyAppearanceProfile(cdpy, XmAPPEARANCE_CLASSIC));
            drain(capp, cdpy);
            CHECK(XtHeight(cscale) == 17);

            XtDestroyWidget(cshell);
            XtCloseDisplay(cdpy);
            XtDestroyApplicationContext(capp);
            XCloseDisplay(srv);
            _exit(0);
        }
        int status = 0;
        CHECK(waitpid(pid, &status, 0) == pid);
        CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
        ++cases;
    }

    printf("PASS modern scale: %u paint and interaction cases\n",cases);return 0;
}
