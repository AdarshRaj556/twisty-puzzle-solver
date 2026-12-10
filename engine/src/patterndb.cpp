#include "patterndb.hpp"

#include <algorithm>

#include "chain.hpp"

static const int MAX_TRACKED = 32;

static unsigned long long mixValue(unsigned long long hash, unsigned long long value) {
    hash ^= value + 0x9E3779B97F4A7C15ULL + (hash << 6) + (hash >> 2);
    hash *= 0xBF58476D1CE4E5B9ULL;
    hash ^= hash >> 31;
    return hash;
}

PatternDatabase::PatternDatabase(const std::vector<int>& trackedSlots, unsigned long long expectedEntries)
    : slots(trackedSlots), tableBits(4), count(0), maxDepth(0) {
    unsigned long long wanted = expectedEntries + expectedEntries / 2 + 16;
    while ((1ULL << tableBits) < wanted) {
        tableBits++;
    }
    table.assign(1ULL << tableBits, 0ULL);
}

unsigned long long PatternDatabase::finishKey(unsigned long long key) const {
    key ^= key >> 33;
    key *= 0xC4CEB9FE1A85EC53ULL;
    key ^= key >> 33;
    return key | (1ULL << 63);
}

bool PatternDatabase::insert(unsigned long long key, int distance) {
    unsigned long long mask = (1ULL << tableBits) - 1;
    unsigned long long index = ((key >> 8) * 0x9E3779B97F4A7C15ULL) >> (64 - tableBits);
    while (true) {
        unsigned long long entry = table[index];
        if (entry == 0) {
            table[index] = (key & ~0xFFULL) | (unsigned long long)distance;
            count++;
            return true;
        }
        if ((entry & ~0xFFULL) == (key & ~0xFFULL)) {
            return false;
        }
        index = (index + 1) & mask;
    }
}

int PatternDatabase::find(unsigned long long key) const {
    unsigned long long mask = (1ULL << tableBits) - 1;
    unsigned long long index = ((key >> 8) * 0x9E3779B97F4A7C15ULL) >> (64 - tableBits);
    while (true) {
        unsigned long long entry = table[index];
        if (entry == 0) {
            return -1;
        }
        if ((entry & ~0xFFULL) == (key & ~0xFFULL)) {
            return (int)(entry & 0xFFULL);
        }
        index = (index + 1) & mask;
    }
}

int PatternDatabase::lookup(const Perm& element) const {
    unsigned long long key = 1469598103934665603ULL;
    for (size_t i = 0; i < slots.size(); i++) {
        key = mixValue(key, (unsigned long long)element[slots[i]]);
    }
    int distance = find(finishKey(key));
    if (distance < 0) {
        return maxDepth + 1;
    }
    return distance;
}

bool PatternDatabase::build(const std::vector<Step>& steps) {
    size_t t = slots.size();
    if (t == 0 || (int)t > MAX_TRACKED) {
        return false;
    }
    std::vector<unsigned short> frontier;
    for (size_t i = 0; i < t; i++) {
        frontier.push_back((unsigned short)slots[i]);
    }
    unsigned long long key = 1469598103934665603ULL;
    for (size_t i = 0; i < t; i++) {
        key = mixValue(key, (unsigned long long)slots[i]);
    }
    insert(finishKey(key), 0);

    int level = 0;
    while (!frontier.empty()) {
        std::vector<unsigned short> next;
        size_t tuples = frontier.size() / t;
        for (size_t ti = 0; ti < tuples; ti++) {
            const unsigned short* base = &frontier[ti * t];
            for (size_t s = 0; s < steps.size(); s++) {
                unsigned short child[MAX_TRACKED];
                unsigned long long childKey = 1469598103934665603ULL;
                for (size_t i = 0; i < t; i++) {
                    child[i] = (unsigned short)steps[s].perm[base[i]];
                    childKey = mixValue(childKey, (unsigned long long)child[i]);
                }
                if (insert(finishKey(childKey), level + 1)) {
                    next.insert(next.end(), child, child + t);
                }
            }
            if (count * 10ULL > (unsigned long long)table.size() * 9ULL) {
                return false;
            }
        }
        frontier.swap(next);
        level++;
        if (!frontier.empty()) {
            maxDepth = level;
        }
    }
    return true;
}

PatternSet::PatternSet(const std::vector<Perm>& movePerms, const std::vector<Step>& steps, int slotCount,
                       unsigned long long memoryBudget, int patternCount) {
    unsigned long long perPatternBytes = memoryBudget / (unsigned long long)std::max(1, patternCount);
    unsigned long long entryCap = perPatternBytes / 24ULL;
    if (entryCap < 64) {
        entryCap = 64;
    }
    std::vector<std::vector<int> > seenSets;
    for (int k = 0; k < patternCount; k++) {
        int shift = (int)(((long long)k * slotCount) / patternCount);
        std::vector<int> sigma(slotCount);
        std::vector<int> sigmaInverse(slotCount);
        for (int i = 0; i < slotCount; i++) {
            sigma[i] = (i + shift) % slotCount;
            sigmaInverse[sigma[i]] = i;
        }
        std::vector<Perm> relabeled;
        for (size_t m = 0; m < movePerms.size(); m++) {
            Perm q(slotCount, 0);
            for (int i = 0; i < slotCount; i++) {
                q[sigma[i]] = sigma[movePerms[m][i]];
            }
            relabeled.push_back(q);
        }
        StabilizerChain chain(relabeled, slotCount);
        std::vector<int> sizes = chain.orbitSizes();
        std::vector<int> bases = chain.baseSlots();
        unsigned long long product = 1;
        std::vector<int> tracked;
        for (size_t j = 0; j < sizes.size() && (int)tracked.size() < MAX_TRACKED; j++) {
            if (product * (unsigned long long)sizes[j] > entryCap) {
                break;
            }
            product *= (unsigned long long)sizes[j];
            tracked.push_back(sigmaInverse[bases[j]]);
        }
        if (tracked.size() < 2) {
            continue;
        }
        std::vector<int> sorted = tracked;
        std::sort(sorted.begin(), sorted.end());
        if (std::find(seenSets.begin(), seenSets.end(), sorted) != seenSets.end()) {
            continue;
        }
        seenSets.push_back(sorted);
        PatternDatabase database(tracked, product);
        if (database.build(steps)) {
            databases.push_back(database);
        }
    }
}

int PatternSet::lookup(const Perm& element) const {
    int best = 0;
    for (size_t i = 0; i < databases.size(); i++) {
        int value = databases[i].lookup(element);
        if (value > best) {
            best = value;
        }
    }
    return best;
}

unsigned long long PatternSet::memoryBytes() const {
    unsigned long long total = 0;
    for (size_t i = 0; i < databases.size(); i++) {
        total += databases[i].memoryBytes();
    }
    return total;
}
