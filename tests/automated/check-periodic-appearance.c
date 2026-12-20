/* Exercise the real demo startup and Mrm hierarchy, replacing only its loop. */
#include <X11/Intrinsic.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#include <X11/Xresource.h>
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <Xm/Calendar.h>
#include <Xm/CascadeB.h>
#include <Xm/CascadeBG.h>
#include <Xm/DialogS.h>
#include <Xm/FileSB.h>
#include <Xm/Frame.h>
#include <Xm/Label.h>
#include <Xm/LabelG.h>
#include <Xm/ListP.h>
#include <Xm/MessageB.h>
#include <Xm/Notebook.h>
#include <Xm/PushBP.h>
#include <Xm/RowColumn.h>
#include <Xm/ScaleP.h>
#ifdef USE_XFT
#include <X11/Xft/Xft.h>
#endif
#include <Xm/XmStringI.h>
static void CheckDialogArtwork(Widget root, Boolean modern)
{
    const char *svg_setting = getenv("PERIODIC_EXPECT_SVG");
    Boolean svg = svg_setting && !strcmp(svg_setting, "1");
    const char *widgets[] = {"*templatePick", "*infoPick", "*warningPick",
        "*errorPick", "*questionPick", "*workingPick", "*filePick",
        "*selectPick", "*promptPick"};
    const char *images[] = {"dialog_template", "dialog_information",
        "dialog_warning", "dialog_error", "dialog_question", "dialog_working",
        "dialog_file", "dialog_selection", "dialog_prompt"};
    for (Cardinal i = 0; i < XtNumber(widgets); ++i) {
        Widget item = XtNameToWidget(root, (char *)widgets[i]);
        Pixel foreground, background;
        Pixmap actual, vector;
        int depth;
        assert(item);
        XtVaGetValues(item, XmNforeground, &foreground,
            XmNbackground, &background, XmNlargeIconPixmap, &actual, NULL);
        XtVaGetValues(XtParent(item), XmNdepth, &depth, NULL);
        assert(actual != None && actual != XmUNSPECIFIED_PIXMAP);
        vector = XmGetScaledPixmap(item, (char *)images[i], foreground,
                                  background, depth, 0.0);
        assert((vector != XmUNSPECIFIED_PIXMAP) == svg);
        if (vector != XmUNSPECIFIED_PIXMAP) {
            assert(modern ? actual == vector : actual != vector);
            XmDestroyPixmap(XtScreen(item), vector);
        }
    }
}

static void VerifyApplication(XtAppContext context);
#define XtAppMainLoop VerifyApplication
#define main PeriodicMain
#include "../../demos/programs/periodic/periodic.c"
#undef main
#undef XtAppMainLoop

static void DrainLayout(XtAppContext context)
{
    unsigned events=0;
    XSync(XtDisplay(shell),False);
    while(XtAppPending(context)) {
        assert(++events<10000);
        XtAppProcessEvent(context,XtIMAll);
        XSync(XtDisplay(shell),False);
    }
}

/* Exercise the actual UIL button's action path and callback, not a clone. */
static void CheckPushFeedback(XtAppContext context, XmAppearanceProfile profile)
{
    Widget button = XtNameToWidget(shell, "*pushButton");
    XmString initial, stopped, restarted;
    Pixel background, arm;
    Dimension highlight, shadow;
    Position rx, ry;
    XEvent event = {0};
    assert(button && XtHasCallbacks(button, XmNactivateCallback) == XtCallbackHasSome);
    XtVaGetValues(button, XmNlabelString, &initial, XmNbackground, &background,
        XmNarmColor, &arm, XmNhighlightThickness, &highlight,
        XmNshadowThickness, &shadow, NULL);
    /* Bring the actual sample into view before recording pointer coordinates. */
    assert(XmProcessTraversal(button, XmTRAVERSE_CURRENT));
    DrainLayout(context);
    event.xbutton.type = ButtonPress;
    event.xbutton.display = XtDisplay(button);
    event.xbutton.window = XtWindow(button);
    event.xbutton.button = Button1;
    event.xbutton.same_screen = True;
    event.xbutton.x = XtWidth(button)/2;
    event.xbutton.y = XtHeight(button)/2;
    XtTranslateCoords(button,event.xbutton.x,event.xbutton.y,&rx,&ry);
    event.xbutton.x_root=rx;event.xbutton.y_root=ry;
    XTestFakeMotionEvent(XtDisplay(button), DefaultScreen(XtDisplay(button)), rx, ry, 0);
    XTestFakeButtonEvent(XtDisplay(button), Button1, True, 0);
    DrainLayout(context);
    assert(((XmPushButtonWidget)button)->pushbutton.armed);
    if(profile == XmAPPEARANCE_MODERN_LIGHT || profile == XmAPPEARANCE_MODERN_DARK) {
        XImage *image=XGetImage(XtDisplay(button),XtWindow(button),0,0,
            XtWidth(button),XtHeight(button),AllPlanes,ZPixmap);
        assert(image && arm != background);
        assert(XGetPixel(image,XtWidth(button)/2,highlight+shadow+1)==arm);
        XDestroyImage(image);
    }
    event.xbutton.type=ButtonRelease;
    XTestFakeButtonEvent(XtDisplay(button), Button1, False, 0);
    DrainLayout(context);
    assert(!((XmPushButtonWidget)button)->pushbutton.armed);
    XtVaGetValues(button,XmNlabelString,&stopped,NULL);
    assert(!XmStringCompare(initial,stopped));
    if(profile == XmAPPEARANCE_MODERN_LIGHT || profile == XmAPPEARANCE_MODERN_DARK) {
        /* Move pointer off the button so WP-49 hover fill clears back to background. */
        XTestFakeMotionEvent(XtDisplay(button), DefaultScreen(XtDisplay(button)), 0, 0, 0);
        DrainLayout(context);
        XImage *image=XGetImage(XtDisplay(button),XtWindow(button),0,0,
            XtWidth(button),XtHeight(button),AllPlanes,ZPixmap);
        assert(image && XGetPixel(image,XtWidth(button)/2,highlight+shadow+1)==background);
        XDestroyImage(image);
        /* Restore pointer to the button so Xvfb PointerRoot delivers XK_space. */
        XTestFakeMotionEvent(XtDisplay(button), DefaultScreen(XtDisplay(button)), rx, ry, 0);
        DrainLayout(context);
    }
    KeyCode key = XKeysymToKeycode(XtDisplay(button), XK_space);
    assert(key);
    XTestFakeKeyEvent(XtDisplay(button), key, True, 0);
    XTestFakeKeyEvent(XtDisplay(button), key, False, 0);
    DrainLayout(context);
    XtVaGetValues(button,XmNlabelString,&restarted,NULL);
    assert(XmStringCompare(initial,restarted));
    XmStringFree(initial);XmStringFree(stopped);XmStringFree(restarted);
}

