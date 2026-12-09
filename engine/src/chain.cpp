#include "chain.hpp"

static const int KIND_IDENTITY = 0;
static const int KIND_MOVE = 1;
static const int KIND_PRODUCT = 2;
static const int KIND_INVERSE = 3;
static const unsigned long long LENGTH_LIMIT = 1ULL << 62;

static unsigned long long addLengths(unsigned long long a, unsigned long long b) {
    if (a > LENGTH_LIMIT - b) {
        return LENGTH_LIMIT;
    }
    return a + b;
}

StabilizerChain::StabilizerChain(const std::vector<Perm>& generatorPerms, int slotCount) : size(slotCount) {
    RecipeNode identityNode = {KIND_IDENTITY, 0, 0, 0};
    recipes.push_back(identityNode);
    for (size_t i = 0; i < generatorPerms.size(); i++) {
        orderList.push_back((int)permOrder(generatorPerms[i]));
    }
    for (size_t i = 0; i < generatorPerms.size(); i++) {
        if (isIdentity(generatorPerms[i])) {
            continue;
        }
        Element element;
        element.perm = generatorPerms[i];
        element.inverse = invertPerm(generatorPerms[i]);
        element.node = makeMoveNode((int)i);
        addStrongGenerator(element, 0);
    }
    checkAllLevels();
}

int StabilizerChain::makeMoveNode(int move) {
    RecipeNode node = {KIND_MOVE, move, 0, 1};
    recipes.push_back(node);
    return (int)recipes.size() - 1;
}

int StabilizerChain::makeProductNode(int left, int right) {
    if (left == 0) {
        return right;
    }
    if (right == 0) {
        return left;
    }
    RecipeNode node = {KIND_PRODUCT, left, right, addLengths(recipes[left].length, recipes[right].length)};
    recipes.push_back(node);
    return (int)recipes.size() - 1;
}

int StabilizerChain::makeInverseNode(int child) {
    if (child == 0) {
        return 0;
    }
    if (recipes[child].kind == KIND_INVERSE) {
        return recipes[child].left;
    }
    RecipeNode node = {KIND_INVERSE, child, 0, recipes[child].length};
    recipes.push_back(node);
    return (int)recipes.size() - 1;
}

Element StabilizerChain::multiplyElements(const Element& first, const Element& second) {
    Element result;
    result.perm = composePerms(first.perm, second.perm);
    result.inverse = composePerms(second.inverse, first.inverse);
    result.node = makeProductNode(first.node, second.node);
    return result;
}

void StabilizerChain::makeLevel(int basePoint) {
    Level level;
    level.base = basePoint;
    level.hasEntry.assign(size, false);
    level.transversal.assign(size, Element());
    level.orbit.push_back(basePoint);
    level.hasEntry[basePoint] = true;
    level.transversal[basePoint].perm = makeIdentity(size);
    level.transversal[basePoint].inverse = makeIdentity(size);
    level.transversal[basePoint].node = 0;
    levelList.push_back(level);
}

void StabilizerChain::growOrbit(int levelIndex) {
    for (size_t index = 0; index < levelList[levelIndex].orbit.size(); index++) {
        int point = levelList[levelIndex].orbit[index];
        for (size_t g = 0; g < levelList[levelIndex].generators.size(); g++) {
            int image = levelList[levelIndex].generators[g].perm[point];
            if (!levelList[levelIndex].hasEntry[image]) {
                Element grown = multiplyElements(levelList[levelIndex].transversal[point], levelList[levelIndex].generators[g]);
                levelList[levelIndex].transversal[image] = grown;
                levelList[levelIndex].hasEntry[image] = true;
                levelList[levelIndex].orbit.push_back(image);
            }
        }
    }
}

int StabilizerChain::addStrongGenerator(const Element& element, int startLevel) {
    int deepest = startLevel;
    while (deepest < (int)levelList.size() && element.perm[levelList[deepest].base] == levelList[deepest].base) {
        deepest++;
    }
    if (deepest == (int)levelList.size()) {
        int newBase = -1;
        for (int point = 0; point < size; point++) {
            if (element.perm[point] != point) {
                newBase = point;
                break;
            }
        }
        makeLevel(newBase);
    }
    for (int j = startLevel; j <= deepest; j++) {
        levelList[j].generators.push_back(element);
        growOrbit(j);
    }
    return deepest;
}

Perm StabilizerChain::siftFrom(const Perm& start, int startLevel, std::vector<int>& usedNodes) const {
    Perm current = start;
    for (int k = startLevel; k < (int)levelList.size(); k++) {
        const Level& level = levelList[k];
        int image = current[level.base];
        if (!level.hasEntry[image]) {
            return current;
        }
        usedNodes.push_back(level.transversal[image].node);
        current = composePerms(current, level.transversal[image].inverse);
    }
    return current;
}

