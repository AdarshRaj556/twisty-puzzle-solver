#pragma once

#include <unordered_map>
#include <vector>

#include "permutation.hpp"
#include "shortener.hpp"
#include "word.hpp"

class PeepholeTable {
public:
    PeepholeTable(const std::vector<Step>& stepList, const std::vector<int>& moveOrders, int slotCount, int maxElements);

    int depth() const { return completeDepth; }
    int elementCount() const { return (int)elementPerms.size(); }
    Word improve(const Word& word, long long maxChecks) const;

private:
    std::vector<Step> steps;
    std::vector<int> orders;
    int size;
    int completeDepth;
    std::vector<Perm> elementPerms;
    std::vector<int> elementLength;
    std::vector<int> elementParent;
    std::vector<int> elementStep;
    std::unordered_map<StateKey, int, StateKeyHash> lookup;
    std::vector<int> firstOfLength;

    std::vector<int> pathOf(int element) const;
    std::vector<int> wordToSteps(const Word& word) const;
    Word stepsToWord(const std::vector<int>& sequence) const;
    bool findReplacement(const std::vector<int>& sequence, size_t start, int window, std::vector<int>& replacement) const;
};
