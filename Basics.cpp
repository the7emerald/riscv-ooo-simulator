#include "Basics.h"

const char *unitTypeToString(UnitType unit)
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

const char *opCodeToString(OpCode op)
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
