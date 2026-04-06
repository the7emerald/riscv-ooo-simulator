#pragma once
#include <iostream>
#include <fstream>
#include <vector>
#include <queue>
#include <iomanip>
#include "Basics.h"
#include "BranchPredictor.h"
#include "ExecutionUnit.h"
#include "LoadStoreQueue.h"

class Processor {
public:
    int pc;
    int clock_cycle;

    // pipeline registers

    std::vector<Instruction> inst_memory;

    // architectural state (do not change)
    std::vector<int> ARF; // regFile
    std::vector<int> Memory; // Memory
    bool exception = false; // exception bit

    // register alias table / reorder buffer

    std::vector<ExecutionUnit> units;
    LoadStoreQueue* lsq;
    BranchPredictor bp;

    Processor(ProcessorConfig& config) {
        pc = 0;
        clock_cycle = 0;
        // init all regs and mem to 0.
        ARF.resize(config.num_regs, 0);
        Memory.resize(config.mem_size, 0);

        // Instantiate Hardware Units
        // Adder
        // Multiplier
        // Divider
        // Branch Computation
        // Bitwise Logic
        // Load-Store Unit

        ExecutionUnit* adder = new ExecutionUnit(UnitType::ADDER, config.add_lat);
        ExecutionUnit* multiplier = new ExecutionUnit(UnitType::MULTIPLIER, config.mul_lat);
        ExecutionUnit* divider = new ExecutionUnit(UnitType::DIVIDER, config.div_lat);
        ExecutionUnit* logic = new ExecutionUnit(UnitType::LOGIC, config.logic_lat);
        lsq = new LoadStoreQueue();
        bp = BranchPredictor();
    }

    void loadProgram(const std::string& filename) {
        std::ifstream file(filename);
        // add code to parse the instruction file and populate the inst_memory vector.
    }

    void flush() {};

    void broadcastOnCDB() {};

    void stageFetch() {
        // if (pc < inst_memory.size()) {
        //     const Instruction& inst = inst_memory[pc];
        //     if(inst.op == OpCode::BEQ || inst.op == OpCode::BNE || inst.op == OpCode::BLT || inst.op == OpCode::BLE || inst.op == OpCode::J) {
        //         pc = bp.predict(pc, inst.src1, inst.src2, inst.imm, inst.op);
        //         // implement correct predict logic
        //     }
        //     else {
        //         pc++; // default sequential execution
        //     }
        // }
    };

    void stageDecode() {};

    void stageExecuteAndBroadcast() {};

    void stageCommit() {};

    bool step() {
        clock_cycle++;
        return true; // return false if CPU has no more to do after this cycle
    }

    void dumpArchitecturalState() {
        std::cout << "\n=== ARCHITECTURAL STATE (CYCLE " << clock_cycle << ") ===\n";
        for (int i = 0; i < ARF.size(); i++) {
            std::cout << "x" << i << ": " << std::setw(4) << ARF[i] << " | ";
            if ((i+1) % 8 == 0) std::cout << std::endl;
        }
        if (exception) {
            std::cout << "EXCEPTION raised by instruction " << pc + 1 << std::endl;
        }
        std::cout << "Branch Predictor Stats: " << bp.correct_predictions << "/" << bp.total_branches << " correct.\n";
    }
};