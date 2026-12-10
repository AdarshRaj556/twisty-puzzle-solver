#pragma once

#include <vector>

#include "patterndb.hpp"
#include "permutation.hpp"
#include "shortener.hpp"
#include "word.hpp"

struct IdaResult {
    bool found = false;
    bool outOfBudget = false;
    int length = 0;
    int startEstimate = 0;
    unsigned long long nodes = 0;
    Word word;
};

std::vector<std::vector<bool> > computeCommutes(const std::vector<Perm>& movePerms);

IdaResult idaStarSearch(const std::vector<Step>& steps, const std::vector<std::vector<bool> >& commutes, const PatternSet& patterns,
                        const Perm& start, unsigned long long maxNodes, int maxDepth);
