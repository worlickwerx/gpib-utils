#!/bin/sh
# ticsconfig.sh - test icsconfig against the fake ICS 8065 in fakeconfig.c
#
# Run with: fakedev sh ticsconfig.sh

. ${srcdir:-.}/tap.sh

ICSCONFIG=${ICSCONFIG:-../src/icsconfig}

# Usage: icsconfig [command...]
icsconfig() {
	$ICSCONFIG 127.0.0.1 "$@" 2>&1
}

# Print the value of one attribute.
get() {
	icsconfig get $1 | sed -e "s/^$1  *//"
}

initial="ident               ICS Electronics, 8065, 000000, 00.15, 080505
enable-dhcp         no
ip-address          192.0.2.10
ip-gateway          192.0.2.1
ip-netmask          255.255.255.0
hostname            gpib-gw
timeout             120
keepalive           120
vxi11-interface     gpib0
gpib-address        0
gpib-controller     yes
gpib-ren-enable     yes"

is "list works" "$initial" "$(icsconfig list)"
is "list is the default command" "$initial" "$(icsconfig)"
is "get works" "hostname            gpib-gw" "$(icsconfig get hostname)"
is "get works with two attributes" \
"timeout             120
ip-address          192.0.2.10" "$(icsconfig get timeout ip-address)"

# Change each attribute and read it back.
while read name value; do
	out=$(icsconfig set $name=$value)
	is "set $name=$value works" ":$value" "$out:$(get $name)"
done <<EOF
enable-dhcp yes
enable-dhcp no
ip-address 198.51.100.20
ip-gateway 198.51.100.1
ip-netmask 255.255.0.0
hostname foo
timeout 30
keepalive 0
vxi11-interface bar
gpib-address 30
gpib-controller no
gpib-ren-enable no
EOF

is "set works with a separate value argument" ":31" \
	"$(icsconfig set timeout 31):$(get timeout)"
is "set fails with a bad IP address" \
	"set: ip-address: parameter error:198.51.100.20" \
	"$(icsconfig set ip-address=foo):$(get ip-address)"
is "set fails if the device rejects the value" \
	"set: gpib-address: parameter error:30" \
	"$(icsconfig set gpib-address=31):$(get gpib-address)"
is "set fails with an unknown attribute" "unknown attribute" \
	"$(icsconfig set foo=bar)"
is "set fails with ident" "ident is read-only" "$(icsconfig set ident=foo)"

is "reload works" "config reloaded from flash" "$(icsconfig reload)"
is "reload discarded all changes" "$initial" "$(icsconfig list)"

icsconfig set hostname=foo
is "reboot works" "rebooting" "$(icsconfig reboot)"
is "reboot discarded uncommitted change" "gpib-gw" "$(get hostname)"

icsconfig set hostname=foo
is "commit works" "current config written" "$(icsconfig commit)"
icsconfig reboot >/dev/null
is "committed change survives reboot" "foo" "$(get hostname)"

is "factory works" "flash reloaded with factory defaults" \
	"$(icsconfig factory)"
is "factory did not change active config" "foo" "$(get hostname)"
icsconfig reload >/dev/null
is "factory defaults are active after reload" "factory" "$(get hostname)"

is "errlog works" \
"[0] GPIB device not accessible
[1] device locked by another link ID" "$(icsconfig errlog)"
is "errlog cleared the log" "" "$(icsconfig errlog)"

out=$($ICSCONFIG 2>&1); rc=$?
is "usage is shown if there is no device" "1:Usage: icsconfig" \
	"$rc:$(echo "$out" | sed -n -e '1s/ DEVICE.*//p')"
out=$(icsconfig foo); rc=$?
is "unknown command fails" "1:Usage: icsconfig" \
	"$rc:$(echo "$out" | sed -n -e '1s/ DEVICE.*//p')"

finish
