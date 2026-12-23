#pragma once
#include <vector>
#include "Basics.h"

class RegisterAliasTable{

private:
    int num_regs;
    int rob_size;
    // Maps architectural register ID -> producing ROB tag.
    // -1 means architectural value is already committed in ARF.
    std::vector<int> rat_table;

    public:
    RegisterAliasTable(int num_regs, int rob_size);

    void updateRegMap(int arch_reg_id, int rob_id);

    int getROBId(int arch_reg_id);

    std::vector<int> getTableSnapshot();

    void unmapRegister(int arch_reg_id);

    void flushRAT();

};

