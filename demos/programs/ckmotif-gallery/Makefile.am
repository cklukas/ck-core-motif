MAINTAINERCLEANFILES = Makefile.in
PYTHON = @PYTHON@

bin_PROGRAMS = ckmotif-gallery
AM_CFLAGS = -Wall -Wextra -Werror

ckmotif_gallery_SOURCES = gallery_audit.h gallery.c gallery_examples.c demo_launch.c demo_launch.h gallery_demos.h
nodist_ckmotif_gallery_SOURCES = gallery_manifest.h gallery_sources.h
BUILT_SOURCES = gallery_manifest.h gallery_sources.h gallery_provenance.json
CLEANFILES = $(BUILT_SOURCES) gallery_assets.stamp
ckmotif_gallery_DEPENDENCIES = $(BUILT_SOURCES)

gallery_assets.stamp: $(srcdir)/../../../docs/modern-gallery-manifest.json \
        $(srcdir)/generate-gallery-assets.py $(srcdir)/gallery_source.py $(srcdir)/gallery_examples.c
	$(AM_V_GEN)$(PYTHON) $(srcdir)/generate-gallery-assets.py \
	  $(srcdir)/../../../docs/modern-gallery-manifest.json \
	  $(srcdir)/gallery_examples.c $(builddir) && touch $@

gallery_manifest.h gallery_sources.h gallery_provenance.json: gallery_assets.stamp
	@if test -f $@; then :; else rm -f $<; $(MAKE) $(AM_MAKEFLAGS) $<; fi

EXTRA_DIST = gallery_source.py generate-gallery-assets.py gallery_examples.c README
LDADD = $(top_builddir)/lib/Xm/libXm.la -lXt -lX11
INCLUDES = -I$(srcdir)/../../../lib -I$(top_builddir)/lib ${X_CFLAGS}

gallery_manifest.h gallery_sources.h: | $(srcdir)/gallery_examples.c

check-local: gallery_provenance.json $(top_srcdir)/docs/modern-gallery-components.md
	$(AM_V_at)$(PYTHON) $(top_srcdir)/tests/automated/check-gallery-manifest.py
	$(AM_V_at)$(PYTHON) $(top_srcdir)/tests/automated/check-gallery-excerpts.py
	$(AM_V_at)$(PYTHON) $(top_srcdir)/tests/automated/check-gallery-source.py
	$(AM_V_at)$(PYTHON) $(top_srcdir)/tests/automated/check-gallery-provenance.py \
	  $(srcdir)/../../../docs/modern-gallery-manifest.json \
	  $(srcdir)/gallery_examples.c $< \
	  $(top_srcdir)/docs/modern-gallery-components.md

AM_CPPFLAGS = -DGALLERY_BUILD_DEMOS='"$(abs_top_builddir)/demos/programs"' \
                -DGALLERY_INSTALL_DEMOS='"$(prefix)/share/Xm"'