static Dimension FontHeight(Widget widget)
{
    XmRenderTable table=NULL;Dimension width,height;
    XmString text=XmStringCreateLocalized("Ag");
    XtVaGetValues(widget,XmNrenderTable,&table,NULL);
    assert(table);XmStringExtent(table,text,&width,&height);XmStringFree(text);
    return height;
}

#ifdef USE_XFT
static Boolean FontFamily(Widget widget, char *family, int *weight)
{
    XmRenderTable table;XmStringTag *tags=NULL;Boolean found=False;
    XtVaGetValues(widget,XmNrenderTable,&table,NULL);
    int count=XmRenderTableGetTags(table,&tags);
    for(int i=0;i<count;i++) {
        XmRendition rendition=XmRenderTableGetRendition(table,tags[i]);
        XmFontType type;XftFont *font=NULL;Arg args[2];
        XtSetArg(args[0],XmNfontType,&type);XtSetArg(args[1],XmNxftFont,&font);
        XmRenditionRetrieve(rendition,args,2);
        if(!found && type==XmFONT_IS_XFT && font && (unsigned long)font!=XmAS_IS) {
            FcChar8 *name;
            if(FcPatternGetString(font->pattern,FC_FAMILY,0,&name)==FcResultMatch) {
                snprintf(family,256,"%s",name);*weight=0;
                FcPatternGetInteger(font->pattern,FC_WEIGHT,0,weight);found=True;
            }
        }
        XmRenditionFree(rendition);XtFree(tags[i]);
    }
    XtFree((char *)tags);return found;
}
#endif

static void CheckOverviewBounds(void);

static void CheckFontLayout(void)
{
    const char *menus[]={"*fileCascade","*editCascade","*viewCascade","*optionsCascade","*helpCascade"};
    for(Cardinal i=0;i<XtNumber(menus);i++) {
        Widget item=XtNameToWidget(shell,(char *)menus[i]);XtWidgetGeometry preferred={0};Dimension width,height;
        assert(item);XtQueryGeometry(item,NULL,&preferred);XtVaGetValues(item,XmNwidth,&width,XmNheight,&height,NULL);
        assert(!(preferred.request_mode & CWWidth) || width>=preferred.width);
        assert(!(preferred.request_mode & CWHeight) || height>=preferred.height);
    }
    Widget container=XtNameToWidget(shell,"*dialogContainer");WidgetList children;Cardinal count;
    assert(container);XtVaGetValues(container,XmNchildren,&children,XmNnumChildren,&count,NULL);
    for(Cardinal i=0;i<count;i++)for(Cardinal j=i+1;j<count;j++)
        if(XmIsIconGadget(children[i]) && XmIsIconGadget(children[j])) {
            Position ax,ay,bx,by;Dimension aw,ah,bw,bh;
            XtVaGetValues(children[i],XmNx,&ax,XmNy,&ay,XmNwidth,&aw,XmNheight,&ah,NULL);
            XtVaGetValues(children[j],XmNx,&bx,XmNy,&by,XmNwidth,&bw,XmNheight,&bh,NULL);
            assert(!(ax<bx+bw && bx<ax+aw && ay<by+bh && by<ay+ah));
        }
}

static void CheckFontChoices(XtAppContext context)
{
    const char *names[]={"*pushButton","*titleLabel","*smallFontButton","*textFrame","*infoDialog*OK"};
    Widget targets[XtNumber(names)];Dimension medium[XtNumber(names)],small[XtNumber(names)];
    double scale_before=1.0,scale_after=1.0;
    XmAppearanceProfile profile_before,profile_after;
    assert(XmGetWidgetScale(shell,&scale_before));
    assert(XmGetAppearanceProfile(XtDisplay(shell),&profile_before));
    for(Cardinal i=0;i<XtNumber(names);i++) {
        targets[i]=XtNameToWidget(shell,(char *)names[i]);
        if(i==3) { WidgetList children;Cardinal count;XtVaGetValues(targets[i],XmNchildren,&children,XmNnumChildren,&count,NULL);
            for(Cardinal j=0;j<count;j++)if(XmIsText(children[j])) { targets[i]=children[j];break; } }
        if(i==4)targets[i]=XmMessageBoxGetChild(XtNameToWidget(shell,"*infoDialog"),XmDIALOG_OK_BUTTON);
        assert(targets[i]);medium[i]=FontHeight(targets[i]);
    }
#ifdef USE_XFT
    char original_family[256];int original_weight;
    Boolean check_family=FontFamily(targets[1],original_family,&original_weight);
#endif
    Widget choice=XtNameToWidget(shell,"*smallFontButton");
    assert(XtHasCallbacks(choice,XmNactivateCallback)==XtCallbackHasSome);
    XtCallCallbacks(choice,XmNactivateCallback,NULL);DrainLayout(context);
    for(Cardinal i=0;i<XtNumber(names);i++) { small[i]=FontHeight(targets[i]);if(small[i]>=medium[i])fprintf(stderr,"font target %s small=%u medium=%u\n",names[i],small[i],medium[i]);assert(small[i]<medium[i]); }
    XtCallCallbacks(XtNameToWidget(shell,"*largeFontButton"),XmNactivateCallback,NULL);DrainLayout(context);
    for(Cardinal i=0;i<XtNumber(names);i++)assert(FontHeight(targets[i])>medium[i]);
#ifdef USE_XFT
    if(check_family) { char family[256];int weight;
        assert(FontFamily(targets[1],family,&weight));
        assert(!strcmp(family,original_family) && weight==original_weight);
    }
#endif
    CheckFontLayout();
    if(XtNameToWidget(shell,"*overviewScroll"))CheckOverviewBounds();
    XtCallCallbacks(XtNameToWidget(shell,"*mediumFontButton"),XmNactivateCallback,NULL);DrainLayout(context);
    for(Cardinal i=0;i<XtNumber(names);i++)assert(FontHeight(targets[i])==medium[i]);
    /* Repeat to detect cumulative resizing or a baseline replaced by Large. */
    XtCallCallbacks(choice,XmNactivateCallback,NULL);DrainLayout(context);
    for(Cardinal i=0;i<XtNumber(names);i++)assert(FontHeight(targets[i])==small[i]);
    XtCallCallbacks(XtNameToWidget(shell,"*mediumFontButton"),XmNactivateCallback,NULL);DrainLayout(context);
    assert(XmGetWidgetScale(shell,&scale_after) && scale_after==scale_before);
    assert(XmGetAppearanceProfile(XtDisplay(shell),&profile_after) && profile_after==profile_before);
}

