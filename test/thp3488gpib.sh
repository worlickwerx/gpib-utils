#!/bin/sh
# thp3488gpib.sh - run thp3488.sh with linux-gpib using the fake library
#
# Run with: fakedev sh thp3488gpib.sh

FAKEGPIB=$(pwd)/.libs/fakegpib.so
if ! test -f $FAKEGPIB; then
	echo "1..0 # SKIP shared libraries are disabled"
	exit 77
fi

HP3488="env LD_PRELOAD=$FAKEGPIB ../src/hp3488"
HP3488_ADDRESS=9

. ${srcdir:-.}/thp3488.sh
