#include "RegisterAliasTable.h"

#include <algorithm>
#include <iostream>

RegisterAliasTable::RegisterAliasTable(int num_regs, int rob_size)
{
    this->num_regs = num_regs;
    this->rob_size = rob_size;
    rat_table.resize(num_regs, -1);
}

void RegisterAliasTable::updateRegMap(int arch_reg_id, int rob_id)
{
    if (arch_reg_id < 0 || arch_reg_id >= num_regs)
    {
        std::cerr << "Invalid architectural register ID: " << arch_reg_id << std::endl;
        return;
    }
    if (rob_id < 0 || rob_id >= rob_size)
    {
        std::cerr << "Invalid ROB tag ID: " << rob_id << std::endl;
        return;
    }
    rat_table[arch_reg_id] = rob_id;
}

int RegisterAliasTable::getROBId(int arch_reg_id)
{
    if (arch_reg_id < 0 || arch_reg_id >= num_regs)
    {
        std::cerr << "Invalid architectural register ID: " << arch_reg_id << std::endl;
        return -1;
    }
    return rat_table[arch_reg_id];
}

std::vector<int> RegisterAliasTable::getTableSnapshot()
{
    return rat_table;
}

void RegisterAliasTable::unmapRegister(int arch_reg_id)
{
    if (arch_reg_id < 0 || arch_reg_id >= num_regs)
    {
        std::cerr << "Invalid architectural register ID: " << arch_reg_id << std::endl;
        return;
    }
    rat_table[arch_reg_id] = -1;
}

void RegisterAliasTable::flushRAT()
{
    std::fill(rat_table.begin(), rat_table.end(), -1);
}
