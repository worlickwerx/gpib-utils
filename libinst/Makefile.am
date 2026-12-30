AM_CFLAGS = @GCCWARN@

AM_CPPFLAGS = \
	-I$(top_srcdir) \
	@GPIB_CPPFLAGS@

noinst_LTLIBRARIES = libinst.la

libinst_la_SOURCES = \
	inst.c \
	inst.h \
	configfile.c \
	configfile.h
