#pragma once

#include <vector>

#include "bigint.hpp"
#include "permutation.hpp"
#include "word.hpp"

struct RecipeNode {
    int kind;
    int left;
    int right;
    unsigned long long length;
};

struct Element {
    Perm perm;
    Perm inverse;
    int node = 0;
};

struct Level {
    int base = 0;
    std::vector<Element> generators;
    std::vector<bool> hasEntry;
    std::vector<Element> transversal;
    std::vector<int> orbit;
    std::vector<int> checkedUpTo;
};

struct FactorResult {
    bool inGroup = false;
    int node = 0;
    unsigned long long estimatedLength = 0;
    int failedLevel = -1;
    int baseSlot = -1;
    std::vector<int> leftoverSlots;
};

struct ChainStats {
    long long entries = 0;
    long long strongGenerators = 0;
    long long schreierChecks = 0;
    long long recipeNodes = 0;
    unsigned long long longestEstimate = 0;
};

class StabilizerChain {
public:
    StabilizerChain(const std::vector<Perm>& generatorPerms, int slotCount);

    const std::vector<Level>& levels() const { return levelList; }
    const std::vector<int>& orders() const { return orderList; }
    BigNumber order() const;
    std::vector<int> orbitSizes() const;
    std::vector<int> baseSlots() const;
    FactorResult factor(const Perm& g);
    Word expand(int node, unsigned long long maxLetters, bool& tooLong) const;
    ChainStats stats() const;

private:
    int size;
    std::vector<int> orderList;
    std::vector<Level> levelList;
    std::vector<RecipeNode> recipes;

    int makeMoveNode(int move);
    int makeProductNode(int left, int right);
    int makeInverseNode(int child);
    Element multiplyElements(const Element& first, const Element& second);
    void makeLevel(int basePoint);
    void growOrbit(int levelIndex);
    int addStrongGenerator(const Element& element, int startLevel);
    Perm siftFrom(const Perm& start, int startLevel, std::vector<int>& usedNodes) const;
    void checkAllLevels();
};
