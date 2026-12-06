/* SPDX-License-Identifier: LGPL-2.0-or-later */
/* Verify that OptLineMetrics (XmStringExtent on single-line optimized
 * XmStrings) resolves renditions using the same _XmRenderTableFindFallback
 * order as _XmRenditionMerge (_XmStringRender and multi-line LineMetrics).
 *
 * Specifically, when an XmRenderTable contains both a wildcard *Font bitmap
 * rendition (_MOTIF_DEFAULT_LOCALE, XmFONT_IS_FONT) and an Xft rendition
 * (e.g. *renderTable: variable with XmFONT_IS_XFT at 192 DPI), single-line
 * XmStringCreateLtoR(..., XmFONTLIST_DEFAULT_TAG) must measure using the Xft
 * rendition rather than the bitmap fallback so XmList row heights match the
 * rendered Xft text. */
#define _POSIX_C_SOURCE 200809L
#include <X11/Intrinsic.h>
#include <X11/Xresource.h>
#include <Xm/Form.h>
#include <Xm/List.h>
#include <Xm/ListP.h>
#include <Xm/Xm.h>

#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        return 1; \
    } \
} while (0)

int
main(int argc, char **argv)
{
    XtAppContext app;
    Display *dpy;
    Widget top, form, list;
    XmRenderTable rt = NULL;
    XmListWidget lw;
    XmString one_line, two_line, localized;
    Dimension w1 = 0, h1 = 0, w2 = 0, h2 = 0, wl = 0, hl = 0;

    XtToolkitInitialize();
    app = XtCreateApplicationContext();
    dpy = XtOpenDisplay(app, NULL, "check-xmstring-opt-xft", "CheckXmStringOptXft",
                        NULL, 0, &argc, argv);
    CHECK(dpy != NULL);

    {
        static const char *rdb_spec =
            "*Font: fixed\n"
            "*renderTable: variable\n"
            "*renderTable.variable.fontName: sans-serif\n"
            "*renderTable.variable.fontSize: 10\n"
            "*renderTable.variable.fontType: FONT_IS_XFT\n"
            "Xft.dpi: 192\n";
        XrmDatabase extra = XrmGetStringDatabase(rdb_spec);
        XrmDatabase screen_db = XtScreenDatabase(DefaultScreenOfDisplay(dpy));
        CHECK(extra != NULL);
        CHECK(screen_db != NULL);
        XrmCombineDatabase(extra, &screen_db, True);
    }

    top = XtAppCreateShell("check-xmstring-opt-xft", "CheckXmStringOptXft",
                           applicationShellWidgetClass, dpy, NULL, 0);
    CHECK(top != NULL);

    form = XmCreateForm(top, "form", NULL, 0);
    XtManageChild(form);

    list = XmCreateScrolledList(form, "coinList", NULL, 0);
    XtVaSetValues(list, XmNvisibleItemCount, 5, NULL);
    XtManageChild(list);

    XtRealizeWidget(top);

    XtVaGetValues(list, XmNrenderTable, &rt, NULL);
    CHECK(rt != NULL);

    one_line = XmStringCreateLtoR("Bitcoin (BTC)   46.039$", XmFONTLIST_DEFAULT_TAG);
    two_line = XmStringCreateLtoR("Bitcoin (BTC)\nEthereum (ETH)", XmFONTLIST_DEFAULT_TAG);
    localized = XmStringCreateLocalized("Bitcoin (BTC)   46.039$");
    CHECK(one_line != NULL && two_line != NULL && localized != NULL);

    XmStringExtent(rt, one_line, &w1, &h1);
    XmStringExtent(rt, two_line, &w2, &h2);
    XmStringExtent(rt, localized, &wl, &hl);

    fprintf(stderr,
            "one_line=%ux%u two_line=%ux%u localized=%ux%u\n",
            (unsigned)w1, (unsigned)h1,
            (unsigned)w2, (unsigned)h2,
            (unsigned)wl, (unsigned)hl);

    /* At 192 DPI, 10pt sans-serif Xft is ~26-34px tall (fixed is ~13px). */
    CHECK(h1 >= 20);
    CHECK(h1 == hl);
    CHECK(w1 == wl);
    CHECK(h2 == (Dimension)(h1 * 2));

    XmListAddItem(list, one_line, 0);
    lw = (XmListWidget)list;
    fprintf(stderr, "XmList MaxItemHeight=%u item0=%ux%u\n",
            (unsigned)lw->list.MaxItemHeight,
            (unsigned)lw->list.InternalList[0]->width,
            (unsigned)lw->list.InternalList[0]->height);
    CHECK(lw->list.MaxItemHeight == h1);
    CHECK(lw->list.InternalList[0]->height == h1);
    CHECK(lw->list.InternalList[0]->width == w1);

    XmStringFree(one_line);
    XmStringFree(two_line);
    XmStringFree(localized);
    XtDestroyWidget(top);
    XtCloseDisplay(dpy);
    XtDestroyApplicationContext(app);

    printf("PASS OptLineMetrics Xft fallback matches _XmStringRender and LineMetrics\n");
    return 0;
}
