# RV32IM Emulator

A minimal, from-scratch RV32IM (RISC-V 32-bit Base Integer + Multiply/Divide) emulator written in C.

## Features
- Full **RV32I** base integer instruction set (ALU, shifts, loads/stores, branches, `JAL`/`JALR`, `LUI`/`AUIPC`, `FENCE`)
- Full **RV32M** multiply and divide extension (`MUL`, `MULH`, `MULHSU`, `MULHU`, `DIV`, `DIVU`, `REM`, `REMU`)
- Opcode dispatch table architecture with clean per-format handler helpers
- Linux-style `ECALL` syscalls: `write` (`a7 = 64`) for `stdout`/`stderr` and `exit` (`a7 = 93`)
- 1 MB flat memory with overflow-safe bounds checking
- Passes all `riscv-tests` (`rv32ui-p-*`) official integer ISA tests

## Build & Run
```bash
make
./rv32i program.bin
