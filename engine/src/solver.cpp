#include "solver.hpp"

#include <algorithm>
#include <chrono>


std::vector<int> applyWord(const PuzzleFile& puzzle, const std::vector<int>& state, const Word& word) {
    std::vector<int> current = state;
    for (size_t i = 0; i < word.size(); i++) {
        Perm step = powerOfPerm(puzzle.perms[word[i].move], word[i].exponent);
        current = applyToState(current, step);
    }
    return current;
}

Engine::Prepared& Engine::prepare(const PuzzleFile& puzzle) {
    std::string key = makePuzzleKey(puzzle);
    std::map<std::string, std::unique_ptr<Prepared> >::iterator found = cache.find(key);
    if (found == cache.end()) {
        cache[key] = std::unique_ptr<Prepared>(new Prepared(puzzle));
        found = cache.find(key);
    }
    return *found->second;
}

static int countTokens(const Word& word) {
    return (int)word.size();
}

static JsonValue makeInvalidInput(const std::vector<InputError>& errors) {
    JsonValue response = makeJsonObject();
    response.add("status", makeJsonString("invalid_input"));
    JsonValue list = makeJsonArray();
    for (size_t i = 0; i < errors.size(); i++) {
        list.push(inputErrorToJson(errors[i]));
    }
    response.add("errors", list);
    return response;
}

static JsonValue makeUnknown(const std::string& reason) {
    JsonValue response = makeJsonObject();
    response.add("status", makeJsonString("unknown"));
    response.add("reason", makeJsonString(reason));
    return response;
}

static JsonValue makeSolved(const PuzzleFile& puzzle, const Word& word, const std::string& method, int chainLength) {
    JsonValue response = makeJsonObject();
    response.add("status", makeJsonString("solved"));
    response.add("moves", makeJsonStringArray(wordToTokens(word, puzzle.moveNames)));
    response.add("length", makeJsonNumber(countTokens(word)));
    response.add("verified", makeJsonBool(true));
    response.add("method", makeJsonString(method));
    if (chainLength >= 0) {
        response.add("chain_solution_length", makeJsonNumber(chainLength));
    }
    return response;
}

