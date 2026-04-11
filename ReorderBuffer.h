#pragma once

#include <vector>
#include "Basics.h"
#include "BranchPredictor.h"

class RegisterAliasTable;

class ReorderBuffer
{
    int head;
    int tail;
    int size;
    std::vector<ROBEntry> buffer;

public:
    explicit ReorderBuffer(int size);
    bool isFull();
    bool isEmpty() const;
    int getHeadIndex() const;
    const ROBEntry *peekHeadEntry() const;

    int allocateEntry(int reg_id, int value, int pc);
    void setEntryMetadata(int rob_id, OpCode op, int imm, int predicted_next_pc);
    bool isEntryReady(int rob_id);
    int getEntryValue(int rob_id);

    bool commitROB(bool &exception,
                   int &exception_pc,
                   bool &should_flush,
                   int &correct_pc,
                   BranchPredictor &bp);

    void clearHeadROB(bool toClear, std::vector<int> &reg_file, RegisterAliasTable *rat);
    void updateEntry(int rob_id, int value, bool has_exception);
    void flushBuff();
};
