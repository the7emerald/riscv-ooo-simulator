# Assignment 2: Out-of-Order Execution

Having seen the RISC-V ISA and pipelined processor implementation, we now move to improving the efficiency of processors by allowing instructions to execute *out of program order*. A common way to do this is by using **Reservation Stations**, **Register Alias Table** and multiple **execution units**.

However, allowing this makes it difficult to deal with exceptions, such as when an instruction causes division by zero. In such a scenario, we want to be able to preserve the architectural state until right before the exception-causing instruction, and then report the instruction which caused the exception. 

So, the architectural state during program execution should be modified strictly in program order. The way to support this is to use **Reorder Buffers**.

## Problem Statement

Implement the (32-bit) out-of-order processor with precise exceptions, utilizing a register alias table, per-execution-unit reservation stations and a reorder buffer. 

You can also implement a compiler which translates the input RISC-V file to a format that is easier for your C++ code to read.

The provided starter code will give you the framework within which to work. Feel free to add members to each class, but do not remove any existing ones.

The number of registers, reorder buffer size, reservation station entries per unit, execution latencies and memory size will be passed as a configurable input to the Processor class.

The program counter, register file and memory must be updated in order and in strict compliance with the given semantics as these will be used to autograde your submission. Some testcases will be released in order to help you cross-check your implementation.

## RISC-V ISA
We will pretend that the instructions are executing on a 32-bit machine. For this reason, none of the code given to you will have `immediate` values that do not fit in 32 bits. Furthermore, exceptions will be designed based around this assumption. We will also introduce exceptions not present in typical RISC-V hardware in order to test the correctness of your precise exception handling.

You need to support the following instructions/syntax:

1. Labelled memory allocation of the form
    ```
    .A: 1 2 3 4 
    ```

2. Memory instructions: `lw`, `sw` 

    (These execute on the **LoadStoreQueue** unit)
    ```
    lw x4, B(x1)
    sw x5, C(x1)
    ```
    These will involve interacting with `Memory[i]`. If an attempt is made to access an address outside `Memory`, raise an exception.

    More details on this follow in the architectural description.


    Note that unlike a real program, our memory is simply positions in an array, so rather than +4 to go to the next item, it would simply be +1. Memory addresses will start from 0. 

3. Mathematical operations (for each of these, if the result exceeds 2**31-1 or is lower than -2\**31, raise an exception): 

    (On **Adder** unit)
    - `add`
    - `sub`
    - `addi`: Addition with immediate

    (On **Multiplier** unit)
    - `mul`
    
    (On **Divider** unit)
    - `div`: Integer division. If second operand is 0, raise an exception
    - `rem`: Remainder after dividing. If second operand is 0, raise an exception

4. Logical operations (for all of these, __no exceptions__ are raised)

    (On **Adder** unit)
    - `slt`: Set output bit to 1 if operand 1 < operand 2
    - `slti`: Set-less-than with immediate

    (On **Logic** unit)
    - `and`
    - `or`
    - `xor`
    - `andi`
    - `ori`
    - `xori` 

5. Branch operations
    - `j`: Unconditional jump. Not dispatched to any execution unit.

    (Resolved on **Branch** unit)
    - `beq`: Branch if equal.
    - `bne`: Branch if not equal.
    - `blt`: Branch if first operand is less than the second.
    - `ble`: Branch if first operand is less than or equal to the second.

    For this purpose, your compiler must support labels which will be used the compute the `immediate` for these branch instructions.

    ```
    loop:
        addi x1, x1, 1
        beq x1, x2, loop
    ```

Finally, you should also be able to ignore blank lines and comments (which will start with a `#`). Ideally after preprocessing, each increment to the PC should correspond to moving to the next instruction.

Note that you do not have to implement any of these operations bit-wise, you can simply use built-in C++ operations to compute the result after the required number of cycles have elapsed.

