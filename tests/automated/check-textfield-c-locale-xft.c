/* Regression test: XmTextField with Xft must measure and render non-blank text
 * in C/POSIX locales (where XmTextUnicodeLocaleAvailable() is False). */
#define _DEFAULT_SOURCE
#include <Xm/Xm.h>
#include <Xm/Form.h>
#include <Xm/TextF.h>
#include <X11/Xlib.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void flush_events(XtAppContext app, Display *dpy)
{
    XSync(dpy, False);
    for (int i = 0; i < 64 && XtAppPending(app); ++i) {
        XEvent ev;
        XtAppNextEvent(app, &ev);
        XtDispatchEvent(&ev);
    }
    XSync(dpy, False);
}

static int wait_viewable(XtAppContext app, Display *dpy, Window win)
{
    for (int attempt = 0; attempt < 50; ++attempt) {
        flush_events(app, dpy);
        XWindowAttributes attr;
        if (XGetWindowAttributes(dpy, win, &attr) &&
            attr.map_state == IsViewable) {
            return 1;
        }
        usleep(20000);
    }
    return 0;
}

int main(int argc, char **argv)
{
    setlocale(LC_ALL, "");

    XtAppContext app;
    Widget shell = XtVaAppInitialize(&app, "TextFieldCLocaleTest", NULL, 0,
                                     &argc, argv, NULL,
                                     XmNallowShellResize, True,
                                     XmNx, 40,
                                     XmNy, 40,
                                     XmNoverrideRedirect, True,
                                     NULL);

    Display *dpy = XtDisplay(shell);

    /* Create an Xft renderTable so TextF_UseXft(tf) is True. */
    Arg rargs[4];
    int rn = 0;
    XtSetArg(rargs[rn], XmNfontName, "monospace"); rn++;
    XtSetArg(rargs[rn], XmNfontSize, 12); rn++;
    XtSetArg(rargs[rn], XmNfontType, XmFONT_IS_XFT); rn++;
    XmRendition rend = XmRenditionCreate(shell, XmFONTLIST_DEFAULT_TAG, rargs, rn);
    if (!rend) {
        fprintf(stderr, "FAIL: XmRenditionCreate(Xft) returned NULL\n");
        return 1;
    }
    XmRenderTable rt = XmRenderTableAddRenditions(NULL, &rend, 1, XmMERGE_NEW);
    XmRenditionFree(rend);

    Widget form = XtVaCreateManagedWidget("form", xmFormWidgetClass, shell, NULL);
    Widget tf = XtVaCreateManagedWidget("tf", xmTextFieldWidgetClass, form,
                                        XmNrenderTable, rt,
                                        XmNvalue, "Hello 123",
                                        XmNcolumns, 20,
                                        XmNtopAttachment, XmATTACH_FORM,
                                        XmNleftAttachment, XmATTACH_FORM,
                                        XmNrightAttachment, XmATTACH_FORM,
                                        XmNbottomAttachment, XmATTACH_FORM,
                                        XmNtopOffset, 12,
                                        XmNleftOffset, 12,
                                        XmNrightOffset, 12,
                                        XmNbottomOffset, 12,
                                        NULL);
    XmRenderTableFree(rt);

    XtRealizeWidget(shell);
    XtMapWidget(shell);
    XRaiseWindow(dpy, XtWindow(shell));
    if (!wait_viewable(app, dpy, XtWindow(tf))) {
        fprintf(stderr, "FAIL: XmTextField window never became viewable\n");
        return 1;
    }

    Position x0 = 0, y0 = 0, x_end = 0, y_end = 0;
    if (!XmTextFieldPosToXY(tf, 0, &x0, &y0) ||
        !XmTextFieldPosToXY(tf, 9, &x_end, &y_end)) {
        fprintf(stderr, "FAIL: XmTextFieldPosToXY failed\n");
        return 1;
    }
    if (x_end <= x0 + 20) {
        fprintf(stderr, "FAIL: XmTextFieldPosToXY measured zero/tiny width: x0=%d x_end=%d\n",
                (int)x0, (int)x_end);
        return 1;
    }

    /* Force a clean redraw and verify non-background pixels are painted. */
    XClearArea(dpy, XtWindow(tf), 0, 0, 0, 0, True);
    flush_events(app, dpy);

    Dimension w = 0, h = 0;
    Pixel bg = 0;
    XtVaGetValues(tf, XmNwidth, &w, XmNheight, &h, XmNbackground, &bg, NULL);
    XImage *img = XGetImage(dpy, XtWindow(tf), 0, 0, w, h, AllPlanes, ZPixmap);
    if (!img) {
        fprintf(stderr, "FAIL: XGetImage returned NULL\n");
        return 1;
    }

    int non_bg = 0;
    int x_start = x0 > 0 ? x0 : 4;
    int x_stop = x_end < (int)w ? x_end : (int)w - 4;
    for (int py = 4; py < (int)h - 4; ++py) {
        for (int px = x_start; px < x_stop; ++px) {
            if (XGetPixel(img, px, py) != bg) {
                non_bg++;
            }
        }
    }
    XDestroyImage(img);

    if (non_bg < 20) {
        fprintf(stderr, "FAIL: XmTextField text area appears blank (non_bg=%d, x0=%d, x_end=%d)\n",
                non_bg, (int)x0, (int)x_end);
        return 1;
    }

    printf("PASS XmTextField Xft C-locale width=%d non_bg=%d\n",
           (int)(x_end - x0), non_bg);
    return 0;
}
