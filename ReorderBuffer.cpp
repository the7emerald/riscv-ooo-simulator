#include "ReorderBuffer.h"

#include <iostream>

#include "RegisterAliasTable.h"

ReorderBuffer::ReorderBuffer(int size)
{
    this->size = size;
    this->head = 0;
    this->tail = 0;
    this->buffer.resize(size, ROBEntry(-1, -1, -1, -1));
}

bool ReorderBuffer::isFull()
{
    return (tail + 1) % size == head;
}

bool ReorderBuffer::isEmpty() const
{
    return head == tail;
}

int ReorderBuffer::getHeadIndex() const
{
    return head;
}

const ROBEntry *ReorderBuffer::peekHeadEntry() const
{
    if (isEmpty())
    {
        return nullptr;
    }
    return &buffer[head];
}

int ReorderBuffer::allocateEntry(int reg_id, int value, int pc)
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

void ReorderBuffer::setEntryMetadata(int rob_id, OpCode op, int imm, int predicted_next_pc)
{
    if (rob_id < 0 || rob_id >= size)
    {
        return;
    }
    buffer[rob_id].op = op;
    buffer[rob_id].imm = imm;
    buffer[rob_id].predicted_next_pc = predicted_next_pc;
}

bool ReorderBuffer::isEntryReady(int rob_id)
{
    if (rob_id < 0 || rob_id >= size)
    {
        return false;
    }
    return buffer[rob_id].ready;
}

int ReorderBuffer::getEntryValue(int rob_id)
{
    if (rob_id < 0 || rob_id >= size)
    {
        return 0;
    }
    return buffer[rob_id].value;
}

bool ReorderBuffer::commitROB(bool &exception, int &exception_pc, bool &should_flush, int &correct_pc, BranchPredictor &bp)
{
    should_flush = false;
    if (isEmpty())
    {
        return false;
    }
    if (buffer[head].raiseException)
    {
        exception = true;
        exception_pc = buffer[head].pc;
        return false;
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
        return true;
    }
    return false;
}

void ReorderBuffer::clearHeadROB(bool toClear, std::vector<int> &reg_file, RegisterAliasTable *rat)
{
    if (toClear)
    {
        if (buffer[head].arch_reg_id > 0 && static_cast<size_t>(buffer[head].arch_reg_id) < reg_file.size())
        {
            reg_file[buffer[head].arch_reg_id] = buffer[head].value;
            if (rat->getROBId(buffer[head].arch_reg_id) == head)
            {
                rat->unmapRegister(buffer[head].arch_reg_id);
            }
        }
        head = (head + 1) % size;
    }
}

void ReorderBuffer::updateEntry(int rob_id, int value, bool has_exception)
{
    if (rob_id < 0 || rob_id >= size)
    {
        std::cerr << "Invalid ROB ID! Cannot update entry." << std::endl;
        return;
    }
    buffer[rob_id].value = value;
    buffer[rob_id].ready = true;
    buffer[rob_id].raiseException = has_exception;
}

void ReorderBuffer::flushBuff()
{
    head = 0;
    tail = 0;
    buffer.clear();
    buffer.resize(size, ROBEntry(-1, -1, -1, -1));
}