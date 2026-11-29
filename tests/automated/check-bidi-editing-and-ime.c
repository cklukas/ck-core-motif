#include <locale.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <X11/Xft/Xft.h>
#include <Xm/Xm.h>
#include <Xm/Form.h>
#include <Xm/Text.h>
#include <Xm/TextF.h>
#include <Xm/TextLayout.h>

extern bool _XmWlImeComputeSurroundingText(
    const char *utf8_text,
    long total_positions,
    long cursor_pos,
    bool has_selection,
    long sel_left,
    long sel_right,
    char *out_buf,
    size_t out_cap,
    int32_t *out_cursor_byte,
    int32_t *out_anchor_byte);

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
test_visual_cursor_progression(Display *dpy, XftFont *font, const char *label, const char *utf8)
{
    XmTextLayout *layout = XmTextLayoutCreate(dpy, font, utf8, strlen(utf8));
    if (!layout) {
        fprintf(stderr, "FAIL %s: XmTextLayoutCreate returned NULL\n", label);
        exit(1);
    }
    double total_w = XmTextLayoutWidth(layout);
    size_t scalar = 0;
    int affinity = 0;
    if (!XmTextLayoutHit(layout, -1.0, &scalar, &affinity)) {
        fprintf(stderr, "FAIL %s: left-edge hit failed\n", label);
        exit(1);
    }
    double prev_x = -1.0;
    if (!XmTextLayoutCaret(layout, scalar, affinity, &prev_x)) {
        fprintf(stderr, "FAIL %s: initial caret failed\n", label);
        exit(1);
    }

    int right_steps = 0;
    for (int step = 0; step < 64; ++step) {
        size_t next_s = 0;
        int next_a = 0;
        if (!XmTextLayoutVisualMove(layout, scalar, affinity, +1, &next_s, &next_a)) {
            fprintf(stderr, "FAIL %s: visual move right failed at step %d\n", label, step);
            exit(1);
        }
        double next_x = 0.0;
        if (!XmTextLayoutCaret(layout, next_s, next_a, &next_x)) {
            fprintf(stderr, "FAIL %s: caret lookup failed after right step %d\n", label, step);
            exit(1);
        }
        if (next_s == scalar && next_a == affinity)
            break;
        if (!(next_x > prev_x + 0.01)) {
            fprintf(stderr, "FAIL %s: right step %d did not strictly advance x (%.2f -> %.2f, scalar %zu:%d -> %zu:%d)\n",
                    label, step, prev_x, next_x, scalar, affinity, next_s, next_a);
            exit(1);
        }
        scalar = next_s;
        affinity = next_a;
        prev_x = next_x;
        right_steps++;
    }
    if (right_steps < 4 || fabs(prev_x - total_w) > 2.0) {
        fprintf(stderr, "FAIL %s: right traversal ended early (steps=%d, x=%.2f, total_w=%.2f)\n",
                label, right_steps, prev_x, total_w);
        exit(1);
    }

    int left_steps = 0;
    for (int step = 0; step < 64; ++step) {
        size_t next_s = 0;
        int next_a = 0;
        if (!XmTextLayoutVisualMove(layout, scalar, affinity, -1, &next_s, &next_a)) {
            fprintf(stderr, "FAIL %s: visual move left failed at step %d\n", label, step);
            exit(1);
        }
        double next_x = 0.0;
        if (!XmTextLayoutCaret(layout, next_s, next_a, &next_x)) {
            fprintf(stderr, "FAIL %s: caret lookup failed after left step %d\n", label, step);
            exit(1);
        }
        if (next_s == scalar && next_a == affinity)
            break;
        if (!(next_x < prev_x - 0.01)) {
            fprintf(stderr, "FAIL %s: left step %d did not strictly decrease x (%.2f -> %.2f)\n",
                    label, step, prev_x, next_x);
            exit(1);
        }
        scalar = next_s;
        affinity = next_a;
        prev_x = next_x;
        left_steps++;
    }
    if (left_steps != right_steps || prev_x > 1.0) {
        fprintf(stderr, "FAIL %s: left traversal mismatch (left=%d, right=%d, end_x=%.2f)\n",
                label, left_steps, right_steps, prev_x);
        exit(1);
    }
    XmTextLayoutFree(layout);
}

