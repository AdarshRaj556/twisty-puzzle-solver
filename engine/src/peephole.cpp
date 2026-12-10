#include "peephole.hpp"

#include <algorithm>

PeepholeTable::PeepholeTable(const std::vector<Step>& stepList, const std::vector<int>& moveOrders, int slotCount, int maxElements)
    : steps(stepList), orders(moveOrders), size(slotCount), completeDepth(0) {
    long long memoryAllowed = 40000000LL / (4LL * slotCount);
    long long cap = std::min<long long>(maxElements, memoryAllowed);

    elementPerms.push_back(makeIdentity(size));
    elementLength.push_back(0);
    elementParent.push_back(-1);
    elementStep.push_back(-1);
    lookup[makeStateKey(elementPerms[0])] = 0;
    firstOfLength.push_back(0);

    size_t levelStart = 0;
    size_t levelEnd = 1;
    while (true) {
        std::vector<Perm> newPerms;
        std::vector<int> newParents;
        std::vector<int> newSteps;
        std::vector<StateKey> newKeys;
        std::unordered_map<StateKey, int, StateKeyHash> seenThisLevel;
        bool overCap = false;
        for (size_t e = levelStart; e < levelEnd && !overCap; e++) {
            for (size_t s = 0; s < steps.size(); s++) {
                Perm child = composePerms(elementPerms[e], steps[s].perm);
                StateKey key = makeStateKey(child);
                if (lookup.count(key) > 0 || seenThisLevel.count(key) > 0) {
                    continue;
                }
                seenThisLevel[key] = 1;
                newPerms.push_back(child);
                newParents.push_back((int)e);
                newSteps.push_back((int)s);
                newKeys.push_back(key);
                if ((long long)(elementPerms.size() + newPerms.size()) > cap) {
                    overCap = true;
                    break;
                }
            }
        }
        if (overCap || newPerms.empty()) {
            break;
        }
        firstOfLength.push_back((int)elementPerms.size());
        for (size_t i = 0; i < newPerms.size(); i++) {
            lookup[newKeys[i]] = (int)elementPerms.size();
            elementPerms.push_back(newPerms[i]);
            elementLength.push_back(completeDepth + 1);
            elementParent.push_back(newParents[i]);
            elementStep.push_back(newSteps[i]);
        }
        levelStart = levelEnd;
        levelEnd = elementPerms.size();
        completeDepth++;
    }
    firstOfLength.push_back((int)elementPerms.size());
}

std::vector<int> PeepholeTable::pathOf(int element) const {
    std::vector<int> reversed;
    for (int e = element; elementParent[e] >= 0; e = elementParent[e]) {
        reversed.push_back(elementStep[e]);
    }
    std::reverse(reversed.begin(), reversed.end());
    return reversed;
}

std::vector<int> PeepholeTable::wordToSteps(const Word& word) const {
    std::vector<int> sequence;
    for (size_t i = 0; i < word.size(); i++) {
        for (size_t s = 0; s < steps.size(); s++) {
            if (steps[s].move == word[i].move && steps[s].exponent == word[i].exponent) {
                sequence.push_back((int)s);
                break;
            }
        }
    }
    return sequence;
}

Word PeepholeTable::stepsToWord(const std::vector<int>& sequence) const {
    Word word;
    for (size_t i = 0; i < sequence.size(); i++) {
        appendLetterMerged(word, steps[sequence[i]].move, steps[sequence[i]].exponent, orders);
    }
    return word;
}

bool PeepholeTable::findReplacement(const std::vector<int>& sequence, size_t start, int window, std::vector<int>& replacement) const {
    Perm windowPerm = makeIdentity(size);
    for (int k = 0; k < window; k++) {
        windowPerm = composePerms(windowPerm, steps[sequence[start + k]].perm);
    }
    int bestTotal = window;
    int bestFirst = -1;
    int bestSecond = -1;
    int lastLength = (window - 1) / 2;
    if (lastLength > completeDepth) {
        lastLength = completeDepth;
    }
    int lastElement = firstOfLength[lastLength + 1];
    for (int a = 0; a < lastElement; a++) {
        Perm inverseA = invertPerm(elementPerms[a]);
        Perm rest = composePerms(inverseA, windowPerm);
        std::unordered_map<StateKey, int, StateKeyHash>::const_iterator found = lookup.find(makeStateKey(rest));
        if (found == lookup.end()) {
            continue;
        }
        int total = elementLength[a] + elementLength[found->second];
        if (total < bestTotal) {
            bestTotal = total;
            bestFirst = a;
            bestSecond = found->second;
        }
    }
    if (bestFirst < 0) {
        return false;
    }
    replacement = pathOf(bestFirst);
    std::vector<int> second = pathOf(bestSecond);
    replacement.insert(replacement.end(), second.begin(), second.end());
    return true;
}

Word PeepholeTable::improve(const Word& word, long long maxChecks) const {
    if (completeDepth < 2) {
        return word;
    }
    std::vector<int> sequence = wordToSteps(word);
    if (sequence.size() != word.size()) {
        return word;
    }
    int window = 2 * completeDepth;
    long long checks = 0;
    bool improvedAny = true;
    bool outOfWork = false;
    while (improvedAny && !outOfWork) {
        improvedAny = false;
        size_t i = 0;
        while (i + window <= sequence.size() && !outOfWork) {
            std::vector<int> replacement;
            checks++;
            if (findReplacement(sequence, i, window, replacement)) {
                sequence.erase(sequence.begin() + i, sequence.begin() + i + window);
                sequence.insert(sequence.begin() + i, replacement.begin(), replacement.end());
                improvedAny = true;
                i = (i > (size_t)window) ? i - window : 0;
            } else {
                i++;
            }
            if (checks >= maxChecks) {
                outOfWork = true;
            }
        }
        Word merged = stepsToWord(sequence);
        sequence = wordToSteps(merged);
    }
    return stepsToWord(sequence);
}
