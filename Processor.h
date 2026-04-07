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
    RegisterAliasTable* rat;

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
        rat=new RegisterAliasTable(config.num_regs, config.rob_size);
        for (int i = 0; i < config.adder_rs_size; i++)
        {
            units.emplace_back(ExecutionUnit(UnitType::ADDER, config.add_lat));
        }
        for (int i = 0; i < config.mult_rs_size; i++)
        {
            units.emplace_back(ExecutionUnit(UnitType::MULTIPLIER, config.mul_lat));
        }
        for (int i = 0; i < config.div_rs_size; i++)
        {
            units.emplace_back(ExecutionUnit(UnitType::DIVIDER, config.div_lat));
        }
        for (int i = 0; i < config.logic_rs_size; i++)
        {
            units.emplace_back(ExecutionUnit(UnitType::LOGIC, config.logic_lat));
        }
        lsq = new LoadStoreQueue();
        bp = BranchPredictor();
    }

    void loadProgram(const std::string &filename)
    {
        std::ifstream file(filename);
        if (!file.is_open())
        {
            throw std::runtime_error("Failed to open program file");
        }

        inst_memory.clear();
        std::fill(Memory.begin(), Memory.end(), 0);
        pc = 0;
        clock_cycle = 0;
        exception = false;

        auto trim = [](const std::string &s)
        {
            const auto first = s.find_first_not_of(" \t\r\n");
            if (first == std::string::npos)
                return std::string();
            const auto last = s.find_last_not_of(" \t\r\n");
            return s.substr(first, last - first + 1);
        };

        auto stripComment = [&](std::string s)
        {
            const auto pos = s.find('#');
            if (pos != std::string::npos)
                s.erase(pos);
            return trim(s);
        };

        auto toLower = [](std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c)
                           { return static_cast<char>(std::tolower(c)); });
            return s;
        };

        auto isNumber = [](const std::string &s)
        {
            if (s.empty())
                return false;
            std::size_t i = 0;
            if (s[0] == '+' || s[0] == '-')
                i = 1;
            if (i >= s.size())
                return false;
            for (; i < s.size(); ++i)
            {
                if (!std::isdigit(static_cast<unsigned char>(s[i])))
                    return false;
            }
            return true;
        };

        auto parseInt = [&](const std::string &s)
        {
            try
            {
                return std::stoi(s);
            }
            catch (...)
            {
                throw std::runtime_error("Invalid integer literal: " + s);
            }
        };

        auto parseRegister = [&](const std::string &token)
        {
            if (token.size() < 2 || (token[0] != 'x' && token[0] != 'X'))
            {
                throw std::runtime_error("Invalid register token: " + token);
            }
            int reg = parseInt(token.substr(1));
            if (reg < 0 || reg >= static_cast<int>(ARF.size()))
            {
                throw std::runtime_error("Register index out of range: " + token);
            }
            return reg;
        };

        std::unordered_map<std::string, int> codeLabels;
        std::unordered_map<std::string, int> memoryLabels;
        std::vector<std::string> programLines;
        int instructionCount = 0;
        int memoryCursor = 0;

        std::string rawLine;
        while (std::getline(file, rawLine))
        {
            std::string line = stripComment(rawLine);
            if (line.empty())
                continue;

            if (line[0] == '.')
            {
                const auto colon = line.find(':');
                if (colon == std::string::npos)
                {
                    throw std::runtime_error("Malformed memory declaration: " + line);
                }

                std::string label = trim(line.substr(1, colon - 1));
                std::string values = trim(line.substr(colon + 1));
                if (label.empty())
                {
                    throw std::runtime_error("Empty memory label declaration");
                }
                if (memoryLabels.count(label))
                {
                    throw std::runtime_error("Duplicate memory label: " + label);
                }

                memoryLabels[label] = memoryCursor;
                if (!values.empty())
                {
                    std::stringstream ss(values);
                    std::string tok;
                    while (ss >> tok)
                    {
                        if (tok == ",")
                            continue;
                        if (memoryCursor >= static_cast<int>(Memory.size()))
                        {
                            throw std::runtime_error("Program data exceeds memory size");
                        }
                        Memory[memoryCursor++] = parseInt(tok);
                    }
                }
                continue;
            }

            const auto colon = line.find(':');
            if (colon != std::string::npos)
            {
                std::string label = trim(line.substr(0, colon));
                std::string rest = trim(line.substr(colon + 1));
                if (label.empty())
                {
                    throw std::runtime_error("Empty code label declaration");
                }
                if (codeLabels.count(label))
                {
                    throw std::runtime_error("Duplicate code label: " + label);
                }
                codeLabels[label] = instructionCount;
                if (rest.empty())
                    continue;
                line = rest;
            }

            programLines.push_back(line);
            ++instructionCount;
        }

        auto resolveMemoryBase = [&](const std::string &token)
        {
            if (isNumber(token))
                return parseInt(token);
            std::string key = token;
            if (!key.empty() && key[0] == '.')
                key.erase(key.begin());
            auto it = memoryLabels.find(key);
            if (it == memoryLabels.end())
            {
                throw std::runtime_error("Unknown memory label: " + token);
            }
            return it->second;
        };

        for (const std::string &rawInstLine : programLines)
        {
            std::string normalized = rawInstLine;
            std::replace(normalized.begin(), normalized.end(), ',', ' ');
            std::replace(normalized.begin(), normalized.end(), '(', ' ');
            std::replace(normalized.begin(), normalized.end(), ')', ' ');

            std::stringstream ss(normalized);
            std::vector<std::string> tokens;
            std::string tok;
            while (ss >> tok)
                tokens.push_back(tok);
            if (tokens.empty())
                continue;

            Instruction inst{};
            inst.dest = -1;
            inst.src1 = -1;
            inst.src2 = -1;
            inst.imm = 0;
            inst.pc = static_cast<int>(inst_memory.size());

            const std::string op = toLower(tokens[0]);

            auto require = [&](std::size_t n)
            {
                if (tokens.size() < n)
                {
                    throw std::runtime_error("Malformed instruction: " + rawInstLine);
                }
            };

            if (op == "add" || op == "sub" || op == "mul" || op == "div" || op == "rem" ||
                op == "slt" || op == "and" || op == "or" || op == "xor")
            {
                require(4);
                inst.op = (op == "add") ? OpCode::ADD : (op == "sub") ? OpCode::SUB
                                                    : (op == "mul")   ? OpCode::MUL
                                                    : (op == "div")   ? OpCode::DIV
                                                    : (op == "rem")   ? OpCode::REM
                                                    : (op == "slt")   ? OpCode::SLT
                                                    : (op == "and")   ? OpCode::AND
                                                    : (op == "or")    ? OpCode::OR
                                                                      : OpCode::XOR;
                inst.dest = parseRegister(tokens[1]);
                inst.src1 = parseRegister(tokens[2]);
                inst.src2 = parseRegister(tokens[3]);
            }
            else if (op == "addi" || op == "slti" || op == "andi" || op == "ori" || op == "xori")
            {
                require(4);
                inst.op = (op == "addi") ? OpCode::ADDI : (op == "slti") ? OpCode::SLTI
                                                      : (op == "andi")   ? OpCode::ANDI
                                                      : (op == "ori")    ? OpCode::ORI
                                                                         : OpCode::XORI;
                inst.dest = parseRegister(tokens[1]);
                inst.src1 = parseRegister(tokens[2]);
                inst.imm = parseInt(tokens[3]);
            }
            else if (op == "lw" || op == "sw")
            {
                require(4);
                inst.op = (op == "lw") ? OpCode::LW : OpCode::SW;
                const int regA = parseRegister(tokens[1]);
                const int baseReg = parseRegister(tokens[3]);
                const int baseAddr = resolveMemoryBase(tokens[2]);

                if (op == "lw")
                {
                    inst.dest = regA;
                    inst.src1 = baseReg;
                    inst.imm = baseAddr;
                }
                else
                {
                    inst.src1 = regA;
                    inst.src2 = baseReg;
                    inst.imm = baseAddr;
                }
            }
            else if (op == "beq" || op == "bne" || op == "blt" || op == "ble")
            {
                require(4);
                inst.op = (op == "beq") ? OpCode::BEQ : (op == "bne") ? OpCode::BNE
                                                    : (op == "blt")   ? OpCode::BLT
                                                                      : OpCode::BLE;
                inst.src1 = parseRegister(tokens[1]);
                inst.src2 = parseRegister(tokens[2]);
                const std::string &label = tokens[3];
                auto it = codeLabels.find(label);
                if (it == codeLabels.end())
                {
                    throw std::runtime_error("Unknown branch label: " + label);
                }
                inst.imm = it->second - inst.pc;
            }
            else if (op == "j")
            {
                require(2);
                inst.op = OpCode::J;
                const std::string &label = tokens[1];
                if (isNumber(label))
                {
                    inst.imm = parseInt(label);
                }
                else
                {
                    auto it = codeLabels.find(label);
                    if (it == codeLabels.end())
                    {
                        throw std::runtime_error("Unknown jump label: " + label);
                    }
                    inst.imm = it->second - inst.pc;
                }
            }
            else
            {
                throw std::runtime_error("Unknown opcode: " + tokens[0]);
            }

            inst_memory.push_back(inst);
        }
    }

    void flush() {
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

    void stageExecuteAndBroadcast() {};

    bool stageCommit()
    {
        return rob->commitROB(exception);
    };

    bool step()
    {
        clock_cycle++;
        bool toClear = stageCommit();
        if(exception) {
            //TODO: uodate pc to the exceptionw ala insturction
            flush();
            return false; // stop execution on exception
        }
        stageExecuteAndBroadcast();
        stageDecode();
        stageFetch();
        rob->clearHeadROB(toClear);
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