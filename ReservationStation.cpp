#include <vector>
#include <iostream>
#include "Basics.h"

using namespace std;

class ReservationStation {

    int size;
    vector<RSEntry> entries;

    public:

    ReservationStation(int size) {
        this->size = size;
        this->entries.resize(size, RSEntry());
    }

    void addEntry(int src1, int src2) {
        if(entries.size() >= size) {
            cout << "Reservation Station is full! Cannot add entry." << endl;
            return;
        }
        // check rat for tags of src1 and src2.
        
    }


};