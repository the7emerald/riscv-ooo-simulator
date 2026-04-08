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

inline const char *unitTypeToString(UnitType unit)
{
    switch (unit)
    {
    case UnitType::ADDER:
        return "ADDER";
    case UnitType::MULTIPLIER:
        return "MULTIPLIER";
    case UnitType::DIVIDER:
        return "DIVIDER";
    case UnitType::LOADSTORE:
        return "LOADSTORE";
    case UnitType::BRANCH:
        return "BRANCH";
    case UnitType::LOGIC:
        return "LOGIC";
    }
    return "UNKNOWN_UNIT";
}

inline const char *opCodeToString(OpCode op)
{
    switch (op)
    {
    case OpCode::ADD:
        return "ADD";
    case OpCode::SUB:
        return "SUB";
    case OpCode::ADDI:
        return "ADDI";
    case OpCode::MUL:
        return "MUL";
    case OpCode::DIV:
        return "DIV";
    case OpCode::REM:
        return "REM";
    case OpCode::LW:
        return "LW";
    case OpCode::SW:
        return "SW";
    case OpCode::BEQ:
        return "BEQ";
    case OpCode::BNE:
        return "BNE";
    case OpCode::BLT:
        return "BLT";
    case OpCode::BLE:
        return "BLE";
    case OpCode::J:
        return "J";
    case OpCode::SLT:
        return "SLT";
    case OpCode::SLTI:
        return "SLTI";
    case OpCode::AND:
        return "AND";
    case OpCode::OR:
        return "OR";
    case OpCode::XOR:
        return "XOR";
    case OpCode::ANDI:
        return "ANDI";
    case OpCode::ORI:
        return "ORI";
    case OpCode::XORI:
        return "XORI";
    }
    return "UNKNOWN_OPCODE";
}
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
    OpCode op;
    int imm;
    int predicted_next_pc;
    bool valid;

    ROBEntry(int reg_id, int value, int tag, int pc)
        : pc(pc), ready(false), value(value), arch_reg_id(reg_id), raiseException(false),
          op(OpCode::ADD), imm(0), predicted_next_pc(-1), valid(true) {}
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
    int rs_id; // stable per-RS unique id, independent of vector index
    int A; //store the dest address for mem instructions
    bool ready;
    bool executing; // if the instruction is currently executing in the EX unit

    RSEntry(int rob_op1, int rob_op2, int value_op1, int value_op2, int rob_destination)
        : rob_op1(rob_op1), rob_op2(rob_op2), value_op1(value_op1), value_op2(value_op2),
          rob_destination(rob_destination), rs_id(-1), A(0), ready(false), executing(false) {}
};

struct LSQEntry {
    bool isLoad;

    int baseTag;
    int baseValue;
    int storeValueTag;

    int offset;
    int address;
    bool addressReady;

    int value;
    bool valueReady;

    int robTag;
    bool issued;
    bool executed;
    int remainingLatency;
    bool forwardingUsed;
    int forwardedValue;
    bool hasException;

    LSQEntry(bool is_load, int rob_tag)
        : isLoad(is_load),
            baseTag(-1),
            baseValue(0),
            storeValueTag(-1),
            offset(0),
            address(0),
            addressReady(false),
            // value pertains only to stores, def values for load.
            value(0),
            valueReady(is_load),
            robTag(rob_tag),
            issued(false),
            executed(false),
            remainingLatency(0),
            forwardingUsed(false),
            forwardedValue(0),
            hasException(false) {}
};