/*
 * Regression test for infinite XtMakeGeometryRequest / XtGeometryAlmost loops
 * in XmPanedWindow GeometryManager when hosted inside a constrained or
 * vertically-stretching XmBulletinBoard subclass (such as DtHelpDialog) during
 * live appearance switches and XtSetValues geometry requests.
 */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <X11/IntrinsicP.h>
#include <Xm/BulletinBP.h>
#include <Xm/Form.h>
#include <Xm/GeoUtilsI.h>
#include <Xm/Label.h>
#include <Xm/PanedW.h>
#include <Xm/PushB.h>
#include <Xm/Xm.h>

static Widget g_top_bar = NULL;
static Widget g_paned = NULL;

static XmGeoMatrix
stretch_bb_geo_matrix_create(Widget wid, Widget instigator,
                             XtWidgetGeometry *desired)
{
    XmBulletinBoardWidget bb = (XmBulletinBoardWidget)wid;
    XmGeoMatrix geoSpec = _XmGeoMatrixAlloc(2, 2, 0);
    XmGeoRowLayout layoutPtr = (XmGeoRowLayout)geoSpec->layouts;
    XmKidGeometry boxPtr = geoSpec->boxes;

    geoSpec->composite = wid;
    geoSpec->instigator = instigator;
    if (desired)
        geoSpec->instig_request = *desired;
    geoSpec->margin_w = bb->bulletin_board.margin_width +
                        bb->manager.shadow_thickness;
    geoSpec->margin_h = bb->bulletin_board.margin_height +
                        bb->manager.shadow_thickness;

    if (g_top_bar && _XmGeoSetupKid(boxPtr, g_top_bar)) {
        layoutPtr->space_above = 0;
        boxPtr += 2;
        ++layoutPtr;
    }

    if (g_paned && _XmGeoSetupKid(boxPtr, g_paned)) {
        layoutPtr->space_above = 0;
        layoutPtr->stretch_height = TRUE;
        layoutPtr->min_height = 100;
        boxPtr += 2;
        ++layoutPtr;
    }

    layoutPtr->end = TRUE;
    return geoSpec;
}

static XmBulletinBoardClassRec stretchBBClassRec = {
    { /* core_class */
        (WidgetClass)&xmBulletinBoardClassRec,  /* superclass */
        "StretchBB",                            /* class_name */
        sizeof(XmBulletinBoardRec),             /* widget_size */
        NULL,                                   /* class_initialize */
        NULL,                                   /* class_part_initialize */
        False,                                  /* class_inited */
        NULL,                                   /* initialize */
        NULL,                                   /* initialize_hook */
        XtInheritRealize,                       /* realize */
        NULL,                                   /* actions */
        0,                                      /* num_actions */
        NULL,                                   /* resources */
        0,                                      /* num_resources */
        NULLQUARK,                              /* xrm_class */
        True,                                   /* compress_motion */
        XtExposeCompressMaximal,                /* compress_exposure */
        True,                                   /* compress_enterleave */
        False,                                  /* visible_interest */
        NULL,                                   /* destroy */
        XtInheritResize,                        /* resize */
        XtInheritExpose,                        /* expose */
        NULL,                                   /* set_values */
        NULL,                                   /* set_values_hook */
        XtInheritSetValuesAlmost,               /* set_values_almost */
        NULL,                                   /* get_values_hook */
        NULL,                                   /* accept_focus */
        XtVersion,                              /* version */
        NULL,                                   /* callback_private */
        XtInheritTranslations,                  /* tm_table */
        XtInheritQueryGeometry,                 /* query_geometry */
        NULL,                                   /* display_accelerator */
        NULL,                                   /* extension */
    },
    { /* composite_class */
        XtInheritGeometryManager,               /* geometry_manager */
        XtInheritChangeManaged,                 /* change_managed */
        XtInheritInsertChild,                   /* insert_child */
        XtInheritDeleteChild,                   /* delete_child */
        NULL,                                   /* extension */
    },
    { /* constraint_class */
        NULL,                                   /* resources */
        0,                                      /* num_resources */
        sizeof(XmManagerConstraintRec),         /* constraint_size */
        NULL,                                   /* initialize */
        NULL,                                   /* destroy */
        NULL,                                   /* set_values */
        NULL,                                   /* extension */
    },
    { /* manager_class */
        XtInheritTranslations,                  /* translations */
        NULL,                                   /* syn_resources */
        0,                                      /* num_syn_resources */
        NULL,                                   /* syn_constraint_resources */
        0,                                      /* num_syn_constraint_resources */
        XmInheritParentProcess,                 /* parent_process */
        NULL,                                   /* extension */
    },
    { /* bulletin_board_class */
        False,                                  /* always_install_accelerators */
        stretch_bb_geo_matrix_create,           /* geo_matrix_create */
        XmInheritFocusMovedProc,                /* focus_moved_proc */
        NULL,                                   /* extension */
    },
};