static void CheckOverviewBounds(void)
{
    Widget table=XtNameToWidget(shell,"*workArea");
    WidgetList cells;Cardinal count;
    Dimension table_width,table_height;
    XtVaGetValues(table,XmNchildren,&cells,XmNnumChildren,&count,
        XmNwidth,&table_width,XmNheight,&table_height,NULL);
    /* The section frame is sufficient: no extra beveled wrapper around
     * the DrawingArea's own plot boundary. */
    Widget drawing=XtNameToWidget(table,"*drawArea");
    Widget drawing_frame=XtNameToWidget(table,"*drawFrame");
    assert(drawing && drawing_frame && XtParent(drawing)==drawing_frame);
    const char *aligned_frames[]={"*spinBoxFrame","*comboBoxFrame","*scrollFrame",
        "*labelFrame","*scaleFrame"};
    for(unsigned i=0;i<XtNumber(aligned_frames);++i) {
        Widget frame=XtNameToWidget(table,(char *)aligned_frames[i]);
        WidgetList parts; Cardinal n;
        Boolean found=False;
        assert(frame);
        XtVaGetValues(frame,XmNchildren,&parts,XmNnumChildren,&n,NULL);
        for(Cardinal j=0;j<n;++j) if(XmIsForm(parts[j])) {
            WidgetList controls;Cardinal nc;
            XtVaGetValues(parts[j],XmNchildren,&controls,XmNnumChildren,&nc,NULL);
            for(Cardinal k=0;k<nc;++k) if(XtIsManaged(controls[k])) {
                unsigned char top,bottom;Position y;
                XtVaGetValues(controls[k],XmNtopAttachment,&top,
                    XmNbottomAttachment,&bottom,XmNy,&y,NULL);
                assert(top==XmATTACH_FORM && bottom==XmATTACH_NONE && y==0);
                found=True;
            }
        }
        assert(found);
    }
    /* Examples demonstrate the toolkit's natural size, not a stretched cell. */
    const char *natural_controls[] = {"*pushButton", "*toggleButton"};
    for (unsigned i=0; i<XtNumber(natural_controls); ++i) {
        Widget control=XtNameToWidget(table,(char *)natural_controls[i]);
        XtWidgetGeometry preferred={0}; Dimension width,height;
        assert(control);
        XtQueryGeometry(control,NULL,&preferred);
        XtVaGetValues(control,XmNwidth,&width,XmNheight,&height,NULL);
        assert((preferred.request_mode & (CWWidth|CWHeight))==(CWWidth|CWHeight));
        if(width!=preferred.width || height!=preferred.height) {
            fprintf(stderr,"Stretched example %s: %ux%u, preferred %ux%u\n",
                XtName(control),width,height,preferred.width,preferred.height);
            abort();
        }
    }
    for(Cardinal i=0;i<count;++i) if(XmIsFrame(cells[i])) {
        Position x,y;Dimension width,height;
        WidgetList children;Cardinal child_count;
        XtVaGetValues(cells[i],XmNx,&x,XmNy,&y,XmNwidth,&width,XmNheight,&height,
            XmNchildren,&children,XmNnumChildren,&child_count,NULL);
        assert(x>=0 && y>=0 && x+width<=table_width && y+height<=table_height);
        for(Cardinal j=0;j<child_count;++j) {
            unsigned char type;
            XtVaGetValues(children[j],XmNframeChildType,&type,NULL);
            if(type==XmFRAME_TITLE_CHILD) {
                XtWidgetGeometry preferred={0};Dimension actual;
                XtQueryGeometry(children[j],NULL,&preferred);
                XtVaGetValues(children[j],XmNwidth,&actual,NULL);
                if((preferred.request_mode & CWWidth) && actual<preferred.width) {
                    fprintf(stderr,"Clipped heading %s: %u < %u\n",XtName(cells[i]),actual,preferred.width);
                    abort();
                }
            }
            if(XmIsRowColumn(children[j])) {
                Boolean radio;WidgetList buttons;Cardinal button_count;
                Dimension box_width,box_height;
                XtVaGetValues(children[j],XmNradioBehavior,&radio,XmNchildren,&buttons,
                    XmNnumChildren,&button_count,XmNwidth,&box_width,XmNheight,&box_height,NULL);
                if(!radio)continue;
                for(Cardinal k=0;k<button_count;++k) {
                    Position bx,by;Dimension bw,bh;
                    XtVaGetValues(buttons[k],XmNx,&bx,XmNy,&by,XmNwidth,&bw,XmNheight,&bh,NULL);
                    assert(bx>=0 && by>=0 && bx+bw<=box_width && by+bh<=box_height);
                }
            }
        }
    }
}

static const char *ExpectedSurfaceHex(XmAppearanceProfile profile)
{
    if (profile == XmAPPEARANCE_MODERN_DARK) return "#202124";
    if (profile == XmAPPEARANCE_HIGH_CONTRAST) return "#000000";
    return "#f1f2f4";
}

static void CheckWidgetSurfaceColor(Widget widget, const char *color, const char *name)
{
    Pixel background;
    Colormap colormap;
    XColor actual, wanted, exact;
    XtVaGetValues(widget, XmNbackground, &background, XmNcolormap, &colormap, NULL);
    actual.pixel = background;
    XQueryColor(XtDisplay(widget), colormap, &actual);
    assert(XAllocNamedColor(XtDisplay(widget), colormap, color, &wanted, &exact));
    if (actual.red != wanted.red || actual.green != wanted.green || actual.blue != wanted.blue) {
        fprintf(stderr, "FAIL %s background: %04x/%04x/%04x expected %s\n",
            name, actual.red, actual.green, actual.blue, color);
        abort();
    }
}

static Boolean FindCalendarDescendant(Widget root, Dimension *width_out, Dimension *height_out)
{
    if (!root) return False;
    if (XmIsCalendar(root)) {
        XtVaGetValues(root, XmNwidth, width_out, XmNheight, height_out, NULL);
        return True;
    }
    if (XtIsComposite(root)) {
        WidgetList children = NULL;
        Cardinal count = 0;
        XtVaGetValues(root, XmNchildren, &children, XmNnumChildren, &count, NULL);
        for (Cardinal i = 0; i < count; ++i)
            if (FindCalendarDescendant(children[i], width_out, height_out))
                return True;
    }
    return False;
}

