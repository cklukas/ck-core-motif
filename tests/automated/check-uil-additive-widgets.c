/* Fetch all 47 ABI 9 additive UIL widget/layout classes through Mrm and verify
 * exact widget classes, resources, enums, constraints, and callbacks. */
#include <Xm/XmAll.h>
#include <Mrm/MrmAppl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks = 0;
static unsigned toggle_callbacks = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "%s:%d: FAILED: %s\n", __FILE__, __LINE__, #cond); \
        return EXIT_FAILURE; \
    } \
    ++checks; \
} while (0)

static void on_toggle_changed(Widget w, XtPointer client, XtPointer call)
{
    (void)w;
    (void)client;
    (void)call;
    ++toggle_callbacks;
}

static void on_header_overflow(Widget w, XtPointer client, XtPointer call)
{
    (void)w;
    (void)client;
    (void)call;
}

static void on_split_changed(Widget w, XtPointer client, XtPointer call)
{
    (void)w;
    (void)client;
    (void)call;
}

static void pump(XtAppContext app, Display *dpy)
{
    XSync(dpy, False);
    for (int i = 0; i < 64 && XtAppPending(app); ++i)
        XtAppProcessEvent(app, XtIMAll);
    XSync(dpy, False);
}

int main(int argc, char **argv)
{
    XtAppContext app;
    Widget shell, root_dock = NULL;
    Display *dpy;
    MrmHierarchy hierarchy = NULL;
    MrmType class_code = 0;
    String uid_list[1];
    MrmRegisterArg reglist[] = {
        {(String)"on_toggle_changed", (XtPointer)on_toggle_changed},
        {(String)"on_header_overflow", (XtPointer)on_header_overflow},
        {(String)"on_split_changed", (XtPointer)on_split_changed}
    };

    if (argc < 2) {
        fprintf(stderr, "usage: %s UID_FILE\n", argv[0]);
        return EXIT_FAILURE;
    }
    uid_list[0] = argv[1];

    MrmInitialize();
    shell = XtVaAppInitialize(&app, "UilAdditiveTest", NULL, 0, &argc, argv,
                              NULL, XmNwidth, 960, XmNheight, 720, NULL);
    dpy = XtDisplay(shell);

    CHECK(MrmOpenHierarchyPerDisplay(dpy, 1, uid_list, NULL, &hierarchy) == MrmSUCCESS);
    CHECK(MrmRegisterNames(reglist, XtNumber(reglist)) == MrmSUCCESS);
    CHECK(MrmFetchWidget(hierarchy, (String)"rootDock", shell, &root_dock, &class_code) == MrmSUCCESS);
    CHECK(root_dock != NULL && XmIsDockLayout(root_dock));
    XtManageChild(root_dock);

    /* Verify every single one of the 47 UIL classes resolved and instantiated. */
    {
        struct {
            const char *path;
            WidgetClass *klass;
        } expected[] = {
            {"*topHeader", &xmHeaderBarWidgetClass},
            {"*leftSidebar", &xmSidebarWidgetClass},
            {"*bottomStatus", &xmStatusBarWidgetClass},
            {"*centerSplit", &xmSplitLayoutWidgetClass},
            {"*leftStack", &xmStackLayoutWidgetClass},
            {"*rightOverlay", &xmOverlayLayoutWidgetClass},
            {"*wToggleSwitch", &xmToggleSwitchWidgetClass},
            {"*wProgressBar", &xmProgressBarWidgetClass},
            {"*wProgressRing", &xmProgressRingWidgetClass},
            {"*wLabeledScale", &xmLabeledScaleWidgetClass},
            {"*wTreeView", &xmTreeViewWidgetClass},
            {"*wDataGrid", &xmDataGridWidgetClass},
            {"*wToolbar", &xmToolbarWidgetClass},
            {"*wFlex", &xmFlexLayoutWidgetClass},
            {"*wFlow", &xmFlexLayoutWidgetClass},
            {"*wGrid", &xmGridLayoutWidgetClass},
            {"*wBadge", &xmBadgeWidgetClass},
            {"*wChip", &xmChipWidgetClass},
            {"*wAvatar", &xmAvatarWidgetClass},
            {"*wIconLabel", &xmIconLabelWidgetClass},
            {"*wDivider", &xmDividerWidgetClass},
            {"*wLink", &xmLinkWidgetClass},
            {"*wSpinner", &xmSpinnerWidgetClass},
            {"*wSkeleton", &xmSkeletonWidgetClass},
            {"*wSearchBox", &xmSearchBoxWidgetClass},
            {"*wAutoSuggestBox", &xmAutoSuggestBoxWidgetClass},
            {"*wNumberBox", &xmNumberBoxWidgetClass},
            {"*wStepper", &xmStepperWidgetClass},
            {"*wRatingControl", &xmRatingControlWidgetClass},
            {"*wSegmentedControl", &xmSegmentedControlWidgetClass},
            {"*wBreadcrumbBar", &xmBreadcrumbBarWidgetClass},
            {"*wDisclosure", &xmDisclosureWidgetClass},
            {"*wFormSection", &xmFormSectionWidgetClass},
            {"*wEmptyState", &xmEmptyStateWidgetClass},
            {"*wInfoBar", &xmInfoBarWidgetClass},
            {"*wToast", &xmToastWidgetClass},
            {"*wPrompt", &xmPromptWidgetClass},
            {"*wDropHighlight", &xmDropHighlightWidgetClass},
            {"*wRowActions", &xmRowActionsWidgetClass},
            {"*wCommandPalette", &xmCommandPaletteWidgetClass},
            {"*wCalendar", &xmCalendarWidgetClass},
            {"*wDatePicker", &xmDatePickerWidgetClass},
            {"*wTimePicker", &xmTimePickerWidgetClass},
            {"*wColorPicker", &xmColorPickerWidgetClass},
            {"*wFlyout", &xmFlyoutWidgetClass},
            {"*wTeachingTip", &xmTeachingTipWidgetClass}
        };
        for (size_t i = 0; i < XtNumber(expected); ++i) {
            Widget w = XtNameToWidget(root_dock, (String)expected[i].path);
            if (!w || !XtIsSubclass(w, *expected[i].klass)) {
                fprintf(stderr, "Missing or wrong class for %s (w=%p)\n",
                        expected[i].path, (void *)w);
                return EXIT_FAILURE;
            }
            ++checks;
        }
    }

    XtRealizeWidget(shell);
    pump(app, dpy);

    /* Verify actual decoded resource values, enums, and constraints! */
    {
        unsigned char corner = 0, area = 0, halign = 0, slot = 0, sev = 0;
        unsigned char stack_parent_cross = 0, stack_child_cross = 0;
        unsigned char ov_h = 0, ov_v = 0, split_pol = 0;
        Boolean set_val = False, expand_val = False, pass_through = False;
        Boolean expanded = False, fmt24 = False;
        int prog_val = 0, scale_val = 0, badge_cnt = 0, ratio = 0;
        int col_span = 0, num_val = 0, year = 0, hour = 0, rating = 0;

        Widget hdr = XtNameToWidget(root_dock, (String)"*topHeader");
        Widget hdr_save = XtNameToWidget(root_dock, (String)"*hdrSave");
        Widget split = XtNameToWidget(root_dock, (String)"*centerSplit");
        Widget stack = XtNameToWidget(root_dock, (String)"*leftStack");
        Widget tgl = XtNameToWidget(root_dock, (String)"*wToggleSwitch");
        Widget pbar = XtNameToWidget(root_dock, (String)"*wProgressBar");
        Widget lscale = XtNameToWidget(root_dock, (String)"*wLabeledScale");
        Widget badge = XtNameToWidget(root_dock, (String)"*wBadge");
        Widget disc = XtNameToWidget(root_dock, (String)"*wDisclosure");
        Widget num = XtNameToWidget(root_dock, (String)"*wNumberBox");
        Widget cal = XtNameToWidget(root_dock, (String)"*wCalendar");
        Widget tp = XtNameToWidget(root_dock, (String)"*wTimePicker");
        Widget rat = XtNameToWidget(root_dock, (String)"*wRatingControl");
        Widget pill = XtNameToWidget(root_dock, (String)"*overlayPill");

        XtVaGetValues(root_dock, XmNdockCornerPolicy, &corner, NULL);
        CHECK(corner == XmDOCK_CORNER_VERTICAL_FIRST);

        XtVaGetValues(hdr, XmNdockArea, &area,
                      XmNheaderBarTitleAlignment, &halign, NULL);
        CHECK(area == XmDOCK_AREA_TOP);
        CHECK(halign == XmHEADER_BAR_TITLE_CENTER);

        XtVaGetValues(hdr_save, XmNheaderBarSlot, &slot, NULL);
        CHECK(slot == XmHEADER_BAR_SLOT_TRAILING);

        XtVaGetValues(split, XmNsplitResizePolicy, &split_pol,
                      XmNsplitRatio, &ratio, NULL);
        CHECK(split_pol == XmSPLIT_RESIZE_PROPORTIONAL);
        CHECK(ratio == 400);

        /* Dual Argument + Constraint resource XmNstackCrossAlignment works on BOTH
         * parent XmStackLayout and child XmToggleSwitch! */
        XtVaGetValues(stack, XmNstackCrossAlignment, &stack_parent_cross, NULL);
        CHECK(stack_parent_cross == XmSTACK_CROSS_STRETCH);
        XtVaGetValues(tgl, XmNset, &set_val,
                      XmNstackExpand, &expand_val,
                      XmNstackCrossAlignment, &stack_child_cross, NULL);
        CHECK(set_val == True);
        CHECK(expand_val == True);
        CHECK(stack_child_cross == XmSTACK_CROSS_CENTER);

        /* Verify UIL callback wired cleanly on XmToggleSwitch. */
        XmToggleSwitchSetState(tgl, False, True);
        CHECK(toggle_callbacks == 1);

        XtVaGetValues(pbar, XmNprogressValue, &prog_val, NULL);
        CHECK(prog_val == 42);

        XtVaGetValues(lscale, XmNvalue, &scale_val, NULL);
        CHECK(scale_val == 60);

        XtVaGetValues(badge, XmNbadgeCount, &badge_cnt,
                      XmNbadgeSeverity, &sev, NULL);
        CHECK(badge_cnt == 7 && sev == XmBADGE_WARNING);

        XtVaGetValues(disc, XmNgridColumnSpan, &col_span,
                      XmNexpanded, &expanded, NULL);
        CHECK(col_span == 2 && expanded == True);

        XtVaGetValues(num, XmNnumberValue, &num_val, NULL);
        CHECK(num_val == 128);

        XtVaGetValues(cal, XmNcalendarYear, &year, NULL);
        CHECK(year == 2026);

        XtVaGetValues(tp, XmNtimePickerHour, &hour,
                      XmNtimePickerFormat24Hour, &fmt24, NULL);
        CHECK(hour == 14 && fmt24 == True);

        XtVaGetValues(rat, XmNratingValue, &rating, NULL);
        CHECK(rating == 4);

        XtVaGetValues(pill, XmNoverlayHorizontalAlignment, &ov_h,
                      XmNoverlayVerticalAlignment, &ov_v,
                      XmNoverlayPassThrough, &pass_through, NULL);
        CHECK(ov_h == XmOVERLAY_ALIGN_END);
        CHECK(ov_v == XmOVERLAY_ALIGN_START);
        CHECK(pass_through == True);
    }

    CHECK(MrmCloseHierarchy(hierarchy) == MrmSUCCESS);
    XtDestroyWidget(shell);
    XtCloseDisplay(dpy);
    XtDestroyApplicationContext(app);
    printf("PASS uil-additive-widgets: %u checks\n", checks);
    return EXIT_SUCCESS;
}
