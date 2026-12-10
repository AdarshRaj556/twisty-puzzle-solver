#include "shortener.hpp"

#include <unordered_map>

StateKey makeStateKey(const std::vector<int>& values) {
    unsigned long long a = 1469598103934665603ULL;
    unsigned long long b = 0x9E3779B97F4A7C15ULL;
    for (size_t i = 0; i < values.size(); i++) {
        unsigned long long v = (unsigned long long)(values[i] + 1);
        a ^= v;
        a *= 1099511628211ULL;
        b += v * 0xBF58476D1CE4E5B9ULL;
        b ^= b >> 29;
        b *= 0x94D049BB133111EBULL;
        b ^= b >> 32;
    }
    StateKey key;
    key.a = a;
    key.b = b;
    return key;
}

std::vector<Step> buildSteps(const std::vector<Perm>& movePerms, const std::vector<int>& orders) {
    std::vector<Step> steps;
    for (size_t m = 0; m < movePerms.size(); m++) {
        int order = orders[m];
        if (order <= 1) {
            continue;
        }
        for (int e = 1; e <= order / 2; e++) {
            Step forward;
            forward.move = (int)m;
            forward.exponent = e;
            forward.perm = powerOfPerm(movePerms[m], e);
            forward.inverse = invertPerm(forward.perm);
            steps.push_back(forward);
            bool isOwnInverse = (order % 2 == 0) && (e == order / 2);
            if (!isOwnInverse) {
                Step backward;
                backward.move = (int)m;
                backward.exponent = -e;
                backward.perm = forward.inverse;
                backward.inverse = forward.perm;
                steps.push_back(backward);
            }
        }
    }
    return steps;
}

namespace {

struct Side {
    bool forward;
    std::vector<int> rootState;
    std::unordered_map<StateKey, int, StateKeyHash> index;
    std::vector<int> parent;
    std::vector<int> stepOf;
    std::vector<int> frontier;
};

void startSide(Side& side, bool isForward, const std::vector<int>& state) {
    side.forward = isForward;
    side.rootState = state;
    side.parent.push_back(-1);
    side.stepOf.push_back(-1);
    side.index[makeStateKey(state)] = 0;
    side.frontier.push_back(0);
}

std::vector<int> stateOfNode(const Side& side, const std::vector<Step>& steps, int node) {
    std::vector<int> path;
    for (int n = node; side.parent[n] >= 0; n = side.parent[n]) {
        path.push_back(side.stepOf[n]);
    }
    std::vector<int> state = side.rootState;
    for (int i = (int)path.size() - 1; i >= 0; i--) {
        const Step& step = steps[path[i]];
        state = applyToState(state, side.forward ? step.perm : step.inverse);
    }
    return state;
}

bool expandLevel(Side& mine, const Side& other, const std::vector<Step>& steps, int maxNodes, int& meetMine, int& meetOther,
                 bool& tooBig) {
    std::vector<int> next;
    for (size_t f = 0; f < mine.frontier.size(); f++) {
        int node = mine.frontier[f];
        std::vector<int> state = stateOfNode(mine, steps, node);
        for (size_t s = 0; s < steps.size(); s++) {
            std::vector<int> child = applyToState(state, mine.forward ? steps[s].perm : steps[s].inverse);
            StateKey key = makeStateKey(child);
            if (mine.index.count(key) > 0) {
                continue;
            }
            if ((int)(mine.parent.size() + other.parent.size()) >= maxNodes) {
                tooBig = true;
                return false;
            }
            int id = (int)mine.parent.size();
            mine.parent.push_back(node);
            mine.stepOf.push_back((int)s);
            mine.index[key] = id;
            next.push_back(id);
            std::unordered_map<StateKey, int, StateKeyHash>::const_iterator found = other.index.find(key);
            if (found != other.index.end()) {
                meetMine = id;
                meetOther = found->second;
                return true;
            }
        }
    }
    mine.frontier = next;
    return false;
}

}

ShortestResult findShortestWord(const std::vector<Step>& steps, const std::vector<int>& start, const std::vector<int>& target,
                                int maxNodes) {
    ShortestResult result;
    if (start == target) {
        result.found = true;
        return result;
    }

    Side forwardSide;
    Side backwardSide;
    startSide(forwardSide, true, start);
    startSide(backwardSide, false, target);

    int meetForward = -1;
    int meetBackward = -1;
    bool met = false;
    while (!met) {
        if (forwardSide.frontier.empty() || backwardSide.frontier.empty()) {
            result.exhausted = true;
            result.nodesUsed = (int)(forwardSide.parent.size() + backwardSide.parent.size());
            return result;
        }
        bool tooBig = false;
        if (forwardSide.frontier.size() <= backwardSide.frontier.size()) {
            met = expandLevel(forwardSide, backwardSide, steps, maxNodes, meetForward, meetBackward, tooBig);
        } else {
            met = expandLevel(backwardSide, forwardSide, steps, maxNodes, meetBackward, meetForward, tooBig);
        }
        if (tooBig) {
            result.tooBig = true;
            result.nodesUsed = (int)(forwardSide.parent.size() + backwardSide.parent.size());
            return result;
        }
    }

    std::vector<int> forwardPath;
    for (int n = meetForward; forwardSide.parent[n] >= 0; n = forwardSide.parent[n]) {
        forwardPath.push_back(forwardSide.stepOf[n]);
    }
    std::vector<int> sequence;
    for (int i = (int)forwardPath.size() - 1; i >= 0; i--) {
        sequence.push_back(forwardPath[i]);
    }
    for (int n = meetBackward; backwardSide.parent[n] >= 0; n = backwardSide.parent[n]) {
        sequence.push_back(backwardSide.stepOf[n]);
    }
    for (size_t i = 0; i < sequence.size(); i++) {
        Letter letter;
        letter.move = steps[sequence[i]].move;
        letter.exponent = steps[sequence[i]].exponent;
        result.word.push_back(letter);
    }
    result.found = true;
    result.nodesUsed = (int)(forwardSide.parent.size() + backwardSide.parent.size());
    return result;
}
