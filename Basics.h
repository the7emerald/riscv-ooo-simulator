#pragma once
#include <string>

enum class OpCode
{
    ADD,
    SUB,
    ADDI,
    MUL,
    DIV,
    REM,
    LW,
    SW,
    BEQ,
    BNE,
    BLT,
    BLE,
    J,
    SLT,
    SLTI,
    AND,
    OR,
    XOR,
    ANDI,
    ORI,
    XORI
};
enum class UnitType
{
    ADDER,
    MULTIPLIER,
    DIVIDER,
    LOADSTORE,
    BRANCH,
    LOGIC
};
/**
 * ADDER: ADD, SUB, ADDI
 * MULTIPLIER: MUL
 * DIVIDER: DIV, REM
 * LOADSTORE: LW, SW
 * BRANCH: BEQ, BNE, BLT, BLE, J
 * LOGIC: SLT, SLTI, AND, OR, XOR, ANDI, ORI, XORI
 */

// dest, src1, src2 store numbers from 0-31, the register IDs.
struct Instruction
{
    OpCode op;
    int dest;
    int src1;
    int src2;
    int imm;
    int pc;
};

struct ProcessorConfig
{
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

struct ROBEntry
{
    // valid bit, ready bit, architectural register ID
    // other fields as required
    int pc;     // for branch mispredicts and execeptions
    bool ready; // if value available
    int value;  // val to store
    int arch_reg_id;
    bool raiseException; // if to raise exception

    ROBEntry(int reg_id, int value, int tag, int pc) : ready(false), arch_reg_id(reg_id), value(value), raiseException(false), pc(pc) {}
};

struct RSEntry
{
    // value, tag, ready ... for both operands
    // other fields as required
    OpCode op;
    int rob_op1; // qi qj
    int rob_op2;
    int value_op1; // vi vj
    int value_op2;
    int rob_destination; // destination ROB entry
    int A; //store the dest address for mem instructions
    bool ready;
    bool available; // if the entry is occupied or not
    
    RSEntry(int rob_op1, int rob_op2, int value_op1, int value_op2, int rob_destination) : rob_op1(rob_op1), rob_op2(rob_op2), value_op1(value_op1), value_op2(value_op2), rob_destination(rob_destination), A(0), ready(false), available(false) {}
};

struct LSQEntry {
    bool isLoad;

    int address;
    bool addressReady;

    int value;
    bool valueReady;

    int robTag;
    bool executed;

    LSQEntry(bool is_load, int rob_tag)
        : isLoad(is_load),
            address(0),
            addressReady(false),
            // value pertains only to stores, def values for load.
            value(0),
            valueReady(is_load),
            robTag(rob_tag),
            executed(false) {}
};