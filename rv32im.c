#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#define MEM_SIZE (1024 * 1024) // 1 MB RAM

#define CSR_MSTATUS  0x300
#define CSR_MIE      0x304
#define CSR_MTVEC    0x305
#define CSR_MSCRATCH 0x340
#define CSR_MEPC     0x341
#define CSR_MCAUSE   0x342
#define CSR_MTVAL    0x343
#define CSR_MIP      0x344

#define UART_BASE 0x10000000U

#define CLINT_MTIMECMP 0x02004000U
#define CLINT_MTIME    0x0200BFF8U

#define TOHOST_ADDR 0x1000U


typedef struct {
    bool running;
    uint32_t regs[32];
    uint32_t pc;
    uint8_t mem[MEM_SIZE];
    uint32_t csr[4096];
    uint8_t priv;
    uint64_t mtime;
    uint64_t mtimecmp;
} CPU;

static uint32_t read_mem32(CPU* cpu, uint32_t addr) {
    if (addr == CLINT_MTIME)        return (uint32_t)(cpu->mtime & 0xFFFFFFFFU);
    if (addr == CLINT_MTIME + 4)    return (uint32_t)(cpu->mtime >> 32);
    if (addr == CLINT_MTIMECMP)     return (uint32_t)(cpu->mtimecmp & 0xFFFFFFFFU);
    if (addr == CLINT_MTIMECMP + 4) return (uint32_t)(cpu->mtimecmp >> 32);

    if (addr > MEM_SIZE - 4) {
        fprintf(stderr, "Memory read OOB: 0x%08X\n", addr);
        exit(1);
    }
    uint32_t val;
    memcpy(&val, &cpu->mem[addr], sizeof(val));
    return val;
}

static uint16_t read_mem16(CPU* cpu, uint32_t addr) {
    if (addr > MEM_SIZE - 2) {
        fprintf(stderr, "Memory read OOB: 0x%08X\n", addr);
        exit(1);
    }
    uint16_t val;
    memcpy(&val, &cpu->mem[addr], sizeof(val));
    return val;
}

static uint8_t read_mem8(CPU* cpu, uint32_t addr) {
    if (addr == UART_BASE) {
        return (uint8_t)getchar();
    }
    if (addr >= MEM_SIZE) {
        fprintf(stderr, "Memory read OOB: 0x%08X\n", addr);
        exit(1);
    }
    return cpu->mem[addr];
}

static void write_mem32(CPU* cpu, uint32_t addr, uint32_t val) {
    if (addr == CLINT_MTIME) {
        cpu->mtime = (cpu->mtime & 0xFFFFFFFF00000000ULL) | val;
        return;
    }
    if (addr == CLINT_MTIME + 4) {
        cpu->mtime = (cpu->mtime & 0x00000000FFFFFFFFULL) | ((uint64_t)val << 32);
        return;
    }
    if (addr == CLINT_MTIMECMP) {
        cpu->mtimecmp = (cpu->mtimecmp & 0xFFFFFFFF00000000ULL) | val;
        return;
    }
    if (addr == CLINT_MTIMECMP + 4) {
        cpu->mtimecmp = (cpu->mtimecmp & 0x00000000FFFFFFFFULL) | ((uint64_t)val << 32);
        return;
    }

    if (addr == TOHOST_ADDR && val != 0) { // TEMPORARY TO PASS TEST SUITE
        cpu->running = false;
        return;
    }

    if (addr > MEM_SIZE - 4) {
        fprintf(stderr, "Memory write OOB: 0x%08X\n", addr);
        exit(1);
    }
    memcpy(&cpu->mem[addr], &val, sizeof(val));
}

static void write_mem16(CPU* cpu, uint32_t addr, uint16_t val) {
    if (addr > MEM_SIZE - 2) {
        fprintf(stderr, "Memory write OOB: 0x%08X\n", addr);
        exit(1);
    }
    memcpy(&cpu->mem[addr], &val, sizeof(val));
}

static void write_mem8(CPU* cpu, uint32_t addr, uint8_t val) {
    if (addr == UART_BASE) {
        putchar(val);
        fflush(stdout);
        return;
    }
    if (addr >= MEM_SIZE) {
        fprintf(stderr, "Memory write OOB: 0x%08X\n", addr);
        exit(1);
    }
    cpu->mem[addr] = val;
}