## Processor Design
The C++ class has the following members that need to be maintained accurately: `pc` corresponding to the Program Counter (incremented by 1 per instruction), `ARF` (register file) and the `exception` boolean (which is set in case of an exception). You must also implement the BranchPredictor `bp`. Of course, to implement Tomasulo's algorithm correctly, you also need the Register Alias Table (`RAT`), a Reorder Buffer (`ROB`) and a Reservation Station (`RS`) for each execution unit and the LoadStoreQueue (`LSQ`).

The processor is pipelined with 4 stages: Fetch, Decode, Execute/Broadcast and Commit.

Though we will execute instructions out-of-order, the most important thing to keep in mind that all changes affecting architectural state must occur in the Commit stage, using the reorder buffer to ensure changes occur in program order. This means that all writes to memory, writes to registers, exception detection, branch resolution/flushes can only occur in the Commit stage. 

`Fetch`: Fetches the instruction at `pc`. Determines the next `pc` via prediction using the `BranchPredictor bp`.

`Decode`: Decodes the instruction. Allocates an ROB entry. Also allocates the reservation station entries and updates the register alias table, if required for the instruction. Keep in mind that if the reservation station of the target unit is full, or the ROB is full, then the instruction needs to wait. Note that _every_ instruction must have an _ROB_ entry allocated.

`Execute`: All execution units/load store queue process their inputs. Note that all execution units are _also pipelined_, which means they can be processing results for multiple instructions at a time, as long as these instructions are in different stages of the units' pipeline. At the start of each cycle, the unit checks its reservation station and starts executing the oldest entry (corresponding to the oldest instruction) that is ready to be executed.
The latency of each execution unit is provided in the given config. For the Branch unit, the latency used should be **the same as the Adder unit**. 

If any instructions are completed on any units, the units broadcast the computation result at the end of that very cycle (before the start of the next cycle) to all other stations/the ROB (so that they can perform tag managing and use the result). We assume a Common Data Bus of sufficient width, so that even if multiple units finish their execution in the same cycle, they can all broadcast their results. All Reservation Station entries are immediately deallocated once they are no longer needed at this time as well. (To be clear: A unit deallocates a Reservation Station entry **only after** the computation for that corresponding instruction has been completed on the unit)