static void CheckManagedMenuPane(Widget pane, const char *label)
{
    WidgetList children = NULL;
    Cardinal count = 0;
    Dimension pw = 0, ph = 0;
    Cardinal managed_items = 0;
    assert(pane != NULL && XmIsRowColumn(pane));
    XtVaGetValues(pane, XmNwidth, &pw, XmNheight, &ph,
        XmNchildren, &children, XmNnumChildren, &count, NULL);
    if (pw < 40 || ph < 20) {
        fprintf(stderr, "FAIL menu %s undersized: %ux%u\n", label, pw, ph);
        abort();
    }
    for (Cardinal i = 0; i < count; ++i) {
        Position ax, ay;
        Dimension aw, ah;
        if (!XtIsManaged(children[i])) continue;
        ++managed_items;
        XtVaGetValues(children[i], XmNx, &ax, XmNy, &ay, XmNwidth, &aw, XmNheight, &ah, NULL);
        if (aw == 0 || ah == 0 || ax < 0 || ay < 0 || ax + (int)aw > (int)pw || ay + (int)ah > (int)ph) {
            fprintf(stderr, "FAIL menu %s child %s out of bounds: (%d,%d %ux%u) in %ux%u\n",
                label, XtName(children[i]), ax, ay, aw, ah, pw, ph);
            abort();
        }
        if (XmIsLabel(children[i]) || XmIsLabelGadget(children[i]))
            assert(FontHeight(children[i]) > 0);
        for (Cardinal j = i + 1; j < count; ++j) {
            Position bx, by;
            Dimension bw, bh;
            if (!XtIsManaged(children[j])) continue;
            XtVaGetValues(children[j], XmNx, &bx, XmNy, &by, XmNwidth, &bw, XmNheight, &bh, NULL);
            if (ax < bx + (int)bw && bx < ax + (int)aw && ay < by + (int)bh && by < ay + (int)ah) {
                fprintf(stderr, "FAIL menu %s overlapping children %s and %s\n",
                    label, XtName(children[i]), XtName(children[j]));
                abort();
            }
        }
    }
    assert(managed_items > 0);
}

static Boolean IsMenuShellMapped(Widget pane)
{
    Widget menu_shell = XtParent(pane);
    XWindowAttributes attrs;
    if (!menu_shell || !XtIsRealized(menu_shell) || !XtWindow(menu_shell))
        return False;
    if (!XGetWindowAttributes(XtDisplay(menu_shell), XtWindow(menu_shell), &attrs))
        return False;
    return attrs.map_state == IsViewable;
}

static void CheckScaleValueVisible(XtAppContext context)
{
    Widget scale = XtNameToWidget(shell, "*valueScale");
    Widget overview = XtNameToWidget(shell, "*overviewScroll");
    XmScaleWidget sw;
    Widget scrollbar;
    Position sb_y = 0;
    Dimension w = 0, h = 0;
    Pixel bg = 0;
    XImage *image;
    unsigned ink = 0;
    assert(scale != NULL && XtIsRealized(scale));
    if (overview != NULL) {
        XmScrollVisible(overview, scale, 16, 16);
        DrainLayout(context);
    }
    sw = (XmScaleWidget)scale;
    assert(sw->composite.num_children >= 2 && sw->composite.children[1] != NULL);
    scrollbar = sw->composite.children[1];
    XtVaGetValues(scale, XmNwidth, &w, XmNheight, &h, XmNbackground, &bg, NULL);
    XtVaGetValues(scrollbar, XmNy, &sb_y, NULL);
    assert(w > 0 && sb_y > 4 && sb_y < (Position)h);
    image = XGetImage(XtDisplay(scale), XtWindow(scale), 0, 0, w, (unsigned)sb_y, AllPlanes, ZPixmap);
    assert(image != NULL);
    for (int py = 0; py < image->height; ++py)
        for (int px = 0; px < image->width; ++px)
            if (XGetPixel(image, px, py) != bg)
                ++ink;
    XDestroyImage(image);
    if (ink == 0) {
        fprintf(stderr, "FAIL valueScale value readout missing above scrollbar (0 ink pixels in %ux%d)\n",
            w, (int)sb_y);
        abort();
    }
}

static void CheckMenus(XtAppContext context)
{
    static const char *cascades[] = {"*fileCascade", "*editCascade", "*viewCascade",
        "*optionsCascade", "*helpCascade"};
    static const char *sub_cascades[] = {"*fontCascade", "*directCascade",
        "*templateFileCascade", "*filterCascade"};
    KeyCode escape_key = XKeysymToKeycode(XtDisplay(shell), XK_Escape);
    assert(escape_key != 0);

    for (Cardinal i = 0; i < XtNumber(cascades); ++i) {
        Widget cascade = XtNameToWidget(shell, (char *)cascades[i]);
        Widget sub = NULL;
        Position rx = 0, ry = 0;
        assert(cascade != NULL);
        XtVaGetValues(cascade, XmNsubMenuId, &sub, NULL);
        assert(sub != NULL && XmIsRowColumn(sub));
        assert(!IsMenuShellMapped(sub));
        XtTranslateCoords(cascade, XtWidth(cascade) / 2, XtHeight(cascade) / 2, &rx, &ry);
        XTestFakeMotionEvent(XtDisplay(shell), DefaultScreen(XtDisplay(shell)), rx, ry, 0);
        XTestFakeButtonEvent(XtDisplay(shell), Button1, True, 0);
        XTestFakeButtonEvent(XtDisplay(shell), Button1, False, 0);
        DrainLayout(context);
        assert(IsMenuShellMapped(sub) && XtIsRealized(sub));
        CheckManagedMenuPane(sub, cascades[i]);
        XTestFakeKeyEvent(XtDisplay(shell), escape_key, True, 0);
        XTestFakeKeyEvent(XtDisplay(shell), escape_key, False, 0);
        DrainLayout(context);
        assert(!IsMenuShellMapped(sub));
    }

    for (Cardinal i = 0; i < XtNumber(sub_cascades); ++i) {
        Widget cascade = XtNameToWidget(shell, (char *)sub_cascades[i]);
        Widget sub = NULL;
        WidgetList children = NULL;
        Cardinal count = 0, managed = 0;
        assert(cascade != NULL);
        XtVaGetValues(cascade, XmNsubMenuId, &sub, NULL);
        assert(sub != NULL && XmIsRowColumn(sub));
        XtVaGetValues(sub, XmNchildren, &children, XmNnumChildren, &count, NULL);
        for (Cardinal j = 0; j < count; ++j) {
            if (!XtIsManaged(children[j])) continue;
            ++managed;
            if (XmIsLabel(children[j]) || XmIsLabelGadget(children[j]))
                assert(FontHeight(children[j]) > 0);
        }
        assert(managed > 0);
    }

    {
        Widget popup_window = XtNameToWidget(shell, "*popupWindow");
        Widget popup_menu = XtNameToWidget(shell, "*popupMenu");
        Widget overview = XtNameToWidget(shell, "*overviewScroll");
        Position rx = 0, ry = 0;
        assert(popup_window != NULL && popup_menu != NULL);
        assert(!IsMenuShellMapped(popup_menu));
        if (overview != NULL) {
            XmScrollVisible(overview, popup_window, 16, 16);
            DrainLayout(context);
        }
        XtTranslateCoords(popup_window, XtWidth(popup_window) / 2, XtHeight(popup_window) / 2, &rx, &ry);
        assert(rx >= 0 && ry >= 0 && rx < WidthOfScreen(XtScreen(shell)) && ry < HeightOfScreen(XtScreen(shell)));
        XTestFakeMotionEvent(XtDisplay(shell), DefaultScreen(XtDisplay(shell)), rx, ry, 0);
        XTestFakeButtonEvent(XtDisplay(shell), Button3, True, 0);
        DrainLayout(context);
        XTestFakeButtonEvent(XtDisplay(shell), Button3, False, 0);
        DrainLayout(context);
        assert(IsMenuShellMapped(popup_menu) && XtIsRealized(popup_menu));
        CheckManagedMenuPane(popup_menu, "*popupMenu");
        XTestFakeKeyEvent(XtDisplay(shell), escape_key, True, 0);
        XTestFakeKeyEvent(XtDisplay(shell), escape_key, False, 0);
        DrainLayout(context);
        assert(!IsMenuShellMapped(popup_menu));
    }
}

