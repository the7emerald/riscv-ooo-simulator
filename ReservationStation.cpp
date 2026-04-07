#include <vector>
#include <iostream>
#include "Basics.h"

using namespace std;

class ReservationStation
{
private:
    int size;
    vector<RSEntry> entries;

public:
    ReservationStation(int size)
    {
        this->size = size;
        this->entries.resize(size);
    }

    bool addEntry(vector<int> &rat, vector<int> &reg_file, int rob_destination, int src1_arch_reg, int src2_arch_reg)
    {
        int val1 = -1, val2 = -1;
        // check rat for tags of src1 and src2.
        int src1 = rat[src1_arch_reg];
        if (src1 == -1) // src1 is ready in reg file
            val1 = reg_file[src1_arch_reg];
        int src2 = rat[src2_arch_reg];
        if (src2 == -1) // src2 is ready in reg file
            val2 = reg_file[src2_arch_reg];
        RSEntry newEntry= RSEntry(src1, src2, val1, val2, rob_destination);
        for(auto i:entries){
            if(i.available){
                i=newEntry;
                return true;
            }
        }
        return false;
    }

};