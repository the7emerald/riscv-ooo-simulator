#pragma once
#include <iostream>
#include <vector>
#include <string>
#include <limits>
#include "Basics.h"
#include "ReservationStation.cpp"

class ExecutionUnit
{
public:
    // per-unit reservation station
    UnitType name;
    int latency;

    bool has_result = false;    // result flag
    bool has_exception = false; // exception flag
    int result_tag = -1;
    int result_value = 0;
    bool has_rs_to_remove = false;
    int rs_index_to_remove = -1;

    ReservationStation rs;

private:
    bool busy = false;
    int cycles_left = 0;
    int active_rs_index = -1;
    RSEntry active_entry = RSEntry(-1, -1, 0, 0, -1);

    bool addWillOverflow(int a, int b)
    {
        long long sum = static_cast<long long>(a) + static_cast<long long>(b);
        return sum > std::numeric_limits<int>::max() || sum < std::numeric_limits<int>::min();
    }

    bool subWillOverflow(int a, int b)
    {
        long long diff = static_cast<long long>(a) - static_cast<long long>(b);
        return diff > std::numeric_limits<int>::max() || diff < std::numeric_limits<int>::min();
    }

    bool mulWillOverflow(int a, int b)
    {
        long long prod = static_cast<long long>(a) * static_cast<long long>(b);
        return prod > std::numeric_limits<int>::max() || prod < std::numeric_limits<int>::min();
    }

    bool divWillOverflow(int a, int b)
    {
        if (b == 0)
            return false;
        long long q = static_cast<long long>(a) / static_cast<long long>(b);
        return q > std::numeric_limits<int>::max() || q < std::numeric_limits<int>::min();
    }

    bool remWillOverflow(int a, int b)
    {
        if (b == 0)
            return false;
        long long r = static_cast<long long>(a) % static_cast<long long>(b);
        return r > std::numeric_limits<int>::max() || r < std::numeric_limits<int>::min();
    }

public:
    ExecutionUnit(UnitType t, int lat, int rs_size) : name(t), latency(lat), rs(rs_size) {}

    void capture(int tag, int val)
    {
        rs.respondToBroadcast(tag, val);
    };

    void executeCycle()
    {
        has_result = false;
        has_exception = false;
        has_rs_to_remove = false;
        rs_index_to_remove = -1;
        // Issue the oldest ready entry from this unit's RS.
        if (!busy)
        {
            auto ready_info = rs.getReadyEntryWithIndex();
            RSEntry *ready = ready_info.second;
            if (ready != nullptr)
            {
                cout << unitTypeToString(name) << " executing instruction with ROB destination: " << ready->rob_destination << " and operands: " << ready->value_op1 << ", " << ready->value_op2 << "\n";
                active_rs_index = ready_info.first;
                active_entry = *ready;
                ready->ready = false;
                cycles_left = latency;
                busy = true;
            }
        }
        // Progress one cycle for currently executing instruction.
        if (busy)
        {
            cout << unitTypeToString(name) << " executing with " << cycles_left << " cycles left\n";
            cycles_left--;
            if (cycles_left == 0)
            {
                int a = active_entry.value_op1;
                int b = active_entry.value_op2;
                int out = 0;

                switch (name)
                {
                case UnitType::ADDER:
                    if (active_entry.op == OpCode::ADD || active_entry.op == OpCode::ADDI)
                    {
                        if (addWillOverflow(a, b))
                            has_exception = true;
                        else
                            out = a + b;
                        cout << unitTypeToString(name) << " result: " << out << endl;
                    }
                    else if (active_entry.op == OpCode::SUB)
                    {
                        if (subWillOverflow(a, b))
                            has_exception = true;
                        else
                            out = a - b;
                        cout << unitTypeToString(name) << " result: " << out << endl;
                    }
                    else if (active_entry.op == OpCode::SLT || active_entry.op == OpCode::SLTI)
                    {
                        out = (a < b) ? 1 : 0;
                        cout << unitTypeToString(name) << " result: " << out << endl;
                    }
                    break;

                case UnitType::MULTIPLIER:
                    if (active_entry.op == OpCode::MUL)
                    {
                        if (mulWillOverflow(a, b))
                            has_exception = true;
                        else
                            out = a * b;
                    }
                    break;

                case UnitType::DIVIDER:
                    if (b == 0)
                    {
                        has_exception = true;
                    }
                    else if (active_entry.op == OpCode::DIV)
                    {
                        if (divWillOverflow(a, b))
                            has_exception = true;
                        else
                            out = a / b;
                    }
                    else if (active_entry.op == OpCode::REM)
                    {
                        if (remWillOverflow(a, b))
                            has_exception = true;
                        else
                            out = a % b;
                    }
                    break;

                case UnitType::LOGIC:
                    if (active_entry.op == OpCode::AND || active_entry.op == OpCode::ANDI)
                        out = a & b;
                    else if (active_entry.op == OpCode::OR || active_entry.op == OpCode::ORI)
                        out = a | b;
                    else if (active_entry.op == OpCode::XOR || active_entry.op == OpCode::XORI)
                        out = a ^ b;
                    break;

                case UnitType::BRANCH:
                    if (active_entry.op == OpCode::BEQ)
                        out = (a == b) ? 1 : 0;
                    else if (active_entry.op == OpCode::BNE)
                        out = (a != b) ? 1 : 0;
                    else if (active_entry.op == OpCode::BLT)
                        out = (a < b) ? 1 : 0;
                    else if (active_entry.op == OpCode::BLE)
                        out = (a <= b) ? 1 : 0;
                    break;

                case UnitType::LOADSTORE:
                    // LSQ handles memory semantics separately.
                    out = active_entry.A;
                    break;
                }

                result_tag = active_entry.rob_destination;
                result_value = out;
                has_result = true;
                has_rs_to_remove = true;
                rs_index_to_remove = active_rs_index;
                active_rs_index = -1;
                busy = false;
            }
        }
    };
};