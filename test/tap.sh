# tap.sh - functions shared by test scripts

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

# Call this last.
finish() {
	echo "1..$test_count"
	test $fail_count -eq 0
}
