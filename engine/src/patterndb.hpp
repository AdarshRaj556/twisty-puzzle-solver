#pragma once

#include <vector>

#include "permutation.hpp"
#include "shortener.hpp"

class PatternDatabase {
public:
    PatternDatabase(const std::vector<int>& trackedSlots, unsigned long long expectedEntries);

    bool build(const std::vector<Step>& steps);
    int lookup(const Perm& element) const;
    unsigned long long entryCount() const { return count; }
    int depth() const { return maxDepth; }
    int trackedCount() const { return (int)slots.size(); }
    unsigned long long memoryBytes() const { return (unsigned long long)table.size() * 8ULL; }
    const std::vector<int>& trackedSlots() const { return slots; }

private:
    std::vector<int> slots;
    std::vector<unsigned long long> table;
    int tableBits;
    unsigned long long count;
    int maxDepth;

    unsigned long long finishKey(unsigned long long key) const;
    bool insert(unsigned long long key, int distance);
    int find(unsigned long long key) const;
};

class PatternSet {
public:
    PatternSet(const std::vector<Perm>& movePerms, const std::vector<Step>& steps, int slotCount, unsigned long long memoryBudget,
               int patternCount);

    int lookup(const Perm& element) const;
    int count() const { return (int)databases.size(); }
    unsigned long long memoryBytes() const;
    const std::vector<PatternDatabase>& all() const { return databases; }

private:
    std::vector<PatternDatabase> databases;
};
