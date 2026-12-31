gpib-utils version 1.6 - 2026-12-30
-----------------------------------

This release gets gpib-utils working on current Linux distributions, and
fixes problems found by testing with ICS Electronics 8064 and 8065 devices.
It also includes changes made in 2016 that were never released.

## Changes from December 2026

Compatibility notes:

 * libvxi11 is no longer installed for general use.
 * An example config file is no longer installed. There is one in
   gpib-utils.conf(5).
 * libtirpc is now required to build with glibc 2.32 or newer.

### Fixes
 * libvxi11: allow for slow clock in ICS 8065 (#20)
 * Improve errors and fix GPIB address parsing (#19)
 * ics8064: fix error reporting (#18)
 * ibquery: fix crash and endless loop, and add tests (#17)
 * icsconfig: fix factory command and add tests (#16)
 * libvxi11: look up server port over UDP (#15)
 * ics8064: fix --verbose and add tests (#12)
 * fix misc VXI-11 problems (#8)

### Cleanup
 * make libvxi11 private and drop gpib-utils.conf (#26)
 * switch config code off of liblsd hash (#23)
 * replace hostlist with a number list parser (#22)
 * drop unused code (#21)

### Build/CI/Testsuite/Documentation
 * update README.md, drop README and AUTHORS (#27)
 * support test deb packaging (#25)
 * fix --with-linux-gpib (#24)
 * build: replace obsolete autoconf macros (#13)
 * test: add fake VXI-11 instrument and libvxi11 tests (#10)
 * ci: add github actions workflow (#9)

## Changes from 2016

Compatibility notes:

 * The config file is now an INI file, with a section for each instrument.
   Convert existing files to the format described in gpib-utils.conf(5).
   Addresses are written the same way as before.
 * The command line usage of `ibquery` and `icsconfig` has changed. See the
   man pages.
 * These utilities were removed: `a34401`, `a6032`, `dg535`, `hp1630`,
   `hp3457`, `hp6038`, `hp6626`, `hp6632`, `hp8656`, `hptodino`, `hptopbm`,
   and `sr620`. Use `ibquery` or one of the alternatives in README.md.

### New Features
 * improve command interfaces + new config file format (#6)
 * minor icsconfig command/attribute changes (#3)

### Cleanup
 * Ics cleanup (#2)
 * bundle of cleanup patches (#1)

### Build/CI/Testsuite/Documentation
 * travis-ci: fix typo in travis.yml (#5)
 * enable travis-ci (#4)


gpib-utils version 1.5 - 2014-08-21
-----------------------------------

Moving code from sourceforge to github:

* Stop tracking autotools build products, etc.

* Remove ChangeLog (use commit log and NEWS), add README.md

These changes were staged in 2011:

* Export libvxi11.so library for general use.

* libvxi11 API cleanup, portability fix to gpib.c [Alessio Bogani].

* New utilities
  - ibquery:  Generic query utility.


gpib-utils version 1.4 - 2009-02-02
-----------------------------------

* Added support for new devices:
  - ics8064:  ICS Electronics 8064 Ethernet to Relay interface
  - a34401:   Agilent 34401A/34410A/34411A DMM.
  - hp6038:   Hewlett-Packard 603xA System DC Power Supply
  - hp6626:   Hewlett-Packard 6625A/6626A/6628A/6629A System DC Power Supply
  - hp6632:   Hewlett-Packard 6632A/6633A/6634A System DC Power Supply

* Handle non-zero GPIB board index and secondary GPIB addresses.

* Changed ics8065 utility to more general purpose icsconfig utility.

* Added automake/autoconf infrastructure so gpib-utils compiles with and
  without linux-gpib.

* Refactored ICS, VXI-11, and LSD code into (non-installed) libraries.


gpib-utils version 1.3 - 2007-11-23
-----------------------------------

* VXI-11 support for devices behind a Ethernet-GPIB gateway such as
  ICS 8065, or with built-in Ethernet ports such as the Agilent 6000
  series oscilloscopes.

* Added config file: /etc/gpib-utils.conf.  Place device addresses here
  and overridde with -a option on command line.  If linux-gpib is used,
  /etc/gpib.conf need only contain bus master device information.

* Added support for new devices:
  - a6032 Agilent 6000-series oscilloscopes
  - dg535 Stanford Research Systems DG535 digital delay/pulse generator
  - sr620 Stanford Research Systems SR620 Universal Time Interval Counter
  - ics8065 ICS Electroncs 8065 Ethernet-GPIB Controller
  - hp3488 Hewlett-Packard 3488A Switch/Control Unit

* Removed support for old instruments that I no longer have access to
  and which I know of nobody using:
  - r5005 Racal Dana model 5005 DMM
  - hp3455 Hewlett-Packard 3455A DMM
  - tek2230 Tektronix 2230 oscilloscope (never really working)
