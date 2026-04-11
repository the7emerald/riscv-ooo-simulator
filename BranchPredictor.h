#pragma once
#include "Basics.h"
#include <iostream>
#include <vector>
#include <map>
#include <unordered_map>

// Simple per-PC 2-bit saturating counter branch predictor.
// Counter meaning:
// 0,1 => predict taken
// 2,3 => predict not taken
class BranchPredictor
{
public:
    // Statistics printed by architectural dump.
    int total_branches = 0;
    int correct_predictions = 0;
    int cnter = 00;

    // Per-branch-site finite-state machine indexed by instruction PC.
    std::unordered_map<int, int> branch_counters;

    // refer piazza @22_f14 to know that prediction must be different for different pc.
    int predict(int current_pc, int imm, OpCode op)
    {
        // For conditional branches, the predictor returns next PC directly.
        // Default state for unseen branches is weakly taken.
        auto it = branch_counters.find(current_pc);
        if (it != branch_counters.end())
        {
            int counter = it->second;
            if (counter < 2)
                return current_pc + imm;
            else
                return current_pc + 1;
        }
        else
        {
            branch_counters[current_pc] = 0; // Initialize counter for this branch to weakly taken
            return current_pc + imm;
        }
    }

    void update(int pc, int actual_target, bool taken, bool was_correct)
    {
        // Update global stats.
        total_branches++;
        if (was_correct)
        {
            correct_predictions++;
        }

        // Move counter toward taken on taken branch; otherwise toward not-taken.
        if (taken)
            branch_counters[pc]--;
        else
            branch_counters[pc]++;

        // Saturate in [0, 3].
        branch_counters[pc] = std::max(branch_counters[pc], 0);
        branch_counters[pc] = std::min(branch_counters[pc], 3);
    }
};