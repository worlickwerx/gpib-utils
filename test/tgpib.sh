#!/bin/sh
# tgpib.sh - test ibquery with linux-gpib using the fake library in fakegpib.c
#
# Run with: fakedev sh tgpib.sh

. ${srcdir:-.}/tap.sh

IBQUERY=${IBQUERY:-../src/ibquery}
FAKEGPIB=$(pwd)/.libs/fakegpib.so
if ! test -f $FAKEGPIB; then
	echo "1..0 # SKIP shared libraries are disabled"
	exit 77
fi

GPIB_UTILS_CONF=$(mktemp) || exit 1
export GPIB_UTILS_CONF
trap 'rm -f $GPIB_UTILS_CONF' EXIT
cat >$GPIB_UTILS_CONF <<EOF
[pad]
address=15
[board-pad]
address=0:15
[pad-sad]
address=16,3
[board-pad-sad]
address=0:16,3
[reos]
address=15
flags=reos
[readerr]
address=17
[absent]
address=16
[absent-sad]
address=15,3
[noboard]
address=1:15
[badpad]
address=31
EOF

IDN="gpib-utils,fakedev,0,1.0"

# Usage: ibquery [args...]
ibquery() {
	LD_PRELOAD=$FAKEGPIB $IBQUERY "$@" 2>&1
}

for name in pad board-pad pad-sad board-pad-sad; do
	is "query works with $name address" "$IDN" "$(ibquery $name '*IDN?')"
done

is "write and read work" "foo" "$(ibquery pad foo read)"
is "multiple commands work" \
"foo
$IDN" "$(ibquery pad foo read '*IDN?')"

lines='foo
bar'
is "read continues past newline without reos flag" "$lines" \
	"$(ibquery pad "$lines" read)"
is "read ends at newline with reos flag" "foo" "$(ibquery reos "$lines" read)"
is "next read returns the rest" "$lines" "$(ibquery reos "$lines" read read)"

# The fake instrument has a fixed status byte of 66 (0x42).
out=$(ibquery pad status 0); rc=$?
is "status works" "0:66" "$rc:$out"
out=$(ibquery pad local clear '*IDN?'); rc=$?
is "local and clear work" "0:$IDN" "$rc:$out"

out=$(ibquery pad read); rc=$?
is "read fails if instrument has nothing to say" \
	"1:ibquery: ibrd timeout" "$rc:$out"
out=$(ibquery readerr read); rc=$?
is "read error is reported" "1:ibquery: ibrd error 0" "$rc:$out"
for name in absent absent-sad; do
	out=$(ibquery $name foo); rc=$?
	is "write fails with $name instrument" \
		"1:ibquery: ibwrt error 2" "$rc:$out"
done
for name in noboard badpad; do
	out=$(ibquery $name foo | tail -1); rc=$?
	is "$name address fails" "Could not initialize $name" \
		"$(echo "$out" | cut -d' ' -f1-4)"
done

finish
