#pragma once
#include "Basics.h"
#include <iostream>
#include <vector>

class BranchPredictor {
public:
    int total_branches = 0;
    int correct_predictions = 0;
    int cnter=00;

    int predict(int current_pc, int src1, int src2, int imm, OpCode op) {
        if(cnter>1)
        return current_pc + 1; 
        else
        return current_pc + imm; 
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