#include <iostream>
#include <string>
#include "Processor.h"

using namespace std;
int main(int argc, char* argv[]) {

    if (argc < 2) {
        cerr << "Usage: ./main <filename.s> [-cycles N]\n";
        return 1;
    }

    int max_cycles = -1;
    if (argc == 4 && string(argv[2]) == "-cycles") {
        max_cycles = stoi(argv[3]);
    }

    ProcessorConfig config;
    Processor cpu = Processor(config);
    
    try {
        cpu.loadProgram(argv[1]);
    } catch (...) {
        cerr << "Failed to parse instruction file.\n";
        return 1;
    }

    int cycle_count = 0;
    // cpu.step() is the instruction that starts execution of the next instruction
    // cpu.step() also stops execution of the program when done.
    // set 4th argument to -1 to run to completion.
    while (cpu.step()) {
        cpu.dumpArchitecturalState();
        cycle_count++;
        if (max_cycles != -1 && cycle_count == max_cycles) {
            cout << "\n[!] Execution halted at cycle limit: " << max_cycles << "\n";
            break;
        }
    }

    if (max_cycles == -1) {
        if (cpu.exception) {
            cout << "\n[+] Execution halted due to exception after " << cpu.clock_cycle << " cycles.\n";
        }
        else {
            cout << "\n[+] Execution complete naturally in " << cpu.clock_cycle << " cycles.\n";
        }
    }

    cpu.dumpArchitecturalState();
    for (int i=0;i<cpu.Memory.size();i++) {
        cout << cpu.Memory[i] << " ";
    }
    cout << endl;
    return 0;
}