#pragma once
#include <vector>
#include <optional>
#include <tuple>
#include "Basics.h"

class LoadStoreQueue {

private:
    int capacity;
    int latency;
    std::vector<LSQEntry> entries;
    std::vector<std::tuple<int, int, bool>> completedBroadcasts;

    int findIndexByRobTag(int robTag) const {
        for (int i = 0; i < static_cast<int>(entries.size()); ++i) {
            if (entries[i].robTag == robTag) {
                return i;
            }
        }
        return -1;
    }

    bool olderStoreUnknownAddress(int idx) const {
        for (int i = 0; i < idx; ++i) {
            const LSQEntry& older = entries[i];
            if (!older.isLoad && !older.addressReady) {
                return true;
            }
        }
        return false;
    }

    bool canIssueLoad(int idx) {
        LSQEntry& load = entries[idx];
        if (!load.addressReady || load.issued || load.executed) {
            return false;
        }
        if (olderStoreUnknownAddress(idx)) {
            return false;
        }

        load.forwardingUsed = false;
        for (int i = 0; i < idx; ++i) {
            const LSQEntry& older = entries[i];
            if (older.isLoad || !older.addressReady) {
                continue;
            }
            if (older.address != load.address) {
                continue;
            }
            if (!older.valueReady) {
                return false;
            }
            load.forwardingUsed = true;
            load.forwardedValue = older.value;
        }
        return true;
    }

    bool canIssueStore(int idx) const {
        const LSQEntry& st = entries[idx];
        return !st.isLoad && st.addressReady && st.valueReady && !st.issued && !st.executed;
    }

    void tryMaterializeAddress(LSQEntry& e) {
        if (!e.addressReady && e.baseTag == -1) {
            e.address = e.baseValue + e.offset;
            e.addressReady = true;
        }
    }

public:
    bool has_result = false;
    int result_tag = -1;
    int result_value = 0;

    explicit LoadStoreQueue(int size = 32, int latency_cycles = 1) : capacity(size), latency(latency_cycles) {}

    bool isFull() const {
        return static_cast<int>(entries.size()) >= capacity;
    }

    bool isEmpty() const {
        return entries.empty();
    }

    int size() const {
        return static_cast<int>(entries.size());
    }

    int addEntry(OpCode op,
                 int robTag,
                 int baseTag,
                 int baseValue,
                 int offset,
                 int storeValueTag = -1,
                 int storeValue = 0,
                 bool storeValueReady = false) {
        if (isFull()) {
            return -1;
        }
        entries.emplace_back(op == OpCode::LW, robTag);
        LSQEntry& e = entries.back();
        e.baseTag = baseTag;
        e.baseValue = baseValue;
        e.offset = offset;
        if (!e.isLoad) {
            e.storeValueTag = storeValueTag;
            e.value = storeValue;
            e.valueReady = storeValueReady;
        }
        tryMaterializeAddress(e);
        cout<< "Added " << (e.isLoad ? "LOAD" : "STORE") << " entry: ROB tag=" << robTag
            << ", baseTag=" << baseTag << ", baseValue=" << baseValue << ", offset=" << offset
            << (e.isLoad ? "" : (", storeValueTag=" + to_string(storeValueTag) + ", storeValue=" + to_string(storeValue))) << endl;
        return static_cast<int>(entries.size()) - 1;
    }

    bool readyStoreValue(int robTag, int value) {
        int idx = findIndexByRobTag(robTag);
        if (idx == -1 || entries[idx].isLoad) {
            return false;
        }
        entries[idx].value = value;
        entries[idx].valueReady = true;
        entries[idx].storeValueTag = -1;
        return true;
    }

    bool canCommitLoad(int robTag) const {
        int idx = findIndexByRobTag(robTag);
        if (idx == -1) {
            return false;
        }
        const LSQEntry& load = entries[idx];
        if (!load.isLoad || !load.executed || load.hasException) {
            return false;
        }
        for (int i = 0; i < idx; ++i) {
            const LSQEntry& older = entries[i];
            if (older.isLoad) {
                continue;
            }
            if (!older.addressReady) {
                return false;
            }
            if (load.addressReady && older.address == load.address && !older.valueReady) {
                return false;
            }
        }
        return true;
    }

