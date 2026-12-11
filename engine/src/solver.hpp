#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "chain.hpp"
#include "peephole.hpp"
#include "shortener.hpp"
#include "shortwords.hpp"
#include "idastar.hpp"
#include "patterndb.hpp"
#include "json.hpp"
#include "puzzle.hpp"
#include "relabeler.hpp"

struct SolveOptions {
    bool wantShortest = true;
    int maxAttempts = 20000;
    unsigned long long smallGroupLimit = 1000000000ULL;
    int searchNodesSmall = 2000000;
    int searchNodesLarge = 200000;
    unsigned long long maxWordLetters = 5000000;
    long long peepholeChecks = 60000;
    bool useShortWords = true;
    long long shortWordCandidates = 0;
    int shortWordMaxLength = 200;
    bool useIda = true;
    unsigned long long idaMemoryBytes = 96ULL * 1024ULL * 1024ULL;
    int idaPatterns = 3;
    unsigned long long idaMaxNodes = 10000000ULL;
    int idaMaxDepth = 40;
    unsigned long long idaGroupLimit = 10000000000000ULL;
    int peepholeMaxElements = 200000;
};

class Engine {
public:
    JsonValue solve(const PuzzleFile& puzzle, const std::vector<int>& current, const std::vector<int>& goal,
                    const SolveOptions& options);
    JsonValue describe(const PuzzleFile& puzzle);
    JsonValue shortWordReport(const PuzzleFile& puzzle, long long candidates, int maxLength);
    JsonValue patternReport(const PuzzleFile& puzzle, unsigned long long memoryBytes, int patternCount);

private:
    struct Prepared {
        PuzzleFile puzzle;
        StabilizerChain chain;
        Relabeler relabeler;
        std::vector<Step> steps;
        std::unique_ptr<PeepholeTable> peephole;
        std::unique_ptr<ShortWordTable> shortWords;
        std::unique_ptr<PatternSet> patterns;
        bool patternsTried = false;
        std::vector<std::vector<bool> > commutes;
        Prepared(const PuzzleFile& file) : puzzle(file), chain(file.perms, file.slots), relabeler(file) {
            steps = buildSteps(file.perms, chain.orders());
        }
    };

    std::map<std::string, std::unique_ptr<Prepared> > cache;
    Prepared& prepare(const PuzzleFile& puzzle);
};

std::vector<int> applyWord(const PuzzleFile& puzzle, const std::vector<int>& state, const Word& word);