static void CheckReachableDialogs(XtAppContext context, XmAppearanceProfile profile)
{
    static const struct {
        const char *name;
        Boolean is_sample;
        Boolean expect_symbol;
    } dialogs[] = {
        {"*templateDialog", True, False},
        {"*showDialog", True, True},
        {"*infoDialog", True, True},
        {"*warningDialog", True, True},
        {"*errorDialog", True, True},
        {"*questionDialog", True, True},
        {"*workingDialog", True, True},
        {"*fileDialog", True, False},
        {"*selectDialog", True, False},
        {"*promptDialog", True, False},
        {"*periodicDocumentDialog", False, False},
        {"*periodicHelpDialog", False, False},
        {"*periodicPreviewDialog", False, False},
        {"*periodicCalendarDialog", False, False},
        {"*periodicUnsavedDialog", False, True},
        {"*periodicOverwriteDialog", False, True}
    };

    for (Cardinal i = 0; i < XtNumber(dialogs); ++i) {
        Widget dlg = XtNameToWidget(shell, (char *)dialogs[i].name);
        Widget dlg_shell;
        Dimension dw = 0, dh = 0, sw = 0, sh = 0;
        assert(dlg != NULL);
        dlg_shell = XtParent(dlg);
        assert(dlg_shell != NULL && XmIsDialogShell(dlg_shell));
        assert(!XtIsManaged(dlg));

        XtManageChild(dlg);
        if (dialogs[i].is_sample)
            PeriodicPrepareSampleDialog(periodic_actions, dlg);
        DrainLayout(context);

        assert(XtIsManaged(dlg) && XtIsRealized(dlg_shell));
        XtVaGetValues(dlg, XmNwidth, &dw, XmNheight, &dh, NULL);
        XtVaGetValues(dlg_shell, XmNwidth, &sw, XmNheight, &sh, NULL);
        if (dw < 80 || dh < 40 || sw < dw || sh < dh) {
            fprintf(stderr, "FAIL dialog %s geometry: dlg=%ux%u shell=%ux%u\n",
                dialogs[i].name, dw, dh, sw, sh);
            abort();
        }
        if (profile != XmAPPEARANCE_CLASSIC)
            CheckWidgetSurfaceColor(dlg, ExpectedSurfaceHex(profile), dialogs[i].name);

        if (XmIsMessageBox(dlg)) {
            static const unsigned char btn_ids[] = {
                XmDIALOG_OK_BUTTON, XmDIALOG_CANCEL_BUTTON, XmDIALOG_HELP_BUTTON
            };
            Widget buttons[3];
            Cardinal btn_count = 0;
            if (dialogs[i].expect_symbol) {
                Pixmap sym = XmUNSPECIFIED_PIXMAP;
                XtVaGetValues(dlg, XmNsymbolPixmap, &sym, NULL);
                assert(sym != None && sym != XmUNSPECIFIED_PIXMAP);
            }
            for (Cardinal b = 0; b < XtNumber(btn_ids); ++b) {
                Widget btn = XmMessageBoxGetChild(dlg, btn_ids[b]);
                if (btn && XtIsManaged(btn)) {
                    Position bx, by;
                    Dimension bw, bh;
                    assert(FontHeight(btn) > 0);
                    XtVaGetValues(btn, XmNx, &bx, XmNy, &by, XmNwidth, &bw, XmNheight, &bh, NULL);
                    if (bw == 0 || bh == 0 || bx < 0 || by < 0 ||
                        bx + (int)bw > (int)dw || by + (int)bh > (int)dh) {
                        fprintf(stderr, "FAIL dialog %s button %s bounds: (%d,%d %ux%u) in %ux%u\n",
                            dialogs[i].name, XtName(btn), bx, by, bw, bh, dw, dh);
                        abort();
                    }
                    buttons[btn_count++] = btn;
                }
            }
            for (Cardinal a = 0; a < btn_count; ++a) {
                Position ax, ay; Dimension aw, ah;
                XtVaGetValues(buttons[a], XmNx, &ax, XmNy, &ay, XmNwidth, &aw, XmNheight, &ah, NULL);
                for (Cardinal b = a + 1; b < btn_count; ++b) {
                    Position bx, by; Dimension bw, bh;
                    XtVaGetValues(buttons[b], XmNx, &bx, XmNy, &by, XmNwidth, &bw, XmNheight, &bh, NULL);
                    if (ax < bx + (int)bw && bx < ax + (int)aw && ay < by + (int)bh && by < ay + (int)ah) {
                        fprintf(stderr, "FAIL dialog %s overlapping action buttons\n", dialogs[i].name);
                        abort();
                    }
                }
            }
        }

        if (!strcmp(dialogs[i].name, "*fileDialog")) {
            Widget list = XmFileSelectionBoxGetChild(dlg, XmDIALOG_LIST);
            Widget text = XmFileSelectionBoxGetChild(dlg, XmDIALOG_TEXT);
            Dimension lw = 0, lh = 0, tw = 0, th = 0;
            assert(list != NULL && text != NULL);
            XtVaGetValues(list, XmNwidth, &lw, XmNheight, &lh, NULL);
            XtVaGetValues(text, XmNwidth, &tw, XmNheight, &th, NULL);
            assert(lw > 0 && lh > 0 && tw > 0 && th > 0);
        }

        if (!strcmp(dialogs[i].name, "*periodicCalendarDialog")) {
            Dimension cw = 0, ch = 0;
            assert(FindCalendarDescendant(dlg, &cw, &ch));
            assert(cw > 0 && ch > 0);
        }

        XtUnmanageChild(dlg);
        DrainLayout(context);
        assert(!XtIsManaged(dlg));
    }
}