static WidgetClass stretchBBWidgetClass = (WidgetClass)&stretchBBClassRec;

static void
drain_events(XtAppContext app, Display *dpy)
{
    XSync(dpy, False);
    for (int i = 0; i < 64 && XtAppPending(app); ++i) {
        XEvent ev;
        XtAppNextEvent(app, &ev);
        XtDispatchEvent(&ev);
    }
    XSync(dpy, False);
}

static void
check_request_terminates(Widget child, XtWidgetGeometry *initial,
                         const char *label)
{
    XtWidgetGeometry req = *initial;
    XtWidgetGeometry reply;
    for (int iter = 0; iter < 16; ++iter) {
        XtGeometryResult res = XtMakeGeometryRequest(child, &req, &reply);
        if (res == XtGeometryYes || res == XtGeometryNo ||
            res == XtGeometryDone)
            return;
        if (res != XtGeometryAlmost) {
            fprintf(stderr, "FAIL %s: unexpected geometry result %d\n",
                    label, (int)res);
            exit(1);
        }
        if (!(req.request_mode & (CWX | CWY)) &&
            (!(req.request_mode & CWWidth) || reply.width == req.width) &&
            (!(req.request_mode & CWHeight) || reply.height == req.height)) {
            fprintf(stderr,
                    "FAIL %s: XtGeometryAlmost repeated identical request "
                    "(%ux%u)\n",
                    label, (unsigned)req.width, (unsigned)req.height);
            exit(1);
        }
        req = reply;
    }
    fprintf(stderr, "FAIL %s: geometry negotiation did not converge\n", label);
    exit(1);
}

static void
on_timeout(int sig)
{
    (void)sig;
    const char msg[] = "FAIL timed out in XmPanedWindow geometry negotiation\n";
    ssize_t ignored = write(STDERR_FILENO, msg, sizeof(msg) - 1);
    (void)ignored;
    _exit(2);
}

