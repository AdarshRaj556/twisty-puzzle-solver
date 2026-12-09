#include "puzzle.hpp"

#include <algorithm>
#include <map>
#include <set>

static bool readWholeNumber(const JsonValue* value, int& output) {
    if (value == nullptr || !value->isWholeNumber()) {
        return false;
    }
    output = (int)value->number;
    return true;
}

static bool readIntList(const JsonValue* value, std::vector<int>& output) {
    if (value == nullptr || !value->isArray()) {
        return false;
    }
    output.clear();
    for (size_t i = 0; i < value->items.size(); i++) {
        int number = 0;
        if (!readWholeNumber(&value->items[i], number)) {
            return false;
        }
        output.push_back(number);
    }
    return true;
}

static bool isValidMoveName(const std::string& name) {
    if (name.empty()) {
        return false;
    }
    for (size_t i = 0; i < name.size(); i++) {
        char c = name[i];
        bool isLetter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
        if (!isLetter) {
            return false;
        }
    }
    return true;
}

static bool isBijection(const Perm& perm) {
    std::vector<bool> seen(perm.size(), false);
    for (size_t i = 0; i < perm.size(); i++) {
        if (perm[i] < 0 || perm[i] >= (int)perm.size() || seen[perm[i]]) {
            return false;
        }
        seen[perm[i]] = true;
    }
    return true;
}

static void checkPieces(LoadResult& result) {
    PuzzleFile& puzzle = result.puzzle;
    std::vector<int> pieceOfSlot(puzzle.slots, -1);
    for (size_t p = 0; p < puzzle.pieces.size(); p++) {
        for (size_t k = 0; k < puzzle.pieces[p].size(); k++) {
            int slot = puzzle.pieces[p][k];
            if (slot < 0 || slot >= puzzle.slots) {
                result.errors.push_back("V5: piece " + std::to_string(p) + " names a slot that does not exist");
                return;
            }
            if (pieceOfSlot[slot] != -1) {
                result.errors.push_back("V5: slot " + std::to_string(slot) + " is in two pieces");
                return;
            }
            pieceOfSlot[slot] = (int)p;
        }
    }
    for (int slot = 0; slot < puzzle.slots; slot++) {
        if (pieceOfSlot[slot] == -1) {
            result.errors.push_back("V5: slot " + std::to_string(slot) + " is in no piece");
            return;
        }
    }
    for (size_t m = 0; m < puzzle.perms.size(); m++) {
        for (size_t p = 0; p < puzzle.pieces.size(); p++) {
            std::set<int> targets;
            for (size_t k = 0; k < puzzle.pieces[p].size(); k++) {
                targets.insert(pieceOfSlot[puzzle.perms[m][puzzle.pieces[p][k]]]);
            }
            if (targets.size() != 1) {
                result.errors.push_back("V5: move " + puzzle.moveNames[m] + " splits piece " + std::to_string(p));
                return;
            }
        }
    }
}

