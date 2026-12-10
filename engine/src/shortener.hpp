#pragma once

#include <vector>

#include "permutation.hpp"
#include "word.hpp"

struct Step {
    int move;
    int exponent;
    Perm perm;
    Perm inverse;
};

struct ShortestResult {
    bool found = false;
    bool exhausted = false;
    bool tooBig = false;
    int nodesUsed = 0;
    Word word;
};

struct StateKey {
    unsigned long long a;
    unsigned long long b;
    bool operator==(const StateKey& other) const { return a == other.a && b == other.b; }
};

struct StateKeyHash {
    size_t operator()(const StateKey& key) const { return (size_t)(key.a ^ (key.b * 0x9E3779B97F4A7C15ULL)); }
};

StateKey makeStateKey(const std::vector<int>& values);
std::vector<Step> buildSteps(const std::vector<Perm>& movePerms, const std::vector<int>& orders);
ShortestResult findShortestWord(const std::vector<Step>& steps, const std::vector<int>& start, const std::vector<int>& target,
                                int maxNodes);
