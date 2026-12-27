# RV32IM + Zicsr Emulator

A minimal, from-scratch 32-bit RISC-V emulator written in C with privilege modes, traps, and basic MMIO peripherals—capable of running a bare-metal OS.

## Features
- Full **RV32I** base integer instruction set (ALU, shifts, loads/stores, branches, `JAL`/`JALR`, `LUI`/`AUIPC`, `FENCE`)
- Full **RV32M** multiply and divide extension (`MUL`, `MULH`, `MULHSU`, `MULHU`, `DIV`, `DIVU`, `REM`, `REMU`)
- **Zicsr** extension (`CSRRW`, `CSRRS`, `CSRRC`, `CSRRWI`, `CSRRSI`, `CSRRCI`) with privilege-level enforcement
- **M-mode & U-mode** privilege levels and hardware-style trap handling (`ECALL`, `EBREAK`, `MRET`, `WFI`, `mstatus`/`mepc`/`mcause`/`mtvec`/`mtval`/`mie`/`mip`)
- **Memory-Mapped I/O (MMIO)**:
  - UART at `0x10000000` (mapped to host `stdout`/`stdin`)
  - CLINT timer (`mtime` at `0x0200BFF8`, `mtimecmp` at `0x02004000`) with machine timer interrupts
- Opcode dispatch table architecture with clean per-format handler helpers
- 1 MB flat RAM with overflow-safe bounds checking

## Build & Run
```bash
make
./rv32 program.bin
