dnl Process this file with autoconf to produce a configure script.
AC_INIT
AC_CONFIG_SRCDIR([lib/Xm/Form.c])
AC_USE_SYSTEM_EXTENSIONS
AC_PREREQ(2.60)
AC_CONFIG_AUX_DIR(.)
AC_CHECK_FILE(/usr/X/include/X11/X.h,
  AC_PREFIX_DEFAULT(/usr/X),
  AC_PREFIX_DEFAULT(/usr))
AC_CHECK_FILE(/usr/X11R6/include/X11/X.h,
  AC_PREFIX_DEFAULT(/usr/X11R6),
  AC_PREFIX_DEFAULT(/usr))

dnl AM_MAINTAINER_MODE
AC_CANONICAL_TARGET

dnl The version of the Motif libraries
CKMOTIF_VERSION=2.4.0
AC_SUBST(CKMOTIF_VERSION)
CURRENT=9
REVISION=0
AGE=0
AC_SUBST(CURRENT)
AC_SUBST(REVISION)
AC_SUBST(AGE)

dnl This is really dumb but it seems to be bug
AM_INIT_AUTOMAKE(motif,2.4.0,no-define)

LIBTOOL_VERSION=$CURRENT:$REVISION:$AGE

dnl
dnl Override a default in libtool.
dnl
dnl AC_DISABLE_STATIC

AC_CONFIG_HEADERS(include/config.h lib/Xm/Xm.h)
AC_CONFIG_FILES([ckmotif-9.pc ckmotif-mrm-9.pc ckmotif-uil-9.pc ckmotif++-9.pc])

AC_ARG_ENABLE([cxx-support],
  [AS_HELP_STRING([--enable-cxx-support],
                  [install the optional header-only C++ support package (default=no)])],
  [], [enable_cxx_support=no])
AM_CONDITIONAL([CXX_SUPPORT], [test "x$enable_cxx_support" = "xyes"])

AC_ARG_ENABLE([demos],
  [AS_HELP_STRING([--enable-demos], [build example applications (default=yes)])],
  [], [enable_demos=yes])
AS_CASE([$enable_demos], [yes|no], [], [AC_MSG_ERROR([--enable-demos expects yes or no])])
AM_CONDITIONAL([BUILD_DEMOS], [test "x$enable_demos" = "xyes"])

dnl Checks for programs.
AC_PROG_CC
AC_PROG_CPP
AC_PATH_PROG([PYTHON], [python3])
AM_PROG_LIBTOOL

AC_EXEEXT

dnl AC_PROG_YACC
dnl Do this the old fashioned way. 'bison -y' doesn't cut it
AC_CHECK_PROGS(YACC, byacc, yacc)

dnl AC_PROG_SPLINT
AC_CHECK_PROGS(SPLINT, splint)

AM_PROG_LEX
dnl Keep the detected lexer support library (libl on macOS, libfl on Linux).

AC_PROG_INSTALL
AC_PROG_LN_S
AC_PROG_MAKE_SET


dnl Checks for libraries.

AC_PATH_X
AC_PATH_XTRA
LT_LIB_XTHREADS

save_LIBS="$LIBS"
PTHREAD_MUTEX_LIBS=""
AC_SEARCH_LIBS([pthread_mutex_lock], [pthread],
  [if test "x$ac_cv_search_pthread_mutex_lock" != "xnone required"; then
     PTHREAD_MUTEX_LIBS="$ac_cv_search_pthread_mutex_lock"
   fi])
LIBS="$save_LIBS"
AC_SUBST([PTHREAD_MUTEX_LIBS])

dnl Checks for Xos_r.h

AC_CHECK_HEADERS([X11/Xos_r.h])
AC_CHECK_HEADERS([X11/Xpoll.h])

dnl Compile in EditRes support if we can find Xmu

