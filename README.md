# RV32I Emulator

A minimal, from-scratch RV32I (RISC-V 32-bit Base Integer) emulator written in C.

## Features
- Full **RV32I** base integer instruction set (ALU, shifts, loads/stores, branches, `JAL`/`JALR`, `LUI`/`AUIPC`, `FENCE`, `ECALL` exit)
- 1 MB flat memory with bounds checking
- Passes all `riscv-tests` (`rv32ui-p-*`) official integer ISA tests

## Build & Run
```bash
make
./rv32i program.bin