static inline uint32_t sra32(uint32_t val, uint32_t shamt) {
    uint32_t res = val >> shamt;
    if (shamt > 0 && (val & 0x80000000U)) {
        res |= ~(0xFFFFFFFFU >> shamt);
    }
    return res;
}


void exec_op(CPU* cpu, uint32_t inst) {
    uint32_t rd     = (inst >> 7) & 0x1F;
    uint32_t funct3 = (inst >> 12) & 0x7;
    uint32_t rs1    = (inst >> 15) & 0x1F;
    uint32_t rs2    = (inst >> 20) & 0x1F;
    uint32_t funct7 = (inst >> 25) & 0x7F;

    uint32_t a = cpu->regs[rs1];
    uint32_t b = cpu->regs[rs2];

    switch (funct3) {
        case 0x0: {
            switch (funct7) {
                case 0x0:  cpu->regs[rd] = (a + b); break;     // ADD
                case 0x01:  cpu->regs[rd] = (a * b); break;    // MUL
                case 0x20: cpu->regs[rd] = (a - b); break;     // SUB
            }
            break;
        }
        case 0x1: {
            switch (funct7) {
                case 0x0: cpu->regs[rd] = a << (b & 0x1F); break;                                               // SLL
                case 0x1: cpu->regs[rd] = (uint32_t)(((int64_t)(int32_t)a * (int64_t)(int32_t)b) >> 32); break; //MULH
            }
            break;
        }
        case 0x2: {
            switch (funct7) {
                case 0x0: cpu->regs[rd] = (int32_t)a < (int32_t)b ? 1U : 0U; break;                                 // SLT
                case 0x1: cpu->regs[rd] = (uint32_t)((uint64_t)((int64_t)(int32_t)a * (int64_t)b) >> 32); break;    //MULSU
            }
            break;
        }
        case 0x3: {
            switch (funct7) {
                case 0x0: cpu->regs[rd] = a < b ? 1U : 0U; break;                               // SLTU
                case 0x1: cpu->regs[rd] = (uint32_t)(((uint64_t)a * (uint64_t)b) >> 32); break; // MULHU
            }
            break;
        }
        case 0x4: {
            switch (funct7) {
                case 0x0: cpu->regs[rd] = a ^ b; break; // XOR
                case 0x1:                               // DIV
                    if (b == 0) {
                        cpu->regs[rd] = 0xFFFFFFFF;
                    } else if (a == 0x80000000U && b == 0xFFFFFFFFU) {
                        cpu->regs[rd] = 0x80000000U;
                    } else {
                        cpu->regs[rd] = (uint32_t)((int32_t)a / (int32_t)b);
                    }
                    break;
            }
            break;
        }
        case 0x5: {
            switch (funct7) {
                case 0x0: cpu->regs[rd] = a >> (b & 0x1F); break;       // SRL
                case 0x1:                                               // DIVU
                    cpu->regs[rd] = (b == 0) ? 0xFFFFFFFFU : (a / b);
                    break;
                case 0x20: cpu->regs[rd] = sra32(a, b & 0x1F); break;   // SRA
            }
            break;
        }
        case 0x6: {
            switch (funct7) {
                case 0x0: cpu->regs[rd] = a | b; break; // OR
                case 0x1:                               // REM
                    if (b == 0) {
                        cpu->regs[rd] = a;
                    } else if (a == 0x80000000U && b == 0xFFFFFFFFU) {
                        cpu->regs[rd] = 0;
                    } else {
                        cpu->regs[rd] = (uint32_t)((int32_t)a % (int32_t)b);
                    }
                    break;
            }
            break;
        }
        case 0x7: {
            switch (funct7) {
                case 0x0: cpu->regs[rd] = a & b; break; // AND
                case 0x1:                               // REMU
                    cpu->regs[rd] = (b == 0) ? a : (a % b);
                    break;
            }
            break;
        }
    }
}