JsonValue Engine::solve(const PuzzleFile& puzzle, const std::vector<int>& current, const std::vector<int>& goal,
                        const SolveOptions& options) {
    std::vector<InputError> errors = checkState(puzzle, current, "current");
    bool goalHasWildcard = std::find(goal.begin(), goal.end(), -1) != goal.end();
    if (!goalHasWildcard) {
        std::vector<InputError> goalErrors = checkState(puzzle, goal, "goal");
        errors.insert(errors.end(), goalErrors.begin(), goalErrors.end());
    }
    if (!errors.empty()) {
        return makeInvalidInput(errors);
    }
    if (goalHasWildcard) {
        return makeUnknown("wildcard_goals_are_not_supported_yet");
    }

    if (current == goal) {
        Word empty;
        return makeSolved(puzzle, empty, "already_solved", 0);
    }

    Prepared& prepared = prepare(puzzle);

    CandidateTable table = prepared.relabeler.findCandidates(current, goal);
    bool uniqueReading = true;
    for (size_t p = 0; p < table.perPiece.size(); p++) {
        if (table.perPiece[p].size() != 1) {
            uniqueReading = false;
        }
    }
    if (!table.piecesWithoutCandidates.empty()) {
        std::vector<int> blame;
        for (size_t i = 0; i < table.piecesWithoutCandidates.size(); i++) {
            const std::vector<int>& slots = prepared.relabeler.pieces()[table.piecesWithoutCandidates[i]];
            blame.insert(blame.end(), slots.begin(), slots.end());
        }
        std::sort(blame.begin(), blame.end());
        JsonValue response = makeJsonObject();
        response.add("status", makeJsonString("impossible"));
        response.add("failed_level", makeJsonString("matching"));
        response.add("base_slot", makeJsonNull());
        response.add("blame_slots", makeJsonIntArray(blame));
        response.add("message", makeJsonString("the stickers on the blamed slots show colours that no piece can show in "
                                               "any reachable arrangement"));
        return response;
    }

    int foundNode = 0;
    unsigned long long foundEstimate = 0;
    Perm foundPerm;
    bool foundSolution = false;
    FactorResult firstFailure;
    bool haveFailure = false;
    EnumerationResult enumeration = prepared.relabeler.enumerate(table, options.maxAttempts, [&](const Perm& g) {
        FactorResult factored = prepared.chain.factor(g);
        if (factored.inGroup) {
            foundNode = factored.node;
            foundEstimate = factored.estimatedLength;
            foundPerm = g;
            foundSolution = true;
            return true;
        }
        if (!haveFailure) {
            firstFailure = factored;
            haveFailure = true;
        }
        return false;
    });

    if (!foundSolution) {
        if (enumeration.hitLimit) {
            return makeUnknown("too_many_ways_to_read_the_colours");
        }
        JsonValue response = makeJsonObject();
        response.add("status", makeJsonString("impossible"));
        if (firstFailure.failedLevel < (int)prepared.chain.levels().size()) {
            response.add("failed_level", makeJsonNumber(firstFailure.failedLevel + 1));
            response.add("base_slot", makeJsonNumber(firstFailure.baseSlot));
            std::vector<int> blame;
            blame.push_back(firstFailure.baseSlot);
            response.add("blame_slots", makeJsonIntArray(blame));
            response.add("message", makeJsonString("the token for slot " + std::to_string(firstFailure.baseSlot) +
                                                   " cannot be brought to its target slot by any sequence of moves"));
        } else {
            response.add("failed_level", makeJsonString("after_last_level"));
            response.add("base_slot", makeJsonNull());
            response.add("blame_slots", makeJsonIntArray(firstFailure.leftoverSlots));
            response.add("message", makeJsonString("the blamed slots stay out of place after every base slot is fixed"));
        }
        return response;
    }

    bool wordIsTooLong = false;
    Word foundWord = prepared.chain.expand(foundNode, options.maxWordLetters, wordIsTooLong);
    int chainLength = wordIsTooLong ? -1 : countTokens(foundWord);
    if (!wordIsTooLong && applyWord(puzzle, current, foundWord) != goal) {
        return makeUnknown("internal_error_chain_word_failed_verification");
    }

    if (options.wantShortest) {
        bool smallGroup = prepared.chain.order().isAtMost(options.smallGroupLimit);
        int nodeLimit = smallGroup ? options.searchNodesSmall : options.searchNodesLarge;
        ShortestResult shortest = findShortestWord(prepared.steps, current, goal, nodeLimit);
        if (shortest.found && applyWord(puzzle, current, shortest.word) == goal) {
            if (wordIsTooLong || countTokens(shortest.word) <= countTokens(foundWord)) {
                return makeSolved(puzzle, shortest.word, "shortest", chainLength);
            }
        }
    }

    if (options.wantShortest && options.useIda && uniqueReading && prepared.chain.order().isAtMost(options.idaGroupLimit)) {
        if (!prepared.patternsTried) {
            prepared.patternsTried = true;
            prepared.patterns.reset(new PatternSet(puzzle.perms, prepared.steps, puzzle.slots, options.idaMemoryBytes, options.idaPatterns));
            prepared.commutes = computeCommutes(puzzle.perms);
        }
        if (prepared.patterns && prepared.patterns->count() > 0) {
            IdaResult ida = idaStarSearch(prepared.steps, prepared.commutes, *prepared.patterns, foundPerm, options.idaMaxNodes,
                                          options.idaMaxDepth);
            if (ida.found && applyWord(puzzle, current, ida.word) == goal) {
                return makeSolved(puzzle, ida.word, "shortest", chainLength);
            }
        }
    }

    Word best = foundWord;
    std::string method = "chain";
    bool haveBest = !wordIsTooLong;

    if (options.useShortWords && (wordIsTooLong || options.wantShortest)) {
        if (!prepared.shortWords) {
            prepared.shortWords.reset(new ShortWordTable(prepared.chain, prepared.steps, prepared.chain.orders(), puzzle.slots));
            long long candidates = options.shortWordCandidates;
            if (candidates <= 0) {
                candidates = 100 * prepared.chain.stats().entries;
                candidates = std::max(20000LL, std::min(400000LL, candidates));
            }
            prepared.shortWords->fill(candidates, options.shortWordMaxLength);
        }
        Word shortWord;
        if (prepared.shortWords->factor(foundPerm, shortWord) && applyWord(puzzle, current, shortWord) == goal) {
            if (!haveBest || countTokens(shortWord) < countTokens(best)) {
                best = shortWord;
                method = "short_words";
                haveBest = true;
            }
        }
    }

    if (!haveBest) {
        JsonValue response = makeUnknown("solution_too_long");
        response.add("reachable", makeJsonBool(true));
        response.add("estimated_length", makeJsonNumber((double)foundEstimate));
        return response;
    }

    if (options.wantShortest) {
        if (!prepared.peephole) {
            prepared.peephole.reset(new PeepholeTable(prepared.steps, prepared.chain.orders(), puzzle.slots,
                                                      options.peepholeMaxElements));
        }
        Word improved = prepared.peephole->improve(best, options.peepholeChecks);
        if (countTokens(improved) < countTokens(best) && applyWord(puzzle, current, improved) == goal) {
            best = improved;
            method = "improved";
        }
    }
    return makeSolved(puzzle, best, method, chainLength);
}

