
bin_PROGRAMS = cfgvalidate

LDADD = $(top_builddir)/lib/libconfig.la $(top_builddir)/schema/lib/libconfigschema.la $(PCRE2_LIBS)

cfgvalidate_SOURCES = cfgvalidate.c

AM_CPPFLAGS = -I $(top_srcdir)/lib -I $(top_srcdir)/schema/lib
