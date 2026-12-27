
# Versioning rules ( C:R:A )
#
# Perform EACH step that applies.
#
# 1. Start with version 0:0:0.
# 2. If any of the sources have changed, increment R. This is a new revision
#    of the current interface.
# 3. If the interface has changed, increment C and set R to 0. This is the
#    first revision of a new interface.
# 4. If the interface has changed, and the new interface is a superset of the
#    previous interface (that is, if the previous interface has not been
#    broken by the changes in this new release), increment A. This release is
#    backwards compatible with the previous release.
# 5. If the new interface has removed elements with respect to the
#    previous interface, then backward compatibility is broken; set A to 0.
#    This release has a new, but backwards incompatible interface.
#
# For more info see section 6.3 of the GNU Libtool Manual.

VERINFO = -version-info 0:0:0

lib_LTLIBRARIES = libconfigschema.la

libconfigschema_la_sources = schema.c util.h

include_HEADERS = libconfigschema.h

libconfigschema_la_CFLAGS = $(PCRE2_CFLAGS)

libconfigschema_la_LDFLAGS = $(VERINFO) -no-undefined

AM_CPPFLAGS = -I $(top_srcdir)/lib -DDEBUG=1

LDADD = $(top_builddir)/lib/libconfig.la $(PCRE2_LIBS)

