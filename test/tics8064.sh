#!/bin/sh
# tics8064.sh - test ics8064 against the fake instrument in fakedev.c
#
# Run with: fakedev sh tics8064.sh
#
# N.B. ics8064 writes its results to stderr.

ICS8064=${ICS8064:-../src/ics8064}
ADDR=127.0.0.1:ics8064

test_count=0
fail_count=0

# Usage: is description expected actual
is() {
	test_count=$((test_count + 1))
	if test "$2" = "$3"; then
		echo "ok $test_count - $1"
	else
		echo "not ok $test_count - $1"
		echo "# expected: $2"
		echo "#   actual: $3"
		fail_count=$((fail_count + 1))
	fi
}

# Usage: ics8064 [options...]
ics8064() {
	$ICS8064 -a $ADDR "$@" 2>&1
}

# Print the numbers of closed relays, separated by spaces.
closed() {
	ics8064 --query | sed -e 's/^ics8064: //' -e 's/ //g' \
		| tr ',' '\n' | grep -n '^1$' | cut -d: -f1 | xargs
}

out=$(ics8064 --get-idn-string)
is "--get-idn-string works" "ics8064: ICS Electronics,8064,0,fakedev" "$out"

out=$(ics8064 --query)
is "--query shows all relays open" \
	"ics8064: 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0" \
	"$out"

out=$(ics8064 --close 3); rc=$?
is "--close works" "0:" "$rc:$out"
is "relay 3 is closed" "3" "$(closed)"

ics8064 --close 1,5-7,16
is "--close works with a relay list" "1 3 5 6 7 16" "$(closed)"

ics8064 --open 5-6
is "--open works with a relay list" "1 3 7 16" "$(closed)"

for relay in 0 17 foo 1-17; do
	out=$(ics8064 --close $relay); rc=$?
	is "--close $relay fails" "1:ics8064: relays are number 1 - 16" "$rc:$out"
done
is "relays did not change" "1 3 7 16" "$(closed)"

ics8064 --radio --close 2
is "--radio --close opens the other relays" "2" "$(closed)"

ics8064 --close 4 --open 2
is "multiple actions work" "4" "$(closed)"

ics8064 --clear
is "--clear opens all relays" "" "$(closed)"

out=$(ics8064 --query-digital)
is "--query-digital works" "ics8064: 165" "$out"

out=$(ics8064 --selftest)
is "--selftest works" "ics8064: self-test OK" "$out"

out=$(ics8064 --local); rc=$?
is "--local works" "0:" "$rc:$out"

out=$(ics8064 --verbose --close 1 | grep '^T: "')
is "--verbose shows commands" 'T: "ROUTE:CLOSE 1\n"' "$out"

out=$(printf 'close 2\nopen 1\nstatus\nquit\n' | ics8064 --shell \
	| grep -c '0,  1,  0,')
is "--shell works" "1:2" "$out:$(closed)"

conf=$(mktemp) || exit 1
trap 'rm -f $conf' EXIT
printf '[myrelay]\naddress=%s\n' $ADDR >$conf
out=$(GPIB_UTILS_CONF=$conf $ICS8064 --name myrelay --get-idn-string 2>&1)
is "--name works" "ics8064: ICS Electronics,8064,0,fakedev" "$out"

out=$(GPIB_UTILS_CONF=$conf $ICS8064 --name nosuch --query 2>&1); rc=$?
is "--name fails if name is not in config file" \
	"1:Please supply --address or cf entry for [nosuch]" "$rc:$out"

$ICS8064 -a 127.0.0.1:nosuch --query >/dev/null 2>&1; rc=$?
is "unknown device fails" "1" "$rc"

echo "1..$test_count"
test $fail_count -eq 0