static void CheckNotebookPages(XtAppContext context, XmAppearanceProfile profile, double scale)
{
    Widget notebook = XtNameToWidget(shell, "*notebook");
    static const char *layout_pages[] = {
        "*layoutLTForm", "*layoutRTForm", "*layoutTLForm", "*layoutTRForm",
        "*layoutBLForm", "*layoutBRForm", "*layoutLBForm", "*layoutRBForm"
    };
    Dimension saved_w = 0, saved_h = 0;
    int current = 0;
    assert(notebook != NULL);
    XtVaGetValues(shell, XmNwidth, &saved_w, XmNheight, &saved_h, NULL);

    /* Page 1: dialog container. */
    XtVaGetValues(notebook, XmNcurrentPageNumber, &current, NULL);
    assert(current == 1);
    CheckFontLayout();

    /* Page 2: widget hierarchy detail Container inside ScrolledWindow. */
    XtVaSetValues(notebook, XmNcurrentPageNumber, 2, NULL);
    DrainLayout(context);
    XtVaGetValues(notebook, XmNcurrentPageNumber, &current, NULL);
    assert(current == 2);
    {
        Widget page2 = XtNameToWidget(shell, "*widgetTreeScrolledWin");
        Widget tree = XtNameToWidget(shell, "*widgetContainer");
        Dimension pw = 0, ph = 0, tw = 0, th = 0;
        unsigned char layout_type = 0;
        Cardinal count = 0;
        assert(page2 != NULL && tree != NULL && XtIsManaged(page2));
        XtVaGetValues(page2, XmNwidth, &pw, XmNheight, &ph, NULL);
        XtVaGetValues(tree, XmNwidth, &tw, XmNheight, &th,
            XmNlayoutType, &layout_type, XmNnumChildren, &count, NULL);
        assert(pw >= 80 && ph >= 60 && tw > 0 && th > 0);
        assert(layout_type == XmDETAIL && count > 10);
    }

    /* Pages 3..10: all eight layout-form demonstration pages. */
    for (Cardinal i = 0; i < XtNumber(layout_pages); ++i) {
        int page_num = 3 + (int)i;
        Widget form;
        Dimension fw = 0, fh = 0;
        WidgetList children = NULL;
        Cardinal count = 0, managed = 0;
        XtVaSetValues(notebook, XmNcurrentPageNumber, page_num, NULL);
        DrainLayout(context);
        XtVaGetValues(notebook, XmNcurrentPageNumber, &current, NULL);
        assert(current == page_num);
        form = XtNameToWidget(shell, (char *)layout_pages[i]);
        assert(form != NULL && XtIsManaged(form) && XtIsRealized(form));
        XtVaGetValues(form, XmNwidth, &fw, XmNheight, &fh,
            XmNchildren, &children, XmNnumChildren, &count, NULL);
        if (fw < 50 || fh < 40) {
            fprintf(stderr, "FAIL notebook page %d (%s) undersized: %ux%u\n",
                page_num, layout_pages[i], fw, fh);
            abort();
        }
        for (Cardinal c = 0; c < count; ++c) {
            Position cx, cy;
            Dimension cw, ch;
            if (!XtIsManaged(children[c])) continue;
            ++managed;
            XtVaGetValues(children[c], XmNx, &cx, XmNy, &cy, XmNwidth, &cw, XmNheight, &ch, NULL);
            if (cw == 0 || ch == 0) {
                fprintf(stderr, "FAIL notebook page %d child %s zero-sized: %ux%u\n",
                    page_num, XtName(children[c]), cw, ch);
                abort();
            }
            if (profile != XmAPPEARANCE_CLASSIC &&
                (cx < 0 || cy < 0 || cx + (int)cw > (int)fw || cy + (int)ch > (int)fh)) {
                fprintf(stderr, "FAIL notebook page %d (%s) child %s clipped: (%d,%d %ux%u) in %ux%u\n",
                    page_num, layout_pages[i], XtName(children[c]), cx, cy, cw, ch, fw, fh);
                abort();
            }
        }
        assert(managed > 0);
    }

    /* Page 11: interactive ToggleButton editor page across scales and densities. */
    if (profile != XmAPPEARANCE_CLASSIC) {
        int max_w = WidthOfScreen(XtScreen(shell)) - 64;
        int max_h = HeightOfScreen(XtScreen(shell)) - 96;
        int want_w = (int)(1440.0 * scale + 0.5);
        int want_h = (int)(1200.0 * scale + 0.5);
        if (want_w > max_w && max_w > 64) want_w = max_w;
        if (want_h > max_h && max_h > 64) want_h = max_h;
        XtVaSetValues(shell, XmNwidth, (Dimension)want_w, XmNheight, (Dimension)want_h, NULL);
    }
    XtVaSetValues(notebook, XmNcurrentPageNumber, 11, NULL);
    DrainLayout(context);
    XtVaGetValues(notebook, XmNcurrentPageNumber, &current, NULL);
    assert(current == 11);
    {
        Widget page11 = XtNameToWidget(shell, "*toggleButtonPage");
        Dimension pw = 0, ph = 0;
        assert(page11 != NULL && XtIsManaged(page11));
        XtVaGetValues(page11, XmNwidth, &pw, XmNheight, &ph, NULL);
        assert(pw >= 80 && ph >= 60);
    }
    if (profile != XmAPPEARANCE_CLASSIC) {
        Widget scroll = XtNameToWidget(shell, "*toggleButtonControlWin"), clip = NULL;
        static const char *controls[] = {"toggleIndOnControl", "toggleTogModeControl",
            "toggleSetControl", "toggleVizOffControl", "toggleFillControl",
            "toggleSelColorControl", "toggleUnselColorControl",
            "toggleIndTypeControl", "toggleIndSizeControl"};
        Position clip_x, clip_y, first_x = 0;
        Dimension clip_width = 0;
        XtVaGetValues(scroll, XmNclipWindow, &clip, NULL);
        assert(clip != NULL);
        XtVaGetValues(clip, XmNwidth, &clip_width, NULL);
        XtTranslateCoords(clip, 0, 0, &clip_x, &clip_y);
        for (unsigned n = 0; n < XtNumber(controls); ++n) {
            char path[80];
            Position x, y;
            Dimension width;
            Widget control;
            snprintf(path, sizeof(path), "*%s", controls[n]);
            control = XtNameToWidget(shell, path);
            assert(control != NULL);
            XtTranslateCoords(control, 0, 0, &x, &y);
            XtVaGetValues(control, XmNwidth, &width, NULL);
            if (x < clip_x || x + width > clip_x + clip_width)
                fprintf(stderr, "Toggle editor %s: x=%d width=%u clip=%d width=%u (scale=%.2f)\n",
                    controls[n], x, width, clip_x, clip_width, scale);
            assert(x >= clip_x && x + width <= clip_x + clip_width);
            if (!n) first_x = x;
            else assert(x == first_x);
        }
    }

    XtVaSetValues(notebook, XmNcurrentPageNumber, 1, NULL);
    if (profile != XmAPPEARANCE_CLASSIC)
        XtVaSetValues(shell, XmNwidth, saved_w, XmNheight, saved_h, NULL);
    DrainLayout(context);
    XtVaGetValues(notebook, XmNcurrentPageNumber, &current, NULL);
    assert(current == 1);
}