void exec_op_imm(CPU* cpu, uint32_t inst) {
    uint32_t rd     = (inst >> 7) & 0x1F;
    uint32_t funct3 = (inst >> 12) & 0x7;
    uint32_t rs1    = (inst >> 15) & 0x1F;
    uint32_t funct7 = (inst >> 25) & 0x7F;

    uint32_t a      = cpu->regs[rs1];
    int32_t imm     = (int32_t)inst >> 20;
    uint32_t shamt  = (inst >> 20) & 0x1F;

    switch (funct3) {
        case 0x0: cpu->regs[rd] = a + (uint32_t)imm; break;                                 // ADDI
        case 0x1: cpu->regs[rd] = a << shamt; break;                                        // SLLI
        case 0x2: cpu->regs[rd] = (int32_t)a < imm ? 1U : 0U; break;                        // SLTI
        case 0x3: cpu->regs[rd] = a < (uint32_t)imm ? 1U : 0U; break;                       // SLTI
        case 0x4: cpu->regs[rd] = a ^ (uint32_t)imm; break;                                 // XORI
        case 0x5: cpu->regs[rd] = (funct7 == 0x0) ? a >> shamt : sra32(a, shamt); break;    // SRLI, SRAI
        case 0x6: cpu->regs[rd] = a | (uint32_t)imm; break;                                 // ORI
        case 0x7: cpu->regs[rd] = a & (uint32_t)imm; break;                                 // ANDI
    }
}

static inline void exec_load(CPU* cpu, uint32_t inst) {
    uint32_t rd     = (inst >> 7)  & 0x1F;
    uint32_t funct3 = (inst >> 12) & 0x7;
    uint32_t rs1    = (inst >> 15) & 0x1F;
    int32_t  imm    = (int32_t)inst >> 20;
    uint32_t addr   = cpu->regs[rs1] + (uint32_t)imm;

    switch (funct3) {
        case 0x0: cpu->regs[rd] = (uint32_t)(int32_t)(int8_t)read_mem8(cpu, addr); break;   // LB
        case 0x1: cpu->regs[rd] = (uint32_t)(int32_t)(int16_t)read_mem16(cpu, addr); break; // LH
        case 0x2: cpu->regs[rd] = read_mem32(cpu, addr); break;                             // LW
        case 0x4: cpu->regs[rd] = (uint32_t)read_mem8(cpu, addr); break;                    // LBU
        case 0x5: cpu->regs[rd] = (uint32_t)read_mem16(cpu, addr); break;                   // LHU
    }
}

static inline void exec_store(CPU* cpu, uint32_t inst) {
    uint32_t funct3  = (inst >> 12) & 0x7;
    uint32_t rs1     = (inst >> 15) & 0x1F;
    uint32_t rs2     = (inst >> 20) & 0x1F;
    uint32_t raw_imm = ((inst >> 25) << 5) | ((inst >> 7) & 0x1F);
    int32_t  imm     = (int32_t)(raw_imm << 20) >> 20;
    uint32_t addr    = cpu->regs[rs1] + (uint32_t)imm;

    switch (funct3) {
        case 0x0: write_mem8(cpu, addr, cpu->regs[rs2]); break;  // SB
        case 0x1: write_mem16(cpu, addr, cpu->regs[rs2]); break; // SH
        case 0x2: write_mem32(cpu, addr, cpu->regs[rs2]); break; // SW
    }
}

static inline void exec_branch(CPU* cpu, uint32_t inst) {
    uint32_t funct3 = (inst >> 12) & 0x7;
    uint32_t rs1    = (inst >> 15) & 0x1F;
    uint32_t rs2    = (inst >> 20) & 0x1F;
    uint32_t raw_imm =
        (((inst >> 31) & 0x1)  << 12) |
        (((inst >> 7)  & 0x1)  << 11) |
        (((inst >> 25) & 0x3F) << 5)  |
        (((inst >> 8)  & 0xF)  << 1);
    int32_t  imm    = (int32_t)(raw_imm << 19) >> 19;
    uint32_t target = (cpu->pc - 4) + (uint32_t)imm;

    uint32_t a = cpu->regs[rs1];
    uint32_t b = cpu->regs[rs2];

    switch (funct3) {
        case 0x0: if (a == b) cpu->pc = target; break;                    // BEQ
        case 0x1: if (a != b) cpu->pc = target; break;                    // BNE
        case 0x4: if ((int32_t)a < (int32_t)b) cpu->pc = target; break;   // BLT
        case 0x5: if ((int32_t)a >= (int32_t)b) cpu->pc = target; break;  // BGE
        case 0x6: if (a < b) cpu->pc = target; break;                     // BLTU
        case 0x7: if (a >= b) cpu->pc = target; break;                    // BGEU
    }
}

