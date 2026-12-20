#include <Xm/XmAll.h>
#include <Xm/LabeledScale.h>
#include <Xm/Accessible.h>
#include <Xm/Appearance.h>
#include <Xm/BulletinB.h>
#include <Xm/Display.h>
#include <Xm/Label.h>
#include <Xm/Scale.h>
#include <X11/keysym.h>
#include <limits.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "%s:%d: FAILED: %s\n", __FILE__, __LINE__, #cond); \
        return EXIT_FAILURE; \
    } \
    ++checks; \
} while (0)

typedef struct {
    unsigned count;
    int last_reason;
    int last_min;
    int last_max;
    int last_value;
    short last_dp;
    char last_formatted[96];
    Boolean destroy_on_call;
} CallbackLog;

static void record_cb(Widget w, XtPointer client, XtPointer call)
{
    CallbackLog *log = (CallbackLog *)client;
    XmLabeledScaleCallbackStruct *cb = (XmLabeledScaleCallbackStruct *)call;
    if (!log || !cb)
        return;
    ++log->count;
    log->last_reason = cb->reason;
    log->last_min = cb->minimum;
    log->last_max = cb->maximum;
    log->last_value = cb->value;
    log->last_dp = cb->decimal_points;
    if (cb->formatted_value) {
        snprintf(log->last_formatted, sizeof(log->last_formatted), "%s",
                 cb->formatted_value);
    } else {
        log->last_formatted[0] = '\0';
    }
    if (log->destroy_on_call)
        XtDestroyWidget(w);
}

static void pump(XtAppContext app, Display *dpy)
{
    XSync(dpy, False);
    for (int i = 0; i < 64 && XtAppPending(app); ++i)
        XtAppProcessEvent(app, XtIMAll);
    XSync(dpy, False);
}

static void send_key(Widget w, KeySym sym)
{
    XEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.xkey.type = KeyPress;
    ev.xkey.display = XtDisplay(w);
    ev.xkey.window = XtWindow(w);
    ev.xkey.root = DefaultRootWindow(XtDisplay(w));
    ev.xkey.same_screen = True;
    ev.xkey.keycode = XKeysymToKeycode(XtDisplay(w), sym);
    XtDispatchEvent(&ev);
}

static Boolean label_equals(Widget label, const char *expected)
{
    XmString s = NULL;
    char *text = NULL;
    Boolean ok = False;
    if (!label)
        return False;
    XtVaGetValues(label, XmNlabelString, &s, NULL);
    if (s) {
        text = XmStringUnparse(s, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                               NULL, 0, XmOUTPUT_ALL);
        XmStringFree(s);
    }
    ok = (text != NULL && strcmp(text, expected) == 0);
    XtFree(text);
    return ok;
}

static Boolean rects_overlap(Widget a, Widget b)
{
    Position ax, ay, bx, by;
    Dimension aw, ah, bw, bh;
    if (!a || !b || !XtIsManaged(a) || !XtIsManaged(b))
        return False;
    Boolean am = False, bm = False;
    XtVaGetValues(a, XmNx, &ax, XmNy, &ay, XmNwidth, &aw, XmNheight, &ah,
                  XmNmappedWhenManaged, &am, NULL);
    XtVaGetValues(b, XmNx, &bx, XmNy, &by, XmNwidth, &bw, XmNheight, &bh,
                  XmNmappedWhenManaged, &bm, NULL);
    if (!am || !bm)
        return False;
    return !(ax + (int)aw <= bx || bx + (int)bw <= ax ||
             ay + (int)ah <= by || by + (int)bh <= ay);
}

