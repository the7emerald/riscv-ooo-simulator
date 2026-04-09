#pragma once
#include <string>

// ISA opcodes understood by the parser and scheduler.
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

// Functional unit categories used during decode/dispatch.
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

// Debug helper for human-readable traces.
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
 * Unit capability mapping (used conceptually by decode):
 * ADDER: ADD, SUB, ADDI
 * MULTIPLIER: MUL
 * DIVIDER: DIV, REM
 * LOADSTORE: LW, SW
 * BRANCH: BEQ, BNE, BLT, BLE, J
 * LOGIC: SLT, SLTI, AND, OR, XOR, ANDI, ORI, XORI
 */

// Decoded instruction representation.
// dest/src1/src2 store architectural register IDs.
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
    // Architectural capacities.
    int num_regs = 32;
    int rob_size = 64;
    int mem_size = 1024;

    // Execution latencies in cycles.
    int logic_lat = 1;
    int add_lat = 2;
    int mul_lat = 4;
    int div_lat = 5;
    int mem_lat = 4;

    // Reservation station and queue capacities.
    int logic_rs_size = 4;
    int adder_rs_size = 4;
    int mult_rs_size = 2;
    int div_rs_size = 2;
    int br_rs_size = 2;
    int lsq_rs_size = 32;
};

struct ROBEntry
{
    // Program counter of producing instruction.
    // Needed for branch correction and exception reporting.
    int pc;

    // Set when execution/LSQ has produced final value or status.
    bool ready;

    // Result value to commit to ARF (or branch condition value).
    int value;

    // Destination architectural register (-1 for non-register-writing ops).
    int arch_reg_id;

    // Raised by execution/memory on fault.
    bool raiseException;

    // Commit-time metadata used for control-flow correctness.
    OpCode op;
    int imm;
    int predicted_next_pc;

    // Kept for compatibility/debug; head/tail track logical occupancy.
    bool valid;

    ROBEntry(int reg_id, int value, int tag, int pc)
        : pc(pc), ready(false), value(value), arch_reg_id(reg_id), raiseException(false),
          op(OpCode::ADD), imm(0), predicted_next_pc(-1), valid(true) {}
};

struct RSEntry
{
    // Operation and producer tags for operand dependencies.
    OpCode op;
    int rob_op1; // Tag for operand1 producer, -1 if value_op1 is ready.
    int rob_op2;

    // Materialized operand values once ready.
    int value_op1;
    int value_op2;

    // Destination ROB entry and stable RS entry ID.
    int rob_destination;
    int rs_id;

    // Scratch/immediate field used by some operations.
    int A;
    bool ready;
    bool executing;

    RSEntry(int rob_op1, int rob_op2, int value_op1, int value_op2, int rob_destination)
        : rob_op1(rob_op1), rob_op2(rob_op2), value_op1(value_op1), value_op2(value_op2),
          rob_destination(rob_destination), rs_id(-1), A(0), ready(false), executing(false) {}
};

struct LSQEntry {
    // Queue role: true => load, false => store.
    bool isLoad;

    // Base address dependency/value.
    int baseTag;
    int baseValue;

    // Store data dependency (unused for loads).
    int storeValueTag;

    // Effective address state.
    int offset;
    int address;
    bool addressReady;

    // Store data; for loads this holds loaded/forwarded value.
    int value;
    bool valueReady;

    // ROB bookkeeping and timing status.
    int robTag;
    bool issued;
    bool executed;
    int remainingLatency;

    // Forwarding metadata for load-from-older-store behavior.
    bool forwardingUsed;
    int forwardedValue;

    // Memory fault flag.
    bool hasException;

    LSQEntry(bool is_load, int rob_tag)
        : isLoad(is_load),
            baseTag(-1),
            baseValue(0),
            storeValueTag(-1),
            offset(0),
            address(0),
            addressReady(false),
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