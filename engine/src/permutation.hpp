#pragma once

#include <vector>

typedef std::vector<int> Perm;

Perm makeIdentity(int size);
Perm composePerms(const Perm& first, const Perm& second);
Perm invertPerm(const Perm& perm);
bool isIdentity(const Perm& perm);
long long permOrder(const Perm& perm);
Perm powerOfPerm(const Perm& perm, int exponent);
std::vector<int> applyToState(const std::vector<int>& state, const Perm& perm);
