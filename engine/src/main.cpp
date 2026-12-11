#include <fstream>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "json.hpp"
#include "puzzle.hpp"
#include "solver.hpp"

static bool readFile(const std::string& path, std::string& text) {
    std::ifstream file(path.c_str(), std::ios::in | std::ios::binary);
    if (!file) {
        return false;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    text = buffer.str();
    return true;
}

static void printUsage() {
    std::cerr << "usage:\n"
              << "  engine info  puzzle.json\n"
              << "  engine solve puzzle.json [request.json]\n"
              << "\n"
              << "solve without a request file uses initial_state and goal_state from the puzzle file.\n"
              << "a request file looks like {\"current\": [...], \"goal\": \"solved\", \"options\": {\"quality\": \"short\"}}\n";
}

static int printErrors(const std::string& status, const std::vector<std::string>& errors) {
    JsonValue response = makeJsonObject();
    response.add("status", makeJsonString(status));
    response.add("errors", makeJsonStringArray(errors));
    std::cout << dumpJson(response) << std::endl;
    return 2;
}

static bool loadJsonFile(const std::string& path, JsonValue& value, std::vector<std::string>& errors) {
    std::string text;
    if (!readFile(path, text)) {
        errors.push_back("cannot read " + path);
        return false;
    }
    std::string parseError;
    if (!parseJson(text, value, parseError)) {
        errors.push_back(path + ": " + parseError);
        return false;
    }
    return true;
}

static bool readNumberList(const JsonValue* value, std::vector<int>& output, bool allowNull) {
    if (value == nullptr || !value->isArray()) {
        return false;
    }
    output.clear();
    for (size_t i = 0; i < value->items.size(); i++) {
        if (allowNull && value->items[i].isNull()) {
            output.push_back(-1);
        } else if (value->items[i].isWholeNumber()) {
            output.push_back((int)value->items[i].number);
        } else {
            output.push_back(-2);
        }
    }
    return true;
}

int main(int argc, char** argv) {
    if (argc < 3) {
        printUsage();
        return 2;
    }
    std::string command = argv[1];
    std::string puzzlePath = argv[2];

    std::vector<std::string> errors;
    JsonValue puzzleJson;
    if (!loadJsonFile(puzzlePath, puzzleJson, errors)) {
        return printErrors("invalid_puzzle", errors);
    }
    LoadResult loaded = loadPuzzle(puzzleJson);
    if (!loaded.ok) {
        return printErrors("invalid_puzzle", loaded.errors);
    }
    const PuzzleFile& puzzle = loaded.puzzle;
    Engine engine;

    if (command == "info") {
        JsonValue info = engine.describe(puzzle);
        info.add("warnings", makeJsonStringArray(loaded.warnings));
        std::cout << dumpJson(info) << std::endl;
        return 0;
    }

    if (command == "shortwords") {
        long long candidates = argc >= 4 ? std::atoll(argv[3]) : 300000;
        int maxLength = argc >= 5 ? std::atoi(argv[4]) : 200;
        std::cout << dumpJson(engine.shortWordReport(puzzle, candidates, maxLength)) << std::endl;
        return 0;
    }

    if (command == "pdb") {
        unsigned long long megabytes = argc >= 4 ? (unsigned long long)std::atoll(argv[3]) : 96ULL;
        int patternCount = argc >= 5 ? std::atoi(argv[4]) : 3;
        std::cout << dumpJson(engine.patternReport(puzzle, megabytes * 1024ULL * 1024ULL, patternCount)) << std::endl;
        return 0;
    }

    if (command != "solve") {
        printUsage();
        return 2;
    }

    std::vector<int> current;
    std::vector<int> goal = puzzle.solved;
    SolveOptions options;

    if (argc >= 4) {
        JsonValue request;
        if (!loadJsonFile(argv[3], request, errors)) {
            return printErrors("invalid_request", errors);
        }
        if (!readNumberList(request.find("current"), current, false)) {
            errors.push_back("the request needs a current list");
            return printErrors("invalid_request", errors);
        }
        const JsonValue* goalValue = request.find("goal");
        if (goalValue != nullptr && goalValue->isArray()) {
            readNumberList(goalValue, goal, true);
        }
        const JsonValue* optionValue = request.find("options");
        if (optionValue != nullptr) {
            const JsonValue* quality = optionValue->find("quality");
            if (quality != nullptr && quality->isString() && quality->text == "fast") {
                options.wantShortest = false;
            }
            const JsonValue* idaOption = optionValue->find("ida");
            if (idaOption != nullptr && idaOption->type == JsonType::Bool) {
                options.useIda = idaOption->boolean;
            }
            const JsonValue* idaNodes = optionValue->find("ida_max_nodes");
            if (idaNodes != nullptr && idaNodes->isWholeNumber() && idaNodes->number >= 0 && idaNodes->number <= 4000000000.0) {
                options.idaMaxNodes = (unsigned long long)idaNodes->number;
            }
            const JsonValue* idaMemory = optionValue->find("ida_memory_mb");
            if (idaMemory != nullptr && idaMemory->isWholeNumber() && idaMemory->number >= 1 && idaMemory->number <= 2000) {
                options.idaMemoryBytes = (unsigned long long)idaMemory->number * 1024ULL * 1024ULL;
            }
            const JsonValue* wordsOption = optionValue->find("short_words");
            if (wordsOption != nullptr && wordsOption->type == JsonType::Bool) {
                options.useShortWords = wordsOption->boolean;
            }
            const JsonValue* candidates = optionValue->find("short_word_candidates");
            if (candidates != nullptr && candidates->isWholeNumber() && candidates->number >= 0 && candidates->number <= 100000000) {
                options.shortWordCandidates = (long long)candidates->number;
            }
            const JsonValue* maxLength = optionValue->find("short_word_max_length");
            if (maxLength != nullptr && maxLength->isWholeNumber() && maxLength->number >= 4 && maxLength->number <= 5000) {
                options.shortWordMaxLength = (int)maxLength->number;
            }
            const JsonValue* checks = optionValue->find("peephole_checks");
            if (checks != nullptr && checks->isWholeNumber() && checks->number >= 0 && checks->number <= 100000000) {
                options.peepholeChecks = (long long)checks->number;
            }
        }
    } else {
        if (!puzzle.hasInitialState) {
            errors.push_back("the puzzle file has no initial_state and no request file was given");
            return printErrors("invalid_request", errors);
        }
        current = puzzle.initialState;
        if (puzzle.hasGoalState) {
            goal = puzzle.goalState;
        }
    }

    JsonValue response = engine.solve(puzzle, current, goal, options);
    std::cout << dumpJson(response) << std::endl;
    return 0;
}
