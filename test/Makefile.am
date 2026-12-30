AM_CFLAGS = @GCCWARN@

AM_CPPFLAGS = \
	-I$(top_srcdir) \
	-I$(top_srcdir)/libvxi11 \
	-I$(top_builddir)/libvxi11 \
	-I$(top_srcdir)/libics \
	-I$(top_builddir)/libics

# Tests run under fakedev, which provides a fake VXI-11 instrument.
# They are skipped if rpcbind is not running.  Tests with the .t extension don't
# need fakedev.
TEST_EXTENSIONS = .sh .t
LOG_COMPILER = ./fakedev
SH_LOG_COMPILER = ./fakedev
AM_SH_LOG_FLAGS = $(SHELL)

# Only one fakedev can be registered with rpcbind at a time.
.NOTPARALLEL:

TESTS = \
	tnumlist.t \
	tvxi11 \
	tics8064.sh \
	ticsconfig.sh \
	tibquery.sh \
	thp3488.sh

dist_check_SCRIPTS = \
	tics8064.sh \
	ticsconfig.sh \
	tibquery.sh \
	thp3488.sh \
	tgpib.sh \
	thp3488gpib.sh

EXTRA_DIST = tap.sh

check_PROGRAMS = thello fakedev tvxi11 tnumlist.t

# fakegpib is a fake linux-gpib library that these tests load with LD_PRELOAD.
if HAVE_LINUX_GPIB
TESTS += tgpib.sh thp3488gpib.sh
check_LTLIBRARIES = fakegpib.la
endif

LDADD = \
	$(top_builddir)/libvxi11/libvxi11.la

thello_SOURCES = thello.c

fakedev_SOURCES = fakedev.c fakeconfig.c
fakedev_LDADD = \
	$(top_builddir)/libics/libicssvc.la \
	$(top_builddir)/libics/libics.la \
	$(top_builddir)/libvxi11/libvxi11svc.la \
	$(LDADD)

tvxi11_SOURCES = tvxi11.c

tnumlist_t_SOURCES = tnumlist.c
tnumlist_t_LDADD = $(top_builddir)/libutil/libutil.la

# -rpath is needed to build a shared library that isn't installed
fakegpib_la_SOURCES = fakegpib.c
fakegpib_la_CPPFLAGS = $(AM_CPPFLAGS) @GPIB_CPPFLAGS@
fakegpib_la_LDFLAGS = -module -avoid-version -shared -rpath /nowhere
fakegpib_la_LIBADD = $(top_builddir)/libvxi11/libvxi11.la
