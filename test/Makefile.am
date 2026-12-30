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

dist_check_SCRIPTS = tics8064.sh ticsconfig.sh tibquery.sh thp3488.sh

EXTRA_DIST = tap.sh

check_PROGRAMS = thello fakedev tvxi11 tnumlist.t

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