save_LIBS="$LIBS"
save_CFLAGS="$CFLAGS"
LIBS="$X_LIBS $LIBS"
CFLAGS="$X_CFLAGS $CFLAGS"
AC_CHECK_HEADERS([X11/extensions/Xdbe.h], [], [], [[#include <X11/Xlib.h>]])
AC_CHECK_HEADERS(X11/Xmu/Editres.h,
AC_CHECK_LIB(Xmu, _XEditResCheckMessages,
X_XMU=-lXmu
AC_DEFINE(HAVE_LIBXMU, 1, This System has libXmu)
, X_XMU="", -lXt -lX11)
AC_CHECK_LIB(Xmu,XmuNCopyISOLatin1Lowered ,
AC_DEFINE(HAVE_XMU_N_COPY_ISO,1,Have XmuNCopyISOLatin1Lowered)
, , -lXt -lX11)
,,[[#include <X11/Intrinsic.h>]]
)


AC_SUBST(X_XMU)
LIBS="$save_LIBS"
CFLAGS="$save_CFLAGS"
AM_CONDITIONAL(OM_XMU, test x$X_XMU != x)

dnl Checks for header files.
AC_HEADER_DIRENT
AC_HEADER_STDC
AC_HEADER_SYS_WAIT
AC_CHECK_HEADERS(fcntl.h limits.h malloc.h sys/malloc.h strings.h sys/file.h sys/time.h unistd.h wchar.h)
AC_CHECK_HEADERS(wctype.h, AC_DEFINE(HAS_WIDECHAR_FUNCTIONS,1,System supports wchar))
AC_CHECK_HEADER(langinfo.h,,AC_DEFINE(CSRG_BASED,1,System Has langinfo.h))
AC_CHECK_HEADER(X11/Xos_r.h,,AC_DEFINE(NEED_XOS_R_H,1,System Missing Xos_r.h))
AC_CHECK_HEADER(X11/Xpoll.h,,AC_DEFINE(NEED_XPOLL_H,1,system Missing X11/Xpoll.h))
dnl Checks for typedefs, structures, and compiler characteristics.
AC_C_CONST
AC_TYPE_MODE_T
AC_TYPE_OFF_T
AC_TYPE_PID_T
AC_TYPE_SIZE_T
AC_HEADER_TIME
AC_STRUCT_TM
AC_TYPE_UID_T
WEAK_ALIAS_SUPPORT

dnl Pixel-center circular rasterization uses the C math library.
AC_SEARCH_LIBS([sqrt], [m], [], [AC_MSG_ERROR([C math library is required])])

dnl Checks for library functions.
AC_FUNC_ALLOCA
AC_FUNC_MEMCMP
AC_FUNC_SETPGRP
AC_TYPE_SIGNAL
AC_FUNC_STRCOLL
AC_FUNC_STRFTIME
AC_FUNC_FORK([])
AC_FUNC_VPRINTF
AM_FUNC_VOID_SPRINTF
AC_CHECK_FUNCS(wcslen wcscpy wcsncpy wcschr wcscat wcsncat getcwd gettimeofday mkdir re_comp regcmp select strcspn strerror strstr strtod strtol uname)
AC_CHECK_FUNCS(strdup,,AC_DEFINE(NEED_STRDUP, 1, no strdup))
AC_CHECK_FUNCS(strcasecmp,,AC_DEFINE(NEED_STRCASECMP, 1, no strcasecmp))
AC_CHECK_FUNCS(putenv,,AC_DEFINE(NO_PUTENV, 1, No PUTENV))
AC_CHECK_FUNCS(regcomp,,AC_DEFINE(NO_REGCOMP, 1, no regcmp))
AC_CHECK_FUNCS(memmove,,AC_DEFINE(NO_MEMMOVE, 1, no memmove))
AC_CHECK_TYPE(XICProc,,AC_DEFINE(NO_XICPROC, 1, XICProc isn't defined), [#include <X11/Xlib.h>])

AC_ARG_ENABLE(message-catalog, [  --enable-message-catalog
                          Enable building of the message catalog (default=no)])
if test "$enable_message_catalog" != "yes"
then
    AC_DEFINE(NO_MESSAGE_CATALOG, 1, No Defined Message Catalog)
fi
AM_CONDITIONAL(MessageCatalog, test x$enable_message_catalog = xyes)

AC_ARG_ENABLE(themes, [  --enable-themes         Enable themes (default=no)])
if test "$enable_themes" = "yes"
then
    if test -f $srcdir/lib/Xm/Theme.h
    then
	AC_DEFINE(USE_XMTHEMES, 1, "Use XmThemes")
	XMTHEME_DIST = "Theme.h ThemeP.h DynLibP.h Theme.c DynLib.c"
    else
	AC_MSG_ERROR([--enable-themes was requested, but this source tree does not provide the theme implementation])
    fi
fi
AC_SUBST(XMTHEME_DIST)
AM_CONDITIONAL(OM_XMTHEMES, test "$enable_themes" = "yes")

AC_ARG_ENABLE(debug-themes, [  --enable-debug-themes   Enable themes debugging (default=no)])
if test "$enable_themes" = "yes"
then
    if test "$enable_debug_themes" = "yes"
    then
	AC_DEFINE(DEBUGTHEMES, 1, "Debug Themes")
    fi
fi

dnl --enable-hardening and --enable-sanitizers (ck_hardening.m4).  The flags
dnl are applied after the last feature test, before the output files.
CK_HARDENING_INIT

dnl -Wno-unused hides unused-but-set variables and dead code; a hardening
dnl build reports them.
ck_legacy_wno_unused=" -Wno-unused"
AS_IF([test "x$enable_hardening" = xyes], [ck_legacy_wno_unused=])

if test x$GCC = xyes
then
    CFLAGS="$CFLAGS -Wall -g -fno-strict-aliasing$ck_legacy_wno_unused -Wno-comment"
    if test ` $CC -dumpversion | sed -e 's/\(^.\).*/\1/'` = "4" ; then
        CFLAGS="$CFLAGS -fno-tree-ter"
    fi
fi
AC_DEFINE(NO_OL_COMPAT, 1, "No OL Compatability")

CDE_INSTALLATION_TOP="\${prefix}/dt"
AC_SUBST(CDE_INSTALLATION_TOP)

CDE_CONFIGURATION_TOP="\${prefix}/etc/dt"
AC_SUBST(CDE_CONFIGURATION_TOP)

LIBDIR="${libdir}/X11"
AC_SUBST(LIBDIR)

MWMRCDIR="${libdir}/X11"
AC_SUBST(MWMRCDIR)

INCDIR="${includedir}/X11"
AC_SUBST(INCDIR)

XMBINDDIR_FALLBACK="${libdir}/X11/bindings"
AC_SUBST(XMBINDDIR_FALLBACK)

RM="rm -f"
AC_SUBST(RM)

AC_ARG_ENABLE(motif22-compatibility, [  --disable-motif22-compatibility
                       Disable binary compatibility with OpenMotif 2.2])
AC_ARG_ENABLE(utf8, [  --disable-utf8
                       Disable UTF-8 support])

case "$host_os" in
    freebsd*) CFLAGS="$CFLAGS -DCSRG_BASED -DXNO_MTSAFE_API -DXNO_MTSAFE_PWDAPI";
        LDFLAGS="$LDFLAGS -L/usr/local/lib";;
    cygwin*) CFLAGS="$CFLAGS -DXNO_MTSAFE_DIRENTDAPI";;
    solaris* | sunos*) X_LIBS="$X_LIBS -L/usr/X/lib" &&
        if test x$enable_motif22_compatibility = x
        then
            enable_motif22_compatibility="no"
        fi;
        if test x$enable_utf8 = x
        then
            enable_utf8="no"
        fi;
        if test x$enable_xft = x
        then
            enable_xft="no"
        fi;;
esac

if test x$enable_motif22_compatibility = x
then
    enable_motif22_compatibility="yes"
fi

if test "$enable_motif22_compatibility" = "yes"
then
  AC_DEFINE([OM22_COMPATIBILITY], [1], [Compatibility with OpenMotif 2.2])
  OM22_COMPATIBILITY_FALSE=!
  OM22_COMPATIBILITY_TRUE=
else
  OM22_COMPATIBILITY_FALSE=
  OM22_COMPATIBILITY_TRUE=!
fi
AC_SUBST(OM22_COMPATIBILITY_FALSE)
AC_SUBST(OM22_COMPATIBILITY_TRUE)

if test x$enable_utf8 = x
then
    enable_utf8="yes"
fi

if test "$enable_utf8" = "yes"
then
  AC_DEFINE([UTF8_SUPPORTED], [1], [UTF8 is supported])
  AC_SEARCH_LIBS([iconv_open], [iconv], ,
    AC_SEARCH_LIBS([libiconv_open], [iconv]))
fi

AC_ARG_ENABLE(printing, [  --disable-printing
                       Disable printing support])

if test x$enable_printing = x
then
    enable_printing="yes"
fi

if test "$enable_printing" = "yes"
then
  AC_MSG_CHECKING([for libXp])
  AC_CHECK_HEADERS(X11/extensions/Print.h,
    AC_CHECK_LIB(Xp, XpCreateContext, ,enable_printing="no"),
  enable_printing="no")
fi

if test "$enable_printing" = "yes"
then
  LIB_XP=-lXp
  AC_DEFINE([PRINTING_SUPPORTED], [1], [Printing is supported])
  PRINTING_SUPPORTED_FALSE=!
  PRINTING_SUPPORTED_TRUE=
else
  LIB_XP=
  PRINTING_SUPPORTED_FALSE=
  PRINTING_SUPPORTED_TRUE=!
fi
AC_SUBST(PRINTING_SUPPORTED_FALSE)
AC_SUBST(PRINTING_SUPPORTED_TRUE)

AM_CONDITIONAL(PRINTING, test "$enable_printing" = "yes")
AC_SUBST(LIB_XP)

dnl Optional accessibility transport; basic widget operation has no service dependency.
AC_ARG_ENABLE([atspi],
  [AS_HELP_STRING([--enable-atspi],
    [enable optional AT-SPI D-Bus transport (default=auto)])],
  [], [enable_atspi=auto])
AS_CASE([$enable_atspi], [yes|no|auto], [],
  [AC_MSG_ERROR([--enable-atspi expects yes, no, or auto])])

AC_ARG_ENABLE([unicode-text],
  [AS_HELP_STRING([--enable-unicode-text],
    [enable Unicode layout via ICU and HarfBuzz (default=auto)])],
  [], [enable_unicode_text=auto])
AS_CASE([$enable_unicode_text], [yes|no|auto], [],
  [AC_MSG_ERROR([--enable-unicode-text expects yes, no, or auto])])

AC_PATH_PROG(PKG_CONFIG, pkg-config)
ATSPI_CFLAGS=
ATSPI_LIBS=
if test "x$enable_atspi" != "xno"; then
  if test -n "$PKG_CONFIG" && $PKG_CONFIG --exists dbus-1; then
    enable_atspi=yes
    ATSPI_CFLAGS=`$PKG_CONFIG --cflags dbus-1`
    ATSPI_LIBS=`$PKG_CONFIG --libs dbus-1`
    AC_DEFINE(HAVE_ATSPI_DBUS, 1, [Build the optional AT-SPI D-Bus transport])
  elif test "x$enable_atspi" = "xyes"; then
    AC_MSG_ERROR([--enable-atspi requires dbus-1 development files and pkg-config])
  else
    enable_atspi=no
    AC_MSG_NOTICE([dbus-1 development files not found; building without AT-SPI D-Bus transport])
  fi
fi
AM_CONDITIONAL(ATSPI_DBUS, test "x$enable_atspi" = "xyes")
AC_SUBST(ATSPI_CFLAGS)
AC_SUBST(ATSPI_LIBS)

AC_FIND_XFT
AM_CONDITIONAL(XFT_TEXT_LAYOUT, test "x$enable_xft" = "xyes")

UNICODE_TEXT_CFLAGS=
UNICODE_TEXT_LIBS=
if test "x$enable_unicode_text" != "xno"; then
  if test "x$enable_xft" != "xyes"; then
    if test "x$enable_unicode_text" = "xyes"; then
      AC_MSG_ERROR([--enable-unicode-text requires --enable-xft])
    fi
    enable_unicode_text=no
    AC_MSG_NOTICE([Xft is disabled; building without ICU/HarfBuzz Unicode text layout])
  elif test -z "$PKG_CONFIG" || ! $PKG_CONFIG --exists icu-uc icu-i18n harfbuzz; then
    if test "x$enable_unicode_text" = "xyes"; then
      AC_MSG_ERROR([--enable-unicode-text requires ICU, HarfBuzz development files and pkg-config])
    fi
    enable_unicode_text=no
    AC_MSG_NOTICE([ICU/HarfBuzz development files not found; building without Unicode text layout])
  else
    AC_MSG_CHECKING([for C11 atomic font-configuration notifications])
    AC_LINK_IFELSE([AC_LANG_PROGRAM([[#include <stdatomic.h>]], [[
      atomic_ulong epoch;
      atomic_init(&epoch, 0);
      unsigned long previous = atomic_load_explicit(&epoch, memory_order_acquire);
      return !atomic_compare_exchange_strong_explicit(&epoch, &previous, previous + 1,
                                                      memory_order_acq_rel, memory_order_acquire);
    ]])], [
      AC_MSG_RESULT([yes])
      enable_unicode_text=yes
      UNICODE_TEXT_CFLAGS=`$PKG_CONFIG --cflags icu-uc icu-i18n harfbuzz`
      UNICODE_TEXT_LIBS="`$PKG_CONFIG --libs icu-uc icu-i18n harfbuzz` -lm"
      AC_DEFINE(HAVE_UNICODE_TEXT, 1, [Build ICU and HarfBuzz Unicode text layout])
    ], [
      AC_MSG_RESULT([no])
      if test "x$enable_unicode_text" = "xyes"; then
        AC_MSG_ERROR([--enable-unicode-text requires supported C11 atomic operations])
      fi
      enable_unicode_text=no
      AC_MSG_NOTICE([C11 atomics unavailable; building without Unicode text layout])
    ])
  fi
fi
AC_SUBST(UNICODE_TEXT_CFLAGS)
AC_SUBST(UNICODE_TEXT_LIBS)

AC_IMAGE_SUPPORT

AC_ARG_ENABLE([xlibre-dpi],
  [AS_HELP_STRING([--enable-xlibre-dpi],
    [enable XLibre / XWayland RandR output-DPI probing (default=auto)])],
  [], [enable_xlibre_dpi=auto])
AS_CASE([$enable_xlibre_dpi], [yes|no|auto], [],
  [AC_MSG_ERROR([--enable-xlibre-dpi expects yes, no, or auto])])
XLIBRE_DPI_LIBS=
if test "x$enable_xlibre_dpi" != "xno"; then
  ck_have_xrandr_h=no
  ck_have_xrandr_lib=no
  AC_CHECK_HEADERS([X11/extensions/Xrandr.h], [ck_have_xrandr_h=yes])
  if test "x$ck_have_xrandr_h" = "xyes"; then
    AC_CHECK_LIB([Xrandr], [XRRQueryExtension],
      [ck_have_xrandr_lib=yes], [], [$X_LIBS -lX11])
  fi
  if test "x$ck_have_xrandr_h" = "xyes" && test "x$ck_have_xrandr_lib" = "xyes"; then
    enable_xlibre_dpi=yes
    XLIBRE_DPI_LIBS="-lXrandr"
    AC_DEFINE([HAVE_XLIBRE_DPI], [1],
      [Build the optional XLibre RandR output-DPI integration])
  elif test "x$enable_xlibre_dpi" = "xyes"; then
    if test "x$ck_have_xrandr_h" != "xyes"; then
      AC_MSG_ERROR([--enable-xlibre-dpi requires Xrandr.h])
    else
      AC_MSG_ERROR([--enable-xlibre-dpi requires libXrandr])
    fi
  else
    enable_xlibre_dpi=no
    AC_MSG_NOTICE([Xrandr development files not found; building without XLibre RandR output-DPI probing])
  fi
fi
AC_SUBST([XLIBRE_DPI_LIBS])
AM_CONDITIONAL([OM_XLIBRE_DPI], [test "x$enable_xlibre_dpi" = "xyes"])

AC_ARG_ENABLE([svg],
  [AS_HELP_STRING([--enable-svg],
    [enable optional SVG image loading through librsvg (default=auto)])],
  [], [enable_svg=auto])
AS_CASE([$enable_svg], [yes|no|auto], [],
  [AC_MSG_ERROR([--enable-svg expects yes, no, or auto])])
SVG_CFLAGS=
SVG_LIBS=
if test "x$enable_svg" != "xno"; then
  if test -n "$PKG_CONFIG" && $PKG_CONFIG --exists 'librsvg-2.0 >= 2.52'; then
    enable_svg=yes
    SVG_CFLAGS=`$PKG_CONFIG --cflags librsvg-2.0`
    SVG_LIBS=`$PKG_CONFIG --libs librsvg-2.0`
    AC_DEFINE([SVG_SUPPORTED], [1], [Build optional librsvg SVG image loading])
  elif test "x$enable_svg" = "xyes"; then
    AC_MSG_ERROR([--enable-svg requires librsvg-2.0 >= 2.52 and pkg-config])
  else
    enable_svg=no
    AC_MSG_NOTICE([librsvg-2.0 >= 2.52 not found; building without SVG image loading])
  fi
fi
AC_SUBST([SVG_CFLAGS])
AC_SUBST([SVG_LIBS])
case "$host_os" in
darwin*)
  ck_packages=""
  if test "x$enable_xft" = "xyes"; then
    ck_packages="xft fontconfig freetype2 xrender"
  fi
  if test "x$enable_unicode_text" = "xyes"; then
    ck_packages="$ck_packages icu-uc icu-i18n harfbuzz"
  fi
  if test "x$enable_svg" = "xyes"; then
    ck_packages="$ck_packages librsvg-2.0"
  fi
  if test -n "$ck_packages"; then
    ck_package_dirs=`$SHELL "$srcdir/scripts/macos-pkg-libdirs.sh" "$PKG_CONFIG" $ck_packages` ||
      AC_MSG_ERROR([cannot resolve macOS package library directories])
    LDFLAGS="$ck_package_dirs $LDFLAGS"
    LIBS="$ck_package_dirs $LIBS"
  fi
  ;;
esac
AM_CONDITIONAL([OM_LIBRSVG], [test "x$enable_svg" = "xyes"])

AC_ARG_ENABLE([wayland],
  [AS_HELP_STRING([--enable-wayland],
    [enable optional native Wayland runtime backend (default=auto)])],
  [], [enable_wayland=auto])
AS_CASE([$enable_wayland], [yes|no|auto], [],
  [AC_MSG_ERROR([--enable-wayland expects yes, no, or auto])])
AC_PATH_PROG([WAYLAND_SCANNER], [wayland-scanner])
WAYLAND_CFLAGS=
WAYLAND_LIBS=
WAYLAND_PROTOCOLS_DATADIR=
WAYLAND_DMABUF_XML=
ck_wayland_dmabuf=no
ck_wayland_xdg_dialog=no
ck_wayland_tearing=no
ck_wayland_fifo=no
ck_wayland_color_mgmt=no
if test "x$enable_wayland" != "xno"; then
  ck_wayland_ok=no
  if test -n "$PKG_CONFIG" && test -n "$WAYLAND_SCANNER" && \
     $PKG_CONFIG --exists 'wayland-client >= 1.20' wayland-cursor 'wayland-protocols >= 1.31' pixman-1 xkbcommon freetype2 fontconfig; then
    WAYLAND_PROTOCOLS_DATADIR=`$PKG_CONFIG --variable=pkgdatadir wayland-protocols`
    if test -f "$WAYLAND_PROTOCOLS_DATADIR/stable/xdg-shell/xdg-shell.xml" && \
       test -f "$WAYLAND_PROTOCOLS_DATADIR/unstable/xdg-decoration/xdg-decoration-unstable-v1.xml" && \
       test -f "$WAYLAND_PROTOCOLS_DATADIR/staging/xdg-toplevel-icon/xdg-toplevel-icon-v1.xml" && \
       test -f "$WAYLAND_PROTOCOLS_DATADIR/staging/xdg-activation/xdg-activation-v1.xml" && \
       test -f "$WAYLAND_PROTOCOLS_DATADIR/staging/cursor-shape/cursor-shape-v1.xml" && \
       test -f "$WAYLAND_PROTOCOLS_DATADIR/unstable/tablet/tablet-unstable-v2.xml" && \
       test -f "$WAYLAND_PROTOCOLS_DATADIR/unstable/primary-selection/primary-selection-unstable-v1.xml" && \
       test -f "$WAYLAND_PROTOCOLS_DATADIR/unstable/text-input/text-input-unstable-v3.xml" && \
       test -f "$WAYLAND_PROTOCOLS_DATADIR/staging/fractional-scale/fractional-scale-v1.xml" && \
       test -f "$WAYLAND_PROTOCOLS_DATADIR/stable/viewporter/viewporter.xml"; then
      ck_wayland_ok=yes
    fi
  fi
  if test "x$ck_wayland_ok" = "xyes"; then
    enable_wayland=yes
    WAYLAND_CFLAGS=`$PKG_CONFIG --cflags wayland-client wayland-cursor pixman-1 xkbcommon freetype2 fontconfig`
    WAYLAND_LIBS=`$PKG_CONFIG --libs wayland-client wayland-cursor pixman-1 xkbcommon freetype2 fontconfig`
    AC_DEFINE([HAVE_WAYLAND_BACKEND], [1], [Build optional native Wayland runtime backend])
    if test -f "$WAYLAND_PROTOCOLS_DATADIR/stable/linux-dmabuf/linux-dmabuf-v1.xml"; then
      WAYLAND_DMABUF_XML="$WAYLAND_PROTOCOLS_DATADIR/stable/linux-dmabuf/linux-dmabuf-v1.xml"
      ck_wayland_dmabuf=yes
      AC_DEFINE([HAVE_WAYLAND_DMABUF], [1], [Have linux-dmabuf-v1 Wayland protocol])
    elif test -f "$WAYLAND_PROTOCOLS_DATADIR/unstable/linux-dmabuf/linux-dmabuf-unstable-v1.xml"; then
      WAYLAND_DMABUF_XML="$WAYLAND_PROTOCOLS_DATADIR/unstable/linux-dmabuf/linux-dmabuf-unstable-v1.xml"
      ck_wayland_dmabuf=yes
      AC_DEFINE([HAVE_WAYLAND_DMABUF], [1], [Have linux-dmabuf-v1 Wayland protocol])
    fi
    if test -f "$WAYLAND_PROTOCOLS_DATADIR/staging/xdg-dialog/xdg-dialog-v1.xml"; then
      ck_wayland_xdg_dialog=yes
      AC_DEFINE([HAVE_WAYLAND_XDG_DIALOG], [1], [Have xdg-dialog-v1 Wayland protocol])
    fi
    if test -f "$WAYLAND_PROTOCOLS_DATADIR/staging/tearing-control/tearing-control-v1.xml"; then
      ck_wayland_tearing=yes
      AC_DEFINE([HAVE_WAYLAND_TEARING_CONTROL], [1], [Have wp-tearing-control-v1 Wayland protocol])
    fi
    if test -f "$WAYLAND_PROTOCOLS_DATADIR/staging/fifo/fifo-v1.xml"; then
      ck_wayland_fifo=yes
      AC_DEFINE([HAVE_WAYLAND_FIFO], [1], [Have wp-fifo-v1 Wayland protocol])
    fi
    if test -f "$WAYLAND_PROTOCOLS_DATADIR/staging/color-management/color-management-v1.xml"; then
      ck_wayland_color_mgmt=yes
      AC_DEFINE([HAVE_WAYLAND_COLOR_MANAGEMENT], [1], [Have wp-color-management-v1 Wayland protocol])
    fi
  elif test "x$enable_wayland" = "xyes"; then
    AC_MSG_ERROR([--enable-wayland requires wayland-client, wayland-cursor, wayland-protocols >= 1.31, wayland-scanner, pixman-1, xkbcommon, freetype2, and fontconfig])
  else
    enable_wayland=no
    AC_MSG_NOTICE([Wayland development packages not found; building without native Wayland backend])
  fi
fi
AC_SUBST([WAYLAND_CFLAGS])
AC_SUBST([WAYLAND_LIBS])
AC_SUBST([WAYLAND_PROTOCOLS_DATADIR])
AC_SUBST([WAYLAND_DMABUF_XML])
AM_CONDITIONAL([OM_WAYLAND], [test "x$enable_wayland" = "xyes"])
AM_CONDITIONAL([OM_WAYLAND_DMABUF], [test "x$ck_wayland_dmabuf" = "xyes"])
AM_CONDITIONAL([OM_WAYLAND_XDG_DIALOG], [test "x$ck_wayland_xdg_dialog" = "xyes"])
AM_CONDITIONAL([OM_WAYLAND_TEARING_CONTROL], [test "x$ck_wayland_tearing" = "xyes"])
AM_CONDITIONAL([OM_WAYLAND_FIFO], [test "x$ck_wayland_fifo" = "xyes"])
AM_CONDITIONAL([OM_WAYLAND_COLOR_MANAGEMENT], [test "x$ck_wayland_color_mgmt" = "xyes"])



# AM_CONDITIONAL(Motif22Compatibility, test x$enable_motif22_compatibility = xyes)

CK_HARDENING_APPLY

AC_CONFIG_FILES([Makefile \
bindings/Makefile \
bitmaps/Makefile \
clients/Makefile \
clients/mwm/Makefile \
clients/mwm/WmWsmLib/Makefile \
clients/uil/Makefile \
clients/xmbind/Makefile \
config/Makefile \
config/util/Makefile \
include/Makefile \
include/Dt/Makefile \
lib/Makefile \
lib/Xm/Makefile \
lib/Mrm/Makefile \
localized/Makefile \
localized/util/Makefile \
doc/Makefile \
doc/man/Makefile \
doc/man/man1/Makefile \
doc/man/man3/Makefile \
doc/man/man4/Makefile \
doc/man/man5/Makefile \
tools/Makefile \
tools/wml/Makefile \
demos/Makefile \
demos/lib/Makefile \
demos/lib/Xmd/Makefile \
demos/lib/Wsm/Makefile \
demos/lib/Exm/Makefile \
demos/lib/Exm/wml/Makefile \
demos/programs/Makefile \
demos/programs/Exm/Makefile \
demos/programs/Exm/app_in_c/Makefile \
demos/programs/Exm/app_in_uil/Makefile \
demos/programs/Exm/simple_app/Makefile \
demos/programs/airport/Makefile \
demos/programs/animate/Makefile \
demos/programs/drag_and_drop/Makefile \
demos/programs/draw/Makefile \
demos/programs/earth/Makefile \
demos/programs/filemanager/Makefile \
demos/programs/fileview/Makefile \
demos/programs/getsubres/Makefile \
demos/programs/hellomotif/Makefile \
demos/programs/hellomotifi18n/Makefile \
demos/programs/hellomotifi18n/C/Makefile \
demos/programs/hellomotifi18n/C/uid/Makefile \
demos/programs/hellomotifi18n/english/Makefile \
demos/programs/hellomotifi18n/english/uid/Makefile \
demos/programs/hellomotifi18n/french/Makefile \
demos/programs/hellomotifi18n/french/uid/Makefile \
demos/programs/hellomotifi18n/hebrew/Makefile \
demos/programs/hellomotifi18n/hebrew/uid/Makefile \
demos/programs/hellomotifi18n/japan/Makefile \
demos/programs/hellomotifi18n/japan/uid/Makefile \
demos/programs/hellomotifi18n/japanese/Makefile \
demos/programs/hellomotifi18n/japanese/uid/Makefile \
demos/programs/hellomotifi18n/swedish/Makefile \
demos/programs/hellomotifi18n/swedish/uid/Makefile \
demos/programs/i18ninput/Makefile \
demos/programs/panner/Makefile \
demos/programs/periodic/Makefile \
demos/programs/piano/Makefile \
demos/programs/popups/Makefile \
demos/programs/sampler2_0/Makefile \
demos/programs/setdate/Makefile \
demos/programs/todo/Makefile \
demos/programs/workspace/Makefile \
demos/programs/tooltips/Makefile \
demos/programs/FontSel/Makefile \
demos/programs/ButtonBox/Makefile \
demos/programs/ColorSel/Makefile \
demos/programs/Column/Makefile \
demos/programs/Combo2/Makefile \
demos/programs/Ext18List/Makefile \
demos/programs/Ext18List/pixmaps/Makefile \
demos/programs/IconB/Makefile \
demos/programs/Outline/Makefile \
demos/programs/Paned/Makefile \
demos/programs/ckmotif-gallery/Makefile \
demos/programs/TabStack/Makefile \
demos/programs/Tree/Makefile \
demos/programs/pixmaps/Makefile \
demos/unsupported/Makefile \
demos/unsupported/Exm/Makefile \
demos/unsupported/aicon/Makefile \
demos/unsupported/dainput/Makefile \
demos/unsupported/dogs/Makefile \
demos/unsupported/hellomotif/Makefile \
demos/unsupported/motifshell/Makefile \
demos/unsupported/uilsymdump/Makefile \
demos/unsupported/xmapdef/Makefile \
demos/unsupported/xmfonts/Makefile \
demos/unsupported/xmforc/Makefile \
demos/unsupported/xmform/Makefile \
demos/doc/Makefile \
demos/doc/programGuide/Makefile \
demos/doc/programGuide/ch05/Makefile \
demos/doc/programGuide/ch05/Scale/Makefile \
demos/doc/programGuide/ch06/Makefile \
demos/doc/programGuide/ch06/spin_box/Makefile \
demos/doc/programGuide/ch06/combo_box/Makefile \
demos/doc/programGuide/ch08/Makefile \
demos/doc/programGuide/ch08/Notebook/Makefile \
demos/doc/programGuide/ch08/Container/Makefile \
demos/doc/programGuide/ch16/Makefile \
demos/doc/programGuide/ch17/Makefile \
demos/doc/programGuide/ch17/simple_drop/Makefile \
demos/doc/programGuide/ch17/simple_drag/Makefile \
lib/Xm/xmstring.list \
])
AC_OUTPUT
AC_MSG_NOTICE([CK Core Motif features: xft=$enable_xft unicode-text=$enable_unicode_text atspi=$enable_atspi svg=$enable_svg xlibre-dpi=$enable_xlibre_dpi wayland=$enable_wayland])