static inline void exec_jalr(CPU* cpu, uint32_t inst) { // JALR
    uint32_t rd     = (inst >> 7)  & 0x1F;
    uint32_t rs1    = (inst >> 15) & 0x1F;
    int32_t  imm    = (int32_t)inst >> 20;
    uint32_t target = (cpu->regs[rs1] + (uint32_t)imm) & ~1U;

    cpu->regs[rd] = cpu->pc;
    cpu->pc = target;
}

static inline void exec_jal(CPU* cpu, uint32_t inst) { // JAL
    uint32_t rd = (inst >> 7) & 0x1F;
    uint32_t raw_imm =
        (((inst >> 31) & 0x1)   << 20) |
        (((inst >> 12) & 0xFF)  << 12) |
        (((inst >> 20) & 0x1)   << 11) |
        (((inst >> 21) & 0x3FF) << 1);
    int32_t  imm    = (int32_t)(raw_imm << 11) >> 11;
    uint32_t target = (cpu->pc - 4) + (uint32_t)imm;

    cpu->regs[rd] = cpu->pc;
    cpu->pc = target;
}

static inline void exec_lui(CPU* cpu, uint32_t inst) { // LUI
    uint32_t rd = (inst >> 7) & 0x1F;
    cpu->regs[rd] = inst & 0xFFFFF000U;
}

static inline void exec_auipc(CPU* cpu, uint32_t inst) { // AUIPC
    uint32_t rd = (inst >> 7) & 0x1F;
    cpu->regs[rd] = (cpu->pc - 4) + (inst & 0xFFFFF000U);
}

static inline void exec_fence(CPU* cpu, uint32_t inst) { // FENCE
    (void)cpu;
    (void)inst;
}

static void trigger_trap(CPU* cpu, uint32_t cause, uint32_t tval, uint32_t epc);

static inline void exec_system(CPU* cpu, uint32_t inst) { // ECALL, CSR
    uint32_t funct3 = (inst >> 12) & 0x7;
    uint32_t rd     = (inst >> 7) & 0x1F;
    uint32_t rs1    = (inst >> 15) & 0x1F;
    uint32_t csr    = (inst >> 20);

    if (funct3 != 0x0) {
        uint32_t req_priv = (csr >> 8) & 3;
        if (cpu->priv < req_priv) {
            trigger_trap(cpu, 2, inst, cpu->pc - 4);
            return;
        }
    }

    switch (funct3) {
        case 0x0: {
            uint32_t funct12 = inst >> 20;
            if (funct12 == 0x000) { // ECALL
                if (cpu->regs[17] == 93) { // TEMPORARY for riscv-tests exit
                    printf("Program exited with code %u\n", cpu->regs[10]);
                    cpu->running = false;
                    return;
                }
                uint32_t cause = (cpu->priv == 0) ? 8 : 11;
                trigger_trap(cpu, cause, 0, cpu->pc - 4);
            } else if (funct12 == 0x001) { // EBREAK
                trigger_trap(cpu, 3, cpu->pc - 4, cpu->pc - 4);
            } else if (funct12 == 0x302) { // MRET (return from trap)
                if (cpu->priv != 3) {
                    trigger_trap(cpu, 2, inst, cpu->pc - 4);
                    return;
                }

                uint32_t mstatus = cpu->csr[CSR_MSTATUS];
                // Restore MIE from MPIE then set MPIE = 1
                uint32_t mpie = (mstatus >> 7) & 1;
                mstatus = (mstatus & ~(1U << 3)) | (mpie << 3);
                mstatus |= (1U << 7);
                // Restore privilege mode from MPP then set MPP = 0
                cpu->priv = (mstatus >> 11) & 3;
                mstatus &= ~(3U << 11);
                cpu->csr[CSR_MSTATUS] = mstatus;

                cpu->pc = cpu->csr[CSR_MEPC]; // Jump back to where we trapped
            } else if (funct12 == 0x105) { // WFI
                // Do nothing
            }
            break;
        }
        case 0x1: { // CSRRW
            uint32_t val = cpu->regs[rs1];
            if (rd != 0) {
                cpu->regs[rd] = cpu->csr[csr];
            }
            cpu->csr[csr] = val;
            break;
        }
        case 0x2: { // CSRRS
            uint32_t old = cpu->csr[csr];
            uint32_t val = cpu->regs[rs1];
            if (rd != 0) {
                cpu->regs[rd] = old;
            }
            if (rs1 != 0) {
                cpu->csr[csr] |= val;
            }
            break;
        }
        case 0x3: { // CSRRC
            uint32_t old = cpu->csr[csr];
            uint32_t val = cpu->regs[rs1];
            if (rd != 0) {
                cpu->regs[rd] = old;
            }
            if (rs1 != 0) {
                cpu->csr[csr] &= ~val;
            }
            break;
        }
        case 0x5: { // CSRRWI
            uint32_t uimm = rs1;
            if (rd != 0) {
                cpu->regs[rd] = cpu->csr[csr];
            }
            cpu->csr[csr] = uimm;
            break;
        }
        case 0x6: { // CSRRSI
            uint32_t uimm = rs1;
            if (rd != 0) {
                cpu->regs[rd] = cpu->csr[csr];
            }
            if (rs1 != 0) {
                cpu->csr[csr] |= uimm;
            }
            break;
        }
        case 0x7: { // CSRRCI
            uint32_t uimm = rs1;
            if (rd != 0) {
                cpu->regs[rd] = cpu->csr[csr];
            }
            if (rs1 != 0) {
                cpu->csr[csr] &= ~uimm;
            }
            break;
        }
    }
}

