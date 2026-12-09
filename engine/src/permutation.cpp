#include "permutation.hpp"

Perm makeIdentity(int size) {
    Perm result;
    for (int i = 0; i < size; i++) {
        result.push_back(i);
    }
    return result;
}

Perm composePerms(const Perm& first, const Perm& second) {
    Perm result;
    for (size_t i = 0; i < first.size(); i++) {
        result.push_back(second[first[i]]);
    }
    return result;
}

Perm invertPerm(const Perm& perm) {
    Perm result(perm.size(), 0);
    for (size_t i = 0; i < perm.size(); i++) {
        result[perm[i]] = (int)i;
    }
    return result;
}

bool isIdentity(const Perm& perm) {
    for (size_t i = 0; i < perm.size(); i++) {
        if (perm[i] != (int)i) {
            return false;
        }
    }
    return true;
}

static long long greatestCommonDivisor(long long a, long long b) {
    while (b != 0) {
        long long rest = a % b;
        a = b;
        b = rest;
    }
    return a;
}

long long permOrder(const Perm& perm) {
    long long order = 1;
    std::vector<bool> seen(perm.size(), false);
    for (size_t start = 0; start < perm.size(); start++) {
        if (seen[start]) {
            continue;
        }
        long long cycleLength = 0;
        int current = (int)start;
        while (!seen[current]) {
            seen[current] = true;
            current = perm[current];
            cycleLength++;
        }
        order = order / greatestCommonDivisor(order, cycleLength) * cycleLength;
    }
    return order;
}

Perm powerOfPerm(const Perm& perm, int exponent) {
    Perm base = perm;
    if (exponent < 0) {
        base = invertPerm(perm);
        exponent = -exponent;
    }
    Perm result = makeIdentity((int)perm.size());
    for (int i = 0; i < exponent; i++) {
        result = composePerms(result, base);
    }
    return result;
}

std::vector<int> applyToState(const std::vector<int>& state, const Perm& perm) {
    std::vector<int> result = state;
    for (size_t i = 0; i < state.size(); i++) {
        result[perm[i]] = state[i];
    }
    return result;
}
