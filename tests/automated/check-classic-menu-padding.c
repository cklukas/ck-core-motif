/* Menu item padding: classic menu bars, pulldowns and popups give their
 * buttons readable, DPI-scaled item margins; work-area buttons, explicit
 * application or resource-database margins and modern profiles keep their
 * established values. Menu rows share one height, classic separators get
 * space around them, toggle indicators and accelerator gaps scale. */
#include <Xm/Xm.h>
#include <Xm/Appearance.h>
#include <Xm/CascadeB.h>
#include <Xm/CascadeBG.h>
#include <Xm/Display.h>
#include <Xm/Form.h>
#include <Xm/PushB.h>
#include <Xm/PushBG.h>
#include <Xm/LabelGP.h>
#include <Xm/SeparatoG.h>
#include <Xm/Separator.h>
#include <Xm/RowColumn.h>
#include <Xm/ToggleB.h>
#include <Xm/ToggleBGP.h>
#include <X11/Shell.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); exit(1); } } while (0)

static unsigned checks;

static void
expect_margins(Widget w, unsigned width, unsigned height, const char *what)
{
    Dimension mw = 0, mh = 0;
    XtVaGetValues(w, XmNmarginWidth, &mw, XmNmarginHeight, &mh, NULL);
    fprintf(stderr, "STATE %-28s marginWidth=%u marginHeight=%u expected=%u/%u\n",
            what, (unsigned)mw, (unsigned)mh, width, height);
    CHECK(mw == width);
    CHECK(mh == height);
    ++checks;
}

static Widget
item(WidgetClass wc, Widget parent, const char *name)
{
    return XtVaCreateManagedWidget(name, wc, parent, NULL);
}


static Dimension
height_of(Widget w)
{
    Dimension h = 0;
    XtVaGetValues(w, XmNheight, &h, NULL);
    return h;
}

/* Rows, separators, toggle indicators and accelerators in one menu pane. */
static void
check_pane_rows(Widget bar, unsigned scale, Boolean classic)
{
    Widget pane = XmCreatePulldownMenu(bar, "rowPane", NULL, 0);
    Widget sub = XmCreatePulldownMenu(pane, "recentPane", NULL, 0);
    XmString accel = XmStringCreateLocalized("Ctrl+T");
    XmString insert = XmStringCreateLocalized("Insert");
    Widget push = XtVaCreateManagedWidget("New Tab", xmPushButtonGadgetClass, pane,
                                          XmNacceleratorText, accel, NULL);
    Widget pushw = XtVaCreateManagedWidget("Close Tab", xmPushButtonWidgetClass, pane,
                                           XmNacceleratorText, accel, NULL);
    Widget sep = XtVaCreateManagedWidget("sep", xmSeparatorGadgetClass, pane, NULL);
    Widget sepw = XtVaCreateManagedWidget("sepWidget", xmSeparatorWidgetClass, pane, NULL);
    Widget cascade = XtVaCreateManagedWidget("Open Recent", xmCascadeButtonGadgetClass,
                                             pane, XmNsubMenuId, sub, NULL);
    Widget cascadew = XtVaCreateManagedWidget("Open Recent", xmCascadeButtonWidgetClass,
                                              pane, XmNsubMenuId, sub, NULL);
    Widget toggle = XtVaCreateManagedWidget("Overstrike", xmToggleButtonGadgetClass, pane,
                                            XmNacceleratorText, insert,
                                            XmNvisibleWhenOff, True, NULL);
    Widget togglew = XtVaCreateManagedWidget("Wrap To Fit", xmToggleButtonWidgetClass,
                                             pane, XmNvisibleWhenOff, True, NULL);
    Widget work = XtVaCreateManagedWidget("workToggle", xmToggleButtonGadgetClass,
                                          XtParent(bar), NULL);
    XmLabelGadget lp = (XmLabelGadget)push, lt = (XmLabelGadget)toggle;
    Dimension row = height_of(push), spacing = 0, indicator = 0, line;
    int inset;

    XtVaCreateManagedWidget("recent1", xmPushButtonGadgetClass, sub, NULL);
    XmStringFree(accel);
    XmStringFree(insert);

    if (classic) {
        fprintf(stderr, "STATE rows push=%u pushW=%u cascade=%u cascadeW=%u toggle=%u toggleW=%u\n",
                (unsigned)row, (unsigned)height_of(pushw), (unsigned)height_of(cascade),
                (unsigned)height_of(cascadew), (unsigned)height_of(toggle),
                (unsigned)height_of(togglew));
        CHECK(height_of(pushw) == row);
        CHECK(height_of(cascade) == row);
        CHECK(height_of(cascadew) == row);
        CHECK(height_of(toggle) == row);
        CHECK(height_of(togglew) == row);
        ++checks;
    }

    /* Etched separators are their shadow thickness tall; classic menus add 3
     * logical pixels above and below, modern menus keep them compact. */
    {
        Dimension st = 0, stw = 0;
        XtVaGetValues(sep, XmNshadowThickness, &st, NULL);
        XtVaGetValues(sepw, XmNshadowThickness, &stw, NULL);
        fprintf(stderr, "STATE separator gadget=%u/%u widget=%u/%u\n",
                (unsigned)height_of(sep), (unsigned)st,
                (unsigned)height_of(sepw), (unsigned)stw);
        CHECK(height_of(sep) == st + (classic ? 6 * scale : 0));
        CHECK(height_of(sepw) == stw + (classic ? 6 * scale : 0));
    }
    ++checks;

    if (classic) {
        /* Toggle indicators: DPI-scaled floor, at most one text line, and a
         * scaled gap to the label; work-area toggles keep 4 pixels. */
        line = LabG_TextRect(lt).height;
        XtVaGetValues(toggle, XmNindicatorSize, &indicator, XmNspacing, &spacing, NULL);
        fprintf(stderr, "STATE toggle indicator=%u line=%u spacing=%u\n",
                (unsigned)indicator, (unsigned)line, (unsigned)spacing);
        CHECK(indicator <= line);
        CHECK(indicator >= (line * 4 / 5 < 9 * scale ? (line < 9 * scale ? line : 9 * scale)
                                                      : line * 4 / 5));
        CHECK(spacing == 6 * scale);
        XtVaGetValues(togglew, XmNspacing, &spacing, NULL);
        CHECK(spacing == 6 * scale);
        XtVaGetValues(work, XmNspacing, &spacing, NULL);
        CHECK(spacing == 4);
        ++checks;
    }

    /* Accelerators: a DPI-scaled gap after the label and, in classic menus,
     * the item's own horizontal inset before the right edge for push and
     * toggle items alike. */
    fprintf(stderr, "STATE accel marginRight=%u accelWidth=%u\n",
            (unsigned)LabG_MarginRight(lp), (unsigned)LabG_AccTextRect(lp).width);
    CHECK(LabG_MarginRight(lp) >= LabG_AccTextRect(lp).width + 15 * scale);
    if (classic) {
        inset = lp->gadget.highlight_thickness + lp->gadget.shadow_thickness +
                LabG_MarginWidth(lp);
        CHECK(LabG_AccTextRect(lp).x + LabG_AccTextRect(lp).width ==
              (int)lp->rectangle.width - inset);
        inset = lt->gadget.highlight_thickness + lt->gadget.shadow_thickness +
                LabG_MarginWidth(lt);
        fprintf(stderr, "STATE toggle accel x=%d width=%u item=%u inset=%d\n",
                LabG_AccTextRect(lt).x, (unsigned)LabG_AccTextRect(lt).width,
                (unsigned)lt->rectangle.width, inset);
        CHECK(LabG_AccTextRect(lt).x + LabG_AccTextRect(lt).width ==
              (int)lt->rectangle.width - inset);
    }
    ++checks;
}