int main(int argc, char **argv)
{
    XtAppContext app;
    Widget shell, board, ls, scale, title_l, val_l, min_l, max_l;
    Display *dpy;
    XmString title;
    CallbackLog vc_log = {0}, drag_log = {0};
    int lo = -1, hi = -1, sval = -1;
    char buf[96];

    shell = XtVaAppInitialize(&app, "LabeledScaleTest", NULL, 0, &argc, argv,
                              NULL, XmNwidth, 460, XmNheight, 360, NULL);
    dpy = XtDisplay(shell);
    board = XmCreateBulletinBoard(shell, (char *)"board", NULL, 0);
    XtManageChild(board);

    /* 1. Null and wrong-class guards. */
    XmLabeledScaleGetRange(NULL, &lo, &hi);
    CHECK(lo == 0 && hi == 0);
    XmLabeledScaleGetRange(board, &lo, &hi);
    CHECK(lo == 0 && hi == 0);
    CHECK(XmLabeledScaleGetValue(NULL) == 0);
    CHECK(XmLabeledScaleGetValue(board) == 0);
    CHECK(XmLabeledScaleGetScale(NULL) == NULL);
    CHECK(XmLabeledScaleGetScale(board) == NULL);
    CHECK(XmLabeledScaleGetTitleLabel(board) == NULL);
    CHECK(XmLabeledScaleGetValueLabel(board) == NULL);
    CHECK(XmLabeledScaleGetMinimumLabel(board) == NULL);
    CHECK(XmLabeledScaleGetMaximumLabel(board) == NULL);
    XmLabeledScaleSetRange(NULL, 0, 10, True);
    XmLabeledScaleSetValue(board, 5, True);
    XmLabeledScaleSyncFromScale(board, True);
    buf[0] = 'X';
    XmLabeledScaleFormatValue(board, 10, buf, sizeof(buf));
    CHECK(buf[0] == '\0');
    XmLabeledScaleFormatValue(NULL, 10, NULL, 0);

    /* 2. Creation and public-child handles. */
    title = XmStringCreateLocalized((char *)"Playback volume");
    ls = XmVaCreateManagedLabeledScale(
        board, (char *)"volume",
        XmNlabelString, title,
        XmNminimum, 0,
        XmNmaximum, 100,
        XmNvalue, 35,
        XmNlabeledScaleUnit, (char *)"%",
        NULL);
    XmStringFree(title);
    CHECK(ls != NULL && XmIsLabeledScale(ls));

    /* Verify convenience constructors compile and work too. */
    {
        Widget w1 = XmCreateLabeledScale(board, (char *)"lsCreate", NULL, 0);
        Widget w2 = XmVaCreateLabeledScale(board, (char *)"lsVa",
                                           XmNminimum, 10, XmNmaximum, 20,
                                           XmNvalue, 15, NULL);
        CHECK(w1 != NULL && XmIsLabeledScale(w1));
        CHECK(w2 != NULL && XmIsLabeledScale(w2));
        CHECK(XmLabeledScaleGetValue(w2) == 15);
        XtDestroyWidget(w1);
        XtDestroyWidget(w2);
    }

    scale = XmLabeledScaleGetScale(ls);
    title_l = XmLabeledScaleGetTitleLabel(ls);
    val_l = XmLabeledScaleGetValueLabel(ls);
    min_l = XmLabeledScaleGetMinimumLabel(ls);
    max_l = XmLabeledScaleGetMaximumLabel(ls);
    CHECK(scale != NULL && XmIsScale(scale));
    CHECK(title_l != NULL && XmIsLabel(title_l));
    CHECK(val_l != NULL && XmIsLabel(val_l));
    CHECK(min_l != NULL && XmIsLabel(min_l));
    CHECK(max_l != NULL && XmIsLabel(max_l));

    {
        unsigned char show_val = XmNEAR_SLIDER;
        XtVaGetValues(scale, XmNshowValue, &show_val, NULL);
        CHECK(show_val == XmNONE);
    }

    /* Synthetic XmNlabelString GetValues must return an independent copy. */
    {
        XmString got = NULL;
        char *txt = NULL;
        XtVaGetValues(ls, XmNlabelString, &got, NULL);
        CHECK(got != NULL);
        txt = XmStringUnparse(got, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT,
                              NULL, 0, XmOUTPUT_ALL);
        CHECK(txt != NULL && strcmp(txt, "Playback volume") == 0);
        XtFree(txt);
        XmStringFree(got);
    }

    XtAddCallback(ls, XmNlabeledScaleValueChangedCallback, record_cb, &vc_log);
    XtAddCallback(ls, XmNlabeledScaleDragCallback, record_cb, &drag_log);

    XtRealizeWidget(shell);
    pump(app, dpy);

    /* 3. Initial state & horizontal layout non-overlap. */
    XmLabeledScaleGetRange(ls, &lo, &hi);
    CHECK(lo == 0 && hi == 100 && XmLabeledScaleGetValue(ls) == 35);
    XmScaleGetValue(scale, &sval);
    CHECK(sval == 35);
    CHECK(label_equals(title_l, "Playback volume"));
    CHECK(label_equals(val_l, "35%"));
    CHECK(label_equals(min_l, "0%"));
    CHECK(label_equals(max_l, "100%"));
    CHECK(!rects_overlap(title_l, val_l));
    CHECK(!rects_overlap(title_l, scale));
    CHECK(!rects_overlap(val_l, scale));
    CHECK(!rects_overlap(min_l, max_l));
    CHECK(!rects_overlap(min_l, scale));
    CHECK(!rects_overlap(max_l, scale));

    /* 4. Stable value width across dragging / updates. */
    {
        Position vx0 = 0, vx1 = 0;
        Dimension vw0 = 0, vw1 = 0, tw0 = 0, tw1 = 0;
        XtVaGetValues(val_l, XmNx, &vx0, XmNwidth, &vw0, NULL);
        XtVaGetValues(title_l, XmNwidth, &tw0, NULL);
        XmLabeledScaleSetValue(ls, 100, True);
        pump(app, dpy);
        CHECK(vc_log.count == 1 && vc_log.last_reason == XmCR_VALUE_CHANGED);
        CHECK(vc_log.last_value == 100 && strcmp(vc_log.last_formatted, "100%") == 0);
        CHECK(label_equals(val_l, "100%"));
        XtVaGetValues(val_l, XmNx, &vx1, XmNwidth, &vw1, NULL);
        XtVaGetValues(title_l, XmNwidth, &tw1, NULL);
        CHECK(vx0 == vx1 && vw0 == vw1 && tw0 == tw1);
        /* No-op set does not emit duplicate callback. */
        XmLabeledScaleSetValue(ls, 100, True);
        CHECK(vc_log.count == 1);
    }

    /* 5. Synchronization from owned XmScale (direct API, XtSetValues, callbacks). */
    XmScaleSetValue(scale, 42);
    XmLabeledScaleSyncFromScale(ls, True);
    pump(app, dpy);
    CHECK(XmLabeledScaleGetValue(ls) == 42);
    CHECK(label_equals(val_l, "42%"));
    CHECK(vc_log.count == 2 && vc_log.last_value == 42);

    /* Direct XtSetValues on scale auto-syncs via XtNchangeHook without
     * clobbering automatic scaleMultiple == 0. */
    XtVaSetValues(scale, XmNvalue, 71, NULL);
    pump(app, dpy);
    CHECK(XmLabeledScaleGetValue(ls) == 71);
    CHECK(label_equals(val_l, "71%"));
    XmLabeledScaleSetRange(ls, 0, 1000, False);
    pump(app, dpy);
    {
        int sm = 0;
        XtVaGetValues(scale, XmNscaleMultiple, &sm, NULL);
        CHECK(sm == 100);
    }
    XmLabeledScaleSetRange(ls, 0, 100, False);
    XmLabeledScaleSetValue(ls, 50, False);
    pump(app, dpy);

    /* Simulated scale drag & valueChanged callbacks. */
    {
        XmScaleCallbackStruct scb = {0};
        scb.reason = XmCR_DRAG;
        scb.value = 64;
        XtCallCallbacks(scale, XmNdragCallback, &scb);
        pump(app, dpy);
        CHECK(XmLabeledScaleGetValue(ls) == 64);
        CHECK(label_equals(val_l, "64%"));
        CHECK(drag_log.count == 1 && drag_log.last_reason == XmCR_DRAG &&
              drag_log.last_value == 64 &&
              strcmp(drag_log.last_formatted, "64%") == 0);

        scb.reason = XmCR_VALUE_CHANGED;
        scb.value = 66;
        XtCallCallbacks(scale, XmNvalueChangedCallback, &scb);
        pump(app, dpy);
        CHECK(XmLabeledScaleGetValue(ls) == 66);
        CHECK(label_equals(val_l, "66%"));
        CHECK(vc_log.count == 3 && vc_log.last_value == 66);
    }

    /* 6. Decimal points, negative values, formatting, and range normalization. */
    XtVaSetValues(ls,
                  XmNminimum, -500,
                  XmNmaximum, 500,
                  XmNvalue, -5,
                  XmNdecimalPoints, 2,
                  XmNlabeledScaleUnit, (char *)" dB",
                  NULL);
    pump(app, dpy);
    CHECK(label_equals(val_l, "-0.05 dB"));
    CHECK(label_equals(min_l, "-5.00 dB"));
    CHECK(label_equals(max_l, "5.00 dB"));
    XmLabeledScaleFormatValue(ls, INT_MIN, buf, sizeof(buf));
    CHECK(strncmp(buf, "-21474836.48 dB", sizeof(buf)) == 0);
    XmLabeledScaleFormatValue(ls, -5, buf, 4);
    CHECK(strcmp(buf, "-0.") == 0);

    /* Optional locale decimal-point verification when a comma locale exists. */
    {
        char *saved = setlocale(LC_NUMERIC, NULL);
        char saved_copy[64] = "C";
        if (saved)
            snprintf(saved_copy, sizeof(saved_copy), "%s", saved);
        if (setlocale(LC_NUMERIC, "de_DE.UTF-8") != NULL ||
            setlocale(LC_NUMERIC, "fr_FR.UTF-8") != NULL) {
            const struct lconv *lc = localeconv();
            if (lc && lc->decimal_point && strcmp(lc->decimal_point, ",") == 0) {
                XmLabeledScaleFormatValue(ls, -5, buf, sizeof(buf));
                CHECK(strcmp(buf, "-0,05 dB") == 0);
            }
        }
        setlocale(LC_NUMERIC, saved_copy);
    }

    /* Inverted, equal, huge-span, and extreme decimal/multiple clamping. */
    XtVaSetValues(ls, XmNdecimalPoints, 99, XmNscaleMultiple, -5, NULL);
    XmLabeledScaleSetRange(ls, 50, 10, False);
    XmLabeledScaleGetRange(ls, &lo, &hi);
    CHECK(lo == 50 && hi == 51 && XmLabeledScaleGetValue(ls) == 50);
    {
        short dp = 0;
        XtVaGetValues(ls, XmNdecimalPoints, &dp, NULL);
        CHECK(dp == 6);
    }
    XmLabeledScaleSetRange(ls, INT_MAX, INT_MAX, False);
    XmLabeledScaleGetRange(ls, &lo, &hi);
    CHECK(lo == INT_MAX - 1 && hi == INT_MAX);
    XmLabeledScaleSetRange(ls, INT_MIN, INT_MAX, False);
    XmLabeledScaleGetRange(ls, &lo, &hi);
    CHECK((long long)hi - (long long)lo == (long long)(INT_MAX / 2));

    /* Restore clean range for layout/RTL/appearance/keyboard/a11y checks. */
    XtVaSetValues(ls,
                  XmNminimum, 0,
                  XmNmaximum, 100,
                  XmNvalue, 50,
                  XmNdecimalPoints, 0,
                  XmNscaleMultiple, 10,
                  XmNlabeledScaleUnit, (char *)"%",
                  NULL);
    pump(app, dpy);

    /* 7. Show/hide flags and vertical orientation. */
    XtVaSetValues(ls, XmNlabeledScaleShowEndpoints, False,
                  XmNlabeledScaleShowValue, False, NULL);
    pump(app, dpy);
    CHECK(!XtIsManaged(min_l) && !XtIsManaged(max_l) && !XtIsManaged(val_l));

    XtVaSetValues(ls, XmNlabeledScaleShowEndpoints, True,
                  XmNlabeledScaleShowValue, True,
                  XmNorientation, XmVERTICAL, NULL);
    pump(app, dpy);
    CHECK(XtIsManaged(min_l) && XtIsManaged(max_l) && XtIsManaged(val_l));
    {
        Position max_y = 0, min_y = 0;
        XtVaGetValues(max_l, XmNy, &max_y, NULL);
        XtVaGetValues(min_l, XmNy, &min_y, NULL);
        CHECK(max_y < min_y);
        CHECK(!rects_overlap(scale, max_l));
        CHECK(!rects_overlap(scale, min_l));
    }
    /* Flip vertical to XmMAX_ON_BOTTOM. */
    XtVaSetValues(ls, XmNprocessingDirection, XmMAX_ON_BOTTOM, NULL);
    pump(app, dpy);
    {
        Position max_y = 0, min_y = 0;
        XtVaGetValues(max_l, XmNy, &max_y, NULL);
        XtVaGetValues(min_l, XmNy, &min_y, NULL);
        CHECK(min_y < max_y);
    }

    /* 8. RTL horizontal mirroring and explicit processingDirection override. */
    {
        XmString rtl_title = XmStringCreateLocalized((char *)"RTL Volume");
        Widget rtl_ls = XmVaCreateManagedLabeledScale(
            board, (char *)"rtlVolume",
            XmNlabelString, rtl_title,
            XmNminimum, 0,
            XmNmaximum, 100,
            XmNvalue, 50,
            XmNlayoutDirection, XmRIGHT_TO_LEFT,
            XmNlabeledScaleUnit, (char *)"%",
            NULL);
        Widget rtl_scale = XmLabeledScaleGetScale(rtl_ls);
        Widget rtl_title_l = XmLabeledScaleGetTitleLabel(rtl_ls);
        Widget rtl_val_l = XmLabeledScaleGetValueLabel(rtl_ls);
        Widget rtl_min_l = XmLabeledScaleGetMinimumLabel(rtl_ls);
        Widget rtl_max_l = XmLabeledScaleGetMaximumLabel(rtl_ls);
        unsigned char pdir = 0, min_al = 0, max_al = 0;
        Position tx = 0, vx = 0, minx = 0, maxx = 0;
        XmStringFree(rtl_title);
        pump(app, dpy);

        XtVaGetValues(rtl_scale, XmNprocessingDirection, &pdir, NULL);
        CHECK(pdir == XmMAX_ON_LEFT);
        XtVaGetValues(rtl_title_l, XmNx, &tx, NULL);
        XtVaGetValues(rtl_val_l, XmNx, &vx, NULL);
        XtVaGetValues(rtl_min_l, XmNx, &minx, XmNalignment, &min_al, NULL);
        XtVaGetValues(rtl_max_l, XmNx, &maxx, XmNalignment, &max_al, NULL);
        CHECK(tx > vx);
        CHECK(maxx < minx);
        CHECK(max_al == XmALIGNMENT_END);       /* physical left in RTL */
        CHECK(min_al == XmALIGNMENT_BEGINNING); /* physical right in RTL */
        CHECK(!rects_overlap(rtl_title_l, rtl_val_l));
        CHECK(!rects_overlap(rtl_min_l, rtl_max_l));

        /* Keyboard in RTL XmMAX_ON_LEFT: Left increments, Right decrements. */
        int before = XmLabeledScaleGetValue(rtl_ls);
        send_key(rtl_ls, XK_Left);
        CHECK(XmLabeledScaleGetValue(rtl_ls) == before + 1);
        send_key(rtl_ls, XK_Right);
        CHECK(XmLabeledScaleGetValue(rtl_ls) == before);

        /* Explicit processingDirection overrides RTL default. */
        XtVaSetValues(rtl_ls, XmNprocessingDirection, XmMAX_ON_RIGHT, NULL);
        pump(app, dpy);
        XtVaGetValues(rtl_scale, XmNprocessingDirection, &pdir, NULL);
        CHECK(pdir == XmMAX_ON_RIGHT);
        XtVaGetValues(rtl_min_l, XmNx, &minx, NULL);
        XtVaGetValues(rtl_max_l, XmNx, &maxx, NULL);
        CHECK(minx < maxx);
        XtDestroyWidget(rtl_ls);
        pump(app, dpy);
    }

    /* Back to LTR horizontal for keyboard, constrained resize, appearance, a11y. */
    XtVaSetValues(ls,
                  XmNorientation, XmHORIZONTAL,
                  XmNprocessingDirection, 0,
                  XmNvalue, 50,
                  NULL);
    pump(app, dpy);

    /* 9. Keyboard stepping (LTR horizontal) and insensitivity guard. */
    send_key(ls, XK_Right);
    CHECK(XmLabeledScaleGetValue(ls) == 51);
    send_key(ls, XK_Left);
    CHECK(XmLabeledScaleGetValue(ls) == 50);
    send_key(ls, XK_Page_Up);
    CHECK(XmLabeledScaleGetValue(ls) == 60);
    send_key(ls, XK_Page_Down);
    CHECK(XmLabeledScaleGetValue(ls) == 50);
    send_key(ls, XK_Home);
    CHECK(XmLabeledScaleGetValue(ls) == 0);
    send_key(ls, XK_End);
    CHECK(XmLabeledScaleGetValue(ls) == 100);
    XtSetSensitive(ls, False);
    send_key(ls, XK_Left);
    CHECK(XmLabeledScaleGetValue(ls) == 100);
    XtSetSensitive(ls, True);
    XmLabeledScaleSetValue(ls, 50, False);
    pump(app, dpy);

    /* 10. Constrained allocations and restoring automatic sizing. */
    {
        Dimension nat_w = 0, nat_h = 0, got_w = 0, got_h = 0;
        XtVaGetValues(ls, XmNwidth, &nat_w, XmNheight, &nat_h, NULL);
        CHECK(nat_w > 100 && nat_h > 30);
        XtVaSetValues(ls, XmNwidth, 40, XmNheight, 24, NULL);
        pump(app, dpy);
        XtVaSetValues(ls, XmNwidth, 10, XmNheight, 10, NULL);
        pump(app, dpy);
        XtVaSetValues(ls, XmNwidth, 1, XmNheight, 1, NULL);
        pump(app, dpy);
        XtVaSetValues(ls, XmNwidth, 0, XmNheight, 0, NULL);
        pump(app, dpy);
        XtVaGetValues(ls, XmNwidth, &got_w, XmNheight, &got_h, NULL);
        CHECK(got_w >= nat_w / 2 && got_h >= nat_h / 2);
        CHECK(!rects_overlap(title_l, val_l));
        CHECK(!rects_overlap(min_l, max_l));
    }

    /* 11. All 4 appearance profiles, density, and live DPI scale. */
    {
        static const XmAppearanceProfile profiles[] = {
            XmAPPEARANCE_CLASSIC,
            XmAPPEARANCE_MODERN_LIGHT,
            XmAPPEARANCE_HIGH_CONTRAST,
            XmAPPEARANCE_MODERN_DARK
        };
        for (size_t i = 0; i < XtNumber(profiles); ++i) {
            CHECK(XmApplyAppearanceProfile(dpy, profiles[i]));
            pump(app, dpy);
            CHECK(!rects_overlap(title_l, val_l));
            CHECK(!rects_overlap(min_l, max_l));
        }
        CHECK(XmApplyAppearanceDensity(dpy, XmAPPEARANCE_DENSITY_COMPACT));
        pump(app, dpy);
        {
            Dimension sp_compact = 0, sp_comf = 0;
            XtVaGetValues(ls, XmNspacing, &sp_compact, NULL);
            CHECK(XmApplyAppearanceDensity(dpy, XmAPPEARANCE_DENSITY_COMFORTABLE));
            pump(app, dpy);
            XtVaGetValues(ls, XmNspacing, &sp_comf, NULL);
            CHECK(sp_compact < sp_comf);
        }
        CHECK(XmSetDisplayScaleOverride(dpy, 2.0));
        pump(app, dpy);
        CHECK(!rects_overlap(title_l, val_l));
        CHECK(!rects_overlap(min_l, max_l));
        XmClearDisplayScaleOverride(dpy);
        pump(app, dpy);
    }

    /* 12. Accessibility projection: role, value, value_text, actions, focus. */
    {
        XmAccessibility *a = XmAccessibilityCreate(shell, "LabeledScaleTest");
        XmAccessibleId id;
        XmAccessibleInfo info;
        char *act0, *act1, *act2, *act3;
        CHECK(a != NULL);
        id = XmAccessibilityWidget(a, ls);
        CHECK(id != XmACCESSIBLE_NONE);
        CHECK(XmAccessibilityQuery(a, id, &info));
        CHECK(info.role == XmACCESSIBLE_SLIDER);
        CHECK(info.has_value);
        CHECK(info.minimum_value == 0 && info.maximum_value == 100 &&
              info.current_value == 50 && info.minimum_increment == 1);
        CHECK(info.action_count == 4);
        CHECK(info.value_text != NULL && strcmp(info.value_text, "50%") == 0);
        CHECK(info.name != NULL && strcmp(info.name, "Playback volume") == 0);
        CHECK((info.states & XmACCESSIBLE_STATE(7)) != 0);
        CHECK((info.states & XmACCESSIBLE_STATE(14)) != 0);
        CHECK((info.states & XmACCESSIBLE_STATE(11)) != 0);
        XmAccessibleInfoClear(&info);

        act0 = XmAccessibilityActionName(a, id, 0);
        act1 = XmAccessibilityActionName(a, id, 1);
        act2 = XmAccessibilityActionName(a, id, 2);
        act3 = XmAccessibilityActionName(a, id, 3);
        CHECK(act0 && strcmp(act0, "increment") == 0);
        CHECK(act1 && strcmp(act1, "decrement") == 0);
        CHECK(act2 && strcmp(act2, "page-increment") == 0);
        CHECK(act3 && strcmp(act3, "page-decrement") == 0);
        XtFree(act0); XtFree(act1); XtFree(act2); XtFree(act3);

        CHECK(XmAccessibilityAction(a, id, 0));
        CHECK(XmLabeledScaleGetValue(ls) == 51);
        CHECK(XmAccessibilityAction(a, id, 1));
        CHECK(XmLabeledScaleGetValue(ls) == 50);
        CHECK(XmAccessibilityAction(a, id, 2));
        CHECK(XmLabeledScaleGetValue(ls) == 60);
        CHECK(XmAccessibilityAction(a, id, 3));
        CHECK(XmLabeledScaleGetValue(ls) == 50);
        CHECK(!XmAccessibilityAction(a, id, 4));
        CHECK(XmAccessibilitySetValue(a, id, 77));
        CHECK(XmLabeledScaleGetValue(ls) == 77);
        CHECK(XmAccessibilityFocus(a, id));
        XtSetSensitive(ls, False);
        CHECK(!XmAccessibilityAction(a, id, 0));
        XtSetSensitive(ls, True);
        XmAccessibilityDestroy(a);
    }

    /* 13. Callback-triggered destruction reentrancy (valueChanged + drag). */
    {
        CallbackLog dlog1 = {0}, dlog2 = {0};
        Widget doomed1 = XmVaCreateManagedLabeledScale(
            board, (char *)"doomed1", XmNminimum, 0, XmNmaximum, 100,
            XmNvalue, 10, NULL);
        Widget doomed2 = XmVaCreateManagedLabeledScale(
            board, (char *)"doomed2", XmNminimum, 0, XmNmaximum, 100,
            XmNvalue, 10, NULL);
        Widget doomed2_scale = XmLabeledScaleGetScale(doomed2);
        dlog1.destroy_on_call = True;
        dlog2.destroy_on_call = True;
        XtAddCallback(doomed1, XmNlabeledScaleValueChangedCallback,
                      record_cb, &dlog1);
        XtAddCallback(doomed2, XmNlabeledScaleDragCallback,
                      record_cb, &dlog2);
        pump(app, dpy);
        XmLabeledScaleSetValue(doomed1, 20, True);
        CHECK(dlog1.count == 1 && dlog1.last_value == 20);
        {
            XmScaleCallbackStruct scb = {0};
            scb.reason = XmCR_DRAG;
            scb.value = 30;
            XtCallCallbacks(doomed2_scale, XmNdragCallback, &scb);
        }
        CHECK(dlog2.count == 1 && dlog2.last_value == 30);
        pump(app, dpy);
    }

    /* 14. Combined SetValues(renderTable + range + value) must not clobber
     * range/value via scale_change_hook, and external child destruction must
     * never leave dangling child pointers. */
    {
        XmRenderTable orig = NULL, copy = NULL;
        int r_lo = 0, r_hi = 0;
        XtVaGetValues(ls, XmNrenderTable, &orig, NULL);
        copy = XmRenderTableCopy(orig, NULL, 0);
        CHECK(copy != NULL);
        XtVaSetValues(ls,
                      XmNrenderTable, copy,
                      XmNminimum, 10,
                      XmNmaximum, 200,
                      XmNvalue, 75,
                      NULL);
        XmRenderTableFree(copy);
        pump(app, dpy);
        XmLabeledScaleGetRange(ls, &r_lo, &r_hi);
        CHECK(r_lo == 10 && r_hi == 200 && XmLabeledScaleGetValue(ls) == 75);
        CHECK(label_equals(val_l, "75%"));

        Widget doomed3 = XmVaCreateManagedLabeledScale(
            board, (char *)"doomed3", XmNminimum, 0, XmNmaximum, 100,
            XmNvalue, 25, NULL);
        pump(app, dpy);
        XtDestroyWidget(XmLabeledScaleGetValueLabel(doomed3));
        XtDestroyWidget(XmLabeledScaleGetScale(doomed3));
        pump(app, dpy);
        CHECK(XmLabeledScaleGetValueLabel(doomed3) == NULL);
        CHECK(XmLabeledScaleGetScale(doomed3) == NULL);
        XmLabeledScaleSetValue(doomed3, 50, False);
        XmLabeledScaleSyncFromScale(doomed3, False);
        XtVaSetValues(doomed3, XmNwidth, 220, NULL);
        pump(app, dpy);
        XtDestroyWidget(doomed3);
        pump(app, dpy);
    }

    XtDestroyWidget(shell);
    printf("PASS labeled-scale: %u checks\n", checks);
    return EXIT_SUCCESS;
}
