#include "BranchPredictor.h"

#include <algorithm>

int BranchPredictor::predict(int current_pc, int imm, OpCode op)
{
    (void)op;

    // For conditional branches, predictor returns next PC directly.
    auto it = branch_counters.find(current_pc);
    if (it != branch_counters.end())
    {
        int counter = it->second;
        if (counter < 2)
            return current_pc + imm;
        return current_pc + 1;
    }

    // Default state for unseen branches is weakly taken.
    branch_counters[current_pc] = 0;
    return current_pc + imm;
}

void BranchPredictor::update(int pc, int actual_target, bool taken, bool was_correct)
{
    (void)actual_target;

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
