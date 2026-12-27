#include "cpu_common.h"

/* 直接包含公共实现以复用 static 的 load_program；将其中的 main 改名避免冲突。 */
#define main cpu_common_dummy_main
#include "cpu_common.c"
#undef main

int main(void)
{
    static const char *names[] = {
        "rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi",
        "r8", "r9", "r10", "r11", "r12", "r13", "r14"
    };
    static const char *stat_names[] = {
        0, "AOK 正常", "HLT 停机", "ADR 地址异常", "INS 非法指令"
    };

    CPU cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.stat = AOK;
    cpu.zf = 1;
    cpu.icode = I_NOP;
    cpu.rA = RNONE;
    cpu.rB = RNONE;

    if (load_program(&cpu, stdin) != 0) return 1;

    int cycles = 0;
    while (cpu.stat == AOK) {
        fetch(&cpu);
        if (cpu.stat == AOK) {
            decode(&cpu);
            execute(&cpu);
            memory_stage(&cpu);
            write_back(&cpu);
            if (cpu.stat == AOK) update_pc(&cpu);
        }
        cycles++;
    }

    printf("一共执行了 %d 个时钟周期\n", cycles);
    printf("最终 STAT = %d -> %s\n", cpu.stat,
           (cpu.stat >= 1 && cpu.stat <= 4) ? stat_names[cpu.stat] : "未知");
    printf("最终非零寄存器:\n");
    for (int i = 0; i < 15; i++) {
        if (cpu.reg[i] != 0)
            printf("    %s = %llu\n", names[i],
                   (unsigned long long)cpu.reg[i]);
    }
    return 0;
}
