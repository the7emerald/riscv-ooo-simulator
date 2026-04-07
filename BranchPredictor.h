#pragma once
#include "Basics.h"
#include <iostream>
#include <vector>
#include <map>

class BranchPredictor {
public:
    int total_branches = 0;
    int correct_predictions = 0;
    int cnter=00;

    std::unordered_map<int, int> branch_counters;

    // refer piazza @22_f14 to know that prediction must be different for different pc.
    int predict(int current_pc, int src1, int src2, int imm, OpCode op) {
        auto it = branch_counters.find(current_pc);
        if (it != branch_counters.end()) {
            int counter = it->second;
            if (counter >= 2) {
                counter = std::min(counter + 1, 3);
                return current_pc + imm;
            } else {
                counter = std::max(counter - 1, 0);
                return current_pc + 1;
            }
        } else {
            branch_counters[current_pc] = 2; // Initialize counter for this branch to weakly taken
            return current_pc + imm;
        }
    }

    void update(int pc, int actual_target, bool taken, bool was_correct) {
        total_branches++;
        if (was_correct) {
            correct_predictions++;
        }
        if(taken) cnter--;
        else cnter++;
        cnter=std::max(cnter, 0);
        cnter=std::min(cnter, 3);
    }
};