#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#define MEM_SIZE (1024 * 1024) // 1 MB RAM

typedef struct {
    bool running;
    uint32_t regs[32];
    uint32_t pc;
    uint8_t mem[MEM_SIZE];
} CPU;

static uint32_t read_mem32(CPU* cpu, uint32_t addr) {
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
    if (addr >= MEM_SIZE) {
        fprintf(stderr, "Memory read OOB: 0x%08X\n", addr);
        exit(1);
    }
    return cpu->mem[addr];
}

static void write_mem32(CPU* cpu, uint32_t addr, uint32_t val) {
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

static inline void exec_system(CPU* cpu, uint32_t inst) { // ECALL
    if (inst != 0x00000073) {
        return;
    }
    
    uint32_t syscall = cpu->regs[17];
    switch (syscall) {
        case 64: { // write(fd, buf, count)
            uint32_t fd  = cpu->regs[10]; // a0
            uint32_t buf = cpu->regs[11]; // a1
            uint32_t len = cpu->regs[12]; // a2

            if (buf > MEM_SIZE || len > MEM_SIZE - buf) {
                fprintf(stderr, "write syscall OOB: buf=0x%08X len=%u\n", buf, len);
                cpu->running = false;
                return;
            }

            if (fd == 1) {
                size_t written = fwrite(&cpu->mem[buf], 1, len, stdout);
                fflush(stdout);
                cpu->regs[10] = (uint32_t)written;
            } else if (fd == 2) {
                size_t written = fwrite(&cpu->mem[buf], 1, len, stderr);
                cpu->regs[10] = (uint32_t)written;
            } else {
                cpu->regs[10] = (uint32_t)-1;
            }
            break;
        }
        case 93: { // exit(code)
            printf("Program exited with code %u\n", cpu->regs[10]);
            cpu->running = false;
            break;
        }
        default:
            fprintf(stderr, "Unhandled syscall: %u\n", syscall);
            cpu->running = false;
            break;
    }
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