Finally, the `LSQ` is unique in the sense that it can only execute in **sequential order**, that is, the `LSQ` does **not** execute instructions dispatched to it out-of-order. This is because Memory addresses are not aliased like registers, and therefore cannot be handled out-of-order like registers. 
Any Load-After-Store hazards do not cause any stalls; because the instructions execute in-order, an uncommitted Store instruction forwards its data to a Load instruction **right before the Load instruction does the CDB broadcast** (IE, the forwarding *does not decrease the latency* of the Load instruction, but merely ensures correctness. 

All exceptions are only detected in the final cycle of the execution of the instruction. In such a case, the execution unit/load store queue sets the `exception` flag when broadcasting the result, which is passed on to the ROB entry for the instruction. The exception propagates to the Processor's `exception` bit ONLY AT THE TIME OF RETIREMENT of the instruction in the ROB (otherwise, branch mispredictions could trigger false exceptions).

`Commit`: The commit stage retires instructions / finally transfers their effects to the architectural elements, like writes to memory/registers, checking correctness of branch prediction or raising an exception. In the case of a branch misprediction, the entire pipeline needs to be flushed and the PC is set to the correct 'next instruction' (IE, if instruction at PC x was the branch and was wrongly predicted taken, after the flush when x is in the commit stage, in the next cycle the instruction fetched should be PC x+1). In the case that the commit stage of an instruction detects an exception, it should set the PC to the PC of the instruction that generated the exception, set the `exception` boolean, flush the rest of the pipeline and halt execution (do not commit anything).

In general, execution should be halted at the end of a cycle at which the ROB is empty and no more instructions are left to be processed. This can be done by returning `false` in the `Processor::step`` function, each call to which should execute exactly one cycle of the CPU as per the given specifications. The CPU will be stepped one cycle at a time and architectural state will be checked every cycle.

## Architectural Details

### Program Counter
The `pc` variable should be maintained as specified for correctness when exceptions occur. The PC starts from 0 (on the first instruction). Empty lines, comments, memory declarations, et cetera do not count as instructions and thus the PC should not be incremented because of these. It is recommended to preprocess and load the instructions into the provided `inst_memory` vector and index into it using the PC.

### Register File
The register file is simply a vector `ARF` in the `Processor` that is indexed normally. Remember that the `x0` register in RISC-V always remains 0 regardless of writes to it. (So x0 will always be up-to-date architecturally. The x0 register is simply asserted to 0 as soon as it is changed- no change to it is ever seen architecturally)
Note that we will never give a register name that does not exist (eg. x100) so no need to think of exception handling for this.

### Memory
The Memory is a vector whose size will be specified via the config. It can be populated using a given source code file by declaring memory labels and their space-separated contents as mentioned in the ISA section. **Unpopulated sections of Memory should be zero'ed out at program start.** Memory will be indexed like a normal vector as well, IE lw x1 A(x1) should load the data from the memory address of A + 1, that is, the next entry in the vector from where A started.
The data of multiple memory labels declared in the code should be filled sequentially on program load. That is,
```
.A: 1 2 3
.B: 4 5 6
```
should populate `Memory[0] = 1`, `Memory[1] = 2`, `Memory[2] = 3`, `Memory[3] = 4`, `Memory[4] = 5` and `Memory[5] = 6`. Any references to A and B should be appropriately replaced with 0 or 3 while preprocessing the code. The given memory to populate will never exceed the amount of memory given in the config. 
If an instruction attemps to access an out of bounds memory address, an exception should be raised.

### Branch Predictor
The Branch Predictor is a per-instruction 2-bit saturating counter. 
State 0- Starting state. Predict taken.
State 1- Predict taken.
State 2- Predict not taken.
State 3- Predict not taken.

The predictor is updated during the commit stage of a branch instruction. These updates change the state of the branch predictor for _that particular instruction_. The transitions are:
```
State 1 -if branch was taken-> State 0
State 2 -if branch was taken-> State 1
State 3 -if branch was taken-> State 2
State 0 -if branch was not taken-> State 1
State 1 -if branch was not taken-> State 2
State 2 -if branch was not taken-> State 3
```
In any other cases the state remains the same.

## Submission & Grading Instructions

To ensure your processor can be accurately tested by the auto-grader, you must provide a `Makefile` at the root of your repository. 

We have provided a sample `main.cpp` file. This file demonstrates which members and methods of your `Processor` class the auto-grader will interface with. Ensure your class structure is compatible with this file.

### Required Makefile Targets

Your `Makefile` must support the following exact commands:

**1. Compilation**
```bash
make compile FILE=<filename.cpp>
```
- **Action:** Compiles your core processor code alongside the provided C++ file in the `FILE` argument.
- **Output:** Must produce an executable named exactly `main`.


**2. Preprocessing**
```bash
make run FILE=<filename.s>
```
- **Action:** Takes the provided RISC-V assembly text file and performs any necessary text-based preprocessing (e.g., label replacement, pseudo-instruction translation).
- **Output:** Writes the preprocessed assembly back into the original text file.


**Execution Format**

Once compiled and preprocessed, the auto-grader will execute your simulator using the following format:
```bash
./main <filename.s> [additional_args...]
```
We will pass this `filename.s` as argument to the `Processor::loadProgram()` function. You do not have to write any `main()` function or worry about any command line argument handling.

<br>

___
___

<br>

# README for the Processor Simulator

## Running Logic
On execution, the `main` function will create an instance of the `Processor` class and call the `loadProgram()` method with the preprocessed assembly file as an argument. 
### loadProgram()

`loadProgram()` performs a two-pass parse. In pass 1, it strips comments/whitespace, records code labels, fills memory labels and data into `Memory`, and stores clean instruction lines.
In pass 2, each normalized line is converted into an `Instruction` object and pushed into `inst_memory`.
The key PC relation is: `inst.pc` is assigned as `inst_memory.size()` at insertion, so every instruction carries its own static PC equal to its index in `inst_memory`.
At runtime, `Processor::pc` is the dynamic fetch pointer, while each instruction's stored `inst.pc` is used for branch target computation (`pc + imm`), ROB metadata, prediction checks, and precise exceptions.

## Program Flow from `main()` to Pipeline

### 1) `main()` flow

1. Parse CLI arguments: required program file, optional `-cycles N`.
2. Build `ProcessorConfig`, construct `Processor`.
3. Call `cpu.loadProgram(file)`.
4. Repeatedly call `cpu.step()` (one cycle per call).
5. Dump architectural state every cycle and stop on completion/exception/cycle-limit.

### 2) Why `step()` runs in this exact order

In `Processor::step()`, the order is:

1. `stageCommit()`
2. `stageExecuteAndBroadcast(cdb)`
3. `stageDecode()`
4. `stageFetch()`
5. RS removal for finished unit entries
6. `rob->clearHeadROB(toClear, ARF, rat)`
7. `broadcastOnCDB(cdb)`

This order is intentional and should be preserved.

1. `Commit` must be first because commit checks the ROB head (oldest instruction), including branch correctness and precise exception behavior before allowing new speculative front-end work.
2. ROB branch correctness check must happen before fetch, because if the head branch is wrong, we must flush and redirect `pc` before fetching another instruction.
3. Execute then decode/fetch models one-cycle staging: results produced in execute are broadcast at end-of-cycle, so decode this cycle does not consume them combinationally.

If the order is changed, behavior changes:

1. If fetch runs before commit, a mispredicted branch at ROB head can allow one more wrong-path fetch/decode before flush.
2. If decode runs before commit flush decisions, we may allocate ROB/RS/LSQ entries for instructions that must be squashed immediately.
3. If broadcast is made visible too early (before decode decisions), decode can observe same-cycle values, changing timing and dependency behavior vs. your current model.

### 3) Important stress point: what if commit runs after execute?

This is exactly the case to avoid in your current design.

1. Suppose the ROB head is a branch whose actual outcome is known and indicates misprediction.
2. If execute/decode/fetch happen first and commit happens later, younger wrong-path work can be issued in the same cycle.
3. Those younger instructions may enter RS/LSQ/ROB and may even execute enough to produce CDB writes before the flush is recognized.
4. Commit-first avoids this by detecting the flush condition early and short-circuiting the rest of the cycle (`control_hazard_flush` path).

In short: **running commit after execute increases wrong-path speculative pollution in the same cycle and complicates precise control recovery.**

### 4) Why ROB head clear and CDB fanout happen after staging

In your code, `toClear` is computed at cycle start, but actual head-clear is done later (`clearHeadROB`) and CDB is also applied at the end (`broadcastOnCDB`).

This gives a clean cycle boundary:

1. Stage decisions are made from a stable beginning-of-cycle snapshot.
2. Architectural writes (ARF/RAT unmap by commit clear) happen only after this cycle's execute/decode/fetch work is staged.
3. CDB updates to RS/LSQ/ROB are visible for the next cycle's decisions, preventing same-cycle feedback loops.

## Core Structures (Detailed)

### Reorder Buffer (ROB)

Purpose: enforce in-order retirement, precise exceptions, and commit-time branch validation.

Key storage:

1. Circular buffer (`buffer`) with `head` (commit candidate) and `tail` (next allocation).
2. One-slot-empty full policy (`(tail+1)%size == head`).

`ROBEntry` attributes and role:

1. `pc`: original instruction PC for exception/branch correction.
2. `ready`: result/status is available from execution/LSQ.
3. `value`: produced value (or branch predicate bit).
4. `arch_reg_id`: architectural destination register (`-1` for no register write).
5. `raiseException`: set by execution/LSQ, consumed at commit for precise exception.
6. `op`, `imm`, `predicted_next_pc`: commit-time branch validation metadata.
7. `valid`: compatibility/debug marker.

Important methods:

1. `allocateEntry(...)`: reserves a tag used by RAT/RS/LSQ.
2. `updateEntry(tag, value, exception)`: CDB/LSQ marks entry ready.
3. `commitROB(...)`: decides commit vs flush/exception signal (does not clear head itself).
4. `clearHeadROB(...)`: performs architectural register writeback and RAT unmap if mapping still points to head tag.
5. `flushBuff()`: clears speculative ROB state.

### Load Store Queue (LSQ)

Purpose: enforce in-order memory issue semantics, forwarding, and commit-time memory safety.

Queue behavior:

1. Entries are inserted in program order.
2. Issue is in order: first blocked memory op stalls younger memory issue.
3. Load/store completion broadcasts ROB-tagged results/status.
4. Actual store write to `Memory` occurs only at commit.

`LSQEntry` attributes and role:

1. `isLoad`: load vs store kind.
2. `baseTag`, `baseValue`: effective-address base dependency/value.
3. `storeValueTag`: pending store-data dependency.
4. `offset`, `address`, `addressReady`: effective address construction state.
5. `value`, `valueReady`: load result or store data readiness.
6. `robTag`: owning ROB tag.
7. `issued`, `executed`, `remainingLatency`: timing pipeline state.
8. `forwardingUsed`, `forwardedValue`: load-from-older-store forwarding metadata.
9. `hasException`: memory fault flag (out-of-bounds).

### Register Alias Table (RAT)

Purpose: rename architectural registers to latest in-flight ROB producer.

State:

1. `rat_table[arch_reg] = rob_tag`.
2. `-1` means architectural register is currently committed and directly readable from `ARF`.

Key behavior:

1. Decode updates mapping for destination registers.
2. Commit clears mapping only if the committing tag is still the latest producer.
3. Flush resets all mappings to `-1`.

### Reservation Stations (RS, per Execution Unit)

Purpose: hold renamed ops until operands are ready, then issue oldest-ready op to that unit.

`RSEntry` attributes and role:

1. `op`: operation class.
2. `rob_op1`, `rob_op2`: operand producer tags (`-1` means value ready).
3. `value_op1`, `value_op2`: materialized operands.
4. `rob_destination`: destination ROB tag.
5. `rs_id`: stable entry id used for deferred removal.
6. `A`: scratch/immediate field.
7. `ready`, `executing`: scheduling state.

Key behavior:

1. On insert, RAT snapshot determines per-source tag/value.
2. CDB broadcast resolves matching tags (`respondToBroadcast`).
3. Unit picks oldest ready non-executing entry (`getReadyEntryWithIndex`).
4. Entry is removed only after result production is staged.

### Stall handling style in this codebase

Most stalls are implemented by early `return` without mutating further stage state:

1. Decode returns if ROB full, target RS full, or LSQ full.
2. Commit returns if LSQ says head memory op cannot safely commit.
3. Fetch returns if front-end latch occupied or `pc` out of range.
4. LSQ issue loop stops (`break`) at first blocked in-order candidate.

This makes stalls explicit and easy to reason about for viva discussion.

## Stage Logic Deep Dive

### Commit Logic

`stageCommit()` inspects ROB head and enforces memory/control correctness before architectural updates.

Memory-specific handling at ROB head:

1. `LW` head: requires `head->ready` and `lsq->canCommitLoad(head_tag)`.
2. `SW` head: requires `head->ready` and `lsq->canCommitStore(head_tag)`.
3. If LSQ commit condition fails, commit stage stalls (`return false`).

What prevents `lw/sw` from executing/retiring?

1. Execution-side (LSQ issue): unresolved base tag/address, unresolved store-data (for store), unknown older store address (for load), unresolved same-address older store value (for load).
2. Commit-side: `executed==false`, memory fault (`hasException`), or unresolved ordering constraints in older LSQ entries.

`commitROB(...)` decision behavior:

1. If ROB empty: no commit.
2. If head `raiseException`: set processor exception info (precise fault at head PC), no commit.
3. If head ready and branch: compute actual target (`taken ? pc+imm : pc+1`), compare with `predicted_next_pc`, update predictor.
4. If branch was wrong: signal `should_flush=true` and corrected `pc`.
5. If head ready and no blocking condition: return `to_clear=true`.

When flush is requested, `Processor::flush()` clears ROB, RAT, all unit RS state, LSQ, and front-end latches. This is why we say commit controls whether speculative state survives.

For memory retire actions after `to_clear`:

1. `LW`: `lsq->commitLoadByRobTag(head_tag)` just removes LSQ entry (value already went to ROB through CDB).
2. `SW`: `lsq->commitStoreByRobTag(head_tag, Memory)` performs actual architectural memory write.

### Execute and Broadcast

`stageExecuteAndBroadcast(cdb)` advances each execution unit and LSQ by one cycle and accumulates all completed results in `cdb`.

Execution unit timing model:

1. Each unit has fixed `latency` and an internal queue pre-filled with `latency-1` bubbles.
2. A ready RS entry is marked executing and inserted into this queue.
3. Effectively, the op spends `n-1` cycles in pipeline delay and computes/publishes on the final cycle.
4. Arithmetic exceptions (overflow/div-by-zero, etc.) are raised with the produced ROB tag.

If a unit/LSQ completes, it contributes `(rob_tag, value, has_exception)` to CDB payload.

### CDB behavior in your implementation

`broadcastOnCDB(cdb)` loops over every broadcast and fans out to all consumers:

1. All execution units call `capture(tag, value)` so their RS entries can resolve operands.
2. LSQ calls `capture(tag, value)` to resolve base/store-data dependencies.
3. ROB calls `updateEntry(tag, value, has_exception)` to mark instruction ready/exception.

This is exactly the central bus mental model to remember for viva: one broadcast updates every waiting structure for that tag.

### Decode (long-form flow)

Decode first moves fetched instruction into decode latch (if needed), then processes one decode candidate.

1. Select destination execution unit class based on opcode (`ADDER`, `MULTIPLIER`, `DIVIDER`, `LOGIC`, `BRANCH`, or LSQ for `LW/SW`).
2. Check capacity constraints before allocation:
3. ROB must have space for every instruction.
4. Target RS must have space for non-memory ops.
5. LSQ must have space for memory ops.
6. If any required structure is full, decode stalls by returning immediately.
7. Allocate ROB entry first and use returned ROB tag as the destination tag for downstream structures.
8. Save branch metadata in ROB (`op`, `imm`, `predicted_next_pc`) for commit-time validation.
9. Build RAT and ARF snapshots; if a source RAT tag points to an already-ready ROB entry, materialize value immediately (dependency folding optimization in your code).

`J` handling is intentionally different:

1. Jump PC redirection is already done in fetch.
2. Decode allocates ROB entry so in-order retirement is still preserved.
3. It marks that ROB entry ready directly and returns (no RS/LSQ dispatch).

Dispatch path after that:

1. For `LW/SW`, create LSQ entry with base/store dependency tags/values.
2. For non-memory ops, create RS entry with source tags/values.
3. For register-writing ops (`dest > 0`), update RAT mapping to this ROB tag only after successful dispatch.
4. Clear decode latch when dispatch succeeds.

### Fetch

Fetch is simple and single-width:

1. If fetch latch is occupied, stall.
2. If `pc` out of instruction memory range, no fetch.
3. Read `inst_memory[pc]`, set fetch latch.
4. Predict next PC for conditional branches via branch predictor.
5. For `j`, unconditionally set next `pc = inst.pc + imm`.
6. For non-control ops, next `pc = inst.pc + 1`.
7. Store predicted next PC with fetched instruction so commit can later verify correctness.

## Quick Summary

1. Every instruction gets ROB entry; commit is the only path to architectural state change.
2. PC has two roles: dynamic fetch `Processor::pc` and per-instruction static `inst.pc`.
3. Commit-first is critical for precise control/exception behavior and to avoid wrong-path same-cycle pollution.
4. LSQ enforces in-order memory issue/commit and supports load forwarding from older stores.
5. CDB is the dependency wakeup backbone: RS + LSQ + ROB all listen to it.