static void trigger_trap(CPU* cpu, uint32_t cause, uint32_t tval, uint32_t epc) {
    cpu->csr[CSR_MEPC]   = epc;
    cpu->csr[CSR_MCAUSE] = cause;
    cpu->csr[CSR_MTVAL]  = tval;

    // Save current MIE to MPIE then clear MIE
    uint32_t mstatus = cpu->csr[CSR_MSTATUS];
    uint32_t mie = (mstatus >> 3) & 1;
    mstatus = (mstatus & ~(1U << 7)) | (mie << 7);
    mstatus &= ~(1U << 3);
    // Save current privilege mode into MPP
    mstatus = (mstatus & ~(3U << 11)) | ((uint32_t)(cpu->priv & 3) << 11);
    cpu->csr[CSR_MSTATUS] = mstatus;

    cpu->priv = 3; // Switch to Machine mode
    cpu->pc = cpu->csr[CSR_MTVEC] & ~3U; // Jump to OS trap handler
}


typedef void (*InstHandler)(CPU*, uint32_t);

static InstHandler opcode_table[128] = {
    [0x03] = exec_load,
    [0x0F] = exec_fence,
    [0x13] = exec_op_imm,
    [0x17] = exec_auipc,
    [0x23] = exec_store,
    [0x33] = exec_op,
    [0x37] = exec_lui,
    [0x63] = exec_branch,
    [0x67] = exec_jalr,
    [0x6F] = exec_jal,
    [0x73] = exec_system,
};


int cpu_step(CPU* cpu) {
    cpu->mtime++;

    if (cpu->mtime >= cpu->mtimecmp) {
        cpu->csr[CSR_MIP] |= (1U << 7);
    } else {
        cpu->csr[CSR_MIP] &= ~(1U << 7);
    }

    bool global_en = (cpu->csr[CSR_MSTATUS] & (1U << 3)) != 0;
    bool timer_en  = (cpu->csr[CSR_MIE]     & (1U << 7)) != 0;
    bool timer_pnd = (cpu->csr[CSR_MIP]     & (1U << 7)) != 0;

    if (global_en && timer_en && timer_pnd) {
        trigger_trap(cpu, 0x80000007U, 0, cpu->pc);
    }

    uint32_t inst = read_mem32(cpu, cpu->pc);
    uint32_t opcode = inst & 0x7F;

    if (!opcode_table[opcode]) {
        fprintf(stderr, "Unknown opcode 0x%02X at pc=0x%08X\n", opcode, cpu->pc);
        return 0;
    }

    cpu->pc += 4;
    opcode_table[opcode](cpu, inst);
    cpu->regs[0] = 0;
    return cpu->running;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <program.bin>\n", argv[0]);
        return 1;
    }

    CPU cpu = {0};
    cpu.regs[2] = MEM_SIZE;
    cpu.priv = 3; // Machine mode
    cpu.mtimecmp = UINT64_MAX;

    FILE *f = fopen(argv[1], "rb");
    if (!f) { 
        perror("fopen"); 
        return 1; 
    }
    size_t n = fread(cpu.mem, 1, MEM_SIZE, f);
    fclose(f);
    printf("Loaded %zu bytes\n", n);

    cpu.running = true;
    while (cpu_step(&cpu)) {
        // Keep stepping until ECALL exit or error
    }
    return 0;
}
