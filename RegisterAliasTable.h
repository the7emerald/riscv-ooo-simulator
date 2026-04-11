#pragma once
#include <iostream>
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
    RegisterAliasTable(int num_regs, int rob_size) {
        this->num_regs = num_regs;
        this->rob_size = rob_size;
        this->rat_table.resize(num_regs, -1); // Initialize all entries to -1 (indicating no mapping)
    }

    // Mark a register as pending from ROB entry rob_id.
    void updateRegMap(int arch_reg_id, int rob_id) {
        if(arch_reg_id < 0 || arch_reg_id >= num_regs) {
            std::cout << "Invalid architectural register ID: " << arch_reg_id << std::endl;
            return;
        }
        if(rob_id < 0 || rob_id >= rob_size) {
            std::cout << "Invalid ROB tag ID: " << rob_id << std::endl;
            return;
        }
        rat_table[arch_reg_id] = rob_id;
    }

    // Query current producer mapping for an architectural register.
    // Returns -1 if register is not renamed.
    int getROBId(int arch_reg_id) {
        if(arch_reg_id < 0 || arch_reg_id >= num_regs) {
            std::cout << "Invalid architectural register ID: " << arch_reg_id << std::endl;
            return -1;
        }
        return rat_table[arch_reg_id];
    }

    std::vector<int> getTableSnapshot()
    {
        // Snapshot is used during decode to atomically inspect dependencies.
        return rat_table;
    }

    void unmapRegister(int arch_reg_id) {
        if(arch_reg_id < 0 || arch_reg_id >= num_regs) {
            std::cout << "Invalid architectural register ID: " << arch_reg_id << std::endl;
            return;
        }
        rat_table[arch_reg_id] = -1; // Unmap the register by setting it back to -1
    }

    void flushRAT() {
        // On control flush/exception, all speculative mappings are invalidated.
        fill(rat_table.begin(), rat_table.end(), -1); // Reset all entries to -1
    }

};