static void VerifyApplication(XtAppContext context)
{
    const char *expected = getenv("PERIODIC_EXPECT");
    const char *profile_env = getenv("PERIODIC_EXPECT_PROFILE");
    const char *density_env = getenv("PERIODIC_EXPECT_DENSITY");
    const char *scale_env = getenv("PERIODIC_EXPECT_SCALE");
    const char *large_font_env = getenv("PERIODIC_EXPECT_LARGE_FONT");
    const char *base_font_env = getenv("PERIODIC_BASE_FONT_HEIGHT");
    const char *print_base_font = getenv("PERIODIC_PRINT_BASE_FONT");
    Boolean historical = expected && !strcmp(expected, "historical");
    Boolean large_font = (large_font_env && !strcmp(large_font_env, "1")) ||
        (expected && !strcmp(expected, "large-font"));
    XmAppearanceProfile profile, want_profile;
    XmAppearanceDensity density, want_density;
    double actual_scale = 1.0, expected_scale = 1.0;
    XClassHint hint;
    XrmValue value;
    char *type;
    const char *names[] = {"*workArea", "*pushButton", "*menuBar", "*infoDialog", "*fileDialog"};
    assert(expected != NULL);
    if (profile_env && *profile_env) {
        if (!strcmp(profile_env, "modern-dark")) want_profile = XmAPPEARANCE_MODERN_DARK;
        else if (!strcmp(profile_env, "high-contrast")) want_profile = XmAPPEARANCE_HIGH_CONTRAST;
        else if (!strcmp(profile_env, "classic")) want_profile = XmAPPEARANCE_CLASSIC;
        else want_profile = XmAPPEARANCE_MODERN_LIGHT;
    } else {
        want_profile = (historical || !strcmp(expected, "classic")) ? XmAPPEARANCE_CLASSIC :
            !strcmp(expected, "dark") ? XmAPPEARANCE_MODERN_DARK :
            !strcmp(expected, "contrast") ? XmAPPEARANCE_HIGH_CONTRAST : XmAPPEARANCE_MODERN_LIGHT;
    }
    if (density_env && *density_env)
        want_density = !strcmp(density_env, "compact") ? XmAPPEARANCE_DENSITY_COMPACT : XmAPPEARANCE_DENSITY_COMFORTABLE;
    else
        want_density = !strcmp(expected, "compact") ? XmAPPEARANCE_DENSITY_COMPACT : XmAPPEARANCE_DENSITY_COMFORTABLE;
    if (scale_env && *scale_env) expected_scale = strtod(scale_env, NULL);
    else if (!strcmp(expected, "scaled")) expected_scale = 1.5;

    assert(XmGetAppearanceProfile(XtDisplay(shell), &profile));
    assert(XmGetAppearanceDensity(XtDisplay(shell), &density));
    assert(profile == want_profile);
    assert(density == want_density);
    assert(XmGetWidgetScale(shell, &actual_scale));
    if (fabs(actual_scale - expected_scale) > 0.01) {
        fprintf(stderr, "FAIL scale: actual=%.3f expected=%.3f\n", actual_scale, expected_scale);
        abort();
    }
    XSync(XtDisplay(shell), False);
    assert(XGetClassHint(XtDisplay(shell), XtWindow(shell), &hint));
    assert(!strcmp(hint.res_class, historical ? HISTORICAL_APP_CLASS : APP_CLASS));
    XFree(hint.res_name); XFree(hint.res_class);
    assert(XtIsRealized(shell));
    DrainLayout(context);
    if (print_base_font && !strcmp(print_base_font, "1")) {
        Widget pb = XtNameToWidget(shell, "*pushButton");
        assert(pb != NULL);
        printf("BASE_FONT_HEIGHT=%u\n", (unsigned)FontHeight(pb));
    }
    if (large_font) {
        Widget pb = XtNameToWidget(shell, "*pushButton");
        Dimension fh = FontHeight(pb);
        unsigned min_expected = base_font_env ? (unsigned)strtoul(base_font_env, NULL, 10) + 1 : 19;
        if (fh < min_expected) {
            fprintf(stderr, "FAIL large-font override: actual height=%u expected>=%u\n", fh, min_expected);
            abort();
        }
        CheckFontLayout();
        if (XtNameToWidget(shell, "*overviewScroll")) CheckOverviewBounds();
    }
    if (!historical && profile != XmAPPEARANCE_CLASSIC) {
        Widget overview=XtNameToWidget(shell,"*overviewScroll");
        Widget main=XtParent(overview);
        Dimension width,height,main_width,main_height,margin,shadow,border;
        XtVaGetValues(overview,XmNwidth,&width,XmNheight,&height,XmNborderWidth,&border,NULL);
        XtVaGetValues(main,XmNwidth,&main_width,XmNheight,&main_height,
                      XmNmainWindowMarginWidth,&margin,XmNshadowThickness,&shadow,NULL);
        if(width+2*(margin+shadow+border)!=main_width)
            fprintf(stderr,"overview width=%u main=%u margin=%u shadow=%u border=%u height=%u/%u\n",width,main_width,margin,shadow,border,height,main_height);
        assert(width+2*(margin+shadow+border)==main_width);
        assert(height>main_height/2);
    }
    if (!historical && profile != XmAPPEARANCE_CLASSIC) {
        Dimension width, height;
        XtVaGetValues(shell, XtNwidth, &width, XtNheight, &height, NULL);
        assert(width >= 800 && height >= 600);
        if (!strcmp(expected, "geometry")) assert(width == 800 && height == 600);
    }
    CheckPushFeedback(context, profile);
    CheckScaleValueVisible(context);
    CheckFontChoices(context);
    CheckMenus(context);
    CheckDialogArtwork(shell, !historical && profile != XmAPPEARANCE_CLASSIC);
    CheckReachableDialogs(context, profile);
    {
        Widget surface = XtNameToWidget(shell,"*popupWindow");
        Dimension border;
        assert(surface);
        XtVaGetValues(surface,XmNborderWidth,&border,NULL);
        assert(border == (historical ? 1 : 0));
    }
    for (Cardinal i = 0; i < XtNumber(names); ++i) {
        Widget widget = XtNameToWidget(shell, (char *)names[i]);
        assert(widget != NULL);
        if (i == 1) {
            XmRenderTable table;
            XmString label;
            Dimension width, height;
            XtVaGetValues(widget, XmNrenderTable, &table, XmNlabelString, &label, NULL);
            assert(table != NULL && label != NULL);
            XmStringExtent(table, label, &width, &height);
            assert(width > 0 && height > 0);
            XmStringFree(label);
        }
        if (profile != XmAPPEARANCE_CLASSIC) {
            const char *color = profile == XmAPPEARANCE_MODERN_DARK ? "#202124" :
                profile == XmAPPEARANCE_HIGH_CONTRAST ? "#000000" :
                i == 1 ? "#e2e6eb" : "#f1f2f4";
            if (i == 1 && !strcmp(expected, "override")) color = "#006644";
            CheckWidgetSurfaceColor(widget, color, names[i]);
        }
    }
    if (profile == XmAPPEARANCE_MODERN_LIGHT || profile == XmAPPEARANCE_MODERN_DARK) {
        Widget title = XtNameToWidget(shell, "*titleLabel");
        Boolean traversal;
        Dimension highlight;
        assert(title != NULL);
        XtVaGetValues(title, XmNtraversalOn, &traversal, XmNhighlightThickness, &highlight, NULL);
        assert(!traversal && highlight == 0);
    }
    CheckNotebookPages(context, profile, actual_scale);
    if(profile!=XmAPPEARANCE_CLASSIC) {
        Widget scroll=XtNameToWidget(shell,"*overviewScroll");
        Dimension table_width,table_height,again_width,again_height;
        Widget table=XtNameToWidget(shell,"*workArea");
        assert(scroll);
        XtVaSetValues(shell,XmNwidth,800,XmNheight,600,NULL);
        DrainLayout(context);CheckOverviewBounds();
        XtVaGetValues(table,XmNwidth,&table_width,XmNheight,&table_height,NULL);
        XtVaSetValues(shell,XmNwidth,1440,XmNheight,1080,NULL);
        DrainLayout(context);CheckOverviewBounds();
        XtVaSetValues(shell,XmNwidth,800,XmNheight,600,NULL);
        DrainLayout(context);CheckOverviewBounds();
        XtVaGetValues(table,XmNwidth,&again_width,XmNheight,&again_height,NULL);
        assert(table_width==again_width && table_height==again_height);
    }
    /* A legacy app-defaults file must not enter the modern resource class. */
    if (!historical && !large_font)
        assert(!XrmGetResource(XrmGetDatabase(XtDisplay(shell)), "periodic.fontList",
                              APP_CLASS ".FontList", &type, &value));
    else if (!historical && large_font &&
             XrmGetResource(XrmGetDatabase(XtDisplay(shell)), "periodic.fontList",
                            APP_CLASS ".FontList", &type, &value))
        assert(strstr((const char *)value.addr, "-100-") == NULL);
    {
        Widget list = XmCreateScrolledList(XtNameToWidget(shell, "*workArea"), "geometryProbe", NULL, 0);
        XmListWidget native = (XmListWidget)list;
        XtWidgetGeometry request, reply;
        Dimension heights[] = {0, 1, 65535};
        native->primitive.shadow_thickness = 0;
        native->list.HighlightThickness = 0;
        native->list.margin_height = 0;
        native->list.spacing = 0;
        request.request_mode = CWWidth | CWHeight;
        request.width = 65535;
        request.height = 65535;
        for (Cardinal i = 0; i < XtNumber(heights); ++i) {
            native->list.MaxItemHeight = heights[i];
            (void)XtQueryGeometry(list, &request, &reply);
        }
        XtDestroyWidget(XtParent(list));
    }
    puts("PASS Periodic startup, UIL controls/menus/dialogs/pages, scales, overrides, bounded list queries");
    XtDestroyWidget(shell);
    XtDestroyApplicationContext(context);
}

int main(int argc, char **argv)
{
    {
        PeriodicOptions options;int n=1;char *plain[]={"periodic",NULL};
        assert(ParseOptions(&n,plain,&options)==1 && !options.profile_given && !options.density_given);
        n=5;char *explicit[]={"periodic","--appearance","modern-dark","--density","compact",NULL};
        assert(ParseOptions(&n,explicit,&options)==1 && options.profile_given && options.density_given);
    }
    /* Exercise the sentinel before any other Motif call initializes its cache. */
    XmStringTag tag = _XmStringCacheTag("periodic-native-tag", XmSTRING_TAG_STRLEN);
    assert(tag != NULL && !strcmp(tag, "periodic-native-tag"));
    assert(_XmStringCacheTag("periodic-native-tag", 19) == tag);
    assert(_XmStringCacheTag(XmFONTLIST_DEFAULT_TAG, XmSTRING_TAG_STRLEN) != NULL);
    return PeriodicMain(argc, argv);
}
