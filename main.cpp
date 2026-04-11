#include <iostream>
#include <string>
#include "Processor.h"

using namespace std;

// Driver program for the out-of-order processor simulator.
//
// Responsibilities:
// 1) Parse command-line arguments.
// 2) Construct a Processor with default ProcessorConfig.
// 3) Load an assembly-like program.
// 4) Run either to completion or up to a cycle cap.
// 5) Dump final architectural registers and memory image.
int main(int argc, char* argv[]) {

    if (argc < 2) {
        cerr << "Usage: ./main <filename.s> [-cycles N]\n";
        return 1;
    }

    int max_cycles = -1;
    if (argc == 4 && string(argv[2]) == "-cycles") {
        max_cycles = stoi(argv[3]);
    }

    // Build the CPU model with default hardware parameters from ProcessorConfig.
    ProcessorConfig config;
    Processor cpu = Processor(config);
    
    try {
        // Parse source program, resolve labels, and initialize instruction/data memory.
        cpu.loadProgram(argv[1]);
    } catch (...) {
        cerr << "Failed to parse instruction file.\n";
        return 1;
    }

    int cycle_count = 0;
    // Each step corresponds to one processor cycle.
    // Internally it performs: commit -> execute/broadcast -> decode -> fetch.
    // Returns false when machine has finished or must stop on exception.
    while (cpu.step()) {
        // cpu.dumpArchitecturalState(); (Debug statement to print state every cycle in case wrong output is recieved.)
        cycle_count++;
        if (max_cycles != -1 && cycle_count == max_cycles) {
            cout << "[!] Execution halted at cycle limit: " << max_cycles << "\n";
            break;
        }
    }

    if (max_cycles == -1) {
        if (cpu.exception) {
            cout << "[+] Execution halted due to exception after " << cpu.clock_cycle << " cycles.\n";
        }
        else {
            cout << "[+] Execution complete naturally in " << cpu.clock_cycle << " cycles.\n";
        }
    }

    // Print final architectural state one more time so the terminal always
    // shows the end-of-run snapshot independent of loop exit reason.
    cpu.dumpArchitecturalState();

    // Dump full memory contents used by assignment output format.
    for (size_t i = 0; i < cpu.Memory.size(); i++) {
        cout << cpu.Memory[i] << " ";
    }
    cout << endl;
    return 0;
}