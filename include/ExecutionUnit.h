#pragma once
#include <queue>
#include "Basics.h"
#include "ReservationStation.h"

class ExecutionUnit
{
public:
    UnitType name;
    int latency;
    bool has_result = false;
    bool has_exception = false;
    int result_tag = -1;
    int result_value = 0;
    bool has_rs_to_remove = false;
    int rs_id_to_remove = -1;
    ReservationStation rs;

private:
    std::queue<std::pair<int, RSEntry>> active_entry;
    bool addWillOverflow(int a, int b);
    bool subWillOverflow(int a, int b);
    bool mulWillOverflow(int a, int b);
    bool divWillOverflow(int a, int b);
    bool remWillOverflow(int a, int b);

public:
    ExecutionUnit(UnitType t, int lat, int rs_size);
    void capture(int tag, int val);
    void flush();
    void executeCycle();
};