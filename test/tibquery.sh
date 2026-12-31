#!/bin/sh
# tibquery.sh - test ibquery against the fake instrument in fakedev.c
#
# Run with: fakedev sh tibquery.sh

. ${srcdir:-.}/tap.sh

IBQUERY=${IBQUERY:-../src/ibquery}

GPIB_UTILS_CONF=$(mktemp) || exit 1
export GPIB_UTILS_CONF
trap 'rm -f $GPIB_UTILS_CONF' EXIT
cat >$GPIB_UTILS_CONF <<EOF
[dut]
address=127.0.0.1:inst0
[baddev]
address=127.0.0.1:nosuch
[gpib-pad]
address=15
[gpib-pad-sad]
address=15,3
[gpib-board-pad]
address=1:15
[gpib-board-pad-sad]
address=1:15,3
EOF

IDN="gpib-utils,fakedev,0,1.0"

# Usage: ibquery [commands...]
ibquery() {
	$IBQUERY dut "$@" 2>&1
}

is "query works" "$IDN" "$(ibquery '*IDN?')"
is "explicit query command works" "$IDN" "$(ibquery query '*IDN?')"
is "write and read work" "foo" "$(ibquery foo read)"
is "explicit write command and ? work" "foo" "$(ibquery write foo '?')"
is "multiple commands work" \
"foo
$IDN" "$(ibquery foo read '*IDN?')"

# The fake instrument has a fixed status byte of 66 (0x42).
out=$(ibquery status 0); rc=$?
is "status works" "0:66" "$rc:$out"
out=$(ibquery status 0x81); rc=$?
is "status succeeds if mask does not match" "0:66" "$rc:$out"
out=$(ibquery status 0x40 '*IDN?'); rc=$?
is "status exits with error if mask matches" "1:66" "$rc:$out"

out=$(ibquery local clear delay 0.01); rc=$?
is "local, clear, and delay work" "0:" "$rc:$out"

for cmd in query write delay status; do
	is "$cmd complains if argument is missing" "$cmd requires" \
		"$(ibquery $cmd | cut -d' ' -f1-2)"
done

is "--verbose shows commands" 'T: "foo"' \
	"$(ibquery --verbose foo | grep '^T:')"

out=$(printf 'foo\nread\n\nquit\nbar\n' | ibquery); rc=$?
is "interactive mode works" \
"0:ibquery> ibquery> foo
ibquery> ibquery> " "$rc:$out"

# Limit the output so this fails instead of hanging if there is a loop.
out=$(printf 'foo\n' | ibquery | head -c 100)
is "interactive mode exits on EOF" "ibquery> ibquery> " "$out"

is "configured instruments are listed" "1" \
	"$($IBQUERY 2>&1 | grep -c '^dut')"

# Usage: with_config [args...]
# Run ibquery with a different config file, read from stdin.
with_config() {
	conf=$(mktemp) || exit 1
	cat >$conf
	GPIB_UTILS_CONF=$conf $IBQUERY "$@" 2>&1
	rm -f $conf
}

out=$(with_config <<EOF
; comment
[zebra]
address=127.0.0.1:inst0
manufacturer=Acme
model=Z1
flags=reos
[apple]
address=127.0.0.1:inst1
manufacturer=Acme
model=A1
[empty]
[mango]
address=127.0.0.1:inst2
manufacturer=Acme
model=M1
[apple]
model=A2
EOF
)
is "listing shows each instrument once, in config file order" \
"$(printf '%-16s %-30s %s\n' \
	zebra 127.0.0.1:inst0 "Acme Z1" \
	apple 127.0.0.1:inst1 "Acme A2" \
	mango 127.0.0.1:inst2 "Acme M1")" "$out"

out=$(with_config --verbose last read <<EOF
$(i=0; while test $i -lt 200; do
	printf '[dev%d]\naddress=127.0.0.1:nosuch%d\n' $i $i
	i=$((i + 1))
done)
[last]
address=127.0.0.1:inst0
flags=reos
EOF
)
is "last of many instruments is found" \
"last: using address 127.0.0.1:inst0
last: initialized
last: setting reos flag" "$(echo "$out" | grep '^last:')"

out=$(printf '[dut]\ncolor=red\n' | with_config | head -1)
is "unknown attribute is an error" \
	"unknown config file attribute 'color'" "$out"
out=$(printf '[dut]\nflags=reos,foo\n' | with_config | head -1)
is "unknown flag is an error" "Unknown flag in config file 'foo'" "$out"

# A config file in the default location would be used instead, if there is one.
if ! test -f ~/.gpib-utils.conf; then
	out=$(GPIB_UTILS_CONF=/nonexistent $IBQUERY 2>&1); rc=$?
	case "$out" in
	"Unable"*)
		is "missing config file is an error" \
"1:Unable to read a config file, see gpib-utils.conf(5)" "$rc:$out"
		;;
	esac
fi

out=$($IBQUERY nosuch '*IDN?' 2>&1); rc=$?
is "unknown instrument fails" \
	"1:No instrument named nosuch is configured" "$rc:$out"
out=$($IBQUERY baddev '*IDN?' 2>&1); rc=$?
is "unreachable instrument fails" \
"1:ibquery (127.0.0.1:nosuch): no device
Could not initialize baddev at 127.0.0.1:nosuch" "$rc:$out"

# If there is no support for GPIB boards, the error message shows how the
# address was parsed.
while read name parsed; do
	out=$($IBQUERY $name read 2>&1 | grep ibdev)
	case "$out" in
	*"no GPIB support"*)
		is "$name address is parsed correctly" \
			"ibquery: ibdev($parsed) failed: no GPIB support" "$out"
		;;
	esac
done <<EOF
gpib-pad 0,15,0x0
gpib-pad-sad 0,15,0x63
gpib-board-pad 1,15,0x0
gpib-board-pad-sad 1,15,0x63
EOF

finish
