#pragma once
#include <iostream>
#include <fstream>
#include <vector>
#include <queue>
#include <iomanip>
#include <sstream>
#include <unordered_map>
#include <algorithm>
#include <cctype>
#include <stdexcept>
#include "Basics.h"
#include "BranchPredictor.h"
#include "ExecutionUnit.h"
#include "LoadStoreQueue.h"
#include "ReorderBuffer.cpp"
#include "RegisterAliasTable.cpp"

class Processor
{
public:
    int pc;
    int clock_cycle;

    // pipeline registers

    std::vector<Instruction> inst_memory;

    // architectural state (do not change)
    std::vector<int> ARF;    // regFile
    std::vector<int> Memory; // Memory
    bool exception = false;  // exception bit

    // register alias table / reorder buffer

    std::vector<ExecutionUnit> units;
    LoadStoreQueue *lsq;
    BranchPredictor bp;
    ReorderBuffer *rob;
    RegisterAliasTable *rat;

    Processor(ProcessorConfig &config)
    {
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
        rob = new ReorderBuffer(config.rob_size);
        rat = new RegisterAliasTable(config.num_regs, config.rob_size);
        units.emplace_back(UnitType::ADDER, config.add_lat, config.adder_rs_size);
        units.emplace_back(UnitType::MULTIPLIER, config.mul_lat, config.mult_rs_size);
        units.emplace_back(UnitType::DIVIDER, config.div_lat, config.div_rs_size);
        units.emplace_back(UnitType::LOGIC, config.logic_lat, config.logic_rs_size);
        lsq = new LoadStoreQueue();
        bp = BranchPredictor();
    }

    void loadProgram(const std::string &filename);

    void flush()
    {
        rob->flushBuff();
    };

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

    void stageExecuteAndBroadcast(vector<pair<int, int>> &cdb)
    {
        for (auto &unit : units)
        {
            unit.executeCycle();
            if (unit.has_result)
            {
                cdb.emplace_back(unit.result_tag, unit.result_value);
            }
        }
        lsq->executeCycle(Memory);
    };

    bool stageCommit()
    {
        return rob->commitROB(exception, pc);
    };

    bool step()
    {
        clock_cycle++;
        bool toClear = stageCommit();
        if (exception)
        {
            flush();
            return false; // stop execution on exception
        }
        vector<pair<int, int>> cdb; // pairs of <rob_index, value>
        stageExecuteAndBroadcast(cdb);
        stageDecode();
        stageFetch();
        for (auto &unit : units)
        {
            if (unit.has_rs_to_remove)
            {
                unit.rs.removeRS(unit.rs_index_to_remove);
                unit.has_rs_to_remove = false;
                unit.rs_index_to_remove = -1;
            }
        }
        rob->clearHeadROB(toClear, ARF, rat);
        return true; // return false if CPU has no more to do after this cycle
    }

    void dumpArchitecturalState()
    {
        std::cout << "\n=== ARCHITECTURAL STATE (CYCLE " << clock_cycle << ") ===\n";
        for (int i = 0; i < ARF.size(); i++)
        {
            std::cout << "x" << i << ": " << std::setw(4) << ARF[i] << " | ";
            if ((i + 1) % 8 == 0)
                std::cout << std::endl;
        }
        if (exception)
        {
            std::cout << "EXCEPTION raised by instruction " << pc + 1 << std::endl;
        }
        std::cout << "Branch Predictor Stats: " << bp.correct_predictions << "/" << bp.total_branches << " correct.\n";
    }
};