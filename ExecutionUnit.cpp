#include "ExecutionUnit.h"

#include <limits>

ExecutionUnit::ExecutionUnit(UnitType t, int lat, int rs_size) : name(t), latency(lat), rs(rs_size)
{
    for (int i = 0; i < latency - 1; i++)
    {
        active_entry.push(std::make_pair(-1, RSEntry(-1, -1, 0, 0, -1)));
    }
}

bool ExecutionUnit::addWillOverflow(int a, int b)
{
    long long sum = static_cast<long long>(a) + static_cast<long long>(b);
    return sum > std::numeric_limits<int>::max() || sum < std::numeric_limits<int>::min();
}

bool ExecutionUnit::subWillOverflow(int a, int b)
{
    long long diff = static_cast<long long>(a) - static_cast<long long>(b);
    return diff > std::numeric_limits<int>::max() || diff < std::numeric_limits<int>::min();
}

bool ExecutionUnit::mulWillOverflow(int a, int b)
{
    long long prod = static_cast<long long>(a) * static_cast<long long>(b);
    return prod > std::numeric_limits<int>::max() || prod < std::numeric_limits<int>::min();
}

bool ExecutionUnit::divWillOverflow(int a, int b)
{
    if (b == 0)
        return false;
    long long q = static_cast<long long>(a) / static_cast<long long>(b);
    return q > std::numeric_limits<int>::max() || q < std::numeric_limits<int>::min();
}

bool ExecutionUnit::remWillOverflow(int a, int b)
{
    if (b == 0)
        return false;
    long long r = static_cast<long long>(a) % static_cast<long long>(b);
    return r > std::numeric_limits<int>::max() || r < std::numeric_limits<int>::min();
}

void ExecutionUnit::capture(int tag, int val)
{
    rs.respondToBroadcast(tag, val);
}

void ExecutionUnit::flush()
{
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

void ExecutionUnit::executeCycle()
{
    has_result = false;
    has_exception = false;
    has_rs_to_remove = false;
    rs_id_to_remove = -1;

    auto ready_info = rs.getReadyEntryWithIndex();
    RSEntry *ready = ready_info.second;
    if (ready != nullptr)
    {
        ready->executing = true;
        active_entry.emplace(ready_info.first, *ready);
    }
    else
    {
        active_entry.emplace(-1, RSEntry(-1, -1, 0, 0, -1));
    }

    if (active_entry.front().first != -1)
    {
        int a = active_entry.front().second.value_op1;
        int b = active_entry.front().second.value_op2;
        int out = 0;

        switch (name)
        {
        case UnitType::ADDER:
            if (active_entry.front().second.op == OpCode::ADD || active_entry.front().second.op == OpCode::ADDI)
            {
                if (addWillOverflow(a, b))
                    has_exception = true;
                else
                    out = a + b;
            }
            else if (active_entry.front().second.op == OpCode::SUB)
            {
                if (subWillOverflow(a, b))
                    has_exception = true;
                else
                    out = a - b;
            }
            else if (active_entry.front().second.op == OpCode::SLT || active_entry.front().second.op == OpCode::SLTI)
            {
                out = (a < b) ? 1 : 0;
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
            if (active_entry.front().second.op == OpCode::AND || active_entry.front().second.op == OpCode::ANDI)
                out = a & b;
            else if (active_entry.front().second.op == OpCode::OR || active_entry.front().second.op == OpCode::ORI)
                out = a | b;
            else if (active_entry.front().second.op == OpCode::XOR || active_entry.front().second.op == OpCode::XORI)
                out = a ^ b;
            break;

        case UnitType::BRANCH:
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
            out = active_entry.front().second.A;
            break;
        }

        result_tag = active_entry.front().second.rob_destination;
        result_value = out;
        has_result = true;
        has_rs_to_remove = true;
        rs_id_to_remove = active_entry.front().first;
    }
    active_entry.pop();
}
