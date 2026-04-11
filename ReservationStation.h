#pragma once

#include <utility>
#include <vector>
#include "Basics.h"

class ReservationStation
{
private:
    int size;
    std::vector<RSEntry> entries;
    int cnt = 0;

public:
    explicit ReservationStation(int size);
    bool isFull();

    int addEntry(std::vector<int> &rat,
                 std::vector<int> &reg_file,
                 int rob_destination,
                 int src1_arch_reg,
                 int src2_arch_reg,
                 OpCode op,
                 bool src2_is_imm = false,
                 int imm = 0);

    void respondToBroadcast(int rob_index, int value);
    std::pair<int, RSEntry *> getReadyEntryWithIndex();
    void removeRS(int rs_id);
    void flush();
};
