#include "idastar.hpp"

std::vector<std::vector<bool> > computeCommutes(const std::vector<Perm>& movePerms) {
    size_t count = movePerms.size();
    std::vector<std::vector<bool> > result(count, std::vector<bool>(count, false));
    for (size_t a = 0; a < count; a++) {
        for (size_t b = 0; b < count; b++) {
            result[a][b] = composePerms(movePerms[a], movePerms[b]) == composePerms(movePerms[b], movePerms[a]);
        }
    }
    return result;
}

namespace {

struct Search {
    const std::vector<Step>& steps;
    const std::vector<std::vector<bool> >& commutes;
    const PatternSet& patterns;
    unsigned long long nodes;
    unsigned long long maxNodes;
    bool outOfBudget;
    int foundDepth;
    std::vector<Perm> levels;
    std::vector<int> path;

    Search(const std::vector<Step>& stepList, const std::vector<std::vector<bool> >& commuteTable, const PatternSet& patternSet,
           unsigned long long budget, int maxDepth, int slotCount)
        : steps(stepList), commutes(commuteTable), patterns(patternSet), nodes(0), maxNodes(budget), outOfBudget(false),
          foundDepth(-1), levels(maxDepth + 2, Perm(slotCount, 0)), path(maxDepth + 2, 0) {}

    bool dfs(int depth, int limit, int lastMove) {
        nodes++;
        if (nodes > maxNodes) {
            outOfBudget = true;
            return false;
        }
        const Perm& current = levels[depth];
        int estimate = patterns.lookup(current);
        if (depth + estimate > limit) {
            return false;
        }
        if (estimate == 0 && isIdentity(current)) {
            foundDepth = depth;
            return true;
        }
        if (depth == limit) {
            return false;
        }
        Perm& next = levels[depth + 1];
        for (size_t s = 0; s < steps.size(); s++) {
            int move = steps[s].move;
            if (lastMove >= 0) {
                if (move == lastMove) {
                    continue;
                }
                if (move < lastMove && commutes[move][lastMove]) {
                    continue;
                }
            }
            const Perm& stepPerm = steps[s].perm;
            for (size_t i = 0; i < current.size(); i++) {
                next[i] = stepPerm[current[i]];
            }
            path[depth] = (int)s;
            if (dfs(depth + 1, limit, move)) {
                return true;
            }
            if (outOfBudget) {
                return false;
            }
        }
        return false;
    }
};

}

IdaResult idaStarSearch(const std::vector<Step>& steps, const std::vector<std::vector<bool> >& commutes, const PatternSet& patterns,
                        const Perm& start, unsigned long long maxNodes, int maxDepth) {
    IdaResult result;
    Search search(steps, commutes, patterns, maxNodes, maxDepth, (int)start.size());
    search.levels[0] = start;
    result.startEstimate = patterns.lookup(start);
    for (int limit = result.startEstimate; limit <= maxDepth; limit++) {
        if (search.dfs(0, limit, -1)) {
            result.found = true;
            result.length = search.foundDepth;
            for (int i = 0; i < search.foundDepth; i++) {
                Letter letter;
                letter.move = steps[search.path[i]].move;
                letter.exponent = steps[search.path[i]].exponent;
                result.word.push_back(letter);
            }
            break;
        }
        if (search.outOfBudget) {
            result.outOfBudget = true;
            break;
        }
    }
    result.nodes = search.nodes;
    return result;
}
