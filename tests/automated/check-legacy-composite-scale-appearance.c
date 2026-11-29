#include <stdio.h>
#include <stdlib.h>
#include <Xm/Xm.h>
#include <Xm/Appearance.h>
#include <Xm/Display.h>
#include <Xm/Form.h>
#include <Xm/IconBox.h>
#include <Xm/ButtonBox.h>
#include <Xm/ColorS.h>
#include <Xm/FontS.h>
#include <Xm/Hierarchy.h>
#include <Xm/Outline.h>
#include <Xm/Label.h>
#include <Xm/PushB.h>

static void
drain_events(XtAppContext app, Display *dpy)
{
    XSync(dpy, False);
    while (XtAppPending(app) & XtIMXEvent) {
        XEvent ev;
        XtAppNextEvent(app, &ev);
        XtDispatchEvent(&ev);
    }
    XSync(dpy, False);
}

static void
expect_dim(const char *label, Dimension got, Dimension want)
{
    if (got != want) {
        fprintf(stderr, "FAIL %s: got %u, want %u\n", label,
                (unsigned)got, (unsigned)want);
        exit(1);
    }
}

static void
expect_gt(const char *label, Dimension a, Dimension b)
{
    if (!(a > b)) {
        fprintf(stderr, "FAIL %s: expected %u > %u\n", label,
                (unsigned)a, (unsigned)b);
        exit(1);
    }
}

static Dimension
get_dim(Widget w, String res)
{
    Dimension v = 0;
    XtVaGetValues(w, res, &v, NULL);
    return v;
}

static Pixel
get_pixel(Widget w, String res)
{
    Pixel p = 0;
    XtVaGetValues(w, res, &p, NULL);
    return p;
}

