AM_CFLAGS = @GCCWARN@

AM_CPPFLAGS = \
	-I$(top_srcdir)/libvxi11 \
	-I$(top_builddir)/libvxi11

# Tests run under fakedev, which provides a fake VXI-11 instrument.
# They are skipped if rpcbind is not running.
LOG_COMPILER = ./fakedev

TESTS = tvxi11

check_PROGRAMS = thello fakedev tvxi11

LDADD = \
	$(top_builddir)/libvxi11/libvxi11.la

thello_SOURCES = thello.c

fakedev_SOURCES = fakedev.c
fakedev_LDADD = \
	$(top_builddir)/libvxi11/libvxi11svc.la \
	$(LDADD)

tvxi11_SOURCES = tvxi11.c
