#include <iostream>
#include <vector>
#include "Basics.h"

using namespace std;

class ReorderBuffer {

    int head;
    int tail;
    int size;
    vector<ROBEntry> buffer;

    public:
        ReorderBuffer(int size) {
            this->size = size;
            this->head = 0;
            this->tail = 0;
            this->buffer.resize(size, ROBEntry());
        }

        bool isFull() {
            return (tail + 1) % size == head;
        }

        bool isEmpty() {
            return head == tail;
        }

        bool addEntry(int reg_id, int value) {
            if(isFull()) {
                cout << "ROB is full! Cannot add entry." << endl;
                return false;
            }
            tail = (tail + 1) % size;
            buffer[tail] = ROBEntry(reg_id, value);
            return true;
        }
        
        // If instructioin at head is ready, commit it and update head. UPDATE ONLY 1 INSTRUCTION PER CYCLE.
        bool updateROB() {
            if(isEmpty()) {
                cout << "ROB is empty! Cannot commit anything." << endl;
                return false;
            }
            if(buffer[head].ready) {
                // Commit the instruction at head
                cout << "Committing instruction with arch reg ID: " << buffer[head].arch_reg_id << " and value: " << buffer[head].value_int << endl;
                head = (head + 1) % size;
                return true;
            }
            cout << "Instruction at head is not ready! Cannot commit." << endl;
            return false;
        }

        // Update ROB entry after execution is completed.
        void updateEntry(int reg_id, int value) {
            for(int i = head; i != tail; i = (i + 1) % size) {
                if(buffer[i].arch_reg_id == reg_id) {
                    buffer[i].value_int = value;
                    buffer[i].ready = true;
                    cout << "Updated ROB entry for arch reg ID: " << reg_id << " with value: " << value << endl;
                    return;
                }
            }
            cout << "No matching ROB entry found for arch reg ID: " << reg_id << " to update!" << endl;
        }
};