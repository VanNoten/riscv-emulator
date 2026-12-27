#!/usr/bin/env bash
set -euo pipefail

SUITES=(
    "rv32ui-p-*"
    "rv32um-p-*"
    "rv32mi-p-csr"
)

EMU="${EMU:-./rv32im}"
ISA_DIR="${ISA_DIR:-riscv-tests/isa}"

if command -v llvm-objcopy >/dev/null 2>&1; then
    OBJCOPY="llvm-objcopy"
elif command -v riscv64-unknown-elf-objcopy >/dev/null 2>&1; then
    OBJCOPY="riscv64-unknown-elf-objcopy"
else
    echo "Error: No objcopy found (install llvm or binutils-riscv64-unknown-elf)"
    exit 1
fi

PASSED=0
FAILED=0

for pattern in "${SUITES[@]}"; do
    for test_file in "$ISA_DIR"/$pattern; do
        [[ ! -f "$test_file" || "$test_file" == *.d || "$test_file" == *.dump ]] && continue

        name=$(basename "$test_file")
        "$OBJCOPY" -O binary "$test_file" /tmp/rv32im_test.bin

        out=$("$EMU" /tmp/rv32im_test.bin 2>&1 || true)
        if echo "$out" | grep -q "code 0"; then
            echo "PASS: $name"
            PASSED=$((PASSED + 1))
        else
            echo "FAIL: $name -> $out"
            FAILED=$((FAILED + 1))
        fi
    done
done

rm -f /tmp/rv32im_test.bin

echo "-----------------------------"
echo "Passed: $PASSED | Failed: $FAILED"

if [[ "$FAILED" -gt 0 || "$PASSED" -eq 0 ]]; then
    exit 1
fi
