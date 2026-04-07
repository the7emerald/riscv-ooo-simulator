#pragma once
#include <vector>
#include <optional>
#include "Basics.h"

class LoadStoreQueue {

private:
    int capacity;
    std::vector<LSQEntry> entries;

    int findIndexByRobTag(int robTag) const {
        for (int i = 0; i < static_cast<int>(entries.size()); ++i) {
            if (entries[i].robTag == robTag) {
                return i;
            }
        }
        return -1;
    }

public:
    bool has_result = false;
    int result_tag = -1;
    int result_value = 0;

    explicit LoadStoreQueue(int size = 32, int /*latency*/ = 1) : capacity(size) {}

    bool isFull() const {
        return static_cast<int>(entries.size()) >= capacity;
    }

    bool isEmpty() const {
        return entries.empty();
    }

    int size() const {
        return static_cast<int>(entries.size());
    }

    // adds LSQEntry to LSQ which 
    int addEntry(OpCode op, int robTag) {
        if (isFull()) {
            return -1;
        }
        entries.emplace_back(op == OpCode::LW, robTag);
        return static_cast<int>(entries.size()) - 1;
    }

    // returns whether effective address is ready or not. If ready, update entry address.
    bool readyAddress(int robTag, int address) {
        int idx = findIndexByRobTag(robTag);
        if (idx == -1) {
            return false;
        }
        entries[idx].address = address;
        entries[idx].addressReady = true;
        return true;    
    }

    // returns if rob has the value to be stored ready or not
    bool readyStoreValue(int robTag, int value) {
        int idx = findIndexByRobTag(robTag);
        if (idx == -1 || entries[idx].isLoad) {
            return false;
        }
        entries[idx].value = value;
        entries[idx].valueReady = true;
        return true;
    }

    // checks if it is okay to execute the store. ie. address and value is ready, and no pending stores to same address.
    bool canExecuteStore(int robTag) const {
        int idx = findIndexByRobTag(robTag);
        if (idx == -1 || entries[idx].isLoad) {
            return false;
        }
        return entries[idx].addressReady && entries[idx].valueReady;
    }

    // tries executing the load.
    std::optional<int> tryExecuteLoad(int robTag, const std::vector<int>& memory) {
        int idx = findIndexByRobTag(robTag);
        // idx should never be -1 since load should be in LSQ until it is executed, but we check just in case.
        if (idx == -1) {
            return std::nullopt;
        }

        LSQEntry& load = entries[idx];
        // if store instruction, or address not ready, or already executed, cannot execute load.
        if (!load.isLoad || !load.addressReady || load.executed) {
            return std::nullopt;
        }

        // check for older stores with same address. if found, and not ready, cannot execute. if ready, forward the value.
        for (int i = 0; i < idx; ++i) {
            const LSQEntry& older = entries[i];
            if (older.isLoad || !older.addressReady) {
                continue;
            }
            if (older.address != load.address) {
                continue;
            }
            if (!older.valueReady) {
                return std::nullopt;
            }
            load.value = older.value;
            load.executed = true;
            return load.value;
        }

        if (load.address < 0 || load.address >= static_cast<int>(memory.size())) {
            return std::nullopt;
        }

        load.value = memory[load.address];
        load.executed = true;
        return load.value;
    }

    // tries to find potential store commits. returns if head is store and is ready wrt address and value.
    std::optional<std::pair<int, int>> getCommittableStore() const {
        if (entries.empty()) {
            return std::nullopt;
        }
        const LSQEntry& head = entries.front();
        if (head.isLoad || !head.addressReady || !head.valueReady) {
            return std::nullopt;
        }
        return std::make_pair(head.address, head.value);
    }

    // commits store to memory if valid.
    bool commitStoreIfHead(std::vector<int>& memory) {
        auto store = getCommittableStore();
        if (!store.has_value()) {
            return false;
        }
        int address = store->first;
        int value = store->second;
        if (address < 0 || address >= static_cast<int>(memory.size())) {
            return false;
        }
        memory[address] = value;
        entries.erase(entries.begin());
        return true;
    }

    bool removeHead() {
        if (entries.empty()) {
            return false;
        }
        entries.erase(entries.begin());
        return true;
    }

    bool removeByRobTag(int robTag) {
        int idx = findIndexByRobTag(robTag);
        if (idx == -1) {
            return false;
        }
        entries.erase(entries.begin() + idx);
        return true;
    }

    const LSQEntry* peekHead() const {
        if (entries.empty()) {
            return nullptr;
        }
        return &entries.front();
    }

    void capture(int robTag, int value) {
        readyStoreValue(robTag, value);
    }

    // Optional helper for future integration: executes at most one ready load.
    void executeCycle(const std::vector<int>& memory) {
        has_result = false;
        result_tag = -1;
        result_value = 0;

        for (LSQEntry& e : entries) {
            if (!e.isLoad || !e.addressReady || e.executed) {
                continue;
            }
            std::optional<int> value = tryExecuteLoad(e.robTag, memory);
            if (!value.has_value()) {
                continue;
            }
            has_result = true;
            result_tag = e.robTag;
            result_value = *value;
            return;
        }
    }
};