    bool canCommitStore(int robTag) const {
        int idx = findIndexByRobTag(robTag);
        if (idx == -1) {
            return false;
        }
        const LSQEntry& st = entries[idx];
        if (st.isLoad || !st.executed || st.hasException) {
            return false;
        }
        for (int i = 0; i < idx; ++i) {
            const LSQEntry& older = entries[i];
            if (!older.executed && !older.hasException) {
                return false;
            }
        }
        return true;
    }

    bool commitLoadByRobTag(int robTag) {
        int idx = findIndexByRobTag(robTag);
        if (idx == -1) {
            return false;
        }
        entries.erase(entries.begin() + idx);
        return true;
    }

    bool commitStoreByRobTag(int robTag, std::vector<int>& memory) {
        int idx = findIndexByRobTag(robTag);
        if (idx == -1) {
            return false;
        }
        LSQEntry st = entries[idx];
        int address = st.address;
        int value = st.value;
        if (address < 0 || address >= static_cast<int>(memory.size())) {
            return false;
        }
        memory[address] = value;
        entries.erase(entries.begin() + idx);
        return true;
    }

    void capture(int robTag, int value) {
        for (LSQEntry& e : entries) {
            if (e.baseTag == robTag) {
                e.baseTag = -1;
                e.baseValue = value;
                tryMaterializeAddress(e);
            }
            if (!e.isLoad && e.storeValueTag == robTag) {
                e.storeValueTag = -1;
                e.value = value;
                e.valueReady = true;
            }
            cout << "LSQ capture: ROB tag=" << robTag << ", value=" << value << " for entry with ROB tag=" << e.robTag << endl;
        }
    }

    void executeCycle(const std::vector<int>& memory) {
        completedBroadcasts.clear();

        for (int i = 0; i < static_cast<int>(entries.size()); ++i) {
            LSQEntry& e = entries[i];
            tryMaterializeAddress(e);
            if (e.issued || e.executed) {
                continue;
            }

            bool can_issue = e.isLoad ? canIssueLoad(i) : canIssueStore(i);
            if (!can_issue) {
                break; // issue in program order, so stop at first that can't issue
            }

            e.issued = true;
            e.remainingLatency = latency;
            break;
        }

        for (LSQEntry& e : entries) {
            if (!e.issued || e.executed) {
                continue;
            }
            e.remainingLatency--;
            cout<< "Executing " << (e.isLoad ? "LOAD" : "STORE") << " entry: ROB tag=" << e.robTag
                << ", remaining latency=" << e.remainingLatency << endl;
            if (e.remainingLatency > 0) {
                continue;
            }
            e.issued = false;
            e.executed = true;

            if (e.address < 0 || e.address >= static_cast<int>(memory.size())) {
                e.hasException = true;
                completedBroadcasts.emplace_back(e.robTag, 0, true);
                continue;
            }

            if (e.isLoad) {
                int out = e.forwardingUsed ? e.forwardedValue : memory[e.address];
                e.value = out;
                completedBroadcasts.emplace_back(e.robTag, out, false);
            } else {
                completedBroadcasts.emplace_back(e.robTag, 0, false);
            }
        }

        if (!completedBroadcasts.empty()) {
            auto [tag, val, exc] = completedBroadcasts.back();
            has_result = true;
            result_tag = tag;
            result_value = val;
        } else {
            has_result = false;
            result_tag = -1;
            result_value = 0;
        }
    }

    const std::vector<std::tuple<int, int, bool>>& getCompletedBroadcasts() const {
        return completedBroadcasts;
    }

    void flush() {
        entries.clear();
        completedBroadcasts.clear();
        has_result = false;
        result_tag = -1;
        result_value = 0;
    }
};