static const char *fallbacks[] = {
    "*fromDatabase.marginWidth: 1",
    "*fromDatabase.marginHeight: 1",
    NULL
};

int
main(int argc, char **argv)
{
    XtAppContext app;
    Widget top = XtAppInitialize(&app, "MenuPadding", NULL, 0, &argc, argv,
                                 (String *)fallbacks, NULL, 0);
    Display *d = XtDisplay(top);
    static const struct {
        XmAppearanceProfile profile;
        XmAppearanceDensity density;
        const char *name;
    } themes[] = {
        {XmAPPEARANCE_CLASSIC, XmAPPEARANCE_DENSITY_COMFORTABLE, "classic"},
        {XmAPPEARANCE_MODERN_LIGHT, XmAPPEARANCE_DENSITY_COMFORTABLE, "modern-light"},
        {XmAPPEARANCE_MODERN_DARK, XmAPPEARANCE_DENSITY_COMPACT, "modern-dark-compact"},
    };

    XtVaSetValues(top, XmNwidth, 400, XmNheight, 300, NULL);
    XtRealizeWidget(top);
    for (unsigned t = 0; t < XtNumber(themes); ++t) {
        for (unsigned scale = 1; scale <= 2; ++scale) {
            Boolean classic = themes[t].profile == XmAPPEARANCE_CLASSIC;
            Boolean compact = themes[t].density == XmAPPEARANCE_DENSITY_COMPACT;
            unsigned item_w, item_h, bar_w, bar_h, toggle_h, pane_h;
            Widget shell, form, bar, pane, popup, w;
            Dimension rc_margin_h = 0;

            CHECK(XmApplyAppearanceProfile(d, themes[t].profile));
            CHECK(XmApplyAppearanceDensity(d, themes[t].density));
            CHECK(XmSetDisplayScaleOverride(d, (double)scale));
            fprintf(stderr, "CASE %s scale=%u\n", themes[t].name, scale);

            if (classic) {
                item_w = 6 * scale; item_h = 3 * scale;
                bar_w = 8 * scale; bar_h = 3 * scale;
                toggle_h = item_h; pane_h = 2 * scale;
            } else {
                /* Modern density metrics are unchanged by this contract. */
                item_w = (compact ? 8 : 12) * scale;
                item_h = (compact ? 3 : 6) * scale;
                bar_w = item_w; bar_h = item_h;
                toggle_h = (compact ? 4 : 6) * scale;
                pane_h = 0;
            }

            shell = XtVaCreatePopupShell("window", topLevelShellWidgetClass, top, NULL);
            form = XtVaCreateManagedWidget("form", xmFormWidgetClass, shell, NULL);
            bar = XmCreateMenuBar(form, "menubar", NULL, 0);
            XtManageChild(bar);
            pane = XmCreatePulldownMenu(bar, "filePane", NULL, 0);
            popup = XmCreatePopupMenu(form, "popup", NULL, 0);

            w = XtVaCreateManagedWidget("File", xmCascadeButtonWidgetClass, bar,
                                        XmNsubMenuId, pane, NULL);
            expect_margins(w, bar_w, bar_h, "menubar CascadeButton");
            w = XtVaCreateManagedWidget("Help", xmCascadeButtonGadgetClass, bar, NULL);
            expect_margins(w, bar_w, bar_h, "menubar CascadeButtonGadget");

            expect_margins(item(xmPushButtonGadgetClass, pane, "exitGadget"),
                           item_w, item_h, "pulldown PushButtonGadget");
            expect_margins(item(xmPushButtonWidgetClass, pane, "exitWidget"),
                           item_w, item_h, "pulldown PushButton");
            expect_margins(item(xmToggleButtonGadgetClass, pane, "toggleGadget"),
                           item_w, toggle_h, "pulldown ToggleButtonGadget");
            expect_margins(item(xmToggleButtonWidgetClass, pane, "toggleWidget"),
                           item_w, toggle_h, "pulldown ToggleButton");
            expect_margins(item(xmCascadeButtonGadgetClass, pane, "moreGadget"),
                           item_w, item_h, "pulldown CascadeButtonGadget");
            expect_margins(item(xmCascadeButtonWidgetClass, pane, "moreWidget"),
                           item_w, item_h, "pulldown CascadeButton");
            expect_margins(item(xmPushButtonGadgetClass, popup, "popupItem"),
                           item_w, item_h, "popup PushButtonGadget");

            XtVaGetValues(pane, XmNmarginHeight, &rc_margin_h, NULL);
            fprintf(stderr, "STATE pulldown marginHeight=%u expected=%u\n",
                    (unsigned)rc_margin_h, pane_h);
            CHECK(rc_margin_h == pane_h);
            XtVaGetValues(popup, XmNmarginHeight, &rc_margin_h, NULL);
            CHECK(rc_margin_h == pane_h);

            check_pane_rows(bar, scale, classic);

            if (classic) {
                /* Ownership: explicit arguments and database values win, and
                 * buttons outside menus keep the historical 2-pixel margin.
                 * Each case gets its own pane or bar because menus equalize
                 * sibling margins so that their columns line up. */
                Widget own = XmCreatePulldownMenu(bar, "explicitPane", NULL, 0);
                w = XtVaCreateManagedWidget("explicit", xmPushButtonGadgetClass, own,
                                            XmNmarginWidth, 1, XmNmarginHeight, 1, NULL);
                expect_margins(w, 1, 1, "explicit pulldown item");
                own = XmCreatePulldownMenu(bar, "databasePane", NULL, 0);
                expect_margins(item(xmPushButtonWidgetClass, own, "fromDatabase"),
                               1, 1, "database pulldown item");
                own = XmCreateMenuBar(form, "explicitBar", NULL, 0);
                w = XtVaCreateManagedWidget("explicitCascade", xmCascadeButtonWidgetClass, own,
                                            XmNmarginWidth, 1, NULL);
                expect_margins(w, 1, bar_h, "explicit menubar cascade");
                own = XmCreateMenuBar(form, "databaseBar", NULL, 0);
                expect_margins(item(xmCascadeButtonGadgetClass, own, "fromDatabase"),
                               1, 1, "database menubar gadget");
                expect_margins(item(xmPushButtonWidgetClass, form, "workArea"),
                               2, 2, "work-area PushButton");
                expect_margins(item(xmPushButtonGadgetClass, form, "workAreaGadget"),
                               2, 2, "work-area PushButtonGadget");
                expect_margins(item(xmToggleButtonGadgetClass, form, "workAreaToggle"),
                               2, 2, "work-area ToggleButtonGadget");
            }
            XtDestroyWidget(shell);
        }
    }
    printf("PASS menu item padding: %u margin checks\n", checks);
    return 0;
}
