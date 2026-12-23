# Out-of-Order Processor Simulator

A cycle-stepped C++ simulator of a 32-bit, RISC-V-like processor, developed for
COL216 Assignment 2 at IIT Delhi. It models register renaming, reservation
stations, pipelined execution units, in-order retirement through a reorder
buffer, and speculative branches with a per-instruction two-bit predictor.

The load/store queue issues memory operations in order, supports store-to-load
forwarding, and writes stores to architectural memory at commit. Arithmetic
and memory faults are reported at retirement to preserve precise exceptions.

## Build and run

Requirements: a C++17 compiler and GNU Make. The regression suite additionally
uses Bash, `file`, `iconv`, `diff`, and standard Unix utilities. Linux is the
verified environment; Windows testing requires a Bash environment such as MSYS2.
There are no third-party C++ dependencies.

```sh
make
./main programs/code1.txt
./main programs/code1.txt -cycles 20
make test
make clean
```

The default build is also available as `make compile FILE=main.cpp`. A custom
driver can replace `main.cpp` through `FILE`, and the compiler and flags can be
overridden with `CXX` and `CXXFLAGS`.

The driver prints completion or exception status, final registers, and the full
memory image. `-cycles N` limits execution for a positive integer `N`; it does
not print a trace of each cycle. The existing command-line parser expects valid
arguments. A simulated processor exception is reported in the output rather
than through a nonzero process exit code.

`Processor::loadProgram()` parses assembly directly, including labels, comments,
and data declarations. No Python preprocessing is required. The assignment's
`make run FILE=program.s` interface remains available as a compatibility check
that the input exists; it does not execute the simulator or modify the file.

## Input format

```asm
.values: 7 11
lw x1, values(x0)
lw x2, 1(x0)
add x3, x1, x2
sw x3, 2(x0)
```

Memory addresses index words in a vector, so adjacent words differ by **1**.
Each instruction also advances the PC by 1. Registers use `x0` through `x31`
with the default configuration, and `x0` remains zero. Blank lines and `#`
comments are ignored. Code labels can be branch or jump targets.

Supported instructions:

| Group | Instructions |
| --- | --- |
| Arithmetic | `add`, `sub`, `addi`, `mul`, `div`, `rem` |
| Comparison and logic | `slt`, `slti`, `and`, `or`, `xor`, `andi`, `ori`, `xori` |
| Memory | `lw`, `sw` |
| Control flow | `beq`, `bne`, `blt`, `ble`, `j` |

This is the assignment's instruction subset and exception model, rather than a
complete RISC-V implementation. It does not run compiled RISC-V binaries.

## Structure and configuration

- `src/`: parser, processor stages, execution units, ROB, RAT, RS, and LSQ.
- `include/`: public headers; `Basics.h` defines `ProcessorConfig`.
- `main.cpp`: command-line driver, kept at the root for custom-driver builds.
- `programs/`: nine sample inputs and reference outputs for inputs 1–7.
- `tests/run_tests.sh`: regression runner used by `make test`.
- [Assignment and design notes](docs/assignment-and-design.md): original course
  specification and implementation notes, retained as historical context.

`ProcessorConfig` defaults to 32 registers, 1,024 memory words, a 64-slot ROB,
and execution latencies of 1/2/4/5/4 cycles for logic/add/multiply/divide/memory.
The circular ROB reserves one slot, giving 63 usable entries. Edit the config in
a driver before constructing `Processor` to change capacities and latencies.
`Processor::step()` advances one cycle; retirement precedes execution, decode,
and fetch, with result broadcasts applied at the cycle boundary.

## Tests and status

This is an educational coursework project, published with its Assignment 2
development history. The seven supplied reference-output tests pass. The runner
normalizes UTF-16 reference files and line endings, writes details to
`output.txt`, and exits nonzero on a failed comparison or simulator error.
Inputs 8 and 9 have no reference outputs and are not regression tests.

The regression suite is limited to the supplied cases; it does not establish
complete ISA correctness or validate every hardware configuration. The original
design notes include assignment requirements and historical explanations that
should be read alongside the current implementation. No license has been added
because the repository includes course-provided material with no supplied
license.

The standalone history was extracted from `assignment2/` in the original course
repository, preserving its 26 commits, messages, authors, and timestamps. Paths
were made relative to this repository, which necessarily changes commit IDs.
The inactive original repository is recorded locally as the `backup` remote;
`origin` is the default push destination for this project.
