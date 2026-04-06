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
    bool valid;
    bool ready;
    int arch_reg_id;
    int value_int;

    ROBEntry() : valid(false), ready(false), arch_reg_id(-1), value_int(0) {}
    ROBEntry(int reg_id, int value) : valid(false), ready(false), arch_reg_id(reg_id), value_int(value) {}
};

struct RSEntry {
    // value, tag, ready ... for both operands
    // other fields as required
    bool valid_op1;
    bool valid_op2;
    int tag_op1;
    int tag_op2;
    int value_op1;
    int value_op2;

    RSEntry() : valid_op1(false), valid_op2(false), tag_op1(-1), tag_op2(-1), value_op1(0), value_op2(0) {}
};