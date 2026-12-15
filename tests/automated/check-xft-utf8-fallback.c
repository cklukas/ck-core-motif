/*
 * Verify that XmString Xft measurement and drawing fall back via Fontconfig
 * when the primary Xft font lacks a UTF-8 glyph (e.g. CJK in DejaVu Sans).
 */

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xft/Xft.h>
#include <fontconfig/fontconfig.h>
#include <Xm/Xm.h>

static int
images_differ(XImage *a, XImage *b, int w, int h)
{
    int x, y;
    for (y = 0; y < h; ++y) {
        for (x = 0; x < w; ++x) {
            if (XGetPixel(a, x, y) != XGetPixel(b, x, y)) {
                return 1;
            }
        }
    }
    return 0;
}

int
main(int argc, char **argv)
{
    XtAppContext app;
    Widget shell;
    Display *dpy;
    int screen;
    Arg args[8];
    int n = 0;
    XmRendition rend;
    XmRenderTable rt;
    XftFont *primary = NULL;
    const char *cjk_utf8 = "\xE7\xBB\xB4\xE5\x9F\xBA\xE7\x99\xBE\xE7\xA7\x91"; /* 维基百科 */
    const char *mixed_utf8 = "CDE - \xE7\xBB\xB4\xE5\x9F\xBA\xE7\x99\xBE\xE7\xA7\x91";
    const FcChar32 cjk_cp = 0x7EF4; /* 维 */
    XmString xm_prefix, xm_mixed, xm_cjk;
    Dimension w_prefix, w_mixed;
    Pixmap pm_xm, pm_raw;
    GC gc;
    XGCValues gcv;
    XftDraw *raw_draw;
    XftColor fg_col;
    XRenderColor rc = { 0, 0, 0, 0xFFFF };
    XImage *img_xm, *img_raw;
    const int pw = 128, ph = 40;

    setlocale(LC_ALL, "C.UTF-8");
    XtSetLanguageProc(NULL, NULL, NULL);
    shell = XtAppInitialize(&app, "CheckXftUtf8Fallback", NULL, 0, &argc, argv,
                            NULL, NULL, 0);
    dpy = XtDisplay(shell);
    screen = DefaultScreen(dpy);

    XtSetArg(args[n], XmNfontType, XmFONT_IS_XFT); n++;
    XtSetArg(args[n], XmNfontName, "DejaVu Sans"); n++;
    XtSetArg(args[n], XmNfontSize, 12); n++;
    rend = XmRenditionCreate(shell, XmFONTLIST_DEFAULT_TAG, args, n);
    if (!rend) {
        fprintf(stderr, "FAIL: XmRenditionCreate returned NULL\n");
        return 1;
    }
    rt = XmRenderTableAddRenditions(NULL, &rend, 1, XmMERGE_NEW);
    XmRenditionFree(rend);

    primary = XftFontOpen(dpy, screen,
                          XFT_FAMILY, XftTypeString, "DejaVu Sans",
                          XFT_SIZE, XftTypeDouble, 12.0,
                          NULL);
    if (!primary) {
        fprintf(stderr, "SKIP: DejaVu Sans unavailable\n");
        XmRenderTableFree(rt);
        XtDestroyWidget(shell);
        return 0;
    }

    if (XftCharExists(dpy, primary, cjk_cp)) {
        fprintf(stderr, "SKIP: primary font already contains U+7EF4\n");
        XftFontClose(dpy, primary);
        XmRenderTableFree(rt);
        XtDestroyWidget(shell);
        return 0;
    }

    xm_prefix = XmStringCreateLocalized("CDE - ");
    xm_mixed = XmStringCreateLocalized((char *)mixed_utf8);
    xm_cjk = XmStringCreateLocalized((char *)cjk_utf8);

    w_prefix = XmStringWidth(rt, xm_prefix);
    w_mixed = XmStringWidth(rt, xm_mixed);
    if (w_mixed <= w_prefix) {
        fprintf(stderr, "FAIL: expected mixed width (%u) > prefix width (%u)\n",
                (unsigned)w_mixed, (unsigned)w_prefix);
        return 1;
    }

    pm_xm = XCreatePixmap(dpy, RootWindow(dpy, screen), pw, ph, DefaultDepth(dpy, screen));
    pm_raw = XCreatePixmap(dpy, RootWindow(dpy, screen), pw, ph, DefaultDepth(dpy, screen));

    gcv.foreground = WhitePixel(dpy, screen);
    gcv.background = WhitePixel(dpy, screen);
    gc = XCreateGC(dpy, pm_xm, GCForeground | GCBackground, &gcv);
    XFillRectangle(dpy, pm_xm, gc, 0, 0, pw, ph);
    XFillRectangle(dpy, pm_raw, gc, 0, 0, pw, ph);

    XSetForeground(dpy, gc, BlackPixel(dpy, screen));
    XmStringDraw(dpy, pm_xm, rt, xm_cjk, gc, 4, 4, pw - 8,
                 XmALIGNMENT_BEGINNING, XmSTRING_DIRECTION_L_TO_R, NULL);

    raw_draw = XftDrawCreate(dpy, pm_raw, DefaultVisual(dpy, screen),
                             DefaultColormap(dpy, screen));
    XftColorAllocValue(dpy, DefaultVisual(dpy, screen),
                       DefaultColormap(dpy, screen), &rc, &fg_col);
    XftDrawStringUtf8(raw_draw, &fg_col, primary, 4, 4 + primary->ascent,
                      (const XftChar8 *)cjk_utf8, (int)strlen(cjk_utf8));
    XftColorFree(dpy, DefaultVisual(dpy, screen), DefaultColormap(dpy, screen), &fg_col);
    XftDrawDestroy(raw_draw);

    XSync(dpy, False);
    img_xm = XGetImage(dpy, pm_xm, 0, 0, pw, ph, AllPlanes, ZPixmap);
    img_raw = XGetImage(dpy, pm_raw, 0, 0, pw, ph, AllPlanes, ZPixmap);
    if (!img_xm || !img_raw) {
        fprintf(stderr, "FAIL: XGetImage failed\n");
        return 1;
    }

    if (!images_differ(img_xm, img_raw, pw, ph)) {
        fprintf(stderr, "FAIL: XmStringDraw output matches raw primary .notdef output (no CJK fallback)\n");
        return 1;
    }

    XDestroyImage(img_xm);
    XDestroyImage(img_raw);
    XFreeGC(dpy, gc);
    XFreePixmap(dpy, pm_xm);
    XFreePixmap(dpy, pm_raw);
    XmStringFree(xm_prefix);
    XmStringFree(xm_mixed);
    XmStringFree(xm_cjk);
    XftFontClose(dpy, primary);
    XmRenderTableFree(rt);
    XtDestroyWidget(shell);
    XtCloseDisplay(dpy);
    XtDestroyApplicationContext(app);

    printf("PASS xft utf8 fontconfig fallback (prefix=%u mixed=%u)\n",
           (unsigned)w_prefix, (unsigned)w_mixed);
    return 0;
}
