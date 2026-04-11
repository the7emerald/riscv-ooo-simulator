#include "ReservationStation.h"

ReservationStation::ReservationStation(int size)
{
    this->size = size;
    this->entries.clear();
}

bool ReservationStation::isFull()
{
    return entries.size() >= static_cast<size_t>(size);
}

int ReservationStation::addEntry(std::vector<int> &rat,
                                 std::vector<int> &reg_file,
                                 int rob_destination,
                                 int src1_arch_reg,
                                 int src2_arch_reg,
                                 OpCode op,
                                 bool src2_is_imm,
                                 int imm)
{
    if (isFull())
    {
        return -1;
    }
    int val1 = -1, val2 = -1;
    int src1 = -1;
    if (src1_arch_reg >= 0)
    {
        src1 = rat[src1_arch_reg];
        if (src1 == -1)
            val1 = reg_file[src1_arch_reg];
    }

    int src2 = -1;
    if (src2_is_imm)
    {
        val2 = imm;
        src2 = -1;
    }
    else if (src2_arch_reg >= 0)
    {
        src2 = rat[src2_arch_reg];
        if (src2 == -1)
            val2 = reg_file[src2_arch_reg];
    }

    RSEntry newEntry = RSEntry(src1, src2, val1, val2, rob_destination);
    newEntry.op = op;
    newEntry.rs_id = cnt++;
    if (src1 == -1 && src2 == -1)
    {
        newEntry.ready = true;
    }
    entries.push_back(newEntry);
    return newEntry.rs_id;
}

void ReservationStation::respondToBroadcast(int rob_index, int value)
{
    for (auto &entry : entries)
    {
        if (entry.executing || entry.ready)
            continue;
        if (entry.rob_op1 == rob_index)
        {
            entry.value_op1 = value;
            entry.rob_op1 = -1;
        }
        if (entry.rob_op2 == rob_index)
        {
            entry.value_op2 = value;
            entry.rob_op2 = -1;
        }
        if (entry.rob_op1 == -1 && entry.rob_op2 == -1)
        {
            entry.ready = true;
        }
    }
}

std::pair<int, RSEntry *> ReservationStation::getReadyEntryWithIndex()
{
    for (size_t i = 0; i < entries.size(); i++)
    {
        if (entries[i].ready && !entries[i].executing)
            return {entries[i].rs_id, &entries[i]};
    }
    return {-1, nullptr};
}

void ReservationStation::removeRS(int rs_id)
{
    if (rs_id < 0)
        return;
    for (auto it = entries.begin(); it != entries.end(); ++it)
    {
        if (it->rs_id == rs_id)
        {
            entries.erase(it);
            return;
        }
    }
}

void ReservationStation::flush()
{
    entries.clear();
}