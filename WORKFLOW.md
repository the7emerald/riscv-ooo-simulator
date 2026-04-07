## How processor works


### RAT
- maps arch reg to rob id --- -1 if not mapped
- on decode, if source arch reg mapped to rob id, get the value from rob if ready, else get the rob id to wait for it
- on decode, if dest arch reg mapped to rob id, mark that rob entry as invalid (since new instruction will write to it)
- on commit, if dest arch reg mapped to rob id, map the arch reg to -1 and clear the rob entry (since instruction has committed and value is now visible to future instructions)
- on flush, clear the RAT (mark all arch reg as unmapped)


### ROB
- circular buffer with head and tail pointers
- on decode, allocate a new entry at tail with dest arch reg, mark it as not ready and valid, and store the pc for exception handling. Update tail pointer. If full, stall
- on execute, when instruction finishes execution, mark the corresponding rob entry as ready and store the value if it's a register write instruction
- on commit, check the head of the ROB, if it's ready, commit the instruction (update architectural state, free the ROB entry, and move head pointer), else stall
- on flush, clear the ROB (mark all entries as invalid and move head and tail pointers to the start)

### RS
- on decode, allocate an entry with source operand values or rob ids to wait for, and dest rob id
- on execute, when an instruction finishes execution, broadcast the result to all RS entries waiting for that dest rob id, and mark them as ready if both operands are now ready
- on flush, clear the RS (mark all entries as invalid)

### LSQ
- stores a queue of load and store instructions in program order, with source operand values or rob ids to wait for, and dest rob id for stores
- on decode, allocate an entry for load/store with source operand values or rob ids to wait for, and dest rob id for store
- on execute, when a load/store instruction finishes execution, mark the corresponding LSQ entry as ready and store the value if it's a store instruction
- on commit, check the head of the LSQ, if it's a store and ready, commit the store (update memory and free the LSQ entry), else stall. For loads, just free the LSQ entry on commit since the value is already available to future instructions through the ROB
- on flush, clear the LSQ (mark all entries as invalid)
