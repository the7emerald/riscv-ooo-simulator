#pragma once
#include <iostream>
#include <vector>
#include <string>
#include "Basics.h"
#include "ReservationStation.cpp"

class ExecutionUnit {
public:
    // per-unit reservation station
    UnitType name;
    int latency;
    
    bool has_result = false; // result flag
    bool has_exception = false; // exception flag

    ReservationStation rs;

    ExecutionUnit(UnitType t, int lat, int rs_size) : name(t), latency(lat), rs(rs_size) {}
    
    void capture(int tag, int val) {};

    void executeCycle() {};

};