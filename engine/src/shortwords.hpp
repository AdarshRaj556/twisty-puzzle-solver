#pragma once

#include <map>
#include <utility>
#include <vector>

#include "chain.hpp"
#include "permutation.hpp"
#include "shortener.hpp"
#include "word.hpp"

struct ShortWordStats {
    int levels = 0;
    long long total = 0;
    long long present = 0;
    int longest = 0;
    double average = 0;
    long long candidatesTried = 0;
};

class ShortWordTable {
public:
    ShortWordTable(const StabilizerChain& chain, const std::vector<Step>& stepList, const std::vector<int>& moveOrders,
                   int slotCount);

    void fill(long long maxCandidates, int maxWordLength);
    bool factor(const Perm& g, Word& result) const;
    ShortWordStats stats() const;

private:
    struct Entry {
        bool present = false;
        Perm perm;
        Perm inverse;
        std::vector<int> word;
    };

    int size;
    std::vector<Step> steps;
    std::vector<int> orders;
    std::vector<int> inverseStep;
    std::map<std::pair<int, int>, int> stepLookup;
    std::vector<int> baseSlots;
    std::vector<std::vector<int> > orbitPosition;
    std::vector<std::vector<int> > orbitPoints;
    std::vector<std::vector<Entry> > entries;
    long long tried;

    void appendStep(std::vector<int>& word, int step) const;
    void appendWord(std::vector<int>& word, const std::vector<int>& more) const;
    std::vector<int> invertSteps(const std::vector<int>& word) const;
    Word toWord(const std::vector<int>& word) const;
    bool offer(const Perm& perm, const std::vector<int>& word, int startLevel, int maxLength);
    void seedFromBall(long long limit, int maxLength);
    bool runRound(int threshold, int maxLength, long long maxCandidates);
};
