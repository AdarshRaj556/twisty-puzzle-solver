#pragma once

#include <string>
#include <vector>

#include "json.hpp"
#include "permutation.hpp"

struct PuzzleFile {
    std::string name;
    int slots = 0;
    std::vector<int> tokenIds;
    std::vector<int> solved;
    std::vector<std::string> moveNames;
    std::vector<Perm> perms;
    std::vector<std::vector<int> > pieces;
    bool hasInitialState = false;
    std::vector<int> initialState;
    bool hasGoalState = false;
    std::vector<int> goalState;
};

struct LoadResult {
    bool ok = false;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
    PuzzleFile puzzle;
};

struct InputError {
    std::string code;
    std::string which;
    int slot = -1;
    int token = -1;
    int expected = -1;
    int found = -1;
};

LoadResult loadPuzzle(const JsonValue& root);
std::string makePuzzleKey(const PuzzleFile& puzzle);
std::vector<InputError> checkState(const PuzzleFile& puzzle, const std::vector<int>& state, const std::string& which);
JsonValue inputErrorToJson(const InputError& error);
