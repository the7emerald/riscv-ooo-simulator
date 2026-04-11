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
    // Architectural fetch PC and global cycle counter.
    int pc;
    int clock_cycle;

    // Minimal front-end pipeline latches.
    bool has_fetched_inst = false;
    bool has_decode_inst = false;
    Instruction fetched_inst{};
    Instruction decode_inst{};
    // Predicted next PC captured alongside each fetched/decoded instruction.
    int fetched_predicted_next_pc = -1;
    int decode_predicted_next_pc = -1;

    // Program instruction memory populated by parser.
    std::vector<Instruction> inst_memory;

    // Architectural state (assignment-visible state).
    std::vector<int> ARF;    // regFile
    std::vector<int> Memory; // Memory
    bool exception = false;  // exception bit

    // Speculative microarchitectural state.

    std::vector<ExecutionUnit> units;
    LoadStoreQueue *lsq;
    BranchPredictor bp;
    ReorderBuffer *rob;
    RegisterAliasTable *rat;
    bool control_hazard_flush = false;

    Processor(ProcessorConfig &config)
    {
        pc = 0;
        clock_cycle = 0;
        // init all regs and mem to 0.
        ARF.resize(config.num_regs, 0);
        Memory.resize(config.mem_size, 0);

        // Instantiate hardware structures.
        // Unit ordering is relied upon by decode's unit_idx mapping.
        rob = new ReorderBuffer(config.rob_size);
        rat = new RegisterAliasTable(config.num_regs, config.rob_size);
        units.emplace_back(UnitType::ADDER, config.add_lat, config.adder_rs_size);
        units.emplace_back(UnitType::MULTIPLIER, config.mul_lat, config.mult_rs_size);
        units.emplace_back(UnitType::DIVIDER, config.div_lat, config.div_rs_size);
        units.emplace_back(UnitType::LOGIC, config.logic_lat, config.logic_rs_size);
        units.emplace_back(UnitType::BRANCH, config.add_lat, config.br_rs_size);
        lsq = new LoadStoreQueue(config.lsq_rs_size, config.mem_lat);
        bp = BranchPredictor();
    }

    void loadProgram(const std::string &filename);

    void flush()
    {
        // Flush all speculative structures after mispredict/exception.
        rob->flushBuff();
        rat->flushRAT();
        for (auto &unit : units)
        {
            unit.flush();
        }
        lsq->flush();
        has_fetched_inst = false;
        has_decode_inst = false;
        fetched_predicted_next_pc = -1;
        decode_predicted_next_pc = -1;
        control_hazard_flush = false;
    };

    void broadcastOnCDB(const vector<tuple<int, int, bool>> &cdb)
    {
        // Fan-out CDB results to all consumers: RS, LSQ, ROB.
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
        // Single-fetch front-end with branch prediction.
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

        // Predict next PC for control-flow ops; otherwise fall-through.
        if (inst.op == OpCode::BEQ || inst.op == OpCode::BNE || inst.op == OpCode::BLT || inst.op == OpCode::BLE)
        {
            fetched_predicted_next_pc = bp.predict(inst.pc, inst.imm, inst.op);
            pc = fetched_predicted_next_pc;
        }
        else if (inst.op == OpCode::J)
        {
            fetched_predicted_next_pc = inst.pc + inst.imm;
            pc = fetched_predicted_next_pc;
        }
        else
        {
            fetched_predicted_next_pc = inst.pc + 1;
            pc = fetched_predicted_next_pc;
        }
    };

    void stageDecode()
    {
        // Move fetched instruction into decode latch when available.
        if (!has_decode_inst && has_fetched_inst)
        {
            decode_inst = fetched_inst;
            decode_predicted_next_pc = fetched_predicted_next_pc;
            has_decode_inst = true;
            has_fetched_inst = false;
        }

        if (!has_decode_inst)
        {
            return;
        }

        Instruction &inst = decode_inst;

        // Select target execution unit family.
        int unit_idx = -1;
        if (inst.op == OpCode::ADD || inst.op == OpCode::SUB || inst.op == OpCode::ADDI || inst.op == OpCode::SLT ||
            inst.op == OpCode::SLTI)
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
        else if (inst.op == OpCode::BEQ || inst.op == OpCode::BNE || inst.op == OpCode::BLT || inst.op == OpCode::BLE)
        {
            unit_idx = 4;
        }

        bool is_memory = (inst.op == OpCode::LW || inst.op == OpCode::SW);
        bool needs_rs = !is_memory && (unit_idx != -1);

        // Backpressure checks: ROB + destination RS/LSQ must have space.
        if (rob->isFull())
        {
            return;
        }
        if (needs_rs && units[unit_idx].rs.isFull())
        {
            return;
        }
        if (is_memory && lsq->isFull())
        {
            return;
        }

        // Determine whether this op allocates a destination architectural register.
        bool writes_reg = (inst.op == OpCode::ADD || inst.op == OpCode::SUB || inst.op == OpCode::ADDI || inst.op == OpCode::MUL ||
                           inst.op == OpCode::DIV || inst.op == OpCode::REM || inst.op == OpCode::SLT || inst.op == OpCode::SLTI ||
                   inst.op == OpCode::AND || inst.op == OpCode::OR || inst.op == OpCode::XOR || inst.op == OpCode::ANDI ||
                   inst.op == OpCode::LW ||
                           inst.op == OpCode::ORI || inst.op == OpCode::XORI);

        // Allocate ROB entry first; it becomes the unique destination tag.
        int arch_dest = writes_reg ? inst.dest : -1;
        int rob_id = rob->allocateEntry(arch_dest, 0, inst.pc);
        if (rob_id == -1)
        {
            return;
        }
        rob->setEntryMetadata(rob_id, inst.op, inst.imm, decode_predicted_next_pc);

        // Capture current rename/architectural snapshot used for source lookup.
        std::vector<int> rat_view = rat->getTableSnapshot();
        std::vector<int> reg_view = ARF;

        if (inst.op == OpCode::J)
        {
            // Jump is resolved in front-end (PC already redirected in fetch).
            // Mark ROB entry ready so it can retire in order.
            if (writes_reg && inst.dest > 0)
            {
                rat->updateRegMap(inst.dest, rob_id);
            }
            rob->updateEntry(rob_id, 0, false);
            has_decode_inst = false;
            return;
        }

        if (!is_memory && unit_idx == -1)
        {
            has_decode_inst = false;
            return;
        }

        auto materializeReadySource = [&](int arch_reg)
        {
            // If RAT points to a ready ROB producer, fold value into local snapshot.
            // This avoids introducing avoidable dependencies in newly dispatched ops.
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

        if (is_memory)
        {
            // LSQ dispatch path with per-source tag/value capture.
            auto readSourceTagValue = [&](int arch_reg)
            {
                int tag = -1;
                int value = 0;
                if (arch_reg >= 0 && arch_reg < static_cast<int>(rat_view.size()))
                {
                    tag = rat_view[arch_reg];
                    if (tag == -1)
                    {
                        value = reg_view[arch_reg];
                    }
                }
                return std::make_pair(tag, value);
            };

            int lsq_slot = -1;
            if (inst.op == OpCode::LW)
            {
                auto [baseTag, baseValue] = readSourceTagValue(inst.src1);
                lsq_slot = lsq->addEntry(inst.op, rob_id, baseTag, baseValue, inst.imm);
            }
            else
            {
                auto [baseTag, baseValue] = readSourceTagValue(inst.src2);
                auto [storeTag, storeValue] = readSourceTagValue(inst.src1);
                lsq_slot = lsq->addEntry(inst.op, rob_id, baseTag, baseValue, inst.imm, storeTag, storeValue, storeTag == -1);
            }

            if (lsq_slot == -1)
            {
                return;
            }

            // Destination rename update is deferred until successful dispatch.
            if (writes_reg && inst.dest > 0)
            {
                rat->updateRegMap(inst.dest, rob_id);
            }

            has_decode_inst = false;
            cout << "Decoded instruction at PC: " << inst.pc << " and dispatched to LSQ with ROB ID: " << rob_id << "\n";
            return;
        }

        // Non-memory ops dispatch through per-unit reservation station.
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
        // Execute each unit for one cycle and collect produced results.
        for (auto &unit : units)
        {
            unit.executeCycle();
            if (unit.has_result)
            {
                cdb.emplace_back(unit.result_tag, unit.result_value, unit.has_exception);
                cout << unitTypeToString(unit.name) << " adding to list Broadcasting on CDB with tag: " << unit.result_tag << " and value: " << unit.result_value << " and exception: " << unit.has_exception << "\n";
            }
        }
        // LSQ executes memory ops and may also contribute CDB results.
        lsq->executeCycle(Memory);
        for (const auto &lsq_broadcast : lsq->getCompletedBroadcasts())
        {
            cdb.push_back(lsq_broadcast);
            auto [tag, value, has_exception] = lsq_broadcast;
            cout << "LSQ adding to list Broadcasting on CDB with tag: " << tag << " and value: " << value << " and exception: " << has_exception << "\n";
        }
    };

    bool stageCommit()
    {
        // Commit always targets oldest ROB entry to preserve precise state.
        // Only one ROB entry commited per cycle.
        const ROBEntry *head = rob->peekHeadEntry();
        int head_tag = rob->getHeadIndex();
        if (head != nullptr)
        {
            // handle memory operations first at commit time.
            // LSQ gate keeps memory commits to preserve ordering semantics.
            if (head->op == OpCode::LW && head->ready)
            {
                // checks in lsq to see if lw can be committed.
                // it shouold not have any older store which is still in lsq
                // if older store present, then it should not have unknown mem add
                // if it has known mem add, then it should have value ready.
                if (!lsq->canCommitLoad(head_tag))
                {
                    return false;
                }
            }
            else if (head->op == OpCode::SW && head->ready)
            {
                if (!lsq->canCommitStore(head_tag))
                {
                    return false;
                }
            }
        }

        bool should_flush = false;
        int correct_pc = pc;
        bool to_clear = rob->commitROB(exception, pc, should_flush, correct_pc, bp);
        if (should_flush)
        {
            // Mispredict recovery: clear speculative state and restart from actual target.
            flush();
            pc = correct_pc;
            control_hazard_flush = true;
            return false;
        }

        if (to_clear && head != nullptr)
        {
            // Memory side effects are finalized only at retirement.
            if (head->op == OpCode::LW)
            {
                lsq->commitLoadByRobTag(head_tag);
            }
            else if (head->op == OpCode::SW)
            {
                if (!lsq->commitStoreByRobTag(head_tag, Memory))
                {
                    throw std::runtime_error("Failed to commit store at ROB head");
                }
            }
        }

        return to_clear;
    };

    bool completed()
    {
        // Machine is done when no fetchable instructions and no speculative work remains.
        return pc >= inst_memory.size() && !has_fetched_inst && !has_decode_inst && rob->isEmpty();
    }

    bool step()
    {
        // One cycle of Tomasulo-like flow:
        // 1) Commit oldest ready ROB entry
        // 2) Advance execution/LSQ and gather CDB payloads
        // 3) Decode/dispatch next instruction
        // 4) Fetch next instruction using prediction
        // 5) Remove RS entries that finished this cycle
        if (completed())
        {
            return false;
        }
        clock_cycle++;
        bool toClear = stageCommit();
        if (control_hazard_flush)
        {
            control_hazard_flush = false;
            return true;
        }
        if (exception)
        {
            // Precise exception termination: flush speculation and stop simulation.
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
        // User-facing register + predictor statistics dump.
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