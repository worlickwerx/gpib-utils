AM_CFLAGS = @GCCWARN@

AM_CPPFLAGS = \
	-I$(top_srcdir)/libvxi11 \
	-I$(top_builddir)/libvxi11

check_PROGRAMS = thello fakedev

LDADD = \
	$(top_builddir)/libvxi11/libvxi11.la

thello_SOURCES = thello.c

fakedev_SOURCES = fakedev.c
fakedev_LDADD = \
	$(top_builddir)/libvxi11/libvxi11svc.la \
	$(LDADD)
