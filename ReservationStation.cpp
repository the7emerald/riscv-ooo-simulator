#include <vector>
#include <iostream>
#include <utility>
#include "Basics.h"

using namespace std;

class ReservationStation
{
private:
    // Maximum number of in-flight entries this station can hold.
    int size;

    // Active RS entries in arrival order.
    vector<RSEntry> entries;

    // Monotonic ID generator; IDs remain stable even if vector indices shift.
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

    // Insert one decoded micro-op into the station.
    // Dependencies are captured as either ROB tags (not ready) or values (ready).
    int addEntry(vector<int> &rat, vector<int> &reg_file, int rob_destination, int src1_arch_reg, int src2_arch_reg,
                 OpCode op, bool src2_is_imm = false, int imm = 0)
    {
        if (isFull())
        {
            cout << "Reservation Station is full! Cannot add entry." << endl;
            return -1;
        }
        int val1 = -1, val2 = -1;
        // Check RAT for producer tags of src1 and src2.
        // If tag is -1, value can be read immediately from architectural view.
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
            // Immediate operand is always ready.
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
        newEntry.rs_id = cnt++;
        if (src2_is_imm)
        {
            newEntry.A = imm;
        }
        // Entry becomes executable when both operands are materialized.
        if (src1 == -1 && src2 == -1)
        {
            newEntry.ready = true;
        }
        entries.push_back(newEntry);
        cout<< "Added entry to RS with ROB destination: " << rob_destination << ", rs_id: " << newEntry.rs_id << ", src1 tag: " << src1 << ", src1 value: " << val1 << ", src2 tag: " << src2 << ", src2 value: " << val2<< " ready: " << newEntry.ready << "\n";
        return newEntry.rs_id;
    }

    void respondToBroadcast(int rob_index, int value)
    {
        // CDB snooping: resolve pending tags that match broadcast producer.
        for(auto &entry : entries)
        {
            if(entry.executing || entry.ready) // skip entries that are currently executing in the EX unit
                continue;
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
            cout<< "RS entry with ROB destination: " << entry.rob_destination << " updated with broadcast. src1 tag: " << entry.rob_op1 << ", src1 value: " << entry.value_op1 << ", src2 tag: " << entry.rob_op2 << ", src2 value: " << entry.value_op2 << "\n";
        }
    }

    pair<int, RSEntry*> getReadyEntryWithIndex()
    {
        // Oldest-first policy: scan in queue order and select first ready non-executing op.
        for (int i = 0; i < entries.size(); i++)
        {
            if (entries[i].ready && !entries[i].executing) // only consider ready entries that are not currently executing
                return {entries[i].rs_id, &entries[i]};
        }
        return {-1, nullptr};
    }

    void removeRS(int rs_id)
    {
        // Execution unit requests removal by stable rs_id once result is produced.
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

    void flush()
    {
        // Flush all speculative work on branch mispredict/exception.
        entries.clear();
        cout << "Reservation Station flushed!" << endl;
    }
};