#include "cpu_common.h"

/* 每个阶段通过 CPU 结构体中的暂存值传递数据。请补全以下六个阶段。 */
void fetch(CPU *cpu)
{
    uint64_t byte0 = read_mem(cpu, cpu->pc, 1);
    if (cpu->stat != AOK) return;
    cpu->icode = (int)(byte0 >> 4);
    cpu->ifun = (int)(byte0 & 15);

    /* TODO: 校验指令和寄存器编码，处理 halt，读取寄存器字节和立即数，计算 valP。
       完成实现后删除下面的占位状态。 */
    uint64_t pc = cpu->pc;

    //越界
    if(pc >= MEM_SIZE){
        cpu->stat = ADR;
        return;
    }
    //指令合法
    switch(cpu->icode){
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 10:
        case 11: break;

        default:
            cpu->stat = INS;
            cpu->valP = pc + 1;
            return;
    }
    pc++;

    //读寄存器
    cpu->rA = 0xf;
    cpu->rB = 0xf;
    int need_reg = (cpu->icode == 2 || 
                    cpu->icode == 3 ||
                    cpu->icode == 4 ||
                    cpu->icode == 5 ||
                    cpu->icode == 6 ||
                    cpu->icode == 10||
                    cpu->icode == 11);
    if(need_reg){
        uint64_t byte1 = read_mem(cpu, pc, 1);
        if (cpu->stat != AOK) return;
        cpu->rA = (int)((byte1 >> 4) & 0xf);
        cpu->rB = (int)(byte1 & 0xf);
        pc++;
    }
    
    //读立即数
    int need_imm = (cpu->icode == 3 ||
                    cpu->icode == 4 ||
                    cpu->icode == 5 ||
                    cpu->icode == 7 ||
                    cpu->icode == 8);
    if(need_imm){
        cpu->valC = read_mem(cpu, pc, 8);
        if (cpu->stat != AOK) return;
        pc += 8;
    }else{
        cpu->valC = 0;
    }
    cpu->valP = pc;

}

void decode(CPU *cpu)
{
    /* TODO: 根据指令选择源寄存器，将读取的值写入 valA 和 valB。
       栈操作隐式使用 RSP，RNONE 对应的值为 0。 */

    int srcA, srcB;

    switch(cpu->icode){
        case 2: 
        case 4:
        case 6:
        case 10:  //RRMOV,RMMOV,ALU,PUSH
            srcA = cpu->rA;
            break;

        case 9:
        case 11:
            srcA = 4;
            break; //POP,RET

        default:
            srcA = 0xf; 
            break;       
    }
    
    switch(cpu->icode){
        case 2:
        case 4:
        case 5:
        case 6:
            srcB = cpu->rB;//RRMOV,RMMOV,MRMOV,ALU
            break;

        case 8:
        case 9:
        case 10:
        case 11:
            srcB = 4;
            break;

        default:
            srcB = 0xf;
            break;
    }
    cpu->valA = (srcA == 0xf) ? 0 : cpu->reg[srcA];
    cpu->valB = (srcB == 0xf) ? 0 : cpu->reg[srcB];
}

