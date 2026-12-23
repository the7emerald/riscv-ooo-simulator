#include "Processor.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace
{
// Remove leading/trailing whitespace from a line/token.
std::string trim(const std::string &s)
{
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
    {
        return std::string();
    }
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

// Remove trailing '#' comments, then trim the result.
std::string stripComment(std::string s)
{
    const auto pos = s.find('#');
    if (pos != std::string::npos)
    {
        s.erase(pos);
    }
    return trim(s);
}

// Lower-case normalization so opcode parsing is case-insensitive.
std::string toLower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c)
                   { return static_cast<char>(std::tolower(c)); });
    return s;
}

// Accept signed/unsigned decimal integer literals.
bool isNumber(const std::string &s)
{
    if (s.empty())
    {
        return false;
    }
    std::size_t i = 0;
    if (s[0] == '+' || s[0] == '-')
    {
        i = 1;
    }
    if (i >= s.size())
    {
        return false;
    }
    for (; i < s.size(); ++i)
    {
        if (!std::isdigit(static_cast<unsigned char>(s[i])))
        {
            return false;
        }
    }
    return true;
}

// Convert string literal to int and provide contextual error on failure.
int parseInt(const std::string &s)
{
    try
    {
        return std::stoi(s);
    }
    catch (...)
    {
        throw std::runtime_error("Invalid integer literal: " + s);
    }
}

// Parse tokens like x0, x1, ..., x31 and range-check against architecture.
int parseRegister(const std::string &token, int regCount)
{
    if (token.size() < 2 || (token[0] != 'x' && token[0] != 'X'))
    {
        throw std::runtime_error("Invalid register token: " + token);
    }
    const int reg = parseInt(token.substr(1));
    if (reg < 0 || reg >= regCount)
    {
        throw std::runtime_error("Register index out of range: " + token);
    }
    return reg;
}
} // namespace

