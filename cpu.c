#include "cpu_common.h"

/* 每个阶段通过 CPU 结构体中的暂存值传递数据。 */

void fetch(CPU *cpu)
{
    uint64_t byte0 = read_mem(cpu, cpu->pc, 1);
    if (cpu->stat != AOK) return;
    cpu->icode = (int)(byte0 >> 4);
    cpu->ifun = (int)(byte0 & 15);

    if (cpu->icode > I_POPQ) {
        cpu->stat = INS;
        return;
    }
    if (cpu->icode == I_HALT) {
        cpu->stat = HLT;
        return;
    }

    int need_reg = (cpu->icode == I_RRMOVQ || cpu->icode == I_IRMOVQ ||
                    cpu->icode == I_RMMOVQ || cpu->icode == I_MRMOVQ ||
                    cpu->icode == I_ALU || cpu->icode == I_PUSHQ ||
                    cpu->icode == I_POPQ);
    int need_valC = (cpu->icode == I_IRMOVQ || cpu->icode == I_RMMOVQ ||
                     cpu->icode == I_MRMOVQ || cpu->icode == I_JMP ||
                     cpu->icode == I_CALL);

    uint64_t addr = cpu->pc + 1;
    if (need_reg) {
        uint64_t reg_byte = read_mem(cpu, addr, 1);
        if (cpu->stat != AOK) return;
        addr += 1;
        cpu->rA = (int)(reg_byte >> 4);
        cpu->rB = (int)(reg_byte & 15);
    }
    if (need_valC) {
        cpu->valC = read_mem(cpu, addr, 8);
        if (cpu->stat != AOK) return;
        addr += 8;
    }
    cpu->valP = addr;
}

void decode(CPU *cpu)
{
    int srcA = RNONE, srcB = RNONE;

    switch (cpu->icode) {
    case I_RRMOVQ:
        srcA = cpu->rA;
        break;
    case I_RMMOVQ:
        srcA = cpu->rA;
        srcB = cpu->rB;
        break;
    case I_MRMOVQ:
        srcB = cpu->rB;
        break;
    case I_ALU:
        srcA = cpu->rA;
        srcB = cpu->rB;
        break;
    case I_CALL:
        srcB = RSP;
        break;
    case I_RET:
        srcA = RSP;
        srcB = RSP;
        break;
    case I_PUSHQ:
        srcA = cpu->rA;
        srcB = RSP;
        break;
    case I_POPQ:
        srcA = RSP;
        srcB = RSP;
        break;
    default:
        break;
    }

    cpu->valA = (srcA == RNONE) ? 0 : cpu->reg[srcA];
    cpu->valB = (srcB == RNONE) ? 0 : cpu->reg[srcB];
}

void execute(CPU *cpu)
{
    cpu->valE = 0;
    cpu->cnd = 0;

    uint64_t aluA = 0, aluB = 0;
    switch (cpu->icode) {
    case I_RRMOVQ:
        aluA = cpu->valA;
        aluB = 0;
        break;
    case I_IRMOVQ:
        aluA = cpu->valC;
        aluB = 0;
        break;
    case I_RMMOVQ:
    case I_MRMOVQ:
        aluA = cpu->valC;
        aluB = cpu->valB;
        break;
    case I_ALU:
        aluA = cpu->valA;
        aluB = cpu->valB;
        break;
    case I_CALL:
    case I_PUSHQ:
        aluA = (uint64_t)0 - 8;
        aluB = cpu->valB;
        break;
    case I_RET:
    case I_POPQ:
        aluA = 8;
        aluB = cpu->valB;
        break;
    default:
        break;
    }

    if (cpu->icode == I_ALU) {
        switch (cpu->ifun) {
        case 0:
            cpu->valE = aluB + aluA;   /* addq */
            break;
        case 1:
            cpu->valE = aluB - aluA;   /* subq */
            break;
        case 2:
            cpu->valE = aluB & aluA;   /* andq */
            break;
        default:
            cpu->valE = aluB ^ aluA;   /* xorq */
            break;
        }

        int64_t signed_a = (int64_t)aluA;
        int64_t signed_b = (int64_t)aluB;
        int64_t signed_r = (int64_t)cpu->valE;

        cpu->zf = (cpu->valE == 0);
        cpu->sf = (int)((cpu->valE >> 63) & 1);
        if (cpu->ifun == 0) {          /* addq 溢出 */
            cpu->of = ((signed_a < 0) == (signed_b < 0)) &&
                      ((signed_r < 0) != (signed_b < 0));
        } else if (cpu->ifun == 1) {   /* subq 溢出 */
            cpu->of = ((signed_a < 0) != (signed_b < 0)) &&
                      ((signed_r < 0) != (signed_b < 0));
        } else {                       /* andq / xorq 不溢出 */
            cpu->of = 0;
        }
    } else {
        cpu->valE = aluB + aluA;
    }

    if (cpu->icode == I_RRMOVQ || cpu->icode == I_JMP)
        cpu->cnd = check_cond(cpu, cpu->ifun);
}

void memory_stage(CPU *cpu)
{
    cpu->valM = 0;

    switch (cpu->icode) {
    case I_RMMOVQ:
        write_mem(cpu, cpu->valE, 8, cpu->valA);
        break;
    case I_PUSHQ:
        write_mem(cpu, cpu->valE, 8, cpu->valA);
        break;
    case I_CALL:
        write_mem(cpu, cpu->valE, 8, cpu->valP);
        break;
    case I_MRMOVQ:
        cpu->valM = read_mem(cpu, cpu->valE, 8);
        break;
    case I_POPQ:
        cpu->valM = read_mem(cpu, cpu->valA, 8);
        break;
    case I_RET:
        cpu->valM = read_mem(cpu, cpu->valA, 8);
        break;
    default:
        break;
    }
}

void write_back(CPU *cpu)
{
    int dstE = RNONE, dstM = RNONE;

    switch (cpu->icode) {
    case I_RRMOVQ:
    case I_IRMOVQ:
    case I_ALU:
        dstE = cpu->rB;
        break;
    case I_CALL:
    case I_RET:
    case I_PUSHQ:
    case I_POPQ:
        dstE = RSP;
        break;
    default:
        break;
    }

    if (cpu->icode == I_MRMOVQ)
        dstM = cpu->rA;
    else if (cpu->icode == I_POPQ)
        dstM = cpu->rA;

    /* cmov 条件不成立则跳过，不写 dstE */
    if (dstE != RNONE &&
        !(cpu->icode == I_RRMOVQ && !cpu->cnd))
        cpu->reg[dstE] = cpu->valE;

    /* 后写 dstM，保证 popq %rsp 时 valM 覆盖 valE */
    if (dstM != RNONE)
        cpu->reg[dstM] = cpu->valM;
}

void update_pc(CPU *cpu)
{
    switch (cpu->icode) {
    case I_CALL:
        cpu->pc = cpu->valC;
        break;
    case I_JMP:
        cpu->pc = cpu->cnd ? cpu->valC : cpu->valP;
        break;
    case I_RET:
        cpu->pc = cpu->valM;
        break;
    default:
        cpu->pc = cpu->valP;
        break;
    }
}
