#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MEM_SIZE (1024 * 1024) // 1 MB RAM

typedef struct {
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


int cpu_step(CPU* cpu) {
    // FETCH
    uint32_t inst = read_mem32(cpu, cpu->pc);
    uint32_t next_pc = cpu->pc + 4;

    // DECODE
    uint32_t opcode = inst & 0x7F;
    uint32_t rd = (inst >> 7) & 0x1F;
    uint32_t funct3 = (inst >> 12) & 0x7;
    uint32_t rs1 = (inst >> 15) & 0x1F;
    uint32_t rs2 = (inst >> 20) & 0x1F;
    uint32_t funct7 = (inst >> 25) & 0x7F;

    switch (opcode) {
        case 0x33: {
            switch (funct3) {
                case 0x0: {
                    if (funct7 == 0x0) {
                        cpu->regs[rd] = cpu->regs[rs1] + cpu->regs[rs2];
                        break;
                    } else {
                        cpu->regs[rd] = cpu->regs[rs1] - cpu->regs[rs2];
                        break;
                    }
                }
                case 0x7: {
                    cpu->regs[rd] = cpu->regs[rs1] & cpu->regs[rs2];
                    break;
                }
                case 0x6: {
                    cpu->regs[rd] = cpu->regs[rs1] | cpu->regs[rs2];
                    break;
                }
                case 0x4: {
                    cpu->regs[rd] = cpu->regs[rs1] ^ cpu->regs[rs2];
                    break;
                }
                case 0x1: {
                    cpu->regs[rd] = cpu->regs[rs1] << (cpu->regs[rs2] & 0x1F);
                    break;
                }
                case 0x5: {
                    if (funct7 == 0x0) {
                        cpu->regs[rd] = cpu->regs[rs1] >> (cpu->regs[rs2] & 0x1F);
                        break;
                    } else {
                        uint32_t val = cpu->regs[rs1];
                        uint32_t shamt = cpu->regs[rs2] & 0x1F;

                        uint32_t res = val >> shamt;

                        if (shamt > 0 && (val & 0x80000000U)) {
                            res |= ~(0xFFFFFFFFU >> shamt);
                        }

                        cpu->regs[rd] = res;
                        break;
                    }
                }
                case 0x2: {
                    cpu->regs[rd] = (int32_t)cpu->regs[rs1] < (int32_t)cpu->regs[rs2] ? 1U : 0U;
                    break;
                }
                case 0x3: {
                    cpu->regs[rd] = cpu->regs[rs1] < cpu->regs[rs2] ? 1U : 0U;
                    break;
                }
            }

            break;
        }
        case 0x13: {
            int32_t imm = (int32_t)inst >> 20;
            uint32_t shamt = (inst >> 20) & 0x1F;

            switch (funct3) {
                case 0x0: {
                    cpu->regs[rd] = cpu->regs[rs1] + (uint32_t)imm;
                    break;
                }
                case 0x7: {
                    cpu->regs[rd] = cpu->regs[rs1] & (uint32_t)imm;
                    break;
                }
                case 0x6: {
                    cpu->regs[rd] = cpu->regs[rs1] | (uint32_t)imm;
                    break;
                }
                case 0x4: {
                    cpu->regs[rd] = cpu->regs[rs1] ^ (uint32_t)imm;
                    break;
                }
                case 0x1: {
                    cpu->regs[rd] = cpu->regs[rs1] << shamt;
                    break;
                }
                case 0x5: {
                    if (funct7 == 0x0) {
                        cpu->regs[rd] = cpu->regs[rs1] >> shamt;
                    } else {
                        uint32_t val = cpu->regs[rs1];
                        uint32_t res = val >> shamt;

                        if (shamt > 0 && (val & 0x80000000U)) {
                            res |= ~(0xFFFFFFFFU >> shamt);
                        }
                        cpu->regs[rd] = res;
                    }
                    break;
                }
                case 0x2: {
                    cpu->regs[rd] = (int32_t)cpu->regs[rs1] < imm ? 1U : 0U;
                    break;
                }
                case 0x3: {
                    cpu->regs[rd] = cpu->regs[rs1] < (uint32_t)imm ? 1U : 0U;
                    break;
                }
            }
            break;
        }
        case 0x3: {
            int32_t imm = (int32_t)inst >> 20;

            switch (funct3) {
                case 0x0: {
                    uint32_t addr = cpu->regs[rs1] + (uint32_t)imm;
                    cpu->regs[rd] = (uint32_t)(int32_t)(int8_t)read_mem8(cpu, addr);
                    break;
                }
                case 0x4: {
                    uint32_t addr = cpu->regs[rs1] + (uint32_t)imm;
                    cpu->regs[rd] = (uint32_t)read_mem8(cpu, addr);
                    break;
                }
                case 0x1: {
                    uint32_t addr = cpu->regs[rs1] + (uint32_t)imm;
                    cpu->regs[rd] = (uint32_t)(int32_t)(int16_t)read_mem16(cpu, addr);
                    break;
                }
                case 0x5: {
                    uint32_t addr = cpu->regs[rs1] + (uint32_t)imm;
                    cpu->regs[rd] = (uint32_t)read_mem16(cpu, addr);
                    break;
                }
                case 0x2: {
                    uint32_t addr = cpu->regs[rs1] + (uint32_t)imm;
                    cpu->regs[rd] = read_mem32(cpu, addr);
                    break;
                }
            }

            break;
        }
        case 0x23: {
            uint32_t raw_imm = ((inst >> 25) << 5) | ((inst >> 7) & 0x1F);
            int32_t imm = (int32_t)(raw_imm << 20) >> 20;

            switch (funct3) {
                case 0x0: {
                    uint32_t addr = cpu->regs[rs1] + (uint32_t)imm;
                    write_mem8(cpu, addr, cpu->regs[rs2]);
                    break;
                }
                case 0x1: {
                    uint32_t addr = cpu->regs[rs1] + (uint32_t)imm;
                    write_mem16(cpu, addr, cpu->regs[rs2]);
                    break;
                }
                case 0x2: {
                    uint32_t addr = cpu->regs[rs1] + (uint32_t)imm;
                    write_mem32(cpu, addr, cpu->regs[rs2]);
                    break;
                }
            }

            break;
        }
        case 0x73: {
            if (cpu->regs[17] == 93) {
                printf("Program exited with code %u\n", cpu->regs[10]);
                return 0;
            }
            break;
        }
        case 0x63: {
            uint32_t raw_imm = 
                (((inst >> 31) & 0x1)  << 12) |
                (((inst >> 7)  & 0x1)  << 11) |
                (((inst >> 25) & 0x3F) << 5)  |
                (((inst >> 8)  & 0xF)  << 1);
            int32_t imm = (int32_t)(raw_imm << 19) >> 19;
            uint32_t target = (cpu->pc) + (uint32_t)imm;

            switch (funct3) {
                case 0x0: if (cpu->regs[rs1] == cpu->regs[rs2]) next_pc = target; break;
                case 0x1: if (cpu->regs[rs1] != cpu->regs[rs2]) next_pc = target; break;
                case 0x4: if ((int32_t)cpu->regs[rs1] < (int32_t)cpu->regs[rs2]) next_pc = target; break;
                case 0x5: if ((int32_t)cpu->regs[rs1] >= (int32_t)cpu->regs[rs2]) next_pc = target; break;
                case 0x6: if (cpu->regs[rs1] < cpu->regs[rs2]) next_pc = target; break;
                case 0x7: if (cpu->regs[rs1] >= cpu->regs[rs2]) next_pc = target; break;
            }

            break;
        }
        case 0x67: {
            int32_t imm = (int32_t)inst >> 20;
            uint32_t target = (cpu->regs[rs1] + (uint32_t)imm) & ~1U;

            cpu->regs[rd] = cpu->pc + 4;
            next_pc = target;
            break;
        }
        case 0x6F: {
            uint32_t raw_imm =
                (((inst >> 31) & 0x1)   << 20) |
                (((inst >> 12) & 0xFF)  << 12) |
                (((inst >> 20) & 0x1)   << 11) |
                (((inst >> 21) & 0x3FF) << 1);
            int32_t imm = (int32_t)(raw_imm << 11) >> 11;
            uint32_t target = (cpu->pc) + (uint32_t)imm;

            cpu->regs[rd] = cpu->pc + 4;
            next_pc = target;
            break;
        }
        case 0x37: {
            cpu->regs[rd] = inst & 0xFFFFF000U;
            break;
        }
        case 0x17: {
            cpu->regs[rd] = cpu->pc + (inst & 0xFFFFF000U);
            break;
        }
        case 0x0F: {
            break;
        }
        default:
            fprintf(stderr, "Unknown opcode 0x%02X at pc=0x%08X\n", opcode, cpu->pc);
            return 0;
    }

    // EXECUTE
    cpu->regs[0] = 0;
    cpu->pc = next_pc;
    return 1;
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

    while (cpu_step(&cpu)) {
        // Keep stepping until ECALL exit or error
    }
    return 0;
}