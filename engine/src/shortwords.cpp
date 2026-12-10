#include "shortwords.hpp"

#include <algorithm>
#include <unordered_set>

ShortWordTable::ShortWordTable(const StabilizerChain& chain, const std::vector<Step>& stepList,
                               const std::vector<int>& moveOrders, int slotCount)
    : size(slotCount), steps(stepList), orders(moveOrders), tried(0) {
    for (size_t s = 0; s < steps.size(); s++) {
        stepLookup[std::make_pair(steps[s].move, steps[s].exponent)] = (int)s;
    }
    for (size_t s = 0; s < steps.size(); s++) {
        int inverseExponent = normalizeExponent(-steps[s].exponent, orders[steps[s].move]);
        inverseStep.push_back(stepLookup[std::make_pair(steps[s].move, inverseExponent)]);
    }
    const std::vector<Level>& levels = chain.levels();
    for (size_t k = 0; k < levels.size(); k++) {
        baseSlots.push_back(levels[k].base);
        orbitPoints.push_back(levels[k].orbit);
        std::vector<int> position(size, -1);
        for (size_t i = 0; i < levels[k].orbit.size(); i++) {
            position[levels[k].orbit[i]] = (int)i;
        }
        orbitPosition.push_back(position);
        std::vector<Entry> row(levels[k].orbit.size());
        int basePosition = position[levels[k].base];
        row[basePosition].present = true;
        row[basePosition].perm = makeIdentity(size);
        row[basePosition].inverse = makeIdentity(size);
        entries.push_back(row);
    }
}

void ShortWordTable::appendStep(std::vector<int>& word, int step) const {
    if (!word.empty() && steps[word.back()].move == steps[step].move) {
        int move = steps[step].move;
        int exponent = normalizeExponent(steps[word.back()].exponent + steps[step].exponent, orders[move]);
        word.pop_back();
        if (exponent != 0) {
            word.push_back(stepLookup.find(std::make_pair(move, exponent))->second);
        }
    } else {
        word.push_back(step);
    }
}

void ShortWordTable::appendWord(std::vector<int>& word, const std::vector<int>& more) const {
    for (size_t i = 0; i < more.size(); i++) {
        appendStep(word, more[i]);
    }
}

std::vector<int> ShortWordTable::invertSteps(const std::vector<int>& word) const {
    std::vector<int> result;
    for (int i = (int)word.size() - 1; i >= 0; i--) {
        result.push_back(inverseStep[word[i]]);
    }
    return result;
}

Word ShortWordTable::toWord(const std::vector<int>& word) const {
    Word result;
    for (size_t i = 0; i < word.size(); i++) {
        appendLetterMerged(result, steps[word[i]].move, steps[word[i]].exponent, orders);
    }
    return result;
}

bool ShortWordTable::offer(const Perm& perm, const std::vector<int>& word, int startLevel, int maxLength) {
    bool changed = false;
    struct Pending {
        Perm perm;
        std::vector<int> word;
        int level;
    };
    std::vector<Pending> stack;
    Pending first;
    first.perm = perm;
    first.word = word;
    first.level = startLevel;
    stack.push_back(first);

    while (!stack.empty()) {
        Pending item = stack.back();
        stack.pop_back();
        Perm current = item.perm;
        std::vector<int> currentWord = item.word;
        for (int k = item.level; k < (int)entries.size(); k++) {
            if ((int)currentWord.size() > maxLength) {
                break;
            }
            int point = current[baseSlots[k]];
            int position = orbitPosition[k][point];
            if (position < 0) {
                break;
            }
            Entry& entry = entries[k][position];
            if (!entry.present) {
                entry.present = true;
                entry.perm = current;
                entry.inverse = invertPerm(current);
                entry.word = currentWord;
                changed = true;
                break;
            }
            if (currentWord.size() < entry.word.size()) {
                Entry old = entry;
                entry.perm = current;
                entry.inverse = invertPerm(current);
                entry.word = currentWord;
                changed = true;
                Perm displaced = composePerms(old.perm, entry.inverse);
                if (!isIdentity(displaced) && k + 1 < (int)entries.size()) {
                    Pending next;
                    next.perm = displaced;
                    next.word = old.word;
                    appendWord(next.word, invertSteps(entry.word));
                    next.level = k + 1;
                    if ((int)next.word.size() <= maxLength) {
                        stack.push_back(next);
                    }
                }
                break;
            }
            current = composePerms(current, entry.inverse);
            if (isIdentity(current)) {
                break;
            }
            appendWord(currentWord, invertSteps(entry.word));
        }
    }
    return changed;
}

