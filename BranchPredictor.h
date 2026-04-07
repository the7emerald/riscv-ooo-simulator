#pragma once
#include "Basics.h"
#include <iostream>
#include <vector>
#include <map>

class BranchPredictor
{
public:
    int total_branches = 0;
    int correct_predictions = 0;
    int cnter = 00;

    std::unordered_map<int, int> branch_counters;

    // refer piazza @22_f14 to know that prediction must be different for different pc.
    int predict(int current_pc, int imm, OpCode op)
    {
        auto it = branch_counters.find(current_pc);
        if (it != branch_counters.end())
        {
            int counter = it->second;
            if (counter >= 2)
                return current_pc + imm;
            else
                return current_pc + 1;
        }
        else
        {
            branch_counters[current_pc] = 2; // Initialize counter for this branch to weakly taken
            return current_pc + imm;
        }
    }

    void update(int pc, int actual_target, bool taken, bool was_correct)
    {
        total_branches++;
        if (was_correct)
        {
            correct_predictions++;
        }
        if (taken)
            branch_counters[pc]--;
        else
            branch_counters[pc]++;
        branch_counters[pc] = std::max(branch_counters[pc], 0);
        branch_counters[pc] = std::min(branch_counters[pc], 3);
    }
};