#include <chrono>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "bigint.hpp"
#include "chain.hpp"
#include "json.hpp"
#include "idastar.hpp"
#include "patterndb.hpp"
#include "peephole.hpp"
#include "permutation.hpp"
#include "shortener.hpp"
#include "shortwords.hpp"
#include "puzzle.hpp"
#include "solver.hpp"
#include "word.hpp"

static int failures = 0;
static int checks = 0;

#define CHECK(condition)                                                                       \
    do {                                                                                       \
        checks++;                                                                              \
        if (!(condition)) {                                                                    \
            failures++;                                                                        \
            std::cout << "  FAIL line " << __LINE__ << ": " << #condition << std::endl;       \
        }                                                                                      \
    } while (0)

#define CHECK_EQ(actual, expected)                                                             \
    do {                                                                                       \
        checks++;                                                                              \
        if (!((actual) == (expected))) {                                                       \
            failures++;                                                                        \
            std::cout << "  FAIL line " << __LINE__ << ": " << #actual << " is " << (actual)   \
                      << " but expected " << (expected) << std::endl;                          \
        }                                                                                      \
    } while (0)

static std::string readText(const std::string& path) {
    std::ifstream file(path.c_str(), std::ios::in | std::ios::binary);
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

static PuzzleFile loadTestPuzzle(const std::string& name) {
    std::string text = readText(std::string(TEST_DATA_DIR) + "/" + name + ".json");
    JsonValue json;
    std::string error;
    bool parsed = parseJson(text, json, error);
    if (!parsed) {
        std::cout << "  cannot parse " << name << ": " << error << std::endl;
        failures++;
        return PuzzleFile();
    }
    LoadResult loaded = loadPuzzle(json);
    if (!loaded.ok) {
        std::cout << "  cannot load " << name << std::endl;
        failures++;
        return PuzzleFile();
    }
    return loaded.puzzle;
}

static std::string statusOf(const JsonValue& response) {
    const JsonValue* status = response.find("status");
    if (status == nullptr) {
        return "";
    }
    return status->text;
}

static std::vector<std::string> movesOf(const JsonValue& response) {
    std::vector<std::string> result;
    const JsonValue* moves = response.find("moves");
    if (moves != nullptr) {
        for (size_t i = 0; i < moves->items.size(); i++) {
            result.push_back(moves->items[i].text);
        }
    }
    return result;
}

static std::vector<int> applyToken(const PuzzleFile& puzzle, const std::vector<int>& state, const std::string& token) {
    size_t letterCount = 0;
    while (letterCount < token.size() && token[letterCount] != '\'' && !(token[letterCount] >= '0' && token[letterCount] <= '9')) {
        letterCount++;
    }
    std::string name = token.substr(0, letterCount);
    std::string rest = token.substr(letterCount);
    bool backwards = false;
    if (!rest.empty() && rest[0] == '\'') {
        backwards = true;
        rest = rest.substr(1);
    }
    int amount = 1;
    if (!rest.empty()) {
        amount = std::stoi(rest);
    }
    for (size_t m = 0; m < puzzle.moveNames.size(); m++) {
        if (puzzle.moveNames[m] == name) {
            Perm step = powerOfPerm(puzzle.perms[m], backwards ? -amount : amount);
            return applyToState(state, step);
        }
    }
    return state;
}

static std::vector<int> applyAllTokens(const PuzzleFile& puzzle, std::vector<int> state, const std::vector<std::string>& tokens) {
    for (size_t i = 0; i < tokens.size(); i++) {
        state = applyToken(puzzle, state, tokens[i]);
    }
    return state;
}

static std::vector<int> scramble(const PuzzleFile& puzzle, std::mt19937& random, int steps) {
    std::vector<int> state = puzzle.solved;
    for (int i = 0; i < steps; i++) {
        int move = (int)(random() % puzzle.perms.size());
        int order = (int)permOrder(puzzle.perms[move]);
        if (order <= 1) {
            continue;
        }
        int exponent = 1 + (int)(random() % (order - 1));
        state = applyToState(state, powerOfPerm(puzzle.perms[move], exponent));
    }
    return state;
}

static int findMovablePiece(const PuzzleFile& puzzle, size_t size, int skip) {
    int seen = 0;
    for (size_t p = 0; p < puzzle.pieces.size(); p++) {
        if (puzzle.pieces[p].size() != size) {
            continue;
        }
        bool moves = false;
        for (size_t m = 0; m < puzzle.perms.size(); m++) {
            if (puzzle.perms[m][puzzle.pieces[p][0]] != puzzle.pieces[p][0]) {
                moves = true;
            }
        }
        if (moves) {
            if (seen == skip) {
                return (int)p;
            }
            seen++;
        }
    }
    return -1;
}

static void testPermutations() {
    std::cout << "permutations" << std::endl;
    Perm a;
    a.push_back(1);
    a.push_back(2);
    a.push_back(0);
    a.push_back(3);
    a.push_back(4);
    a.push_back(5);
    Perm b;
    b.push_back(0);
    b.push_back(1);
    b.push_back(3);
    b.push_back(4);
    b.push_back(2);
    b.push_back(5);
    Perm ab = composePerms(a, b);
    CHECK_EQ(ab[0], 1);
    CHECK_EQ(ab[1], 3);
    CHECK_EQ(ab[2], 0);
    CHECK_EQ(ab[3], 4);
    CHECK_EQ(ab[4], 2);
    CHECK(ab != composePerms(b, a));
    CHECK(isIdentity(composePerms(a, invertPerm(a))));
    CHECK_EQ(permOrder(a), 3);
    Perm mixed;
    int mixedValues[] = {1, 2, 0, 4, 3, 5};
    for (int i = 0; i < 6; i++) {
        mixed.push_back(mixedValues[i]);
    }
    CHECK_EQ(permOrder(mixed), 6);
    CHECK(isIdentity(powerOfPerm(mixed, 6)));
    std::vector<int> state;
    int stateValues[] = {0, 0, 1, 1, 2, 2};
    for (int i = 0; i < 6; i++) {
        state.push_back(stateValues[i]);
    }
    Perm rotate;
    int rotateValues[] = {1, 2, 3, 4, 5, 0};
    for (int i = 0; i < 6; i++) {
        rotate.push_back(rotateValues[i]);
    }
    std::vector<int> turned = applyToState(state, rotate);
    int expected[] = {2, 0, 0, 1, 1, 2};
    for (int i = 0; i < 6; i++) {
        CHECK_EQ(turned[i], expected[i]);
    }
}

static void testWords() {
    std::cout << "words" << std::endl;
    std::vector<int> orders;
    orders.push_back(3);
    orders.push_back(4);
    std::vector<std::string> names;
    names.push_back("X");
    names.push_back("Y");
    Letter x1 = {0, 1};
    Letter xBack = {0, -1};
    Letter y1 = {1, 1};
    Word first;
    first.push_back(x1);
    Word second;
    second.push_back(xBack);
    CHECK(joinWords(first, second, orders).empty());

    Word twice;
    twice.push_back(x1);
    twice.push_back(x1);
    Word merged = joinWords(Word(), twice, orders);
    CHECK_EQ(merged.size(), 1u);
    CHECK_EQ(wordToText(merged, names), std::string("X'"));

    Word thrice = joinWords(merged, first, orders);
    CHECK(thrice.empty());

    Word fourTimes;
    for (int i = 0; i < 3; i++) {
        fourTimes.push_back(y1);
    }
    CHECK_EQ(wordToText(joinWords(Word(), fourTimes, orders), names), std::string("Y'"));

    Word mixed;
    mixed.push_back(y1);
    mixed.push_back(y1);
    CHECK_EQ(wordToText(joinWords(Word(), mixed, orders), names), std::string("Y2"));
    Word mergedMixed = joinWords(Word(), mixed, orders);
    CHECK_EQ(wordToText(invertWord(mergedMixed), names), std::string("Y'2"));
}

static void testBigNumber() {
    std::cout << "big numbers" << std::endl;
    BigNumber value;
    for (unsigned int i = 2; i <= 25; i++) {
        value.multiplyBy(i);
    }
    CHECK_EQ(value.toString(), std::string("15511210043330985984000000"));
    BigNumber small;
    small.multiplyBy(720);
    CHECK(small.isAtMost(720));
    CHECK(!small.isAtMost(719));
    CHECK(!value.isAtMost(1000000000000ULL));
}

static void testJson() {
    std::cout << "json" << std::endl;
    JsonValue value;
    std::string error;
    CHECK(parseJson("{\"a\": [1, 2.5, -3], \"b\": {\"c\": null, \"d\": true}, \"e\": \"x\\\"y\\u0041\"}", value, error));
    CHECK(value.isObject());
    CHECK_EQ(value.find("a")->items.size(), 3u);
    CHECK_EQ(value.find("a")->items[1].number, 2.5);
    CHECK(value.find("b")->find("c")->isNull());
    CHECK(value.find("b")->find("d")->boolean);
    CHECK_EQ(value.find("e")->text, std::string("x\"yA"));
    CHECK_EQ(dumpJson(value), std::string("{\"a\":[1,2.5,-3],\"b\":{\"c\":null,\"d\":true},\"e\":\"x\\\"yA\"}"));
    CHECK(!parseJson("{\"a\": [1, 2", value, error));
    CHECK(!parseJson("{\"a\": 1} extra", value, error));
    CHECK(!parseJson("{a: 1}", value, error));
}

static void testLoadValidation() {
    std::cout << "puzzle file validation" << std::endl;
    PuzzleFile prism = loadTestPuzzle("prism_painted");
    CHECK_EQ(prism.slots, 20);
    CHECK_EQ(prism.moveNames.size(), 4u);
    CHECK(prism.hasInitialState);
    CHECK(prism.hasGoalState);

    JsonValue json;
    std::string error;
    parseJson("{\"format_version\":1,\"slots\":3,\"tokens\":[{\"id\":0}],\"solved\":[0,0,0],\"moves\":{\"A\":{\"perm\":[0,0,2]}}}", json, error);
    LoadResult broken = loadPuzzle(json);
    CHECK(!broken.ok);

    parseJson("{\"format_version\":1,\"slots\":3,\"tokens\":[{\"id\":0}],\"solved\":[0,0],\"moves\":{\"A\":{\"perm\":[1,2,0]}}}", json, error);
    CHECK(!loadPuzzle(json).ok);

    parseJson("{\"format_version\":1,\"slots\":3,\"tokens\":[{\"id\":0}],\"solved\":[0,0,0],\"moves\":{\"A1\":{\"perm\":[1,2,0]}}}", json, error);
    CHECK(!loadPuzzle(json).ok);

    parseJson("{\"format_version\":1,\"slots\":3,\"tokens\":[{\"id\":0}],\"solved\":[0,0,0],\"moves\":{\"A\":{\"perm\":[1,2,0]}},\"pieces\":[[0,1],[1,2]]}", json, error);
    CHECK(!loadPuzzle(json).ok);

    parseJson("{\"format_version\":1,\"slots\":3,\"tokens\":[{\"id\":0}],\"solved\":[0,0,0],\"moves\":{\"A\":{\"perm\":[1,2,0]}}}", json, error);
    LoadResult fine = loadPuzzle(json);
    CHECK(fine.ok);
    CHECK_EQ(fine.puzzle.pieces.size(), 3u);

    bool sawNeverMoved = false;
    JsonValue prismJson;
    parseJson(readText(std::string(TEST_DATA_DIR) + "/prism_painted.json"), prismJson, error);
    LoadResult prismLoaded = loadPuzzle(prismJson);
    for (size_t i = 0; i < prismLoaded.warnings.size(); i++) {
        if (prismLoaded.warnings[i].find("V4") != std::string::npos) {
            sawNeverMoved = true;
        }
    }
    CHECK(sawNeverMoved);
}

static std::string groupOrderOf(const std::string& name) {
    PuzzleFile puzzle = loadTestPuzzle(name);
    StabilizerChain chain(puzzle.perms, puzzle.slots);
    return chain.order().toString();
}

static void testGroupOrders() {
    std::cout << "group orders" << std::endl;
    CHECK_EQ(groupOrderOf("prism_painted"), std::string("720"));
    CHECK_EQ(groupOrderOf("cube2"), std::string("3674160"));
    CHECK_EQ(groupOrderOf("cube3"), std::string("1038048078587756544000"));
    CHECK_EQ(groupOrderOf("skewb"), std::string("6298560"));
    CHECK_EQ(groupOrderOf("megaminx"), std::string("100669616553523347122516032313645505168688116411019768627200000000000"));
    CHECK_EQ(groupOrderOf("pyraminx"), std::string("75582720"));
    PuzzleFile cube2 = loadTestPuzzle("cube2");
    StabilizerChain chain(cube2.perms, cube2.slots);
    std::vector<int> sizes = chain.orbitSizes();
    int expected[] = {21, 18, 15, 12, 9, 6};
    CHECK_EQ(sizes.size(), 6u);
    for (size_t i = 0; i < sizes.size() && i < 6; i++) {
        CHECK_EQ(sizes[i], expected[i]);
    }
}

static void checkRandomScrambles(const std::string& name, int count, int maxSteps, bool wantShortest) {
    PuzzleFile puzzle = loadTestPuzzle(name);
    Engine engine;
    std::mt19937 random(12345);
    SolveOptions options;
    options.wantShortest = wantShortest;
    int solved = 0;
    int verified = 0;
    for (int i = 0; i < count; i++) {
        std::vector<int> state = scramble(puzzle, random, 1 + (int)(random() % maxSteps));
        JsonValue response = engine.solve(puzzle, state, puzzle.solved, options);
        if (statusOf(response) == "solved") {
            solved++;
            if (applyAllTokens(puzzle, state, movesOf(response)) == puzzle.solved) {
                verified++;
            }
        }
    }
    std::cout << "  " << name << ": " << solved << "/" << count << " solved, " << verified << " independently verified" << std::endl;
    CHECK_EQ(solved, count);
    CHECK_EQ(verified, count);
}

static void testRandomScrambles() {
    std::cout << "random scrambles" << std::endl;
    checkRandomScrambles("prism_painted", 300, 30, true);
    checkRandomScrambles("cube2", 300, 30, true);
    checkRandomScrambles("skewb", 200, 30, true);
    checkRandomScrambles("pyraminx", 200, 30, true);
    checkRandomScrambles("cube2_numbers", 100, 30, true);
    checkRandomScrambles("cube3", 60, 40, false);
}

static void testLargePuzzle() {
    std::cout << "megaminx: solved with short words, impossible states, word length cap" << std::endl;
    PuzzleFile puzzle = loadTestPuzzle("megaminx");
    Engine engine;
    SolveOptions options;
    std::mt19937 random(2024);

    int solvedCount = 0;
    int longest = 0;
    for (int i = 0; i < 4; i++) {
        std::vector<int> state = scramble(puzzle, random, 30);
        JsonValue response = engine.solve(puzzle, state, puzzle.solved, options);
        if (statusOf(response) == "solved" && applyAllTokens(puzzle, state, movesOf(response)) == puzzle.solved) {
            solvedCount++;
            int length = (int)response.find("length")->number;
            if (length > longest) {
                longest = length;
            }
        }
    }
    std::cout << "  solved " << solvedCount << " of 4, longest " << longest << " moves" << std::endl;
    CHECK_EQ(solvedCount, 4);
    CHECK(longest < 1000);

    SolveOptions noShortWords;
    noShortWords.useShortWords = false;
    std::vector<int> state = scramble(puzzle, random, 30);
    JsonValue tooLong = engine.solve(puzzle, state, puzzle.solved, noShortWords);
    CHECK_EQ(statusOf(tooLong), std::string("unknown"));
    CHECK_EQ(tooLong.find("reason")->text, std::string("solution_too_long"));
    CHECK(tooLong.find("reachable")->boolean);

    int corner = findMovablePiece(puzzle, 3, 0);
    CHECK(corner >= 0);
    std::vector<int> twisted = puzzle.solved;
    const std::vector<int>& slots = puzzle.pieces[corner];
    twisted[slots[0]] = puzzle.solved[slots[1]];
    twisted[slots[1]] = puzzle.solved[slots[2]];
    twisted[slots[2]] = puzzle.solved[slots[0]];
    JsonValue impossible = engine.solve(puzzle, twisted, puzzle.solved, options);
    CHECK_EQ(statusOf(impossible), std::string("impossible"));
}

static void testWordLengthCap() {
    std::cout << "word length cap" << std::endl;
    PuzzleFile puzzle = loadTestPuzzle("cube3");
    Engine engine;
    std::mt19937 random(5);
    std::vector<int> state = scramble(puzzle, random, 30);

    SolveOptions capped;
    capped.maxWordLetters = 10;
    capped.useShortWords = false;
    JsonValue refused = engine.solve(puzzle, state, puzzle.solved, capped);
    CHECK_EQ(statusOf(refused), std::string("unknown"));
    CHECK_EQ(refused.find("reason")->text, std::string("solution_too_long"));
    CHECK(refused.find("reachable")->boolean);

    SolveOptions rescued;
    rescued.maxWordLetters = 10;
    JsonValue answer = engine.solve(puzzle, state, puzzle.solved, rescued);
    CHECK_EQ(statusOf(answer), std::string("solved"));
    CHECK(applyAllTokens(puzzle, state, movesOf(answer)) == puzzle.solved);
    CHECK(answer.find("chain_solution_length") == nullptr);

    SolveOptions normal;
    JsonValue solved = engine.solve(puzzle, state, puzzle.solved, normal);
    CHECK_EQ(statusOf(solved), std::string("solved"));
}

static void testPrismPainted() {
    std::cout << "painted prism from the file" << std::endl;
    PuzzleFile puzzle = loadTestPuzzle("prism_painted");
    Engine engine;
    SolveOptions options;
    JsonValue response = engine.solve(puzzle, puzzle.initialState, puzzle.goalState, options);
    CHECK_EQ(statusOf(response), std::string("solved"));
    CHECK_EQ(response.find("length")->number, 3.0);
    CHECK_EQ(response.find("method")->text, std::string("shortest"));
    CHECK_EQ(response.find("chain_solution_length")->number, 25.0);
    std::vector<std::string> moves = movesOf(response);
    CHECK_EQ(moves.size(), 3u);
    CHECK(applyAllTokens(puzzle, puzzle.initialState, moves) == puzzle.goalState);

    SolveOptions fast;
    fast.wantShortest = false;
    JsonValue fastResponse = engine.solve(puzzle, puzzle.initialState, puzzle.goalState, fast);
    CHECK_EQ(statusOf(fastResponse), std::string("solved"));
    CHECK_EQ(fastResponse.find("method")->text, std::string("chain"));
    CHECK(applyAllTokens(puzzle, puzzle.initialState, movesOf(fastResponse)) == puzzle.goalState);

    JsonValue already = engine.solve(puzzle, puzzle.solved, puzzle.solved, options);
    CHECK_EQ(statusOf(already), std::string("solved"));
    CHECK(movesOf(already).empty());
}

static void testCustomGoal() {
    std::cout << "custom goal" << std::endl;
    PuzzleFile puzzle = loadTestPuzzle("cube2");
    Engine engine;
    std::mt19937 random(777);
    SolveOptions options;
    std::vector<int> start = scramble(puzzle, random, 20);
    std::vector<int> goal = scramble(puzzle, random, 20);
    JsonValue response = engine.solve(puzzle, start, goal, options);
    CHECK_EQ(statusOf(response), std::string("solved"));
    CHECK(applyAllTokens(puzzle, start, movesOf(response)) == goal);
}

static void testImpossible() {
    std::cout << "impossible states" << std::endl;
    SolveOptions options;

    PuzzleFile cube2 = loadTestPuzzle("cube2");
    Engine engine2;
    int corner = findMovablePiece(cube2, 3, 1);
    CHECK(corner >= 0);
    std::vector<int> twisted = cube2.solved;
    const std::vector<int>& slots = cube2.pieces[corner];
    twisted[slots[0]] = cube2.solved[slots[1]];
    twisted[slots[1]] = cube2.solved[slots[2]];
    twisted[slots[2]] = cube2.solved[slots[0]];
    JsonValue r1 = engine2.solve(cube2, twisted, cube2.solved, options);
    std::cout << "  2x2 twisted corner: " << dumpJson(r1) << std::endl;
    CHECK_EQ(statusOf(r1), std::string("impossible"));

    PuzzleFile cube3 = loadTestPuzzle("cube3");
    Engine engine3;
    int corner3 = findMovablePiece(cube3, 3, 0);
    std::vector<int> twisted3 = cube3.solved;
    const std::vector<int>& cs = cube3.pieces[corner3];
    twisted3[cs[0]] = cube3.solved[cs[1]];
    twisted3[cs[1]] = cube3.solved[cs[2]];
    twisted3[cs[2]] = cube3.solved[cs[0]];
    JsonValue r2 = engine3.solve(cube3, twisted3, cube3.solved, options);
    std::cout << "  3x3 twisted corner: " << dumpJson(r2) << std::endl;
    CHECK_EQ(statusOf(r2), std::string("impossible"));

    int edge = findMovablePiece(cube3, 2, 0);
    std::vector<int> flipped = cube3.solved;
    const std::vector<int>& es = cube3.pieces[edge];
    flipped[es[0]] = cube3.solved[es[1]];
    flipped[es[1]] = cube3.solved[es[0]];
    JsonValue r3 = engine3.solve(cube3, flipped, cube3.solved, options);
    std::cout << "  3x3 flipped edge: " << dumpJson(r3) << std::endl;
    CHECK_EQ(statusOf(r3), std::string("impossible"));

    int edgeA = findMovablePiece(cube3, 2, 0);
    int edgeB = findMovablePiece(cube3, 2, 1);
    std::vector<int> swapped = cube3.solved;
    for (size_t k = 0; k < 2; k++) {
        swapped[cube3.pieces[edgeA][k]] = cube3.solved[cube3.pieces[edgeB][k]];
        swapped[cube3.pieces[edgeB][k]] = cube3.solved[cube3.pieces[edgeA][k]];
    }
    JsonValue r4 = engine3.solve(cube3, swapped, cube3.solved, options);
    std::cout << "  3x3 two edges swapped: " << dumpJson(r4) << std::endl;
    CHECK_EQ(statusOf(r4), std::string("impossible"));

    PuzzleFile prism = loadTestPuzzle("prism_painted");
    Engine enginePrism;
    std::vector<int> centres = prism.solved;
    centres[18] = prism.solved[19];
    centres[19] = prism.solved[18];
    JsonValue r5 = enginePrism.solve(prism, centres, prism.solved, options);
    std::cout << "  prism swapped centres: " << dumpJson(r5) << std::endl;
    CHECK_EQ(statusOf(r5), std::string("impossible"));
    CHECK_EQ(dumpJson(*r5.find("blame_slots")), std::string("[18,19]"));

    std::vector<int> mirrored = prism.solved;
    mirrored[1] = prism.solved[2];
    mirrored[2] = prism.solved[1];
    JsonValue r6 = enginePrism.solve(prism, mirrored, prism.solved, options);
    CHECK_EQ(statusOf(r6), std::string("impossible"));
    CHECK_EQ(dumpJson(*r6.find("blame_slots")), std::string("[0,1,2]"));
}

static void testInvalidInput() {
    std::cout << "invalid input" << std::endl;
    PuzzleFile prism = loadTestPuzzle("prism_painted");
    Engine engine;
    SolveOptions options;
    std::vector<int> typo = prism.initialState;
    typo[0] = 0;
    JsonValue response = engine.solve(prism, typo, prism.solved, options);
    CHECK_EQ(statusOf(response), std::string("invalid_input"));
    CHECK_EQ(dumpJson(response), std::string("{\"status\":\"invalid_input\",\"errors\":[{\"code\":\"S3\",\"state\":\"current\",\"token\":0,\"expected\":4,\"found\":5},{\"code\":\"S3\",\"state\":\"current\",\"token\":1,\"expected\":4,\"found\":3}]}"));

    std::vector<int> shortState = prism.solved;
    shortState.pop_back();
    CHECK_EQ(statusOf(engine.solve(prism, shortState, prism.solved, options)), std::string("invalid_input"));

    std::vector<int> unknownToken = prism.solved;
    unknownToken[3] = 99;
    CHECK_EQ(statusOf(engine.solve(prism, unknownToken, prism.solved, options)), std::string("invalid_input"));

    PuzzleFile numbers = loadTestPuzzle("cube2_numbers");
    std::vector<int> duplicate = numbers.solved;
    duplicate[0] = duplicate[1];
    CHECK_EQ(statusOf(engine.solve(numbers, duplicate, numbers.solved, options)), std::string("invalid_input"));
}


static std::vector<int> orderList(const PuzzleFile& puzzle) {
    std::vector<int> orders;
    for (size_t m = 0; m < puzzle.perms.size(); m++) {
        orders.push_back((int)permOrder(puzzle.perms[m]));
    }
    return orders;
}

static void testShortestIsOptimal() {
    std::cout << "shortest solutions are really shortest (prism, all 720 states checked by brute force)" << std::endl;
    PuzzleFile puzzle = loadTestPuzzle("prism_painted");
    int n = puzzle.slots;
    std::vector<Step> steps = buildSteps(puzzle.perms, orderList(puzzle));
    std::map<std::vector<int>, int> distance;
    std::vector<std::vector<int> > frontier;
    distance[makeIdentity(n)] = 0;
    frontier.push_back(makeIdentity(n));
    while (!frontier.empty()) {
        std::vector<std::vector<int> > next;
        for (size_t i = 0; i < frontier.size(); i++) {
            for (size_t s = 0; s < steps.size(); s++) {
                std::vector<int> child = composePerms(frontier[i], steps[s].perm);
                if (distance.count(child) == 0) {
                    distance[child] = distance[frontier[i]] + 1;
                    next.push_back(child);
                }
            }
        }
        frontier = next;
    }
    CHECK_EQ(distance.size(), 720u);

    Engine engine;
    SolveOptions options;
    std::mt19937 random(31);
    int matched = 0;
    for (int i = 0; i < 150; i++) {
        Perm p = makeIdentity(n);
        for (int k = 0; k < 25; k++) {
            int move = (int)(random() % puzzle.perms.size());
            int order = (int)permOrder(puzzle.perms[move]);
            p = composePerms(p, powerOfPerm(puzzle.perms[move], 1 + (int)(random() % (order - 1))));
        }
        std::vector<int> state = applyToState(puzzle.solved, p);
        JsonValue response = engine.solve(puzzle, state, puzzle.solved, options);
        int expected = distance[invertPerm(p)];
        if ((int)response.find("length")->number == expected && response.find("method")->text == "shortest") {
            matched++;
        }
    }
    CHECK_EQ(matched, 150);
}

static void testGodsNumberOn2x2() {
    std::cout << "2x2: every scramble solved in at most 11 moves (the known worst case)" << std::endl;
    PuzzleFile puzzle = loadTestPuzzle("cube2");
    Engine engine;
    SolveOptions options;
    std::mt19937 random(404);
    int longest = 0;
    int shortestCount = 0;
    for (int i = 0; i < 300; i++) {
        std::vector<int> state = scramble(puzzle, random, 40);
        JsonValue response = engine.solve(puzzle, state, puzzle.solved, options);
        int length = (int)response.find("length")->number;
        if (length > longest) {
            longest = length;
        }
        if (response.find("method")->text == "shortest") {
            shortestCount++;
        }
    }
    std::cout << "  longest solution found: " << longest << " moves" << std::endl;
    CHECK(longest <= 11);
    CHECK_EQ(shortestCount, 300);
}

static void testWindowShortening() {
    std::cout << "window shortening keeps the effect and never lengthens" << std::endl;
    PuzzleFile puzzle = loadTestPuzzle("cube2");
    std::vector<int> orders = orderList(puzzle);
    std::vector<Step> steps = buildSteps(puzzle.perms, orders);
    PeepholeTable table(steps, orders, puzzle.slots, 200000);
    CHECK(table.depth() >= 3);
    std::mt19937 random(8);
    int shorter = 0;
    for (int trial = 0; trial < 40; trial++) {
        Word word;
        for (int k = 0; k < 80; k++) {
            const Step& step = steps[random() % steps.size()];
            appendLetterMerged(word, step.move, step.exponent, orders);
        }
        Word better = table.improve(word, 100000);
        CHECK(better.size() <= word.size());
        std::vector<int> ramp = makeIdentity(puzzle.slots);
        CHECK(applyWord(puzzle, ramp, word) == applyWord(puzzle, ramp, better));
        if (better.size() < word.size()) {
            shorter++;
        }
    }
    std::cout << "  shortened " << shorter << " of 40 random words" << std::endl;
    CHECK(shorter > 30);
}

static void testImprovedOn3x3() {
    std::cout << "3x3: short words and windows give short solutions" << std::endl;
    PuzzleFile puzzle = loadTestPuzzle("cube3");
    Engine engine;
    SolveOptions options;
    std::mt19937 random(3);
    int longest = 0;
    int shorter = 0;
    for (int i = 0; i < 8; i++) {
        std::vector<int> state = scramble(puzzle, random, 40);
        JsonValue response = engine.solve(puzzle, state, puzzle.solved, options);
        CHECK_EQ(statusOf(response), std::string("solved"));
        CHECK(applyAllTokens(puzzle, state, movesOf(response)) == puzzle.solved);
        int length = (int)response.find("length")->number;
        if (length > longest) {
            longest = length;
        }
        if (length * 10 < (int)response.find("chain_solution_length")->number) {
            shorter++;
        }
    }
    std::cout << "  longest solution: " << longest << " moves" << std::endl;
    CHECK(longest < 250);
    CHECK_EQ(shorter, 8);
}

static void testShortWordTable() {
    std::cout << "short-word table is complete, valid and repeatable" << std::endl;
    PuzzleFile puzzle = loadTestPuzzle("cube3");
    StabilizerChain chain(puzzle.perms, puzzle.slots);
    std::vector<int> orders = orderList(puzzle);
    std::vector<Step> steps = buildSteps(puzzle.perms, orders);
    ShortWordTable first(chain, steps, orders, puzzle.slots);
    first.fill(30000, 200);
    ShortWordStats stats = first.stats();
    std::cout << "  filled " << stats.present << " of " << stats.total << ", longest entry " << stats.longest << std::endl;
    CHECK_EQ(stats.present, stats.total);
    CHECK(stats.longest <= 60);

    ShortWordTable second(chain, steps, orders, puzzle.slots);
    second.fill(30000, 200);
    CHECK_EQ(second.stats().longest, stats.longest);
    CHECK_EQ(second.stats().average, stats.average);

    std::mt19937 random(12);
    for (int i = 0; i < 20; i++) {
        Perm g = makeIdentity(puzzle.slots);
        for (int k = 0; k < 40; k++) {
            int move = (int)(random() % puzzle.perms.size());
            g = composePerms(g, powerOfPerm(puzzle.perms[move], 1 + (int)(random() % 3)));
        }
        Word word;
        CHECK(first.factor(g, word));
        std::vector<int> ramp = makeIdentity(puzzle.slots);
        CHECK(applyWord(puzzle, applyToState(ramp, g), word) == ramp);
    }
}

static bool readingIsUnique(const PuzzleFile& puzzle, const Relabeler& relabeler, const std::vector<int>& state) {
    CandidateTable table = relabeler.findCandidates(state, puzzle.solved);
    for (size_t p = 0; p < table.perPiece.size(); p++) {
        if (table.perPiece[p].size() != 1) {
            return false;
        }
    }
    return true;
}

static void checkPatternSearchAgainstBreadthFirst(const std::string& name, int count) {
    PuzzleFile puzzle = loadTestPuzzle(name);
    std::vector<int> orders = orderList(puzzle);
    std::vector<Step> steps = buildSteps(puzzle.perms, orders);
    PatternSet patterns(puzzle.perms, steps, puzzle.slots, 32ULL * 1024ULL * 1024ULL, 3);
    std::vector<std::vector<bool> > commutes = computeCommutes(puzzle.perms);
    Relabeler relabeler(puzzle);
    std::mt19937 random(61);
    int compared = 0;
    int admissibleCount = 0;
    int equalCount = 0;
    for (int i = 0; i < count; i++) {
        Perm g = makeIdentity(puzzle.slots);
        for (int k = 0; k < 25; k++) {
            int move = (int)(random() % puzzle.perms.size());
            int order = (int)permOrder(puzzle.perms[move]);
            if (order > 1) {
                g = composePerms(g, powerOfPerm(puzzle.perms[move], 1 + (int)(random() % (order - 1))));
            }
        }
        std::vector<int> state = applyToState(puzzle.solved, g);
        if (!readingIsUnique(puzzle, relabeler, state)) {
            continue;
        }
        ShortestResult bfs = findShortestWord(steps, state, puzzle.solved, 3000000);
        if (!bfs.found) {
            continue;
        }
        IdaResult ida = idaStarSearch(steps, commutes, patterns, g, 50000000ULL, 40);
        compared++;
        if (patterns.lookup(g) <= (int)bfs.word.size()) {
            admissibleCount++;
        }
        if (ida.found && (int)ida.word.size() == (int)bfs.word.size() && applyWord(puzzle, state, ida.word) == puzzle.solved) {
            equalCount++;
        }
    }
    std::cout << "  " << name << ": compared " << compared << " states, estimates admissible " << admissibleCount
              << ", same length as breadth-first " << equalCount << std::endl;
    CHECK(compared >= count / 2);
    CHECK_EQ(admissibleCount, compared);
    CHECK_EQ(equalCount, compared);
}

static void testPatternSearchAgreesWithBreadthFirst() {
    std::cout << "pattern databases never overestimate, and IDA* matches breadth-first search" << std::endl;
    checkPatternSearchAgainstBreadthFirst("prism_painted", 40);
    checkPatternSearchAgainstBreadthFirst("cube2", 30);
    checkPatternSearchAgainstBreadthFirst("skewb", 30);
    checkPatternSearchAgainstBreadthFirst("tower223", 30);
    checkPatternSearchAgainstBreadthFirst("pyraminx", 20);
}

static void testPatternMemoryBudget() {
    std::cout << "pattern databases respect the memory budget" << std::endl;
    PuzzleFile puzzle = loadTestPuzzle("tower332");
    std::vector<int> orders = orderList(puzzle);
    std::vector<Step> steps = buildSteps(puzzle.perms, orders);
    unsigned long long budget = 24ULL * 1024ULL * 1024ULL;
    PatternSet small(puzzle.perms, steps, puzzle.slots, budget, 3);
    std::cout << "  budget 24 MB, used " << small.memoryBytes() / 1048576 << " MB in " << small.count() << " databases" << std::endl;
    CHECK(small.count() >= 1);
    CHECK(small.memoryBytes() <= budget);
    PatternSet again(puzzle.perms, steps, puzzle.slots, budget, 3);
    CHECK_EQ(again.count(), small.count());
    CHECK_EQ(again.memoryBytes(), small.memoryBytes());
}

static void testMediumPuzzleIsSolvedOptimally() {
    std::cout << "3x3x2 tower (3.2 billion states): every scramble solved with a proven shortest solution" << std::endl;
    PuzzleFile puzzle = loadTestPuzzle("tower332");
    std::vector<int> orders = orderList(puzzle);
    std::vector<Step> steps = buildSteps(puzzle.perms, orders);
    Engine engine;
    SolveOptions options;
    std::mt19937 random(17);
    int shortestCount = 0;
    int longest = 0;
    int agreed = 0;
    int checked = 0;
    for (int i = 0; i < 12; i++) {
        std::vector<int> state = scramble(puzzle, random, 60);
        JsonValue response = engine.solve(puzzle, state, puzzle.solved, options);
        CHECK_EQ(statusOf(response), std::string("solved"));
        CHECK(applyAllTokens(puzzle, state, movesOf(response)) == puzzle.solved);
        int length = (int)response.find("length")->number;
        if (response.find("method")->text == "shortest") {
            shortestCount++;
        }
        if (length > longest) {
            longest = length;
        }
        ShortestResult bfs = findShortestWord(steps, state, puzzle.solved, 4000000);
        if (bfs.found) {
            checked++;
            if ((int)bfs.word.size() == length) {
                agreed++;
            }
        }
    }
    std::cout << "  proven shortest " << shortestCount << " of 12, longest " << longest << " moves, cross-checked "
              << checked << " against breadth-first search" << std::endl;
    CHECK_EQ(shortestCount, 12);
    CHECK(longest <= 16);
    CHECK_EQ(agreed, checked);

    SolveOptions tiny;
    tiny.idaMaxNodes = 200;
    std::vector<int> hard = scramble(puzzle, random, 80);
    JsonValue exhausted = engine.solve(puzzle, hard, puzzle.solved, tiny);
    CHECK_EQ(statusOf(exhausted), std::string("solved"));
    CHECK(applyAllTokens(puzzle, hard, movesOf(exhausted)) == puzzle.solved);

    SolveOptions off;
    off.useIda = false;
    std::vector<int> state = scramble(puzzle, random, 60);
    JsonValue fallback = engine.solve(puzzle, state, puzzle.solved, off);
    CHECK_EQ(statusOf(fallback), std::string("solved"));
    CHECK(applyAllTokens(puzzle, state, movesOf(fallback)) == puzzle.solved);
}

static void testDeterminism() {
    std::cout << "determinism" << std::endl;
    PuzzleFile puzzle = loadTestPuzzle("cube3");
    std::mt19937 random(99);
    std::vector<int> state = scramble(puzzle, random, 30);
    SolveOptions options;
    Engine first;
    Engine second;
    std::string a = dumpJson(first.solve(puzzle, state, puzzle.solved, options));
    std::string b = dumpJson(second.solve(puzzle, state, puzzle.solved, options));
    std::string c = dumpJson(first.solve(puzzle, state, puzzle.solved, options));
    CHECK_EQ(a, b);
    CHECK_EQ(a, c);
}

static void testIgnoresGeometry() {
    std::cout << "geometry is ignored" << std::endl;
    PuzzleFile withGeometry = loadTestPuzzle("prism_painted");
    JsonValue json;
    std::string error;
    parseJson(readText(std::string(TEST_DATA_DIR) + "/prism_painted.json"), json, error);
    JsonValue stripped = makeJsonObject();
    for (size_t i = 0; i < json.members.size(); i++) {
        if (json.members[i].first != "geometry" && json.members[i].first != "name") {
            stripped.add(json.members[i].first, json.members[i].second);
        }
    }
    LoadResult loaded = loadPuzzle(stripped);
    CHECK(loaded.ok);
    Engine engine;
    SolveOptions options;
    std::string a = dumpJson(engine.solve(withGeometry, withGeometry.initialState, withGeometry.goalState, options));
    std::string b = dumpJson(engine.solve(loaded.puzzle, loaded.puzzle.initialState, loaded.puzzle.goalState, options));
    CHECK_EQ(a, b);
}

static void testRenumberedSlots() {
    std::cout << "renumbered slots give the same answers" << std::endl;
    PuzzleFile original = loadTestPuzzle("prism_painted");
    int n = original.slots;
    std::mt19937 random(7);
    std::vector<int> sigma = makeIdentity(n);
    for (int i = n - 1; i > 0; i--) {
        int j = (int)(random() % (i + 1));
        std::swap(sigma[i], sigma[j]);
    }
    PuzzleFile shuffled = original;
    for (size_t m = 0; m < original.perms.size(); m++) {
        for (int i = 0; i < n; i++) {
            shuffled.perms[m][sigma[i]] = sigma[original.perms[m][i]];
        }
    }
    for (int i = 0; i < n; i++) {
        shuffled.solved[sigma[i]] = original.solved[i];
        shuffled.initialState[sigma[i]] = original.initialState[i];
        shuffled.goalState[sigma[i]] = original.goalState[i];
    }
    for (size_t p = 0; p < original.pieces.size(); p++) {
        for (size_t k = 0; k < original.pieces[p].size(); k++) {
            shuffled.pieces[p][k] = sigma[original.pieces[p][k]];
        }
    }
    StabilizerChain chainA(original.perms, n);
    StabilizerChain chainB(shuffled.perms, n);
    CHECK_EQ(chainA.order().toString(), chainB.order().toString());
    Engine engine;
    SolveOptions options;
    JsonValue a = engine.solve(original, original.initialState, original.goalState, options);
    JsonValue b = engine.solve(shuffled, shuffled.initialState, shuffled.goalState, options);
    CHECK_EQ(dumpJson(*a.find("moves")), dumpJson(*b.find("moves")));
}

static void timed(const char* label, void (*test)()) {
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    test();
    std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now();
    long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    std::cout << "  (" << label << " took " << ms << " ms)" << std::endl;
}

int main() {
    timed("permutations", testPermutations);
    timed("words", testWords);
    timed("big numbers", testBigNumber);
    timed("json", testJson);
    timed("validation", testLoadValidation);
    timed("group orders", testGroupOrders);
    timed("random scrambles", testRandomScrambles);
    timed("shortest is optimal", testShortestIsOptimal);
    timed("2x2 worst case", testGodsNumberOn2x2);
    timed("window shortening", testWindowShortening);
    timed("3x3 short solutions", testImprovedOn3x3);
    timed("short-word table", testShortWordTable);
    timed("pattern databases vs breadth-first", testPatternSearchAgreesWithBreadthFirst);
    timed("pattern memory budget", testPatternMemoryBudget);
    timed("medium puzzle optimal", testMediumPuzzleIsSolvedOptimally);
    timed("large puzzle", testLargePuzzle);
    timed("word length cap", testWordLengthCap);
    timed("painted prism", testPrismPainted);
    timed("custom goal", testCustomGoal);
    timed("impossible", testImpossible);
    timed("invalid input", testInvalidInput);
    timed("determinism", testDeterminism);
    timed("geometry ignored", testIgnoresGeometry);
    timed("renumbered slots", testRenumberedSlots);
    std::cout << std::endl << checks << " checks, " << failures << " failures" << std::endl;
    return failures == 0 ? 0 : 1;
}
