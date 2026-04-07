#pragma once
#include <string>

enum class OpCode { ADD, SUB, ADDI, MUL, DIV, REM, LW, SW, BEQ, BNE, BLT, BLE, J, SLT, SLTI, AND, OR, XOR, ANDI, ORI, XORI };
enum class UnitType { ADDER, MULTIPLIER, DIVIDER, LOADSTORE, BRANCH, LOGIC };
/**
 * ADDER: ADD, SUB, ADDI
 * MULTIPLIER: MUL
 * DIVIDER: DIV, REM
 * LOADSTORE: LW, SW
 * BRANCH: BEQ, BNE, BLT, BLE, J
 * LOGIC: SLT, SLTI, AND, OR, XOR, ANDI, ORI, XORI
 */

 // dest, src1, src2 store numbers from 0-31, the register IDs.
struct Instruction {
    OpCode op;
    int dest;
    int src1;
    int src2;
    int imm;
    int pc;
};

struct ProcessorConfig {
    int num_regs = 32;
    int rob_size = 64;
    int mem_size = 1024;

    int logic_lat = 1;
    int add_lat = 2;
    int mul_lat = 4;
    int div_lat = 5;
    int mem_lat = 4;

    int logic_rs_size = 4;
    int adder_rs_size = 4;
    int mult_rs_size = 2;
    int div_rs_size = 2;
    int br_rs_size = 2;
    int lsq_rs_size = 32;
};

struct ROBEntry {
    // valid bit, ready bit, architectural register ID
    // other fields as required
    int pc;
    bool valid;
    bool ready;
    int arch_reg_id;
    int tag_id;
    int value_int;
    bool raiseException;

    ROBEntry() : valid(false), ready(false), arch_reg_id(-1), value_int(0), tag_id(-1),raiseException(false) {}
    ROBEntry(int reg_id, int value, int tag,int pc) : valid(false), ready(false), arch_reg_id(reg_id), value_int(value), tag_id(tag),raiseException(false), pc(pc) {}
};

struct RSEntry {
    // value, tag, ready ... for both operands
    // other fields as required
    int rob_op1; //qi qj
    int rob_op2;
    int value_op1; //vi vj
    int value_op2;
    int destination; 
    int A;
    bool ready;

    RSEntry() : rob_op1(-1), rob_op2(-1), value_op1(0), value_op2(0), destination(-1), A(0), ready(false) {}
    RSEntry(int rob_op1, int rob_op2, int value_op1, int value_op2, int destination) :
     rob_op1(rob_op1), rob_op2(rob_op2), value_op1(value_op1), value_op2(value_op2), destination(destination), A(0), ready(false) {}
};