void StabilizerChain::checkAllLevels() {
    int i = (int)levelList.size() - 1;
    while (i >= 0) {
        bool foundNew = false;
        for (size_t position = 0; !foundNew && position < levelList[i].orbit.size(); position++) {
            if (levelList[i].checkedUpTo.size() <= position) {
                levelList[i].checkedUpTo.resize(position + 1, 0);
            }
            while (!foundNew && levelList[i].checkedUpTo[position] < (int)levelList[i].generators.size()) {
                int g = levelList[i].checkedUpTo[position];
                levelList[i].checkedUpTo[position] = g + 1;
                int point = levelList[i].orbit[position];
                const Element& walkIn = levelList[i].transversal[point];
                const Element& generator = levelList[i].generators[g];
                const Element& walkBack = levelList[i].transversal[generator.perm[point]];
                Perm schreier = composePerms(composePerms(walkIn.perm, generator.perm), walkBack.inverse);
                std::vector<int> usedNodes;
                Perm leftover = siftFrom(schreier, i + 1, usedNodes);
                if (!isIdentity(leftover)) {
                    int node = makeProductNode(makeProductNode(walkIn.node, generator.node), makeInverseNode(walkBack.node));
                    for (size_t u = 0; u < usedNodes.size(); u++) {
                        node = makeProductNode(node, makeInverseNode(usedNodes[u]));
                    }
                    Element added;
                    added.perm = leftover;
                    added.inverse = invertPerm(leftover);
                    added.node = node;
                    i = addStrongGenerator(added, i + 1);
                    foundNew = true;
                }
            }
        }
        if (!foundNew) {
            i--;
        }
    }
}

BigNumber StabilizerChain::order() const {
    BigNumber total;
    for (size_t k = 0; k < levelList.size(); k++) {
        total.multiplyBy((unsigned int)levelList[k].orbit.size());
    }
    return total;
}

std::vector<int> StabilizerChain::orbitSizes() const {
    std::vector<int> sizes;
    for (size_t k = 0; k < levelList.size(); k++) {
        sizes.push_back((int)levelList[k].orbit.size());
    }
    return sizes;
}

std::vector<int> StabilizerChain::baseSlots() const {
    std::vector<int> bases;
    for (size_t k = 0; k < levelList.size(); k++) {
        bases.push_back(levelList[k].base);
    }
    return bases;
}

FactorResult StabilizerChain::factor(const Perm& g) {
    FactorResult result;
    Perm current = g;
    std::vector<int> usedNodes;
    for (int k = 0; k < (int)levelList.size(); k++) {
        const Level& level = levelList[k];
        int image = current[level.base];
        if (!level.hasEntry[image]) {
            result.failedLevel = k;
            result.baseSlot = level.base;
            return result;
        }
        usedNodes.push_back(level.transversal[image].node);
        current = composePerms(current, level.transversal[image].inverse);
    }
    if (!isIdentity(current)) {
        result.failedLevel = (int)levelList.size();
        for (int slot = 0; slot < size; slot++) {
            if (current[slot] != slot) {
                result.leftoverSlots.push_back(slot);
            }
        }
        return result;
    }
    int node = 0;
    for (size_t k = 0; k < usedNodes.size(); k++) {
        node = makeProductNode(node, makeInverseNode(usedNodes[k]));
    }
    result.inGroup = true;
    result.node = node;
    result.estimatedLength = recipes[node].length;
    return result;
}

Word StabilizerChain::expand(int root, unsigned long long maxLetters, bool& tooLong) const {
    tooLong = false;
    Word word;
    if (recipes[root].length > maxLetters) {
        tooLong = true;
        return word;
    }
    struct Frame {
        int node;
        bool inverted;
    };
    std::vector<Frame> stack;
    Frame first = {root, false};
    stack.push_back(first);
    while (!stack.empty()) {
        Frame frame = stack.back();
        stack.pop_back();
        const RecipeNode& node = recipes[frame.node];
        if (node.kind == KIND_IDENTITY) {
            continue;
        }
        if (node.kind == KIND_MOVE) {
            appendLetterMerged(word, node.left, frame.inverted ? -1 : 1, orderList);
            continue;
        }
        if (node.kind == KIND_INVERSE) {
            Frame child = {node.left, !frame.inverted};
            stack.push_back(child);
            continue;
        }
        Frame leftFrame = {node.left, frame.inverted};
        Frame rightFrame = {node.right, frame.inverted};
        if (!frame.inverted) {
            stack.push_back(rightFrame);
            stack.push_back(leftFrame);
        } else {
            stack.push_back(leftFrame);
            stack.push_back(rightFrame);
        }
    }
    return word;
}

ChainStats StabilizerChain::stats() const {
    ChainStats result;
    result.recipeNodes = (long long)recipes.size();
    for (size_t k = 0; k < levelList.size(); k++) {
        result.entries += (long long)levelList[k].orbit.size();
        result.strongGenerators += (long long)levelList[k].generators.size();
        for (size_t p = 0; p < levelList[k].checkedUpTo.size(); p++) {
            result.schreierChecks += levelList[k].checkedUpTo[p];
        }
        for (size_t i = 0; i < levelList[k].orbit.size(); i++) {
            unsigned long long length = recipes[levelList[k].transversal[levelList[k].orbit[i]].node].length;
            if (length > result.longestEstimate) {
                result.longestEstimate = length;
            }
        }
    }
    return result;
}