LoadResult loadPuzzle(const JsonValue& root) {
    LoadResult result;
    PuzzleFile& puzzle = result.puzzle;
    if (!root.isObject()) {
        result.errors.push_back("the file is not a JSON object");
        return result;
    }

    int version = 0;
    if (!readWholeNumber(root.find("format_version"), version) || version != 1) {
        result.errors.push_back("format_version must be 1");
    }

    const JsonValue* nameValue = root.find("name");
    if (nameValue != nullptr && nameValue->isString()) {
        puzzle.name = nameValue->text;
    }

    if (!readWholeNumber(root.find("slots"), puzzle.slots) || puzzle.slots < 2 || puzzle.slots > 2000) {
        result.errors.push_back("slots must be a whole number from 2 to 2000");
        return result;
    }

    const JsonValue* tokens = root.find("tokens");
    if (tokens == nullptr || !tokens->isArray() || tokens->items.empty()) {
        result.errors.push_back("tokens must be a list");
        return result;
    }
    for (size_t i = 0; i < tokens->items.size(); i++) {
        int id = 0;
        if (!readWholeNumber(tokens->items[i].find("id"), id)) {
            result.errors.push_back("every token needs a whole number id");
            return result;
        }
        if (std::find(puzzle.tokenIds.begin(), puzzle.tokenIds.end(), id) != puzzle.tokenIds.end()) {
            result.errors.push_back("token id " + std::to_string(id) + " appears twice");
            return result;
        }
        puzzle.tokenIds.push_back(id);
    }

    if (!readIntList(root.find("solved"), puzzle.solved) || (int)puzzle.solved.size() != puzzle.slots) {
        result.errors.push_back("V1: solved must be a list of exactly slots numbers");
        return result;
    }
    for (size_t i = 0; i < puzzle.solved.size(); i++) {
        if (std::find(puzzle.tokenIds.begin(), puzzle.tokenIds.end(), puzzle.solved[i]) == puzzle.tokenIds.end()) {
            result.errors.push_back("V1: solved has token " + std::to_string(puzzle.solved[i]) + " that is not declared");
            return result;
        }
    }

    const JsonValue* moves = root.find("moves");
    if (moves == nullptr || !moves->isObject() || moves->members.empty() || moves->members.size() > 64) {
        result.errors.push_back("moves must hold 1 to 64 moves");
        return result;
    }
    std::map<std::string, Perm> byName;
    for (size_t i = 0; i < moves->members.size(); i++) {
        const std::string& name = moves->members[i].first;
        if (!isValidMoveName(name)) {
            result.errors.push_back("move name " + name + " must use only letters and underscore");
            return result;
        }
        Perm perm;
        if (!readIntList(moves->members[i].second.find("perm"), perm) || (int)perm.size() != puzzle.slots) {
            result.errors.push_back("V2: move " + name + " needs a perm of exactly slots numbers");
            return result;
        }
        if (!isBijection(perm)) {
            result.errors.push_back("V2: move " + name + " is not a permutation of 0.." + std::to_string(puzzle.slots - 1));
            return result;
        }
        byName[name] = perm;
    }
    for (std::map<std::string, Perm>::const_iterator it = byName.begin(); it != byName.end(); ++it) {
        puzzle.moveNames.push_back(it->first);
        puzzle.perms.push_back(it->second);
    }

    std::vector<bool> everMoved(puzzle.slots, false);
    for (size_t m = 0; m < puzzle.perms.size(); m++) {
        for (int slot = 0; slot < puzzle.slots; slot++) {
            if (puzzle.perms[m][slot] != slot) {
                everMoved[slot] = true;
            }
        }
    }
    std::string neverMoved;
    for (int slot = 0; slot < puzzle.slots; slot++) {
        if (!everMoved[slot]) {
            neverMoved += (neverMoved.empty() ? "" : ", ") + std::to_string(slot);
        }
    }
    if (!neverMoved.empty()) {
        result.warnings.push_back("V4: slots never moved by any move: " + neverMoved);
    }

    const JsonValue* piecesValue = root.find("pieces");
    if (piecesValue != nullptr) {
        if (!piecesValue->isArray()) {
            result.errors.push_back("V5: pieces must be a list of lists");
        } else {
            for (size_t i = 0; i < piecesValue->items.size(); i++) {
                std::vector<int> group;
                if (!readIntList(&piecesValue->items[i], group)) {
                    result.errors.push_back("V5: every piece must be a list of slot numbers");
                    return result;
                }
                puzzle.pieces.push_back(group);
            }
            checkPieces(result);
        }
    } else {
        for (int slot = 0; slot < puzzle.slots; slot++) {
            std::vector<int> single;
            single.push_back(slot);
            puzzle.pieces.push_back(single);
        }
    }

    const JsonValue* initialValue = root.find("initial_state");
    if (initialValue != nullptr && initialValue->isArray()) {
        puzzle.hasInitialState = true;
        for (size_t i = 0; i < initialValue->items.size(); i++) {
            int number = -2;
            readWholeNumber(&initialValue->items[i], number);
            puzzle.initialState.push_back(number);
        }
    }
    const JsonValue* goalValue = root.find("goal_state");
    if (goalValue != nullptr && goalValue->isArray()) {
        puzzle.hasGoalState = true;
        for (size_t i = 0; i < goalValue->items.size(); i++) {
            int number = -2;
            if (goalValue->items[i].isNull()) {
                number = -1;
            } else {
                readWholeNumber(&goalValue->items[i], number);
            }
            puzzle.goalState.push_back(number);
        }
    }

    result.ok = result.errors.empty();
    return result;
}

std::string makePuzzleKey(const PuzzleFile& puzzle) {
    std::string key = std::to_string(puzzle.slots) + ";";
    for (size_t m = 0; m < puzzle.perms.size(); m++) {
        for (size_t i = 0; i < puzzle.perms[m].size(); i++) {
            key += std::to_string(puzzle.perms[m][i]) + ",";
        }
        key += ";";
    }
    for (size_t p = 0; p < puzzle.pieces.size(); p++) {
        for (size_t k = 0; k < puzzle.pieces[p].size(); k++) {
            key += std::to_string(puzzle.pieces[p][k]) + ",";
        }
        key += "|";
    }
    return key;
}

std::vector<InputError> checkState(const PuzzleFile& puzzle, const std::vector<int>& state, const std::string& which) {
    std::vector<InputError> errors;
    if ((int)state.size() != puzzle.slots) {
        InputError error;
        error.code = "S1";
        error.which = which;
        error.expected = puzzle.slots;
        error.found = (int)state.size();
        errors.push_back(error);
        return errors;
    }
    for (int slot = 0; slot < puzzle.slots; slot++) {
        if (std::find(puzzle.tokenIds.begin(), puzzle.tokenIds.end(), state[slot]) == puzzle.tokenIds.end()) {
            InputError error;
            error.code = "S2";
            error.which = which;
            error.slot = slot;
            error.token = state[slot];
            errors.push_back(error);
        }
    }
    if (!errors.empty()) {
        return errors;
    }
    for (size_t t = 0; t < puzzle.tokenIds.size(); t++) {
        int id = puzzle.tokenIds[t];
        int expected = (int)std::count(puzzle.solved.begin(), puzzle.solved.end(), id);
        int found = (int)std::count(state.begin(), state.end(), id);
        if (expected != found) {
            InputError error;
            error.code = "S3";
            error.which = which;
            error.token = id;
            error.expected = expected;
            error.found = found;
            errors.push_back(error);
        }
    }
    return errors;
}

JsonValue inputErrorToJson(const InputError& error) {
    JsonValue json = makeJsonObject();
    json.add("code", makeJsonString(error.code));
    json.add("state", makeJsonString(error.which));
    if (error.slot >= 0) {
        json.add("slot", makeJsonNumber(error.slot));
    }
    if (error.token >= 0) {
        json.add("token", makeJsonNumber(error.token));
    }
    if (error.expected >= 0) {
        json.add("expected", makeJsonNumber(error.expected));
    }
    if (error.found >= 0) {
        json.add("found", makeJsonNumber(error.found));
    }
    return json;
}
