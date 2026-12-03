#!/usr/bin/env sh

set -eu

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <path-to-zakayo-binary>" >&2
    exit 2
fi

zakayo_binary=$1

case "$zakayo_binary" in
    /*) ;;
    *) zakayo_binary="$(pwd)/$zakayo_binary" ;;
esac

if [ ! -x "$zakayo_binary" ]; then
    echo "error: '$zakayo_binary' is not executable" >&2
    exit 2
fi

tests_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work_root=$(mktemp -d "${TMPDIR:-/tmp}/zakayo-tests.XXXXXX")
trap 'rm -rf "$work_root"' EXIT INT TERM

failures=0
total=0

for script in "$tests_dir"/cases/*.zk; do
    name=$(basename "$script" .zk)
    expected_output="$tests_dir/expected/$name.out"
    expected_error="$tests_dir/expected/$name.err"
    expected_exit_file="$tests_dir/expected/$name.exit"

    if [ ! -f "$expected_output" ]; then
        echo "FAIL $name (missing $expected_output)" >&2
        failures=$((failures + 1))
        continue
    fi

    total=$((total + 1))
    work_dir="$work_root/$name"
    mkdir -p "$work_dir"

    set +e
    (cd "$work_dir" && "$zakayo_binary" "$script" >stdout.txt 2>stderr.txt)
    actual_exit=$?
    set -e

    expected_exit=0
    if [ -f "$expected_exit_file" ]; then
        expected_exit=$(cat "$expected_exit_file")
    fi

    case_failed=0

    if [ "$actual_exit" -ne "$expected_exit" ]; then
        echo "FAIL $name (exit $actual_exit, expected $expected_exit)" >&2
        case_failed=1
    fi

    if ! diff -u "$expected_output" "$work_dir/stdout.txt"; then
        echo "FAIL $name (stdout mismatch)" >&2
        case_failed=1
    fi

    if [ -f "$expected_error" ]; then
        if ! diff -u "$expected_error" "$work_dir/stderr.txt"; then
            echo "FAIL $name (stderr mismatch)" >&2
            case_failed=1
        fi
    elif [ -s "$work_dir/stderr.txt" ]; then
        echo "FAIL $name (unexpected stderr output)" >&2
        cat "$work_dir/stderr.txt" >&2
        case_failed=1
    fi

    if [ "$case_failed" -eq 0 ]; then
        echo "PASS $name"
    else
        failures=$((failures + 1))
    fi
done

if [ "$failures" -ne 0 ]; then
    echo "$failures of $total integration tests failed" >&2
    exit 1
fi

echo "All $total integration tests passed"
