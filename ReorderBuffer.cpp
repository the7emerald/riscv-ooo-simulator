#include <iostream>
#include <vector>
#include "Basics.h"
#include "BranchPredictor.h"
#include "RegisterAliasTable.h"

using namespace std;

class ReorderBuffer
{

    int head;
    int tail;
    int size;
    vector<ROBEntry> buffer;

public:
    ReorderBuffer(int size)
    {
        this->size = size;
        this->head = 0;
        this->tail = 0;
        this->buffer.resize(size, ROBEntry(-1, -1, -1, -1)); // Initialize buffer with default entries
    }

    bool isFull()
    {
        return (tail + 1) % size == head;
    }

    bool isEmpty() const
    {
        return head == tail;
    }

    int getHeadIndex() const
    {
        return head;
    }

    const ROBEntry *peekHeadEntry() const
    {
        if (isEmpty())
        {
            return nullptr;
        }
        return &buffer[head];
    }

    bool addEntry(int reg_id, int value, int tag, int pc)
    {
        if (isFull())
        {
            cout << "ROB is full! Cannot add entry." << endl;
            return false;
        }
        tail = (tail + 1) % size;
        buffer[tail] = ROBEntry(reg_id, value, tag, pc);
        return true;
    }

    int allocateEntry(int reg_id, int value, int pc)
    {
        if (isFull())
        {
            return -1;
        }
        int allocated = tail;
        buffer[allocated] = ROBEntry(reg_id, value, allocated, pc);
        tail = (tail + 1) % size;
        return allocated;
    }

    void setEntryMetadata(int rob_id, OpCode op, int imm, int predicted_next_pc)
    {
        if (rob_id < 0 || rob_id >= size)
        {
            return;
        }
        buffer[rob_id].op = op;
        buffer[rob_id].imm = imm;
        buffer[rob_id].predicted_next_pc = predicted_next_pc;
    }

    bool isEntryReady(int rob_id)
    {
        if (rob_id < 0 || rob_id >= size)
        {
            return false;
        }
        return buffer[rob_id].ready;
    }

    int getEntryValue(int rob_id)
    {
        if (rob_id < 0 || rob_id >= size)
        {
            return 0;
        }
        return buffer[rob_id].value;
    }

    // TODO: check for branch misredicts -- flush the rob accordingly -- also check for load store operations
    //  If instructioin at head is ready, commit it and update head. UPDATE ONLY 1 INSTRUCTION PER CYCLE.
    bool commitROB(bool &exception, int &exception_pc, bool &should_flush, int &correct_pc, BranchPredictor &bp)
    {
        should_flush = false;
        if (isEmpty())
        {
            // cout << "ROB is empty! Cannot commit anything." << endl;
            return false;
        }
        if (buffer[head].raiseException)
        {
            // cout << "Instruction at head has raised an exception! Flushing ROB." << endl;
            exception = true;
            exception_pc = buffer[head].pc;
            return false; // signal to flush the ROB
        }
        if (buffer[head].ready)
        {
            ROBEntry &entry = buffer[head];

            bool is_cond_branch = (entry.op == OpCode::BEQ || entry.op == OpCode::BNE ||
                                   entry.op == OpCode::BLT || entry.op == OpCode::BLE);
            if (is_cond_branch)
            {
                bool taken = (entry.value != 0);
                int actual_target = taken ? (entry.pc + entry.imm) : (entry.pc + 1);
                bool was_correct = (entry.predicted_next_pc == actual_target);
                bp.update(entry.pc, actual_target, taken, was_correct);

                if (!was_correct)
                {
                    should_flush = true;
                    correct_pc = actual_target;
                }
            }

            // Commit the instruction at head
            cout << "Committing instruction with arch reg ID: " << buffer[head].arch_reg_id << " and value: " << buffer[head].value << endl;
            return true;
        }
        // cout << "Instruction at head is not ready! Cannot commit." << endl;
        return false;
    }

    void clearHeadROB(bool toClear, vector<int> &reg_file, RegisterAliasTable *rat)
    {
        if (toClear)
        {
            cout << "Clearing head ROB entry (pc: " << buffer[head].pc << ") with arch reg ID: " << buffer[head].arch_reg_id << endl;
            if (buffer[head].arch_reg_id > 0 && buffer[head].arch_reg_id < reg_file.size())
            {
                reg_file[buffer[head].arch_reg_id] = buffer[head].value;
                if (rat->getROBId(buffer[head].arch_reg_id) == head)
                {
                    rat->unmapRegister(buffer[head].arch_reg_id); // mark as ready in RAT
                }
            }
            head = (head + 1) % size;
        }
    }

    // Update ROB entry after execution is completed.
    void updateEntry(int rob_id, int value, bool has_exception)
    {
        if (rob_id < 0 || rob_id >= size)
        {
            cout << "Invalid ROB ID! Cannot update entry." << endl;
            return;
        }
        buffer[rob_id].value = value;
        buffer[rob_id].ready = true;
        buffer[rob_id].raiseException = has_exception;
    }

    void flushBuff()
    {
        head = 0;
        tail = 0;
        buffer.clear();
        buffer.resize(size, ROBEntry(-1, -1, -1, -1));
        cout << "ROB flushed!" << endl;
    }
};