int
main(int argc, char **argv)
{
    signal(SIGALRM, on_timeout);
    alarm(10);

    XtAppContext app;
    Widget shell = XtVaAppInitialize(&app, "CheckPanedWGeoLoop", NULL, 0,
                                     &argc, argv, NULL,
                                     XmNwidth, 640,
                                     XmNheight, 560,
                                     XmNallowShellResize, False,
                                     NULL);
    Display *dpy = XtDisplay(shell);

    if (!XmApplyAppearanceProfile(dpy, XmAPPEARANCE_CLASSIC)) {
        fprintf(stderr, "FAIL could not set initial CLASSIC profile\n");
        return 1;
    }

    Widget bb = XtVaCreateManagedWidget(
        "helpDialogLike", stretchBBWidgetClass, shell,
        XmNresizePolicy, XmRESIZE_GROW,
        XmNshadowThickness, 1,
        XmNmarginWidth, 4,
        XmNmarginHeight, 4,
        XmNwidth, 640,
        XmNheight, 560,
        NULL);

    g_top_bar = XtVaCreateManagedWidget(
        "topBar", xmLabelWidgetClass, bb,
        XmNheight, 32,
        XmNrecomputeSize, False,
        NULL);

    g_paned = XtVaCreateManagedWidget(
        "panedWindow", xmPanedWindowWidgetClass, bb,
        XmNspacing, 8,
        XmNmarginWidth, 3,
        XmNmarginHeight, 3,
        NULL);

    Widget top_pane = XtVaCreateManagedWidget(
        "tocForm", xmFormWidgetClass, g_paned,
        XmNheight, 110,
        XmNpaneMinimum, 60,
        XmNpaneMaximum, 400,
        NULL);
    XtVaCreateManagedWidget("tocLabel", xmLabelWidgetClass, top_pane,
                            XmNtopAttachment, XmATTACH_FORM,
                            XmNleftAttachment, XmATTACH_FORM,
                            XmNrightAttachment, XmATTACH_FORM,
                            NULL);

    Widget display_form = XtVaCreateManagedWidget(
        "DisplayAreaForm", xmFormWidgetClass, g_paned,
        XmNwidth, 600,
        XmNheight, 360,
        XmNpaneMinimum, 100,
        XmNpaneMaximum, 800,
        XmNallowResize, True,
        NULL);
    XtVaCreateManagedWidget("displayButton", xmPushButtonWidgetClass,
                            display_form,
                            XmNtopAttachment, XmATTACH_FORM,
                            XmNleftAttachment, XmATTACH_FORM,
                            NULL);

    XtRealizeWidget(shell);
    drain_events(app, dpy);

    /* 1. Live appearance transitions: CLASSIC -> MODERN_LIGHT -> MODERN_DARK -> CLASSIC */
    const XmAppearanceProfile profiles[] = {
        XmAPPEARANCE_MODERN_LIGHT,
        XmAPPEARANCE_MODERN_DARK,
        XmAPPEARANCE_CLASSIC,
        XmAPPEARANCE_MODERN_LIGHT,
        XmAPPEARANCE_CLASSIC,
    };
    for (size_t i = 0; i < sizeof(profiles) / sizeof(profiles[0]); ++i) {
        if (!XmApplyAppearanceProfile(dpy, profiles[i])) {
            fprintf(stderr, "FAIL XmApplyAppearanceProfile step %zu\n", i);
            return 1;
        }
        drain_events(app, dpy);
    }

    /* 2. Direct XtSetValues shrink/grow requests under XmRESIZE_GROW and XmRESIZE_NONE */
    unsigned char policies[] = { XmRESIZE_GROW, XmRESIZE_NONE };
    for (size_t p = 0; p < 2; ++p) {
        XtVaSetValues(bb, XmNresizePolicy, policies[p], NULL);
        drain_events(app, dpy);

        /* Shrink below stretched height (triggers reply_major > new_major) */
        XtVaSetValues(display_form, XmNheight, 200, NULL);
        drain_events(app, dpy);

        /* Shrink below paneMinimum */
        XtVaSetValues(display_form, XmNheight, 20, NULL);
        drain_events(app, dpy);

        /* Grow above parent available height */
        XtVaSetValues(display_form, XmNheight, 700, NULL);
        drain_events(app, dpy);

        /* Width shrink and grow */
        XtVaSetValues(display_form, XmNwidth, 300, XmNheight, 250, NULL);
        drain_events(app, dpy);
        XtVaSetValues(display_form, XmNwidth, 900, XmNheight, 300, NULL);
        drain_events(app, dpy);

        /* Direct XtMakeGeometryRequest convergence checks */
        XtWidgetGeometry req;
        req.request_mode = CWHeight;
        req.height = 180;
        check_request_terminates(display_form, &req, "shrink-height");

        req.request_mode = CWWidth | CWHeight;
        req.width = 900;
        req.height = 750;
        check_request_terminates(display_form, &req, "oversize-both");

        req.request_mode = CWWidth | CWHeight;
        req.width = 100;
        req.height = 10;
        check_request_terminates(display_form, &req, "undersize-both");
    }

    alarm(0);
    printf("PASS XmPanedWindow geometry negotiation terminates cleanly\n");
    return 0;
}