static void
test_split_selection_region(Display *dpy, XftFont *font)
{
    /* Logical: 'a'(0) 'b'(1) ALEF(2) BET(3). Visual: a b BET ALEF.
     * Selecting logical [1, 3) selects 'b' and ALEF, leaving BET unselected in between! */
    const char *mixed = "ab\xd7\x90\xd7\x91";
    XmTextLayout *layout = XmTextLayoutCreate(dpy, font, mixed, strlen(mixed));
    if (!layout) {
        fprintf(stderr, "FAIL split-selection: layout creation failed\n");
        exit(1);
    }
    double b_lead = 0, b_trail = 0, alef_lead = 0, alef_trail = 0, bet_lead = 0, bet_trail = 0;
    if (!XmTextLayoutCaret(layout, 1, 0, &b_lead) ||
        !XmTextLayoutCaret(layout, 2, 1, &b_trail) ||
        !XmTextLayoutCaret(layout, 2, 0, &alef_lead) ||
        !XmTextLayoutCaret(layout, 3, 1, &alef_trail) ||
        !XmTextLayoutCaret(layout, 3, 0, &bet_lead) ||
        !XmTextLayoutCaret(layout, 4, 1, &bet_trail)) {
        fprintf(stderr, "FAIL split-selection: caret queries failed\n");
        exit(1);
    }

    XRectangle vp = {0, 0, 800, 30};
    Region sel = XmTextLayoutSelectionRegion(layout, 0.0, 1, 3, &vp);
    if (!sel) {
        fprintf(stderr, "FAIL split-selection: XmTextLayoutSelectionRegion returned NULL\n");
        exit(1);
    }
    int mid_b = (int)lround(0.5 * (b_lead + b_trail));
    int mid_alef = (int)lround(0.5 * (alef_lead + alef_trail));
    int mid_bet = (int)lround(0.5 * (bet_lead + bet_trail));

    if (!XPointInRegion(sel, mid_b, 15)) {
        fprintf(stderr, "FAIL split-selection: 'b' center (%d) not in selection\n", mid_b);
        exit(1);
    }
    if (!XPointInRegion(sel, mid_alef, 15)) {
        fprintf(stderr, "FAIL split-selection: ALEF center (%d) not in selection\n", mid_alef);
        exit(1);
    }
    if (XPointInRegion(sel, mid_bet, 15)) {
        fprintf(stderr, "FAIL split-selection: BET center (%d) should NOT be in disjoint selection\n", mid_bet);
        exit(1);
    }
    XDestroyRegion(sel);
    XmTextLayoutFree(layout);
}

static void
test_wayland_surrounding_text_offsets(void)
{
    /* "Hi " (3 ASCII bytes, 3 chars) + "مرحبا" (5 Arabic chars = 10 UTF-8 bytes) + "!" (1 byte) = 14 bytes, 9 chars */
    const char *mixed_ar = "Hi \xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7!";
    char buf[4001];
    int32_t cur = -1, anc = -1;

    /* Cursor after 2nd Arabic char (logical pos 5 -> 3 + 2*2 = 7 bytes), no selection */
    if (!_XmWlImeComputeSurroundingText(mixed_ar, 9, 5, false, 0, 0, buf, sizeof(buf), &cur, &anc)) {
        fprintf(stderr, "FAIL surrounding-text: Arabic no-sel call failed\n");
        exit(1);
    }
    if (strcmp(buf, mixed_ar) != 0 || cur != 7 || anc != 7) {
        fprintf(stderr, "FAIL surrounding-text: Arabic no-sel got cur=%d anc=%d, want 7/7\n", cur, anc);
        exit(1);
    }

    /* Forward selection [2, 6): ' '(1) + 3 Arabic chars(6), cursor at 6 (byte 9), anchor at 2 (byte 2) */
    if (!_XmWlImeComputeSurroundingText(mixed_ar, 9, 6, true, 2, 6, buf, sizeof(buf), &cur, &anc)) {
        fprintf(stderr, "FAIL surrounding-text: Arabic fwd-sel failed\n");
        exit(1);
    }
    if (cur != 9 || anc != 2) {
        fprintf(stderr, "FAIL surrounding-text: Arabic fwd-sel got cur=%d anc=%d, want 9/2\n", cur, anc);
        exit(1);
    }

    /* Backward selection [2, 6): cursor at 2 (byte 2), anchor at 6 (byte 9) */
    if (!_XmWlImeComputeSurroundingText(mixed_ar, 9, 2, true, 2, 6, buf, sizeof(buf), &cur, &anc)) {
        fprintf(stderr, "FAIL surrounding-text: Arabic bwd-sel failed\n");
        exit(1);
    }
    if (cur != 2 || anc != 9) {
        fprintf(stderr, "FAIL surrounding-text: Arabic bwd-sel got cur=%d anc=%d, want 2/9\n", cur, anc);
        exit(1);
    }

    /* >4000-byte Arabic string windowing on UTF-8 codepoint boundaries */
    const int nchars = 2500; /* 5000 UTF-8 bytes */
    char *big = (char *)malloc((size_t)nchars * 2u + 1u);
    if (!big) exit(1);
    for (int i = 0; i < nchars; ++i) {
        big[2 * i] = (char)0xd9;
        big[2 * i + 1] = (char)0x85; /* U+0645 ARABIC LETTER MEEM */
    }
    big[2 * nchars] = '\0';

    if (!_XmWlImeComputeSurroundingText(big, nchars, 1250, true, 1240, 1250, buf, sizeof(buf), &cur, &anc)) {
        fprintf(stderr, "FAIL surrounding-text: >4000B window failed\n");
        exit(1);
    }
    size_t blen = strlen(buf);
    if (blen == 0 || blen > 4000u || (blen % 2u) != 0) {
        fprintf(stderr, "FAIL surrounding-text: >4000B window invalid len=%zu\n", blen);
        exit(1);
    }
    if ((((unsigned char)buf[0]) & 0xc0u) == 0x80u || (cur - anc) != 20) {
        fprintf(stderr, "FAIL surrounding-text: >4000B UTF-8 boundary or delta wrong (cur=%d anc=%d)\n", cur, anc);
        exit(1);
    }
    free(big);
}

