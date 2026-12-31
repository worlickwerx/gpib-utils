## gpib-utils

*gpib-utils* is a small set of command line utilities for test and
measurement instruments:

- **icsconfig** configures ICS Electronics VXI-11 devices, such as the 8065
  Ethernet-GPIB controller and the 8064 Ethernet-relay interface
- **ics8064** operates the relays and digital inputs of the ICS 8064
- **hp3488** operates the HP 3488A switch/control unit
- **ibquery** sends commands and queries to any instrument

Instruments can be on the network (VXI-11), on a GPIB bus behind a VXI-11
gateway like the 8065, or on a local GPIB interface supported by
[linux-gpib](https://linux-gpib.sourceforge.io).

### Configuring ICS Electronics devices

These devices are obsolete but still useful, and *icsconfig* can change
their settings from Linux.  For example, to switch a device at 10.0.0.5
to DHCP:

```
icsconfig 10.0.0.5 list
icsconfig 10.0.0.5 set enable-dhcp=yes
icsconfig 10.0.0.5 commit
icsconfig 10.0.0.5 reboot
```

See icsconfig(1) for the other commands and settings.

### Alternatives

For general instrument control, there are now better choices:

- [PyVISA](https://pyvisa.readthedocs.io) is the usual way to control
  instruments from Python.  With the
  [PyVISA-py](https://pyvisa.readthedocs.io/projects/pyvisa-py) backend, it
  needs no proprietary software, and handles network, USB, serial, and GPIB
  instruments (the latter with linux-gpib).
- [lxi-tools](https://github.com/lxi-tools/lxi-tools) can discover LXI
  instruments on the network, send them SCPI commands, and capture
  screenshots, from the command line or a GUI.  Its library,
  [liblxi](https://github.com/lxi-tools/liblxi), is for C programs.
- [linux-gpib](https://linux-gpib.sourceforge.io) has C and Python
  interfaces for local GPIB hardware.  Its drivers are included in Linux
  6.19 and later.

### Building a Debian package

In a git clone, install the build dependencies, then build a package in
`debbuild/`:

```
sudo apt build-dep ./
scripts/debbuild.sh
```

`make deb` does the same thing in a tree that has been configured.

To include support for local GPIB interfaces, install `libgpib-dev` before
building.
