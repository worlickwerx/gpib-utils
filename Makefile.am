SUBDIRS = libvxi11 libics libutil libinst libini src man etc test

EXTRA_DIST = NEWS.md README.md scripts/debbuild.sh

# build a debian package in debbuild/ from the working tree
deb:
	+@$(top_srcdir)/scripts/debbuild.sh

clean-local:
	rm -rf debbuild

.PHONY: deb