void Processor::loadProgram(const std::string &filename)
{
    // Program loading is intentionally two-pass:
    // pass 1: collect labels + raw instruction text and initialize .data memory,
    // pass 2: tokenize and translate each instruction into Instruction records.

    std::ifstream file(filename);
    if (!file.is_open())
    {
        throw std::runtime_error("Failed to open program file");
    }

    // Reset Processor state before loading new program.
    // Keep this here to support running multiple programs on one Processor instance.
    flush();
    inst_memory.clear();
    std::fill(ARF.begin(), ARF.end(), 0);
    std::fill(Memory.begin(), Memory.end(), 0);
    bp = BranchPredictor();
    pc = 0;
    clock_cycle = 0;
    exception = false;

    std::unordered_map<std::string, int> codeLabels;
    std::unordered_map<std::string, int> memoryLabels;
    std::vector<std::string> programLines;
    int instructionCount = 0;
    int memoryCursor = 0;

    std::string rawLine;
    while (std::getline(file, rawLine))
    {
        std::string line = stripComment(rawLine);
        if (line.empty()) continue;
        if (line[0] == '.')
        {
            // Data declaration format: .label: v1, v2, v3 ...
            // The label stores the base address where this data begins.
            const auto colon = line.find(':');
            if (colon == std::string::npos)
            {
                throw std::runtime_error("Malformed memory declaration: " + line);
            }

            const std::string label = trim(line.substr(1, colon - 1));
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

            // Accept both space-separated and comma-separated data lists.
            std::replace(values.begin(), values.end(), ',', ' ');
            if (!values.empty())
            {
                std::stringstream ss(values);
                std::string tok;
                while (ss >> tok)
                {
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
            // Code label format: label: instruction
            // Label points to current instruction index (PC in instruction memory).
            const std::string label = trim(line.substr(0, colon));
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
            {
                continue;
            }
            line = rest;
        }

        programLines.push_back(line);
        ++instructionCount;
    }

    auto resolveMemoryBase = [&](const std::string &token)
    {
        // Supports either immediate numeric base or symbolic .label reference.
        if (isNumber(token))
        {
            return parseInt(token);
        }
        std::string key = token;
        if (!key.empty() && key[0] == '.')
        {
            key.erase(key.begin());
        }
        const auto it = memoryLabels.find(key);
        if (it == memoryLabels.end())
        {
            throw std::runtime_error("Unknown memory label: " + token);
        }
        return it->second;
    };

    for (const std::string &rawInstLine : programLines)
    {
        // Canonical tokenization: commas and memory parens are rewritten to spaces,
        // so forms like "lw x1, .arr(x2)" become regular whitespace-separated tokens.
        std::string normalized = rawInstLine;
        std::replace(normalized.begin(), normalized.end(), ',', ' ');
        std::replace(normalized.begin(), normalized.end(), '(', ' ');
        std::replace(normalized.begin(), normalized.end(), ')', ' ');

        std::stringstream ss(normalized);
        std::vector<std::string> tokens;
        std::string tok;
        while (ss >> tok)
        {
            tokens.push_back(tok);
        }
        if (tokens.empty())
        {
            continue;
        }

        Instruction inst{};
        inst.dest = -1;
        inst.src1 = -1;
        inst.src2 = -1;
        inst.imm = 0;
        // PC is assigned as instruction-memory index at insertion time.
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
            // R-type arithmetic/logic: op rd, rs1, rs2
            require(4);
            inst.op = (op == "add") ? OpCode::ADD : (op == "sub") ? OpCode::SUB
                                                : (op == "mul")   ? OpCode::MUL
                                                : (op == "div")   ? OpCode::DIV
                                                : (op == "rem")   ? OpCode::REM
                                                : (op == "slt")   ? OpCode::SLT
                                                : (op == "and")   ? OpCode::AND
                                                : (op == "or")    ? OpCode::OR
                                                                  : OpCode::XOR;
            inst.dest = parseRegister(tokens[1], static_cast<int>(ARF.size()));
            inst.src1 = parseRegister(tokens[2], static_cast<int>(ARF.size()));
            inst.src2 = parseRegister(tokens[3], static_cast<int>(ARF.size()));
        }
        else if (op == "addi" || op == "slti" || op == "andi" || op == "ori" || op == "xori")
        {
            // I-type arithmetic/logic: op rd, rs1, imm
            require(4);
            inst.op = (op == "addi") ? OpCode::ADDI : (op == "slti") ? OpCode::SLTI
                                                  : (op == "andi")   ? OpCode::ANDI
                                                  : (op == "ori")    ? OpCode::ORI
                                                                     : OpCode::XORI;
            inst.dest = parseRegister(tokens[1], static_cast<int>(ARF.size()));
            inst.src1 = parseRegister(tokens[2], static_cast<int>(ARF.size()));
            inst.imm = parseInt(tokens[3]);
        }
        else if (op == "lw" || op == "sw")
        {
            // Memory form handled as: lw rd, baseLabel(baseReg) / sw rs, baseLabel(baseReg)
            // Effective address = resolved(baseLabel) + value(baseReg)
            require(4);
            inst.op = (op == "lw") ? OpCode::LW : OpCode::SW;
            const int regA = parseRegister(tokens[1], static_cast<int>(ARF.size()));
            const int baseReg = parseRegister(tokens[3], static_cast<int>(ARF.size()));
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
            // Branch immediate stores relative displacement from current instruction.
            // Runtime target = inst.pc + inst.imm.
            require(4);
            inst.op = (op == "beq") ? OpCode::BEQ : (op == "bne") ? OpCode::BNE
                                                : (op == "blt")   ? OpCode::BLT
                                                                  : OpCode::BLE;
            inst.src1 = parseRegister(tokens[1], static_cast<int>(ARF.size()));
            inst.src2 = parseRegister(tokens[2], static_cast<int>(ARF.size()));
            const std::string &label = tokens[3];
            const auto it = codeLabels.find(label);
            if (it == codeLabels.end())
            {
                throw std::runtime_error("Unknown branch label: " + label);
            }
            inst.imm = it->second - inst.pc;
        }
        else if (op == "j")
        {
            // Jump accepts either numeric displacement or code label.
            require(2);
            inst.op = OpCode::J;
            const std::string &label = tokens[1];
            if (isNumber(label))
            {
                inst.imm = parseInt(label);
            }
            else
            {
                const auto it = codeLabels.find(label);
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

        // Materialized instruction enters instruction memory in source order.
        inst_memory.push_back(inst);
    }
}
