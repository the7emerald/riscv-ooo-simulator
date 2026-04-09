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
    // Functional-unit identity and fixed execution latency.
    UnitType name;
    int latency;

    // One-cycle result interface toward CDB.
    bool has_result = false;    // result flag
    bool has_exception = false; // exception flag
    int result_tag = -1;
    int result_value = 0;

    // Deferred removal request for RS entry that just finished.
    bool has_rs_to_remove = false;
    int rs_id_to_remove = -1;

    // Reservation station feeding this unit.
    ReservationStation rs;

private:
    // Internal latency pipeline.
    // Pair = <rs_id, entry>. Dummy entries use rs_id = -1.
    std::queue<pair<int, RSEntry>> active_entry;

    // Overflow helpers: compute in wider type and check int32 bounds.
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
    ExecutionUnit(UnitType t, int lat, int rs_size) : name(t), latency(lat), rs(rs_size)
    {
        // Prime latency pipeline with bubbles.
        for (int i = 0; i < latency - 1; i++)
            active_entry.push(std::make_pair(-1, RSEntry(-1, -1, 0, 0, -1)));
    }

    void capture(int tag, int val)
    {
        // Forward CDB result to waiting RS entries.
        rs.respondToBroadcast(tag, val);
    };

    void flush()
    {
        // Remove all speculative state and refill latency bubbles.
        rs.flush();
        has_result = false;
        has_exception = false;
        result_tag = -1;
        result_value = 0;
        has_rs_to_remove = false;
        rs_id_to_remove = -1;
        while (!active_entry.empty())
        {
            active_entry.pop();
        }
        for (int i = 0; i < latency - 1; i++)
        {
            active_entry.push(std::make_pair(-1, RSEntry(-1, -1, 0, 0, -1)));
        }
    }

    void executeCycle()
    {
        // Diagnostic printout of currently occupied pipeline stages.
        std::queue<pair<int, RSEntry>> temp_queue;
        while (!active_entry.empty())
        {
            auto entry = active_entry.front();
            active_entry.pop();
            if (entry.first != -1)
            {
                cout << unitTypeToString(name) << " currently executing entry with ROB destination: " << entry.second.rob_destination << " and operands: " << entry.second.value_op1 << ", " << entry.second.value_op2 << "\n";
            }
            temp_queue.push(entry);
        }
        active_entry = temp_queue; // restore the original queue after printing

        // Reset one-cycle output signals.
        has_result = false;
        has_exception = false;
        has_rs_to_remove = false;
        rs_id_to_remove = -1;

        // Issue the oldest ready entry from this unit's RS.
        auto ready_info = rs.getReadyEntryWithIndex();
        RSEntry *ready = ready_info.second;
        if (ready != nullptr)
        {
            cout << unitTypeToString(name) << " started executing instruction with ROB destination: " << ready->rob_destination << " and operands: " << ready->value_op1 << ", " << ready->value_op2 << "\n";
            ready->executing = true;
            active_entry.emplace(ready_info.first, *ready);
        }
        else
        {
            // Keep timing model consistent by advancing a bubble.
            active_entry.emplace(-1, RSEntry(-1, -1, 0, 0, -1)); // No ready entry, push a dummy entry to maintain pipeline flow
        }

        // Progress one cycle for currently executing instruction.
        if (active_entry.front().first != -1)
        {
            int a = active_entry.front().second.value_op1;
            int b = active_entry.front().second.value_op2;
            int out = 0;

            switch (name)
            {
            case UnitType::ADDER:
                // Adder unit also serves SUB, SLT/SLTI, and ADDI.
                if (active_entry.front().second.op == OpCode::ADD || active_entry.front().second.op == OpCode::ADDI)
                {
                    if (addWillOverflow(a, b))
                        has_exception = true;
                    else
                        out = a + b;
                    cout << unitTypeToString(name) << " result: " << out << endl;
                }
                else if (active_entry.front().second.op == OpCode::SUB)
                {
                    if (subWillOverflow(a, b))
                        has_exception = true;
                    else
                        out = a - b;
                    cout << unitTypeToString(name) << " result: " << out << endl;
                }
                else if (active_entry.front().second.op == OpCode::SLT || active_entry.front().second.op == OpCode::SLTI)
                {
                    out = (a < b) ? 1 : 0;
                    cout << unitTypeToString(name) << " result: " << out << endl;
                }
                break;

            case UnitType::MULTIPLIER:
                if (active_entry.front().second.op == OpCode::MUL)
                {
                    if (mulWillOverflow(a, b))
                        has_exception = true;
                    else
                        out = a * b;
                }
                break;

            case UnitType::DIVIDER:
                // Divide-by-zero maps to exception bit and no valid arithmetic result.
                if (b == 0)
                {
                    has_exception = true;
                }
                else if (active_entry.front().second.op == OpCode::DIV)
                {
                    if (divWillOverflow(a, b))
                        has_exception = true;
                    else
                        out = a / b;
                }
                else if (active_entry.front().second.op == OpCode::REM)
                {
                    if (remWillOverflow(a, b))
                        has_exception = true;
                    else
                        out = a % b;
                }
                break;

            case UnitType::LOGIC:
                // Includes both register-register and immediate forms.
                if (active_entry.front().second.op == OpCode::AND || active_entry.front().second.op == OpCode::ANDI)
                    out = a & b;
                else if (active_entry.front().second.op == OpCode::OR || active_entry.front().second.op == OpCode::ORI)
                    out = a | b;
                else if (active_entry.front().second.op == OpCode::XOR || active_entry.front().second.op == OpCode::XORI)
                    out = a ^ b;
                break;

            case UnitType::BRANCH:
                // Branch unit returns predicate bit (1=taken, 0=not taken).
                if (active_entry.front().second.op == OpCode::BEQ)
                    out = (a == b) ? 1 : 0;
                else if (active_entry.front().second.op == OpCode::BNE)
                    out = (a != b) ? 1 : 0;
                else if (active_entry.front().second.op == OpCode::BLT)
                    out = (a < b) ? 1 : 0;
                else if (active_entry.front().second.op == OpCode::BLE)
                    out = (a <= b) ? 1 : 0;
                break;

            case UnitType::LOADSTORE:
                // LSQ handles memory semantics separately.
                out = active_entry.front().second.A;
                break;
            }

            // Publish result metadata; removal of RS entry is performed later in Processor::step.
            result_tag = active_entry.front().second.rob_destination;
            result_value = out;
            has_result = true;
            has_rs_to_remove = true;
            rs_id_to_remove = active_entry.front().first;
        }
        active_entry.pop();
    };
};