int
main(int argc, char **argv)
{
    setlocale(LC_ALL, "");
    XtAppContext app = NULL;
    Widget shell = XtVaAppInitialize(&app, "BidiEditingImeTest",
                                     NULL, 0, &argc, argv, NULL, NULL);
    Display *dpy = XtDisplay(shell);
    int screen = DefaultScreen(dpy);
    XftFont *font = XftFontOpenName(dpy, screen, "DejaVu Sans:size=12");
    if (!font) font = XftFontOpenName(dpy, screen, "sans:size=12");
    if (!font) {
        fprintf(stderr, "FAIL: unable to open Xft font\n");
        return 1;
    }

    test_visual_cursor_progression(dpy, font, "latin-hebrew-latin", "ab\xd7\x90\xd7\x91" "cd");
    test_visual_cursor_progression(dpy, font, "latin-arabic-punct", "Hi \xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7!");
    test_split_selection_region(dpy, font);
    test_wayland_surrounding_text_offsets();

    /* Exercise live XmText and XmTextField with mixed Hebrew/Arabic text + split selection + actions */
    Widget form = XtVaCreateManagedWidget("form", xmFormWidgetClass, shell, NULL);
    Widget tf = XtVaCreateManagedWidget("tf", xmTextFieldWidgetClass, form,
                                        XmNvalue, "ab\xd7\x90\xd7\x91" "cd",
                                        XmNtopAttachment, XmATTACH_FORM,
                                        XmNleftAttachment, XmATTACH_FORM,
                                        NULL);
    Widget tw = XtVaCreateManagedWidget("tw", xmTextWidgetClass, form,
                                        XmNeditMode, XmMULTI_LINE_EDIT,
                                        XmNvalue, "Hi \xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7!\nab\xd7\x90\xd7\x91" "cd",
                                        XmNtopAttachment, XmATTACH_WIDGET,
                                        XmNtopWidget, tf,
                                        XmNleftAttachment, XmATTACH_FORM,
                                        NULL);
    XtRealizeWidget(shell);
    drain_events(app, dpy);

    XmTextFieldSetSelection(tf, 1, 3, CurrentTime);
    XmTextSetSelection(tw, 2, 6, CurrentTime);
    drain_events(app, dpy);

    XmTextFieldSetInsertionPosition(tf, 0);
    XtCallActionProc(tf, "forward-character", NULL, NULL, 0);
    XtCallActionProc(tf, "forward-character", NULL, NULL, 0);
    XtCallActionProc(tf, "forward-character", NULL, NULL, 0);
    XtCallActionProc(tf, "backward-character", NULL, NULL, 0);

    XmTextSetInsertionPosition(tw, 0);
    XtCallActionProc(tw, "forward-character", NULL, NULL, 0);
    XtCallActionProc(tw, "forward-character", NULL, NULL, 0);
    XtCallActionProc(tw, "backward-character", NULL, NULL, 0);
    drain_events(app, dpy);

    XftFontClose(dpy, font);
    XtDestroyWidget(shell);
    XtDestroyApplicationContext(app);
    printf("PASS bidi-editing-and-ime\n");
    return 0;
}
