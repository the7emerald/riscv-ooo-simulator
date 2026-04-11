#pragma once
#include <vector>
#include <tuple>
#include "Basics.h"

class LoadStoreQueue
{
private:
    int capacity;
    int latency;
    std::vector<LSQEntry> entries;
    std::vector<std::tuple<int, int, bool>> completedBroadcasts;

    int findIndexByRobTag(int robTag) const;
    bool olderStoreUnknownAddress(int idx) const;
    bool canIssueLoad(int idx);
    bool canIssueStore(int idx) const;
    void tryMaterializeAddress(LSQEntry &e);

public:
    explicit LoadStoreQueue(int size = 32, int latency_cycles = 1);

    bool isFull() const;
    int addEntry(OpCode op,
                 int robTag,
                 int baseTag,
                 int baseValue,
                 int offset,
                 int storeValueTag = -1,
                 int storeValue = 0,
                 bool storeValueReady = false);
    bool canCommitLoad(int robTag) const;
    bool canCommitStore(int robTag) const;
    bool commitLoadByRobTag(int robTag);
    bool commitStoreByRobTag(int robTag, std::vector<int> &memory);
    void capture(int robTag, int value);
    void executeCycle(const std::vector<int> &memory);
    const std::vector<std::tuple<int, int, bool>> &getCompletedBroadcasts() const;
    void flush();
};