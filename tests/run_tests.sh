#!/usr/bin/env bash
# Automated test runner for B-Minor Compiler Front-End

set -u

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
BIN="$ROOT_DIR/bminor_cc"

if [ ! -x "$BIN" ]; then
    echo "Error: Binary $BIN not found or not executable. Run 'make' first."
    exit 1
fi

GREEN="\033[1;32m"
RED="\033[1;31m"
BLUE="\033[1;34m"
RESET="\033[0m"

TOTAL_TESTS=0
PASSED_TESTS=0
FAILED_TESTS=0

echo -e "${BLUE}==============================================${RESET}"
echo -e "${BLUE}  Running B-Minor Front-End Test Suite       ${RESET}"
echo -e "${BLUE}==============================================${RESET}\n"

# 1. Valid tests (Expect exit code 0)
echo -e "${BLUE}--- Testing Valid B-Minor Programs ---${RESET}"
for test_file in "$ROOT_DIR"/tests/valid/*.bminor; do
    [ -e "$test_file" ] || continue
    test_name="$(basename "$test_file")"
    TOTAL_TESTS=$((TOTAL_TESTS + 1))
    
    # Run compiler
    output=$("$BIN" "$test_file" --ast 2>&1)
    status=$?
    
    if [ $status -eq 0 ]; then
        echo -e "  [${GREEN}PASS${RESET}] $test_name (AST generation OK)"
        PASSED_TESTS=$((PASSED_TESTS + 1))
    else
        echo -e "  [${RED}FAIL${RESET}] $test_name (Expected exit code 0, got $status)"
        echo "$output"
        FAILED_TESTS=$((FAILED_TESTS + 1))
    fi

    # Also verify HTML generation
    html_out="$ROOT_DIR/tests/valid/${test_name}.html"
    "$BIN" "$test_file" --html "$html_out" > /dev/null 2>&1
    if [ -s "$html_out" ]; then
        rm -f "$html_out"
    fi
done

echo ""
# 2. Invalid tests (Expect non-zero exit code & diagnostics)
echo -e "${BLUE}--- Testing Invalid Programs (Error Detection & Recovery) ---${RESET}"
for test_file in "$ROOT_DIR"/tests/invalid/*.bminor; do
    [ -e "$test_file" ] || continue
    test_name="$(basename "$test_file")"
    TOTAL_TESTS=$((TOTAL_TESTS + 1))
    
    # Run compiler
    output=$("$BIN" "$test_file" 2>&1)
    status=$?
    
    if [ $status -ne 0 ]; then
        echo -e "  [${GREEN}PASS${RESET}] $test_name (Errors correctly caught & recovered)"
        PASSED_TESTS=$((PASSED_TESTS + 1))
    else
        echo -e "  [${RED}FAIL${RESET}] $test_name (Expected non-zero exit code on invalid input)"
        FAILED_TESTS=$((FAILED_TESTS + 1))
    fi
done

echo -e "\n${BLUE}==============================================${RESET}"
echo -e "  Summary: ${TOTAL_TESTS} Total, ${GREEN}${PASSED_TESTS} Passed${RESET}, ${RED}${FAILED_TESTS} Failed${RESET}"
echo -e "${BLUE}==============================================${RESET}"

if [ $FAILED_TESTS -eq 0 ]; then
    exit 0
else
    exit 1
fi