JsonValue Engine::shortWordReport(const PuzzleFile& puzzle, long long candidates, int maxLength) {
    Prepared& prepared = prepare(puzzle);
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    prepared.shortWords.reset(new ShortWordTable(prepared.chain, prepared.steps, prepared.chain.orders(), puzzle.slots));
    prepared.shortWords->fill(candidates, maxLength);
    double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    ShortWordStats stats = prepared.shortWords->stats();
    JsonValue report = makeJsonObject();
    report.add("levels", makeJsonNumber(stats.levels));
    report.add("entries_total", makeJsonNumber((double)stats.total));
    report.add("entries_filled", makeJsonNumber((double)stats.present));
    report.add("longest_entry", makeJsonNumber(stats.longest));
    report.add("average_entry", makeJsonNumber(stats.average));
    report.add("candidates_tried", makeJsonNumber((double)stats.candidatesTried));
    report.add("seconds", makeJsonNumber(seconds));
    return report;
}

JsonValue Engine::patternReport(const PuzzleFile& puzzle, unsigned long long memoryBytes, int patternCount) {
    Prepared& prepared = prepare(puzzle);
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    PatternSet patterns(puzzle.perms, prepared.steps, puzzle.slots, memoryBytes, patternCount);
    double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    JsonValue report = makeJsonObject();
    JsonValue list = makeJsonArray();
    for (size_t i = 0; i < patterns.all().size(); i++) {
        const PatternDatabase& database = patterns.all()[i];
        JsonValue item = makeJsonObject();
        item.add("tracked_slots", makeJsonIntArray(database.trackedSlots()));
        item.add("entries", makeJsonNumber((double)database.entryCount()));
        item.add("depth", makeJsonNumber(database.depth()));
        item.add("megabytes", makeJsonNumber((double)database.memoryBytes() / 1048576.0));
        list.push(item);
    }
    report.add("patterns", list);
    report.add("total_megabytes", makeJsonNumber((double)patterns.memoryBytes() / 1048576.0));
    report.add("seconds", makeJsonNumber(seconds));
    return report;
}

JsonValue Engine::describe(const PuzzleFile& puzzle) {
    Prepared& prepared = prepare(puzzle);
    JsonValue info = makeJsonObject();
    info.add("name", makeJsonString(puzzle.name));
    info.add("slots", makeJsonNumber(puzzle.slots));
    JsonValue moves = makeJsonArray();
    for (size_t m = 0; m < puzzle.moveNames.size(); m++) {
        JsonValue move = makeJsonObject();
        move.add("name", makeJsonString(puzzle.moveNames[m]));
        move.add("order", makeJsonNumber((double)permOrder(puzzle.perms[m])));
        moves.push(move);
    }
    info.add("moves", moves);
    info.add("pieces", makeJsonNumber((double)puzzle.pieces.size()));
    info.add("group_order", makeJsonString(prepared.chain.order().toString()));
    info.add("orbit_sizes", makeJsonIntArray(prepared.chain.orbitSizes()));
    info.add("base_slots", makeJsonIntArray(prepared.chain.baseSlots()));
    ChainStats stats = prepared.chain.stats();
    JsonValue chainInfo = makeJsonObject();
    chainInfo.add("levels", makeJsonNumber((double)prepared.chain.levels().size()));
    chainInfo.add("entries", makeJsonNumber((double)stats.entries));
    chainInfo.add("strong_generators", makeJsonNumber((double)stats.strongGenerators));
    chainInfo.add("schreier_checks", makeJsonNumber((double)stats.schreierChecks));
    chainInfo.add("recipe_nodes", makeJsonNumber((double)stats.recipeNodes));
    chainInfo.add("longest_word_estimate", makeJsonNumber((double)stats.longestEstimate));
    info.add("chain_stats", chainInfo);
    return info;
}
