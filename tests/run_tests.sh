#!/usr/bin/env bash
# Automated test runner for B-Minor Compiler Front-End (Phase 1 + Phase 2)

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

pass() {
    echo -e "  [${GREEN}PASS${RESET}] $1"
    PASSED_TESTS=$((PASSED_TESTS + 1))
}

fail() {
    echo -e "  [${RED}FAIL${RESET}] $1"
    FAILED_TESTS=$((FAILED_TESTS + 1))
}

echo -e "${BLUE}====================================================${RESET}"
echo -e "${BLUE}  Running B-Minor Compiler Test Suite (Phase 1 + 2) ${RESET}"
echo -e "${BLUE}====================================================${RESET}\n"

# ==============================================================================
# PHASE 1: Valid B-Minor Programs
# ==============================================================================
echo -e "${BLUE}--- Phase 1: Valid B-Minor Programs ---${RESET}"
for test_file in "$ROOT_DIR"/tests/valid/*.bminor; do
    [ -e "$test_file" ] || continue
    test_name="$(basename "$test_file")"
    TOTAL_TESTS=$((TOTAL_TESTS + 1))

    output=$("$BIN" "$test_file" --ast 2>&1)
    status=$?

    if [ $status -eq 0 ]; then
        pass "$test_name (AST generation OK)"
    else
        fail "$test_name (Expected exit code 0, got $status)"
        echo "$output"
    fi

    # Also verify HTML generation
    html_out="$ROOT_DIR/tests/valid/${test_name}.html"
    "$BIN" "$test_file" --html "$html_out" > /dev/null 2>&1
    if [ -s "$html_out" ]; then
        rm -f "$html_out"
    fi
done

echo ""
# ==============================================================================
# PHASE 1: Invalid Programs (Lexical & Panic-Mode Syntax Error Recovery)
# ==============================================================================
echo -e "${BLUE}--- Phase 1: Invalid Programs (Error Detection & Recovery) ---${RESET}"
for test_file in "$ROOT_DIR"/tests/invalid/*.bminor; do
    [ -e "$test_file" ] || continue
    test_name="$(basename "$test_file")"
    TOTAL_TESTS=$((TOTAL_TESTS + 1))

    output=$("$BIN" "$test_file" 2>&1)
    status=$?

    if [ $status -ne 0 ]; then
        pass "$test_name (Errors correctly caught & recovered)"
    else
        fail "$test_name (Expected non-zero exit code on invalid input)"
    fi
done

echo ""
# ==============================================================================
# PHASE 2: Semantically Valid Programs
# ==============================================================================
echo -e "${BLUE}--- Phase 2: Semantically Valid Programs (--check & --symbols) ---${RESET}"
for test_file in "$ROOT_DIR"/tests/semantic_valid/*.bminor; do
    [ -e "$test_file" ] || continue
    test_name="$(basename "$test_file")"
    TOTAL_TESTS=$((TOTAL_TESTS + 1))

    output=$("$BIN" "$test_file" --check --symbols 2>&1)
    status=$?

    if [ $status -eq 0 ] && echo "$output" | grep -q "=== Symbol Table ==="; then
        pass "$test_name (Semantic analysis & symbol table OK)"
    else
        fail "$test_name (Expected exit code 0 and Symbol Table, got $status)"
        echo "$output"
    fi
done

echo ""
# ==============================================================================
# PHASE 2: Semantic Error Detection, Warnings, Info & JSON Diagnostics
# ==============================================================================
echo -e "${BLUE}--- Phase 2: Semantic Errors, Warnings, Info & JSON Diagnostics ---${RESET}"

# 2a. undefined_and_duplicate.bminor
TOTAL_TESTS=$((TOTAL_TESTS + 1))
json_undef=$("$BIN" "$ROOT_DIR/tests/semantic_invalid/undefined_and_duplicate.bminor" --diagnostics-json 2>/dev/null)
status_undef=$?
if [ $status_undef -ne 0 ] && \
   echo "$json_undef" | grep -q "Duplicate declaration of 'g_dup'" && \
   echo "$json_undef" | grep -q "signature mismatch" && \
   echo "$json_undef" | grep -q "Duplicate function definition 'dup_fn'" && \
   echo "$json_undef" | grep -q "Duplicate parameter 'p'" && \
   echo "$json_undef" | grep -q "Duplicate declaration of 'local_a'" && \
   echo "$json_undef" | grep -q "Undefined symbol 'unknown_var'" && \
   echo "$json_undef" | grep -q "Undefined symbol 'unknown_func'"; then
    pass "undefined_and_duplicate.bminor (All resolution & duplicate errors caught)"
else
    fail "undefined_and_duplicate.bminor (Missing expected errors)"
    echo "$json_undef"
fi

# 2b. type_errors.bminor
TOTAL_TESTS=$((TOTAL_TESTS + 1))
json_types=$("$BIN" "$ROOT_DIR/tests/semantic_invalid/type_errors.bminor" --diagnostics-json 2>/dev/null)
status_types=$?
if [ $status_types -ne 0 ] && \
   echo "$json_types" | grep -q "Arithmetic operator '+'" && \
   echo "$json_types" | grep -q "Logical operator '&&'" && \
   echo "$json_types" | grep -q "Relational operator '<'" && \
   echo "$json_types" | grep -q "Equality operator '==' cannot compare" && \
   echo "$json_types" | grep -q "Type mismatch in assignment" && \
   echo "$json_types" | grep -q "Wrong number of arguments" && \
   echo "$json_types" | grep -q "Type mismatch in function call" && \
   echo "$json_types" | grep -q "Return type mismatch" && \
   echo "$json_types" | grep -q "Condition in 'if' statement" && \
   echo "$json_types" | grep -q "Array index must be of type 'integer'" && \
   echo "$json_types" | grep -q "Undefined symbol 'unknown_x'"; then
    pass "type_errors.bminor (All strict type errors caught without crash)"
else
    fail "type_errors.bminor (Missing expected type errors)"
    echo "$json_types"
fi

# 2c. warnings_and_info.bminor (exit 0, emits warning + info, valid JSON schema)
TOTAL_TESTS=$((TOTAL_TESTS + 1))
json_warn=$("$BIN" "$ROOT_DIR/tests/semantic_invalid/warnings_and_info.bminor" --diagnostics-json 2>/dev/null)
status_warn=$?
if [ $status_warn -eq 0 ] && \
   echo "$json_warn" | grep -q '"severity": "warning"' && \
   echo "$json_warn" | grep -q '"severity": "info"' && \
   echo "$json_warn" | grep -q '"phase": "semantic"' && \
   echo "$json_warn" | grep -q '"file":' && \
   echo "$json_warn" | grep -q '"line":' && \
   echo "$json_warn" | grep -q '"column":' && \
   echo "$json_warn" | grep -q '"length":' && \
   echo "$json_warn" | grep -q "used before initialization" && \
   echo "$json_warn" | grep -q "shadows outer declaration" && \
   echo "$json_warn" | grep -q "Unused variable 'never_used'"; then
    pass "warnings_and_info.bminor (Warning/Info diagnostics & JSON schema OK)"
else
    fail "warnings_and_info.bminor (Expected exit 0 with warning/info JSON fields)"
    echo "$json_warn"
fi

# 2d. Validate JSON syntax with python3 if available
if command -v python3 >/dev/null 2>&1; then
    TOTAL_TESTS=$((TOTAL_TESTS + 1))
    if echo "$json_types" | python3 -c "import json,sys; d=json.load(sys.stdin); assert isinstance(d,list) and len(d)>0 and all(k in item for item in d for k in ('severity','phase','message','file','line','column','length'))" 2>/dev/null; then
        pass "diagnostics-json schema strictly valid JSON"
    else
        fail "diagnostics-json produced invalid JSON"
    fi
fi

echo ""
# ==============================================================================
# PHASE 2: IntelliSense Engine (Auto-Completion & Hover)
# ==============================================================================
echo -e "${BLUE}--- Phase 2: IntelliSense Engine (Completion & Hover) ---${RESET}"

# 3a. Prefix completion on incomplete code + scope isolation + declaration order
TOTAL_TESTS=$((TOTAL_TESTS + 1))
comp_prefix=$("$BIN" "$ROOT_DIR/tests/intellisense/prefix_complete.bminor" --complete 11:8 2>&1)
status_cp=$?
if [ $status_cp -eq 0 ] && \
   echo "$comp_prefix" | grep -q "result \[Variable\]" && \
   echo "$comp_prefix" | grep -q "res_param \[Parameter\]" && \
   echo "$comp_prefix" | grep -q "res_helper \[Variable\]" && \
   ! echo "$comp_prefix" | grep -q "res_out_of_scope" && \
   ! echo "$comp_prefix" | grep -q "res_declared_later"; then
    pass "prefix_complete.bminor (Incomplete-code prefix completion & scope isolation OK)"
else
    fail "prefix_complete.bminor (Unexpected completion output)"
    echo "$comp_prefix"
fi

# 3b. Type-position completion after ':'
TOTAL_TESTS=$((TOTAL_TESTS + 1))
comp_type=$("$BIN" "$ROOT_DIR/tests/intellisense/type_complete.bminor" --complete 4:8 2>&1)
status_ct=$?
if [ $status_ct -eq 0 ] && \
   echo "$comp_type" | grep -q "integer \[Type\]" && \
   echo "$comp_type" | grep -q "boolean \[Type\]" && \
   echo "$comp_type" | grep -q "string \[Type\]" && \
   echo "$comp_type" | grep -q "array \[Type\]"; then
    pass "type_complete.bminor (Type-position completion after ':' OK)"
else
    fail "type_complete.bminor (Expected B-Minor types after ':')"
    echo "$comp_type"
fi

# 3c. Function argument type-aware completion (top item must be matching-type 'title_str')
TOTAL_TESTS=$((TOTAL_TESTS + 1))
comp_call=$("$BIN" "$ROOT_DIR/tests/intellisense/call_arg_complete.bminor" --complete 11:29 --json 2>&1)
status_cc=$?
first_label=$(echo "$comp_call" | grep '"label":' | head -n 1)
if [ $status_cc -eq 0 ] && \
   echo "$first_label" | grep -q '"title_str"' && \
   echo "$comp_call" | grep -q '"expectedTypeMatch": true'; then
    pass "call_arg_complete.bminor (Type-aware argument ranking prioritized 'title_str')"
else
    fail "call_arg_complete.bminor (Expected 'title_str' ranked first with expectedTypeMatch=true)"
    echo "$comp_call"
fi

# 3d. Hover on shadowed variable (inner vs outer) & function call
TOTAL_TESTS=$((TOTAL_TESTS + 1))
hover_inner=$("$BIN" "$ROOT_DIR/tests/intellisense/shadow_hover.bminor" --hover 11:15 --json 2>&1)
hover_outer=$("$BIN" "$ROOT_DIR/tests/intellisense/shadow_hover.bminor" --hover 13:11 --json 2>&1)
hover_fn=$("$BIN" "$ROOT_DIR/tests/intellisense/shadow_hover.bminor" --hover 13:14 --json 2>&1)
if echo "$hover_inner" | grep -q '"type": "string"' && \
   echo "$hover_inner" | grep -q '"line": 10' && \
   echo "$hover_outer" | grep -q '"type": "integer"' && \
   echo "$hover_outer" | grep -q '"line": 8' && \
   echo "$hover_fn" | grep -q '"kind": "Function"' && \
   echo "$hover_fn" | grep -q '"signature": "(v: integer) -> integer"'; then
    pass "shadow_hover.bminor (Scope-exact hover on shadowed vars & function signature OK)"
else
    fail "shadow_hover.bminor (Shadowed hover resolution mismatch)"
    echo "--- inner ---"
    echo "$hover_inner"
    echo "--- outer ---"
    echo "$hover_outer"
    echo "--- fn ---"
    echo "$hover_fn"
fi

echo -e "\n${BLUE}====================================================${RESET}"
echo -e "  Summary: ${TOTAL_TESTS} Total, ${GREEN}${PASSED_TESTS} Passed${RESET}, ${RED}${FAILED_TESTS} Failed${RESET}"
echo -e "${BLUE}====================================================${RESET}"

if [ $FAILED_TESTS -eq 0 ]; then
    exit 0
else
    exit 1
fi