int
main(int argc, char **argv)
{
    XtAppContext app = NULL;
    Widget shell = XtVaAppInitialize(&app, "LegacyScaleAppearanceTest",
                                     NULL, 0, &argc, argv, NULL,
                                     XmNallowShellResize, True,
                                     NULL);
    Display *dpy = XtDisplay(shell);

    Widget form = XtVaCreateManagedWidget("form", xmFormWidgetClass, shell, NULL);

    Widget icon_box = XtVaCreateManagedWidget("iconBox", xmIconBoxWidgetClass, form,
                                              XmNtopAttachment, XmATTACH_FORM,
                                              XmNleftAttachment, XmATTACH_FORM,
                                              NULL);
    XtVaCreateManagedWidget("ib1", xmPushButtonWidgetClass, icon_box, NULL);
    XtVaCreateManagedWidget("ib2", xmPushButtonWidgetClass, icon_box, NULL);

    Widget btn_box = XtVaCreateManagedWidget("buttonBox", xmButtonBoxWidgetClass, form,
                                             XmNtopAttachment, XmATTACH_WIDGET,
                                             XmNtopWidget, icon_box,
                                             XmNleftAttachment, XmATTACH_FORM,
                                             NULL);
    XtVaCreateManagedWidget("bb1", xmPushButtonWidgetClass, btn_box, NULL);
    XtVaCreateManagedWidget("bb2", xmPushButtonWidgetClass, btn_box, NULL);

    Widget explicit_bb = XtVaCreateManagedWidget("explicitBB", xmButtonBoxWidgetClass, form,
                                                 XmNmarginWidth, 17,
                                                 XmNtopAttachment, XmATTACH_WIDGET,
                                                 XmNtopWidget, btn_box,
                                                 XmNleftAttachment, XmATTACH_FORM,
                                                 NULL);
    XtVaCreateManagedWidget("ebb1", xmPushButtonWidgetClass, explicit_bb, NULL);

    Widget color_sel = XtVaCreateManagedWidget("colorSel", xmColorSelectorWidgetClass, form,
                                               XmNtopAttachment, XmATTACH_FORM,
                                               XmNleftAttachment, XmATTACH_WIDGET,
                                               XmNleftWidget, icon_box,
                                               NULL);

    Widget font_sel = XtVaCreateManagedWidget("fontSel", xmFontSelectorWidgetClass, form,
                                              XmNtopAttachment, XmATTACH_FORM,
                                              XmNleftAttachment, XmATTACH_WIDGET,
                                              XmNleftWidget, color_sel,
                                              NULL);

    Widget outline = XtVaCreateManagedWidget("outline", xmOutlineWidgetClass, form,
                                             XmNtopAttachment, XmATTACH_WIDGET,
                                             XmNtopWidget, explicit_bb,
                                             XmNleftAttachment, XmATTACH_FORM,
                                             NULL);
    Widget root_node = XtVaCreateManagedWidget("rootNode", xmLabelWidgetClass, outline, NULL);
    XtVaCreateManagedWidget("childNode", xmLabelWidgetClass, outline,
                            XmNparentNode, root_node,
                            NULL);

    XtRealizeWidget(shell);
    drain_events(app, dpy);

    /* 1. modern-light + comfortable */
    if (!XmApplyAppearanceProfile(dpy, XmAPPEARANCE_MODERN_LIGHT) ||
        !XmApplyAppearanceDensity(dpy, XmAPPEARANCE_DENSITY_COMFORTABLE)) {
        fprintf(stderr, "FAIL: modern-light comfortable apply failed\n");
        return 1;
    }
    drain_events(app, dpy);

    expect_dim("light/comf iconBox.shadowThickness", get_dim(icon_box, XmNshadowThickness), 0);
    expect_dim("light/comf btnBox.shadowThickness", get_dim(btn_box, XmNshadowThickness), 0);
    expect_dim("light/comf colorSel.shadowThickness", get_dim(color_sel, XmNshadowThickness), 0);
    expect_dim("light/comf fontSel.shadowThickness", get_dim(font_sel, XmNshadowThickness), 0);
    expect_dim("light/comf outline.shadowThickness", get_dim(outline, XmNshadowThickness), 0);

    expect_dim("light/comf iconBox.hMargin", get_dim(icon_box, XmNhorizontalMargin), 8);
    expect_dim("light/comf iconBox.vMargin", get_dim(icon_box, XmNverticalMargin), 8);
    expect_dim("light/comf btnBox.mWidth", get_dim(btn_box, XmNmarginWidth), 8);
    expect_dim("light/comf btnBox.mHeight", get_dim(btn_box, XmNmarginHeight), 8);
    expect_dim("light/comf explicitBB.mWidth", get_dim(explicit_bb, XmNmarginWidth), 17);
    expect_dim("light/comf colorSel.mWidth", get_dim(color_sel, XmNmarginWidth), 12);
    expect_dim("light/comf colorSel.mHeight", get_dim(color_sel, XmNmarginHeight), 12);
    expect_dim("light/comf fontSel.mHeight", get_dim(font_sel, XmNmarginHeight), 8);
    expect_dim("light/comf fontSel.spacing", get_dim(font_sel, XmNspacing), 8);
    expect_dim("light/comf outline.hMargin", get_dim(outline, XmNhorizontalMargin), 8);
    expect_dim("light/comf outline.vMargin", get_dim(outline, XmNverticalMargin), 8);
    expect_dim("light/comf outline.indentSpace", get_dim(outline, XmNindentSpace), 30);

    Pixel light_bg = get_pixel(icon_box, XmNbackground);

    /* 2. compact density */
    if (!XmApplyAppearanceDensity(dpy, XmAPPEARANCE_DENSITY_COMPACT)) {
        fprintf(stderr, "FAIL: compact density apply failed\n");
        return 1;
    }
    drain_events(app, dpy);

    expect_dim("light/comp iconBox.hMargin", get_dim(icon_box, XmNhorizontalMargin), 4);
    expect_dim("light/comp iconBox.vMargin", get_dim(icon_box, XmNverticalMargin), 4);
    expect_dim("light/comp btnBox.mWidth", get_dim(btn_box, XmNmarginWidth), 4);
    expect_dim("light/comp btnBox.mHeight", get_dim(btn_box, XmNmarginHeight), 4);
    expect_dim("light/comp explicitBB.mWidth", get_dim(explicit_bb, XmNmarginWidth), 17);
    expect_dim("light/comp colorSel.mWidth", get_dim(color_sel, XmNmarginWidth), 6);
    expect_dim("light/comp colorSel.mHeight", get_dim(color_sel, XmNmarginHeight), 6);
    expect_dim("light/comp fontSel.mHeight", get_dim(font_sel, XmNmarginHeight), 4);
    expect_dim("light/comp fontSel.spacing", get_dim(font_sel, XmNspacing), 4);
    expect_dim("light/comp outline.hMargin", get_dim(outline, XmNhorizontalMargin), 4);
    expect_dim("light/comp outline.vMargin", get_dim(outline, XmNverticalMargin), 4);
    expect_dim("light/comp outline.indentSpace", get_dim(outline, XmNindentSpace), 24);

    /* 3. modern-dark & high-contrast palettes */
    if (!XmApplyAppearanceProfile(dpy, XmAPPEARANCE_MODERN_DARK)) {
        fprintf(stderr, "FAIL: modern-dark apply failed\n");
        return 1;
    }
    drain_events(app, dpy);
    Pixel dark_bg = get_pixel(icon_box, XmNbackground);
    if (dark_bg == light_bg) {
        fprintf(stderr, "FAIL: modern-dark background did not change\n");
        return 1;
    }
    expect_dim("dark iconBox.shadowThickness", get_dim(icon_box, XmNshadowThickness), 0);
    expect_dim("dark outline.shadowThickness", get_dim(outline, XmNshadowThickness), 0);

    if (!XmApplyAppearanceProfile(dpy, XmAPPEARANCE_HIGH_CONTRAST)) {
        fprintf(stderr, "FAIL: high-contrast apply failed\n");
        return 1;
    }
    drain_events(app, dpy);
    Pixel hc_bg = get_pixel(icon_box, XmNbackground);
    if (hc_bg == light_bg || hc_bg == dark_bg) {
        fprintf(stderr, "FAIL: high-contrast background did not change\n");
        return 1;
    }
    expect_dim("hc iconBox.shadowThickness", get_dim(icon_box, XmNshadowThickness), 0);
    expect_dim("hc colorSel.shadowThickness", get_dim(color_sel, XmNshadowThickness), 0);

    /* 4. Live DPI 2.0x -> 1.0x under modern-light + comfortable */
    if (!XmApplyAppearanceProfile(dpy, XmAPPEARANCE_MODERN_LIGHT) ||
        !XmApplyAppearanceDensity(dpy, XmAPPEARANCE_DENSITY_COMFORTABLE)) {
        fprintf(stderr, "FAIL: restore modern-light comfortable failed\n");
        return 1;
    }
    drain_events(app, dpy);

    Dimension ib_w1 = get_dim(icon_box, XmNwidth);
    Dimension ib_h1 = get_dim(icon_box, XmNheight);
    Dimension bb_w1 = get_dim(btn_box, XmNwidth);
    Dimension bb_h1 = get_dim(btn_box, XmNheight);
    Dimension cs_w1 = get_dim(color_sel, XmNwidth);
    Dimension cs_h1 = get_dim(color_sel, XmNheight);
    Dimension fs_w1 = get_dim(font_sel, XmNwidth);
    Dimension fs_h1 = get_dim(font_sel, XmNheight);
    Dimension ol_w1 = get_dim(outline, XmNwidth);
    Dimension ol_h1 = get_dim(outline, XmNheight);

    if (!XmSetDisplayScaleOverride(dpy, 2.0)) {
        fprintf(stderr, "FAIL: XmSetDisplayScaleOverride(2.0) failed\n");
        return 1;
    }
    drain_events(app, dpy);

    expect_dim("2x iconBox.hMargin", get_dim(icon_box, XmNhorizontalMargin), 16);
    expect_dim("2x iconBox.vMargin", get_dim(icon_box, XmNverticalMargin), 16);
    expect_dim("2x btnBox.mWidth", get_dim(btn_box, XmNmarginWidth), 16);
    expect_dim("2x btnBox.mHeight", get_dim(btn_box, XmNmarginHeight), 16);
    expect_dim("2x explicitBB.mWidth", get_dim(explicit_bb, XmNmarginWidth), 17);
    expect_dim("2x colorSel.mWidth", get_dim(color_sel, XmNmarginWidth), 24);
    expect_dim("2x colorSel.mHeight", get_dim(color_sel, XmNmarginHeight), 24);
    expect_dim("2x fontSel.mHeight", get_dim(font_sel, XmNmarginHeight), 16);
    expect_dim("2x fontSel.spacing", get_dim(font_sel, XmNspacing), 16);
    expect_dim("2x outline.hMargin", get_dim(outline, XmNhorizontalMargin), 16);
    expect_dim("2x outline.vMargin", get_dim(outline, XmNverticalMargin), 16);
    expect_dim("2x outline.indentSpace", get_dim(outline, XmNindentSpace), 60);

    expect_gt("2x iconBox reflowed area", (Dimension)(get_dim(icon_box, XmNwidth) + get_dim(icon_box, XmNheight)), (Dimension)(ib_w1 + ib_h1));
    expect_gt("2x btnBox reflowed area", (Dimension)(get_dim(btn_box, XmNwidth) + get_dim(btn_box, XmNheight)), (Dimension)(bb_w1 + bb_h1));
    expect_gt("2x colorSel reflowed area", (Dimension)(get_dim(color_sel, XmNwidth) + get_dim(color_sel, XmNheight)), (Dimension)(cs_w1 + cs_h1));
    expect_gt("2x fontSel reflowed area", (Dimension)(get_dim(font_sel, XmNwidth) + get_dim(font_sel, XmNheight)), (Dimension)(fs_w1 + fs_h1));
    expect_gt("2x outline reflowed area", (Dimension)(get_dim(outline, XmNwidth) + get_dim(outline, XmNheight)), (Dimension)(ol_w1 + ol_h1));

    if (!XmSetDisplayScaleOverride(dpy, 1.0)) {
        fprintf(stderr, "FAIL: XmSetDisplayScaleOverride(1.0) failed\n");
        return 1;
    }
    drain_events(app, dpy);

    expect_dim("1x revert iconBox.hMargin", get_dim(icon_box, XmNhorizontalMargin), 8);
    expect_dim("1x revert btnBox.mWidth", get_dim(btn_box, XmNmarginWidth), 8);
    expect_dim("1x revert colorSel.mWidth", get_dim(color_sel, XmNmarginWidth), 12);
    expect_dim("1x revert fontSel.spacing", get_dim(font_sel, XmNspacing), 8);
    expect_dim("1x revert outline.indentSpace", get_dim(outline, XmNindentSpace), 30);

    /* 5. Classic profile live DPI scale 1x -> 2x -> 1x */
    if (!XmApplyAppearanceProfile(dpy, XmAPPEARANCE_CLASSIC)) {
        fprintf(stderr, "FAIL: classic apply failed\n");
        return 1;
    }
    drain_events(app, dpy);
    Dimension classic_ib_h = get_dim(icon_box, XmNhorizontalMargin);
    Dimension classic_bb_w = get_dim(btn_box, XmNmarginWidth);
    Dimension classic_cs_w = get_dim(color_sel, XmNmarginWidth);
    Dimension classic_fs_sp = get_dim(font_sel, XmNspacing);
    Dimension classic_ol_ind = get_dim(outline, XmNindentSpace);

    if (!XmSetDisplayScaleOverride(dpy, 2.0)) {
        fprintf(stderr, "FAIL: classic 2.0 scale override failed\n");
        return 1;
    }
    drain_events(app, dpy);
    expect_gt("classic 2x iconBox.hMargin", get_dim(icon_box, XmNhorizontalMargin), classic_ib_h);
    if (classic_bb_w > 0)
        expect_gt("classic 2x btnBox.mWidth", get_dim(btn_box, XmNmarginWidth), classic_bb_w);
    else
        expect_dim("classic 2x btnBox.mWidth", get_dim(btn_box, XmNmarginWidth), 0);
    expect_gt("classic 2x colorSel.mWidth", get_dim(color_sel, XmNmarginWidth), classic_cs_w);
    if (classic_fs_sp > 0)
        expect_gt("classic 2x fontSel.spacing", get_dim(font_sel, XmNspacing), classic_fs_sp);
    expect_gt("classic 2x outline.indentSpace", get_dim(outline, XmNindentSpace), classic_ol_ind);
    expect_dim("classic 2x explicitBB.mWidth", get_dim(explicit_bb, XmNmarginWidth), 17);

    if (!XmSetDisplayScaleOverride(dpy, 1.0)) {
        fprintf(stderr, "FAIL: classic 1.0 revert failed\n");
        return 1;
    }
    drain_events(app, dpy);
    expect_dim("classic 1x iconBox.hMargin", get_dim(icon_box, XmNhorizontalMargin), classic_ib_h);
    expect_dim("classic 1x outline.indentSpace", get_dim(outline, XmNindentSpace), classic_ol_ind);

    XtDestroyWidget(shell);
    XtDestroyApplicationContext(app);
    printf("PASS legacy-composite-scale-appearance\n");
    return 0;
}
