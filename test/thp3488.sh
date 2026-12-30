#!/bin/sh
# thp3488.sh - test hp3488 against the fake instrument in fakedev.c
#
# Run with: fakedev sh thp3488.sh

. ${srcdir:-.}/tap.sh

HP3488=${HP3488:-../src/hp3488}
HP3488_ADDRESS=${HP3488_ADDRESS:-127.0.0.1:hp3488}

# Usage: hp3488 [options...]
hp3488() {
	$HP3488 -a $HP3488_ADDRESS "$@" 2>&1
}

# Print the addresses of closed channels, separated by spaces.
closed() {
	hp3488 --queryall | sed -n -e 's/: 1$//p' | xargs
}

is "--get-idn works" "HP3488A" "$(hp3488 --get-idn)"
is "--selftest works" "hp3488: selftest passed" "$(hp3488 --selftest)"

is "--showconfig shows detected cards" "44470 0 44472 0 0" \
	"$(hp3488 --showconfig | awk '{print $2}' | xargs)"
is "--list shows valid channels" \
"100 101 102 103 104 105 106 107 108 109 300 301 302 303 310 311 312 313" \
	"$(hp3488 --list | xargs)"
is "--config overrides detected cards" \
	"200 201 202 203 204 205 206 400 401 402 403" \
	"$(hp3488 --config 0,44477,0,44476,0 --list | xargs)"

is "all channels are open" "" "$(closed)"
out=$(hp3488 --close 101); rc=$?
is "--close works" "0::101" "$rc:$out:$(closed)"
is "--query works" "101: 1
102: 0" "$(hp3488 --query 101,102)"
hp3488 --open 101
is "--open works" "" "$(closed)"

# Forms of channel list that are described in the man page
hp3488 --close 101,102,103
is "comma-separated list works" "101 102 103" "$(closed)"
hp3488 --open '[101-103]'
is "range in brackets works" "" "$(closed)"
hp3488 --close '[101-103],[300-301]'
is "multiple ranges in brackets work" "101 102 103 300 301" "$(closed)"
# and some that are not
hp3488 --open 101-103,300
is "range without brackets works" "301" "$(closed)"
hp3488 --close '3[00-03,10-11]'
is "brackets after a prefix work" "300 301 302 303 310 311" "$(closed)"
hp3488 --open '[300-313]' >/dev/null

is "channels are handled in the order given" "103 101 102" \
	"$(hp3488 --query 103,101-102 | cut -d: -f1 | xargs)"

is "invalid channels are skipped with an error" \
"hp3488: 110: invalid channel address
hp3488: 200: invalid channel address
109" "$(hp3488 --close 109-110,200; closed)"
hp3488 --open 109

for list in foo 103-101 101-; do
	is "--close $list fails" "hp3488: $list: invalid channel address:" \
		"$(hp3488 --close $list):$(closed)"
done

out=$(printf 'on 105\nquery 105\noff 105\nquery 105\nquit\n' \
	| hp3488 --shell | sed -e 's/hp3488> //g' | xargs)
is "--shell works" "105: 1 105: 0" "$out"

out=$(hp3488 --config 44470,0 --list); rc=$?
is "--config fails if there are not five models" \
"1:hp3488: specify models for all five slots (0=empty)" "$rc:$out"
out=$(hp3488 --config 1,0,0,0,0 --list); rc=$?
is "--config fails with an unknown model" "1:hp3488: unknown model: 1" \
	"$rc:$out"

finish
