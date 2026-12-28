
check_PROGRAMS = libconfig_tests
noinst_PROGRAMS=$(check_PROGRAMS)
TESTS = $(check_PROGRAMS)

libconfig_tests_SOURCES = tests.c

libconfig_tests_CPPFLAGS = -I$(top_srcdir)/tinytest -I$(top_srcdir)/lib

libconfig_tests_LDADD = -L$(top_builddir)/tinytest -ltinytest \
	-L$(top_builddir)/lib/.libs -lconfig

if BUILDCXX
check_PROGRAMS += libconfig_cxx_tests

libconfig_cxx_tests_SOURCES = tests_cxx.cpp

libconfig_cxx_tests_CPPFLAGS = -I$(top_srcdir)/lib

libconfig_cxx_tests_LDADD = -L$(top_builddir)/lib/.libs -lconfig++ -lconfig
endif


EXTRA_DIST = \
	tests.vcproj \
	tests.vcxproj \
	testdata/*.cfg \
	testdata/*.txt \
	CMakeLists.txt