void execute(CPU *cpu)
{
    /* TODO: 选择 ALU 操作数并计算 valE。OPq 更新 ZF、SF、OF。
       条件传送和跳转使用 check_cond 计算 cnd。使用无符号运算实现 64 位回绕。 */
    switch(cpu->icode){
        case 0:
            cpu->stat = HLT;
            break;

        case 2:
            if(cpu->ifun > 6){
                cpu->stat = INS;
                return;
            }
            cpu->valE = 0 + cpu->valA;
            cpu->cnd = check_cond(cpu, cpu->ifun);
            break;

        case 3:
            cpu->valE = 0 + cpu->valC;
            cpu->cnd = 1;
            break;

        case 4:
        case 5:
            cpu->valE = cpu->valB + cpu->valC;
            break;

        case 6:
            switch(cpu->ifun){
                case 0: cpu->valE = cpu->valB + cpu->valA; break;
                case 1: cpu->valE = cpu->valB - cpu->valA; break;
                case 2: cpu->valE = cpu->valB & cpu->valA; break;
                case 3: cpu->valE = cpu->valB ^ cpu->valA; break;
                default:
                    cpu->stat = INS;
                    return;
            }

            uint64_t a = cpu->valA, b = cpu->valB, e = cpu->valE;
            cpu->zf = (e == 0);
            cpu->sf = (int)((e >> 63) & 1);
            if(cpu->ifun == 0){
                cpu->of = (int)(((a ^ e) & (b ^ e)) >> 63 & 1);//同号相加得异号
            }else if(cpu->ifun == 1){
                cpu->of = (int)(((a ^ b) & (b ^ e)) >> 63 & 1);//异号相减得异号
            }else{
                cpu->of = 0;
            }
            cpu->cnd = 1;
            break;

        case 7:
            if(cpu->ifun > 6){
                cpu->stat = INS;
                return;
            }
            cpu->cnd = check_cond(cpu, cpu->ifun);
            break;

        case 8:
        case 10:  //CALL PUSH
            cpu->valE = cpu->valB - 8;
            cpu->cnd = 1;
            break;

        case 9:
        case 11:
            cpu->valE = cpu->valB + 8;
            cpu->cnd = 1;
            break;            
            
        default:
            cpu->valE = 0;
            break;
    }
}

void memory_stage(CPU *cpu)
{
    /* TODO: 根据指令访问内存。pushq 写入 valA，call 写入 valP。
       读取操作将结果写入 valM，使用 read_mem 和 write_mem 检查地址。 */
    if(cpu->stat != AOK) return;

    switch (cpu->icode){
        case 4:
        case 10: //RMMOV,PUSH
            if(cpu->valE > MEM_SIZE - 8){
                cpu->stat = ADR;
                break;
            }
            write_mem(cpu, cpu->valE, 8, cpu->valA);
            break;

        case 5:
            if(cpu->valE > MEM_SIZE - 8){
                cpu->stat = ADR;
                break;
            }
            cpu->valM = read_mem(cpu, cpu->valE, 8);
            break;

        case 8:
            if(cpu->valE > MEM_SIZE - 8){
                cpu->stat = ADR;
                break;
            }
            write_mem(cpu, cpu->valE, 8, cpu->valP);
            break;

        case 9:
        case 11:
            if(cpu->valA > MEM_SIZE - 8){
                cpu->stat = ADR;
                break;
            }
            cpu->valM = read_mem(cpu, cpu->valA, 8);
            break;

        default:
            cpu->valM = 0;
            break;
    }

}

void write_back(CPU *cpu)
{
    /* TODO: 选择 dstE、dstM 并写入寄存器。
       若两者均为 RSP，valM 应覆盖 valE。 */
    if(cpu->stat == INS) return;

    switch(cpu->icode){
        case 2:
        case 3:
        case 6:
            if(cpu->cnd && cpu->rB != 0xf){
                cpu->reg[cpu->rB] = cpu->valE;
            }
            break;

        case 5:
            if(cpu->rA != 0xf){
                cpu->reg[cpu->rA] = cpu->valM;
            }
            break;

        case 8:
        case 9:
        case 10:
            cpu->reg[4] = cpu->valE;
            break;

        case 11: //pop
            cpu->reg[4] = cpu->valE; //新rsp
            if(cpu->rA != 0xf){
                cpu->reg[cpu->rA] = cpu->valM;
            }
            break;

        default:
            break;
    }
}

void update_pc(CPU *cpu)
{
    /* TODO: 按 call、条件跳转、ret 或顺序执行选择下一条指令的地址。 */
    if(cpu->stat != AOK) return;

    switch (cpu->icode){
        case 7:
            cpu->pc = cpu->cnd ? cpu->valC : cpu->valP;
            break;

        case 8:
            cpu->pc = cpu->valC;
            break;

        case 9:
            cpu->pc = cpu->valM;
            break;

        default:
            cpu->pc = cpu->valP;
            break;
    }


}
