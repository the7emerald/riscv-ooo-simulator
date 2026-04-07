#include <iostream>
#include <vector>
#include "Basics.h"
#include "RegisterAliasTable.cpp"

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
        this->buffer.resize(size);
    }

    bool isFull()
    {
        return (tail + 1) % size == head;
    }

    bool isEmpty()
    {
        return head == tail;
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


    // TODO: check for branch misredicts -- flush the rob accordingly -- also check for load store operations
    //  If instructioin at head is ready, commit it and update head. UPDATE ONLY 1 INSTRUCTION PER CYCLE.
    bool commitROB(bool &exception, int &exception_pc)
    {
        if (isEmpty())
        {
            cout << "ROB is empty! Cannot commit anything." << endl;
            return false;
        }
        if (buffer[head].raiseException)
        {
            cout << "Instruction at head has raised an exception! Flushing ROB." << endl;
            exception = true;
            exception_pc = buffer[head].pc;
            return false; // signal to flush the ROB
        }
        if (buffer[head].ready)
        {
            // Commit the instruction at head
            cout << "Committing instruction with arch reg ID: " << buffer[head].arch_reg_id << " and value: " << buffer[head].value << endl;
            return true;
        }
        cout << "Instruction at head is not ready! Cannot commit." << endl;
        return false;
    }

    void clearHeadROB(bool toClear, vector<int> &reg_file,RegisterAliasTable *rat) {
        if(toClear){
            cout << "Clearing head ROB entry with arch reg ID: " << buffer[head].arch_reg_id << endl;
            reg_file[buffer[head].arch_reg_id] = buffer[head].value;
            if(rat->getROBId(buffer[head].arch_reg_id) == head) {
                rat->unmapRegister(buffer[head].arch_reg_id); // mark as ready in RAT
            }
            head = (head + 1) % size;
        }
    }

    // Update ROB entry after execution is completed.
    void updateEntry(int rob_id, int value) {
        if(rob_id < 0 || rob_id >= size) {
            cout << "Invalid ROB ID! Cannot update entry." << endl;
            return;
        }
       buffer[rob_id].value = value;
       buffer[rob_id].ready = true;
    }

    void flushBuff() {
        head = 0;
        tail = 0;
        buffer.clear();
        buffer.resize(size);
        cout << "ROB flushed!" << endl;
    }
};