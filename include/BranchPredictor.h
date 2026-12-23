#pragma once
#include "Basics.h"
#include <unordered_map>

// Simple per-PC 2-bit saturating counter branch predictor.
// Counter meaning:
// 0,1 => predict taken
// 2,3 => predict not taken
class BranchPredictor
{
public:
    int total_branches = 0;
    int correct_predictions = 0;
    int cnter = 0;
    std::unordered_map<int, int> branch_counters;

    int predict(int current_pc, int imm, OpCode op);
    void update(int pc, int actual_target, bool taken, bool was_correct);
};