void ShortWordTable::seedFromBall(long long limit, int maxLength) {
    std::unordered_set<unsigned long long> seen;
    std::vector<std::pair<Perm, std::vector<int> > > frontier;
    frontier.push_back(std::make_pair(makeIdentity(size), std::vector<int>()));
    seen.insert(makeStateKey(frontier[0].first).a);
    long long count = 0;
    while (!frontier.empty() && count < limit) {
        std::vector<std::pair<Perm, std::vector<int> > > next;
        for (size_t f = 0; f < frontier.size() && count < limit; f++) {
            for (size_t s = 0; s < steps.size() && count < limit; s++) {
                Perm child = composePerms(frontier[f].first, steps[s].perm);
                unsigned long long key = makeStateKey(child).a;
                if (seen.count(key) > 0) {
                    continue;
                }
                seen.insert(key);
                std::vector<int> word = frontier[f].second;
                appendStep(word, (int)s);
                offer(child, word, 0, maxLength);
                tried++;
                count++;
                next.push_back(std::make_pair(child, word));
            }
        }
        frontier = next;
    }
}

bool ShortWordTable::runRound(int threshold, int maxLength, long long maxCandidates) {
    bool changed = false;
    std::vector<std::pair<int, int> > list;
    for (size_t k = 0; k < entries.size(); k++) {
        for (size_t i = 0; i < entries[k].size(); i++) {
            if (entries[k][i].present && !entries[k][i].word.empty()) {
                list.push_back(std::make_pair((int)k, (int)i));
            }
        }
    }
    std::stable_sort(list.begin(), list.end(), [this](const std::pair<int, int>& a, const std::pair<int, int>& b) {
        return entries[a.first][a.second].word.size() < entries[b.first][b.second].word.size();
    });

    for (size_t a = 0; a < list.size() && tried < maxCandidates; a++) {
        Entry t = entries[list[a].first][list[a].second];
        for (size_t s = 0; s < steps.size() && tried < maxCandidates; s++) {
            std::vector<int> word = t.word;
            appendStep(word, (int)s);
            if (offer(composePerms(t.perm, steps[s].perm), word, 0, maxLength)) {
                changed = true;
            }
            tried++;

            std::vector<int> conjugateWord;
            appendStep(conjugateWord, (int)s);
            appendWord(conjugateWord, t.word);
            appendStep(conjugateWord, inverseStep[s]);
            Perm conjugate = composePerms(composePerms(steps[s].perm, t.perm), steps[s].inverse);
            if (offer(conjugate, conjugateWord, 0, maxLength)) {
                changed = true;
            }
            tried++;
        }
    }

    for (size_t a = 0; a < list.size() && tried < maxCandidates; a++) {
        Entry t = entries[list[a].first][list[a].second];
        for (size_t b = a + 1; b < list.size() && tried < maxCandidates; b++) {
            Entry u = entries[list[b].first][list[b].second];
            if ((int)(t.word.size() + u.word.size()) > threshold) {
                break;
            }
            Perm tu = composePerms(t.perm, u.perm);
            Perm commutator = composePerms(composePerms(tu, t.inverse), u.inverse);
            if (isIdentity(commutator)) {
                continue;
            }
            std::vector<int> word = t.word;
            appendWord(word, u.word);
            appendWord(word, invertSteps(t.word));
            appendWord(word, invertSteps(u.word));
            if (offer(commutator, word, 0, maxLength)) {
                changed = true;
            }
            tried++;
        }
    }
    return changed;
}

void ShortWordTable::fill(long long maxCandidates, int maxWordLength) {
    seedFromBall(maxCandidates / 5, maxWordLength);
    int threshold = 8;
    while (tried < maxCandidates) {
        for (int repeat = 0; repeat < 8 && tried < maxCandidates; repeat++) {
            if (!runRound(threshold, maxWordLength, maxCandidates)) {
                break;
            }
        }
        if (threshold >= maxWordLength) {
            break;
        }
        threshold = std::min(maxWordLength, threshold * 2);
    }
}

bool ShortWordTable::factor(const Perm& g, Word& result) const {
    Perm current = g;
    std::vector<int> total;
    for (size_t k = 0; k < entries.size(); k++) {
        int point = current[baseSlots[k]];
        int position = orbitPosition[k][point];
        if (position < 0 || !entries[k][position].present) {
            return false;
        }
        const Entry& entry = entries[k][position];
        appendWord(total, invertSteps(entry.word));
        current = composePerms(current, entry.inverse);
    }
    if (!isIdentity(current)) {
        return false;
    }
    result = toWord(total);
    return true;
}

ShortWordStats ShortWordTable::stats() const {
    ShortWordStats result;
    result.levels = (int)entries.size();
    long long letters = 0;
    for (size_t k = 0; k < entries.size(); k++) {
        for (size_t i = 0; i < entries[k].size(); i++) {
            result.total++;
            if (entries[k][i].present) {
                result.present++;
                letters += (long long)entries[k][i].word.size();
                if ((int)entries[k][i].word.size() > result.longest) {
                    result.longest = (int)entries[k][i].word.size();
                }
            }
        }
    }
    if (result.present > 0) {
        result.average = (double)letters / (double)result.present;
    }
    result.candidatesTried = tried;
    return result;
}
