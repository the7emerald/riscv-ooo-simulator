#pragma once
#include <iostream>
#include <vector>
#include "Basics.h"

using namespace std;

class RegisterAliasTable{

private:
    int num_regs;
    int rob_size;
    vector<int> rat_table; // Maps architectural register ID to ROB tag ID

    public:
    RegisterAliasTable(int num_regs, int rob_size) {
        this->num_regs = num_regs;
        this->rob_size = rob_size;
        this->rat_table.resize(num_regs, -1); // Initialize all entries to -1 (indicating no mapping)
    }

    // Update the RAT entry for a given architectural register with the corresponding ROB tag
    void updateRegMap(int arch_reg_id, int rob_id) {
        if(arch_reg_id < 0 || arch_reg_id >= num_regs) {
            cout << "Invalid architectural register ID: " << arch_reg_id << endl;
            return;
        }
        if(rob_id < 0 || rob_id >= rob_size) {
            cout << "Invalid ROB tag ID: " << rob_id << endl;
            return;
        }
        rat_table[arch_reg_id] = rob_id;
    }

    // Get the ROB tag for a given architectural register. Returns -1 if there is no mapping.
    int getROBId(int arch_reg_id) {
        if(arch_reg_id < 0 || arch_reg_id >= num_regs) {
            cout << "Invalid architectural register ID: " << arch_reg_id << endl;
            return -1;
        }
        return rat_table[arch_reg_id];
    }

    vector<int> getTableSnapshot()
    {
        return rat_table;
    }

    void unmapRegister(int arch_reg_id) {
        if(arch_reg_id < 0 || arch_reg_id >= num_regs) {
            cout << "Invalid architectural register ID: " << arch_reg_id << endl;
            return;
        }
        rat_table[arch_reg_id] = -1; // Unmap the register by setting it back to -1
    }

    void flushRAT() {
        fill(rat_table.begin(), rat_table.end(), -1); // Reset all entries to -1
    }

};

