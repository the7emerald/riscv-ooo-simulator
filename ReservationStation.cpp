#include <vector>
#include <iostream>
#include <utility>
#include "Basics.h"

using namespace std;

class ReservationStation
{
private:
    int size;
    vector<RSEntry> entries;
    int cnt = 0;

public:
    ReservationStation(int size)
    {
        this->size = size;
        this->entries.clear();
    }

    bool isFull()
    {
        return entries.size() >= size;
    }

    int addEntry(vector<int> &rat, vector<int> &reg_file, int rob_destination, int src1_arch_reg, int src2_arch_reg,
                 OpCode op, bool src2_is_imm = false, int imm = 0)
    {
        if (isFull())
        {
            cout << "Reservation Station is full! Cannot add entry." << endl;
            return -1;
        }
        int val1 = -1, val2 = -1;
        // check rat for tags of src1 and src2.
        int src1 = -1;
        if (src1_arch_reg >= 0)
        {
            src1 = rat[src1_arch_reg];
            if (src1 == -1) // src1 is ready in reg file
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
            if (src2 == -1) // src2 is ready in reg file
                val2 = reg_file[src2_arch_reg];
        }

        RSEntry newEntry = RSEntry(src1, src2, val1, val2, rob_destination);
        newEntry.op = op;
        if (src2_is_imm)
        {
            newEntry.A = imm;
        }
        if (src1 == -1 && src2 == -1)
        {
            newEntry.ready = true;
        }
        entries.push_back(newEntry);
        return entries.size() - 1;
    }

    void respondToBroadcast(int rob_index, int value)
    {
        for(auto &entry : entries)
        {
            if(entry.rob_op1 == rob_index)
            {
                entry.value_op1 = value;
                entry.rob_op1 = -1; // mark operand as ready
            }
            if(entry.rob_op2 == rob_index)
            {
                entry.value_op2 = value;
                entry.rob_op2 = -1; // mark operand as ready
            }
            if(entry.rob_op1 == -1 && entry.rob_op2 == -1)
            {
                entry.ready = true; // mark entry as ready if both operands are ready
            }
        }
    }

    RSEntry* getReadyEntry()
    {
        for(auto &entry : entries)
        {
            if(entry.ready)
                return &entry;
        }
        return nullptr; // no ready entry found
    }

    pair<int, RSEntry*> getReadyEntryWithIndex()
    {
        for (int i = 0; i < entries.size(); i++)
        {
            if (entries[i].ready)
                return {i, &entries[i]};
        }
        return {-1, nullptr};
    }

    void removeRS(int idx)
    {
        if (idx < 0 || idx >= entries.size())
            return;
        entries.erase(entries.begin() + idx);
    }

    void flush()
    {
        entries.clear();
        cout << "Reservation Station flushed!" << endl;
    }
};