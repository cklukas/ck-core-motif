/* Installed-prefix regression for XmMessageBox default SVG vs override precedence. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <X11/Xutil.h>
#include <Xm/Xm.h>
#include <Xm/MessageB.h>
#include <Xm/Display.h>

static int get_dim(Display *d, Pixmap p, unsigned *w, unsigned *h)
{
    Window root;
    int x, y;
    unsigned b, depth;

    *w = 0;
    *h = 0;
    if (p == None || p == XmUNSPECIFIED_PIXMAP)
        return 0;
    return XGetGeometry(d, p, &root, &x, &y, w, h, &b, &depth) != 0;
}

int main(int argc, char **argv)
{
    XtAppContext app;
    Widget shell, box;
    Display *d;
    Screen *s;
    const char *mode = argc > 1 ? argv[1] : "default";
    Pixmap sym = XmUNSPECIFIED_PIXMAP;
    Pixmap probe;
    unsigned w = 0, h = 0;
    Boolean svg_available;

    shell = XtVaAppInitialize(&app, "DialogIconPrecedence", NULL, 0,
                              &argc, argv, NULL, NULL);
    d = XtDisplay(shell);
    s = XtScreen(shell);
    if (!XmSetDisplayScaleOverride(d, 1.0))
        return 10;

    probe = XmGetScaledPixmap(shell, (char *)"dialog_error",
                              BlackPixelOfScreen(s), WhitePixelOfScreen(s),
                              DefaultDepthOfScreen(s), 1.0);
    svg_available = (probe != XmUNSPECIFIED_PIXMAP && probe != None);
    if (svg_available)
        XmDestroyPixmap(s, probe);

    if (strcmp(mode, "poison") == 0 || strcmp(mode, "xbmlangpath-poison") == 0) {
        Pixmap bm = XmGetPixmapByDepth(s, (char *)"xm_error", 1, 0, 1);
        unsigned bw = 0, bh = 0;
        if (!get_dim(d, bm, &bw, &bh)) {
            fprintf(stderr, "FAIL %s: pre-loaded depth-1 xm_error failed\n", mode);
            return 11;
        }
        XmDestroyPixmap(s, bm);
    } else if (strcmp(mode, "install") == 0) {
        static char bits[19 * 3];
        XImage *img;

        memset(bits, 0xff, sizeof(bits));
        img = XCreateImage(d, DefaultVisualOfScreen(s), 1, XYBitmap, 0,
                           bits, 19, 19, 8, 3);
        if (img == NULL)
            return 12;
        img->byte_order = LSBFirst;
        img->bitmap_bit_order = LSBFirst;
        if (!XmInstallImage(img, (char *)"xm_error")) {
            fprintf(stderr, "FAIL install: XmInstallImage rejected xm_error\n");
            return 13;
        }
    }

    box = XtVaCreateWidget("mb", xmMessageBoxWidgetClass, shell,
                           XmNdialogType, XmDIALOG_ERROR, NULL);
    XtVaGetValues(box, XmNsymbolPixmap, &sym, NULL);
    if (!get_dim(d, sym, &w, &h)) {
        fprintf(stderr, "FAIL %s: missing symbol pixmap\n", mode);
        return 14;
    }

    if (strcmp(mode, "default") == 0 || strcmp(mode, "poison") == 0) {
        if (svg_available) {
            if (w != 40 || h != 40) {
                fprintf(stderr, "FAIL %s: expected 40x40 SVG, got %ux%u\n", mode, w, h);
                return 15;
            }
        } else if (w == 0 || h == 0 || w >= 40 || h >= 40) {
            fprintf(stderr, "FAIL %s: expected legacy bitmap, got %ux%u\n", mode, w, h);
            return 16;
        }
    } else if (strcmp(mode, "install") == 0 ||
               strcmp(mode, "xbmlangpath") == 0 ||
               strcmp(mode, "xmiconsearchpath") == 0 ||
               strcmp(mode, "xbmlangpath-poison") == 0) {
        if (w != 19 || h != 19) {
            fprintf(stderr, "FAIL %s: expected 19x19 override, got %ux%u\n", mode, w, h);
            return 17;
        }
    } else {
        fprintf(stderr, "FAIL unknown mode %s\n", mode);
        return 2;
    }

    XtDestroyWidget(shell);
    XtCloseDisplay(d);
    XtDestroyApplicationContext(app);
    printf("PASS %s (%ux%u)\n", mode, w, h);
    return 0;
}
