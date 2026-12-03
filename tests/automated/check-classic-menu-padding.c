/* Menu item padding: classic menu bars, pulldowns and popups give their
 * buttons readable, DPI-scaled item margins; work-area buttons, explicit
 * application or resource-database margins and modern profiles keep their
 * established values. */
#include <Xm/Xm.h>
#include <Xm/Appearance.h>
#include <Xm/CascadeB.h>
#include <Xm/CascadeBG.h>
#include <Xm/Display.h>
#include <Xm/Form.h>
#include <Xm/PushB.h>
#include <Xm/PushBG.h>
#include <Xm/RowColumn.h>
#include <Xm/ToggleB.h>
#include <Xm/ToggleBG.h>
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
