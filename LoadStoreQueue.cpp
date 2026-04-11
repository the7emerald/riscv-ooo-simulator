#include "LoadStoreQueue.h"

LoadStoreQueue::LoadStoreQueue(int size, int latency_cycles) : capacity(size), latency(latency_cycles) {}

bool LoadStoreQueue::isFull() const
{
    return static_cast<int>(entries.size()) >= capacity;
}

int LoadStoreQueue::findIndexByRobTag(int robTag) const
{
    for (int i = 0; i < static_cast<int>(entries.size()); ++i)
    {
        if (entries[i].robTag == robTag)
        {
            return i;
        }
    }
    return -1;
}

bool LoadStoreQueue::olderStoreUnknownAddress(int idx) const
{
    for (int i = 0; i < idx; ++i)
    {
        const LSQEntry &older = entries[i];
        if (!older.isLoad && !older.addressReady)
        {
            return true;
        }
    }
    return false;
}

bool LoadStoreQueue::canIssueLoad(int idx)
{
    LSQEntry &load = entries[idx];
    if (!load.addressReady || load.issued || load.executed)
    {
        return false;
    }
    if (olderStoreUnknownAddress(idx))
    {
        return false;
    }

    load.forwardingUsed = false;
    for (int i = 0; i < idx; ++i)
    {
        const LSQEntry &older = entries[i];
        if (older.isLoad || !older.addressReady)
        {
            continue;
        }
        if (older.address != load.address)
        {
            continue;
        }
        if (!older.valueReady)
        {
            return false;
        }
        load.forwardingUsed = true;
        load.forwardedValue = older.value;
    }
    return true;
}

bool LoadStoreQueue::canIssueStore(int idx) const
{
    const LSQEntry &st = entries[idx];
    return !st.isLoad && st.addressReady && st.valueReady && !st.issued && !st.executed;
}

void LoadStoreQueue::tryMaterializeAddress(LSQEntry &e)
{
    if (!e.addressReady && e.baseTag == -1)
    {
        e.address = e.baseValue + e.offset;
        e.addressReady = true;
    }
}

int LoadStoreQueue::addEntry(OpCode op,
                             int robTag,
                             int baseTag,
                             int baseValue,
                             int offset,
                             int storeValueTag,
                             int storeValue,
                             bool storeValueReady)
{
    if (isFull())
    {
        return -1;
    }
    entries.emplace_back(op == OpCode::LW, robTag);
    LSQEntry &e = entries.back();
    e.baseTag = baseTag;
    e.baseValue = baseValue;
    e.offset = offset;
    if (!e.isLoad)
    {
        e.storeValueTag = storeValueTag;
        e.value = storeValue;
        e.valueReady = storeValueReady;
    }
    tryMaterializeAddress(e);
    return static_cast<int>(entries.size()) - 1;
}

bool LoadStoreQueue::canCommitLoad(int robTag) const
{
    int idx = findIndexByRobTag(robTag);
    if (idx == -1)
    {
        return false;
    }
    const LSQEntry &load = entries[idx];
    if (!load.isLoad || !load.executed || load.hasException)
    {
        return false;
    }
    for (int i = 0; i < idx; ++i)
    {
        const LSQEntry &older = entries[i];
        if (older.isLoad)
        {
            continue;
        }
        if (!older.addressReady)
        {
            return false;
        }
        if (load.addressReady && older.address == load.address && !older.valueReady)
        {
            return false;
        }
    }
    return true;
}

bool LoadStoreQueue::canCommitStore(int robTag) const
{
    int idx = findIndexByRobTag(robTag);
    if (idx == -1)
    {
        return false;
    }
    const LSQEntry &st = entries[idx];
    if (st.isLoad || !st.executed || st.hasException)
    {
        return false;
    }
    for (int i = 0; i < idx; ++i)
    {
        const LSQEntry &older = entries[i];
        if (!older.executed && !older.hasException)
        {
            return false;
        }
    }
    return true;
}

bool LoadStoreQueue::commitLoadByRobTag(int robTag)
{
    int idx = findIndexByRobTag(robTag);
    if (idx == -1)
    {
        return false;
    }
    entries.erase(entries.begin() + idx);
    return true;
}

bool LoadStoreQueue::commitStoreByRobTag(int robTag, std::vector<int> &memory)
{
    int idx = findIndexByRobTag(robTag);
    if (idx == -1)
    {
        return false;
    }
    LSQEntry st = entries[idx];
    int address = st.address;
    int value = st.value;
    if (address < 0 || address >= static_cast<int>(memory.size()))
    {
        return false;
    }
    memory[address] = value;
    entries.erase(entries.begin() + idx);
    return true;
}

void LoadStoreQueue::capture(int robTag, int value)
{
    for (LSQEntry &e : entries)
    {
        if (e.baseTag == robTag)
        {
            e.baseTag = -1;
            e.baseValue = value;
            tryMaterializeAddress(e);
        }
        if (!e.isLoad && e.storeValueTag == robTag)
        {
            e.storeValueTag = -1;
            e.value = value;
            e.valueReady = true;
        }
    }
}

void LoadStoreQueue::executeCycle(const std::vector<int> &memory)
{
    completedBroadcasts.clear();

    for (int i = 0; i < static_cast<int>(entries.size()); ++i)
    {
        LSQEntry &e = entries[i];
        tryMaterializeAddress(e);
        if (e.issued || e.executed)
        {
            continue;
        }

        bool can_issue = e.isLoad ? canIssueLoad(i) : canIssueStore(i);
        if (!can_issue)
        {
            break;
        }

        e.issued = true;
        e.remainingLatency = latency;
        break;
    }

    for (LSQEntry &e : entries)
    {
        if (!e.issued || e.executed)
        {
            continue;
        }
        e.remainingLatency--;
        if (e.remainingLatency > 0)
        {
            continue;
        }
        e.issued = false;
        e.executed = true;

        if (e.address < 0 || e.address >= static_cast<int>(memory.size()))
        {
            e.hasException = true;
            completedBroadcasts.emplace_back(e.robTag, 0, true);
            continue;
        }

        if (e.isLoad)
        {
            int out = e.forwardingUsed ? e.forwardedValue : memory[e.address];
            e.value = out;
            completedBroadcasts.emplace_back(e.robTag, out, false);
        }
        else
        {
            completedBroadcasts.emplace_back(e.robTag, 0, false);
        }
    }
}

const std::vector<std::tuple<int, int, bool>> &LoadStoreQueue::getCompletedBroadcasts() const
{
    return completedBroadcasts;
}

void LoadStoreQueue::flush()
{
    entries.clear();
    completedBroadcasts.clear();
}
