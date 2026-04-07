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
#include "RegisterAliasTable.h"

class Processor
{
public:
    int pc;
    int clock_cycle;

    // pipeline registers
    bool has_fetched_inst = false;
    bool has_decode_inst = false;
    Instruction fetched_inst{};
    Instruction decode_inst{};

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

    void broadcastOnCDB(const vector<tuple<int, int, bool>> &cdb)
    {
        for (const auto &broadcast : cdb)
        {
            auto [tag, value, has_exception] = broadcast;
            cout << "Broadcasting on CDB with tag: " << tag << " and value: " << value << " and exception: " << has_exception << "\n";
            // Broadcast to reservation stations
            for (auto &unit : units)
            {
                unit.capture(tag, value);
            }
            // Broadcast to LSQ
            lsq->capture(tag, value);
            // Update ROB entry
            rob->updateEntry(tag, value, has_exception);
        }
    };

    void stageFetch()
    {
        if (has_fetched_inst)
        {
            return;
        }
        if (pc < 0 || pc >= inst_memory.size())
        {
            return;
        }

        Instruction inst = inst_memory[pc];
        cout << "Fetched instruction at PC: " << pc << " with opcode: " << opCodeToString(inst.op) << "\n";
        fetched_inst = inst;
        has_fetched_inst = true;

        if (inst.op == OpCode::BEQ || inst.op == OpCode::BNE || inst.op == OpCode::BLT || inst.op == OpCode::BLE)
        {
            pc = bp.predict(inst.pc, inst.imm, inst.op);
        }
        else if (inst.op == OpCode::J)
        {
            pc = inst.pc + inst.imm;
        }
        else
        {
            pc = inst.pc + 1;
        }
    };

    void stageDecode()
    {
        if (!has_decode_inst && has_fetched_inst)
        {
            decode_inst = fetched_inst;
            has_decode_inst = true;
            has_fetched_inst = false;
        }

        if (!has_decode_inst)
        {
            return;
        }

        Instruction &inst = decode_inst;

        if (inst.op == OpCode::LW || inst.op == OpCode::SW)
        {
            // LSQ dispatch intentionally deferred for now.
            return;
        }

        int unit_idx = -1;
        if (inst.op == OpCode::ADD || inst.op == OpCode::SUB || inst.op == OpCode::ADDI || inst.op == OpCode::SLT ||
            inst.op == OpCode::SLTI || inst.op == OpCode::BEQ || inst.op == OpCode::BNE || inst.op == OpCode::BLT ||
            inst.op == OpCode::BLE)
        {
            unit_idx = 0;
        }
        else if (inst.op == OpCode::MUL)
        {
            unit_idx = 1;
        }
        else if (inst.op == OpCode::DIV || inst.op == OpCode::REM)
        {
            unit_idx = 2;
        }
        else if (inst.op == OpCode::AND || inst.op == OpCode::OR || inst.op == OpCode::XOR || inst.op == OpCode::ANDI ||
                 inst.op == OpCode::ORI || inst.op == OpCode::XORI)
        {
            unit_idx = 3;
        }

        if (rob->isFull())
        {
            return;
        }
        if (unit_idx != -1 && units[unit_idx].rs.isFull())
        {
            return;
        }

        bool writes_reg = (inst.op == OpCode::ADD || inst.op == OpCode::SUB || inst.op == OpCode::ADDI || inst.op == OpCode::MUL ||
                           inst.op == OpCode::DIV || inst.op == OpCode::REM || inst.op == OpCode::SLT || inst.op == OpCode::SLTI ||
                           inst.op == OpCode::AND || inst.op == OpCode::OR || inst.op == OpCode::XOR || inst.op == OpCode::ANDI ||
                           inst.op == OpCode::ORI || inst.op == OpCode::XORI);

        int arch_dest = writes_reg ? inst.dest : -1;
        int rob_id = rob->allocateEntry(arch_dest, 0, inst.pc);
        if (rob_id == -1)
        {
            return;
        }

        std::vector<int> rat_view = rat->getTableSnapshot();
        std::vector<int> reg_view = ARF;

        if (inst.op == OpCode::J)
        {
            if (writes_reg && inst.dest > 0)
            {
                rat->updateRegMap(inst.dest, rob_id);
            }
            rob->updateEntry(rob_id, 0, false);
            has_decode_inst = false;
            return;
        }

        if (unit_idx == -1)
        {
            has_decode_inst = false;
            return;
        }

        auto materializeReadySource = [&](int arch_reg)
        {
            if (arch_reg < 0 || arch_reg >= rat_view.size())
            {
                return;
            }
            int tag = rat_view[arch_reg];
            if (tag != -1 && rob->isEntryReady(tag))
            {
                reg_view[arch_reg] = rob->getEntryValue(tag);
                rat_view[arch_reg] = -1;
            }
        };

        materializeReadySource(inst.src1);
        materializeReadySource(inst.src2);

        bool src2_is_imm = (inst.op == OpCode::ADDI || inst.op == OpCode::SLTI || inst.op == OpCode::ANDI || inst.op == OpCode::ORI || inst.op == OpCode::XORI);
        int rs_slot = units[unit_idx].rs.addEntry(rat_view, reg_view, rob_id, inst.src1, src2_is_imm ? -1 : inst.src2, inst.op, src2_is_imm, inst.imm);

        if (rs_slot == -1)
        {
            return;
        }

        if (writes_reg && inst.dest > 0)
        {
            rat->updateRegMap(inst.dest, rob_id);
        }

        has_decode_inst = false;
        cout << "Decoded instruction at PC: " << inst.pc << " and dispatched to " << unitTypeToString(units[unit_idx].name) << " with ROB ID: " << rob_id << "\n";
    };

    void stageExecuteAndBroadcast(vector<tuple<int, int, bool>> &cdb)
    {
        for (auto &unit : units)
        {
            unit.executeCycle();
            if (unit.has_result)
            {
                cdb.emplace_back(unit.result_tag, unit.result_value, unit.has_exception);
                cout << unitTypeToString(unit.name) << " adding to list Broadcasting on CDB with tag: " << unit.result_tag << " and value: " << unit.result_value << " and exception: " << unit.has_exception << "\n";
            }
        }
        lsq->executeCycle(Memory);
    };

    bool stageCommit()
    {
        return rob->commitROB(exception, pc);
    };

    bool completed()
    {
        return pc >= inst_memory.size() && !has_fetched_inst && !has_decode_inst && rob->isEmpty();
    }

    bool step()
    {
        if (completed())
        {
            return false;
        }
        clock_cycle++;
        bool toClear = stageCommit();
        if (exception)
        {
            flush();
            return false; // stop execution on exception
        }
        vector<tuple<int, int, bool>> cdb; // tuples of <rob_index, value, has_exception>
        stageExecuteAndBroadcast(cdb);
        stageDecode();
        stageFetch();
        for (auto &unit : units)
        {
            if (unit.has_rs_to_remove)
            {
                unit.rs.removeRS(unit.rs_id_to_remove);
                unit.has_rs_to_remove = false;
                unit.rs_id_to_remove = -1;
            }
        }
        rob->clearHeadROB(toClear, ARF, rat);
        broadcastOnCDB(cdb);
        if (completed())
        {
            return false;
        }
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