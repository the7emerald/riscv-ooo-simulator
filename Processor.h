#pragma once
#include <string>
#include <tuple>
#include <vector>
#include "Basics.h"
#include "BranchPredictor.h"
#include "ExecutionUnit.h"
#include "LoadStoreQueue.h"
#include "ReorderBuffer.h"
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

    Processor(ProcessorConfig &config);

    void loadProgram(const std::string &filename);
    void flush();
    void broadcastOnCDB(const std::vector<std::tuple<int, int, bool>> &cdb);
    void stageFetch();
    void stageDecode();
    void stageExecuteAndBroadcast(std::vector<std::tuple<int, int, bool>> &cdb);
    bool stageCommit();
    bool completed();
    bool step();
    void dumpArchitecturalState();
};