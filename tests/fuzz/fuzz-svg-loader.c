/*
 * Fuzz target: WP-05 bounded SVG rasterization loader (lib/Xm/Svg.c,
 * compiled unchanged against librsvg-2.0 and cairo with a headless X11
 * Screen/Visual stand-in).
 *
 * Input layout:
 *   byte 0: mode/selector
 *     bits 0..2: scale preset (1.0, 2.0, 0.5, 1.5, 0.0, -1.0, NaN, +Inf)
 *     bits 3..4: visual preset (24-bit TrueColor, 16-bit RGB565, PseudoColor, DirectColor)
 *     bits 5..6: dispatch (0..2 = in-memory render_svg_source,
 *                          3 = builtin lookup + scratch-file _XmSvgGetImage)
 *   bytes 1..N: raw SVG document bytes (or builtin name in mode 3)
 */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define XLIB_ILLEGAL_ACCESS 1
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Intrinsic.h>

/* Stand-in for XQueryColor so Svg.c never touches a live X server. */
int XQueryColor(Display *dpy, Colormap cmap, XColor *def_in_out)
{
    (void)dpy;
    (void)cmap;
    if (def_in_out == NULL)
        return 0;
    def_in_out->red = (unsigned short)((def_in_out->pixel & 0xff0000UL) >> 8);
    def_in_out->green = (unsigned short)(def_in_out->pixel & 0x00ff00UL);
    def_in_out->blue = (unsigned short)((def_in_out->pixel & 0x0000ffUL) << 8);
    def_in_out->flags = DoRed | DoGreen | DoBlue;
    return 1;
}

/* Compile the real production SVG loader unchanged. */
#include "Svg.c"

static Visual g_visual;
static Depth g_depths[2];
static Screen g_screen;
static ScreenFormat g_formats[3];
static struct _XDisplay g_display;
static int g_inited;
static char g_scratch_path[512];

static Screen *headless_screen(unsigned int visual_mode)
{
    if (!g_inited) {
        g_formats[0].depth = 1;
        g_formats[0].bits_per_pixel = 1;
        g_formats[0].scanline_pad = 32;
        g_formats[1].depth = 16;
        g_formats[1].bits_per_pixel = 16;
        g_formats[1].scanline_pad = 32;
        g_formats[2].depth = 24;
        g_formats[2].bits_per_pixel = 32;
        g_formats[2].scanline_pad = 32;

        g_depths[0].depth = 16;
        g_depths[0].nvisuals = 1;
        g_depths[0].visuals = &g_visual;
        g_depths[1].depth = 24;
        g_depths[1].nvisuals = 1;
        g_depths[1].visuals = &g_visual;

        memset(&g_screen, 0, sizeof(g_screen));
        g_screen.display = &g_display;
        g_screen.root = (Window)1;
        g_screen.width = 1024;
        g_screen.height = 768;
        g_screen.ndepths = 2;
        g_screen.depths = g_depths;
        g_screen.root_visual = &g_visual;
        g_screen.cmap = (Colormap)1;
        g_screen.white_pixel = 0x00ffffffUL;
        g_screen.black_pixel = 0x00000000UL;

        memset(&g_display, 0, sizeof(g_display));
        g_display.byte_order = LSBFirst;
        g_display.bitmap_unit = 32;
        g_display.bitmap_pad = 32;
        g_display.bitmap_bit_order = LSBFirst;
        g_display.nformats = 3;
        g_display.pixmap_format = g_formats;
        g_display.default_screen = 0;
        g_display.nscreens = 1;
        g_display.screens = &g_screen;

        const char *td = getenv("TMPDIR");
        if (!td || !td[0])
            td = "/var/tmp";
        snprintf(g_scratch_path, sizeof(g_scratch_path),
                 "%s/fuzz-svg-%ld.svg", td, (long)getpid());
        g_inited = 1;
    }

    memset(&g_visual, 0, sizeof(g_visual));
    g_visual.visualid = 0x21;
    g_visual.bits_per_rgb = 8;
    g_visual.map_entries = 256;

    switch (visual_mode & 3U) {
    case 1U: /* 16-bit RGB565 TrueColor */
        g_visual.class = TrueColor;
        g_visual.red_mask = 0xf800UL;
        g_visual.green_mask = 0x07e0UL;
        g_visual.blue_mask = 0x001fUL;
        g_screen.root_depth = 16;
        break;
    case 2U: /* PseudoColor (must be cleanly rejected by create_ximage) */
        g_visual.class = PseudoColor;
        g_visual.red_mask = 0;
        g_visual.green_mask = 0;
        g_visual.blue_mask = 0;
        g_screen.root_depth = 24;
        break;
    case 3U: /* DirectColor */
        g_visual.class = DirectColor;
        g_visual.red_mask = 0x000000ffUL;
        g_visual.green_mask = 0x0000ff00UL;
        g_visual.blue_mask = 0x00ff0000UL;
        g_screen.root_depth = 24;
        break;
    default: /* 24-bit TrueColor */
        g_visual.class = TrueColor;
        g_visual.red_mask = 0x00ff0000UL;
        g_visual.green_mask = 0x0000ff00UL;
        g_visual.blue_mask = 0x000000ffUL;
        g_screen.root_depth = 24;
        break;
    }
    return &g_screen;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static const double scales[8] = {
        1.0, 2.0, 0.5, 1.5, 0.0, -1.0, NAN, INFINITY
    };
    if (size < 2)
        return 0;

    unsigned int sel = data[0];
    double scale = scales[sel & 7U];
    Screen *screen = headless_screen((sel >> 3) & 3U);
    unsigned int mode = (sel >> 5) & 3U;
    const unsigned char *payload = data + 1;
    size_t payload_len = size - 1;
    Pixel bg = (Pixel)(0x00204060UL ^ ((unsigned long)sel << 8));
    XImage *image = NULL;

    if (mode == 3U) {
        /* Exercise builtin lookup with fuzz-supplied name and file-backed loader. */
        char name[64];
        size_t nlen = payload_len < sizeof(name) - 1 ? payload_len : sizeof(name) - 1;
        memcpy(name, payload, nlen);
        name[nlen] = '\0';
        if (_XmSvgGetBuiltinImage(screen, name, bg, scale, &image) == 0 && image != NULL) {
            XDestroyImage(image);
            image = NULL;
        }
        FILE *fp = fopen(g_scratch_path, "wb");
        if (fp != NULL) {
            (void)fwrite(payload, 1, payload_len, fp);
            fclose(fp);
            if (_XmSvgGetImage(screen, g_scratch_path, bg, scale, &image) == 0 &&
                image != NULL) {
                XDestroyImage(image);
                image = NULL;
            }
            unlink(g_scratch_path);
        }
        return 0;
    }

    if (render_svg_source(screen, payload, payload_len, bg, scale, &image) == 0 &&
        image != NULL) {
        XDestroyImage(image);
    }
    return 0;
}
