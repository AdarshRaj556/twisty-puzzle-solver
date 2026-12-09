#pragma once

#include <functional>
#include <vector>

#include "permutation.hpp"
#include "puzzle.hpp"

struct Placement {
    int piece;
    std::vector<int> slots;
};

struct CandidateTable {
    std::vector<std::vector<Placement> > perPiece;
    std::vector<int> piecesWithoutCandidates;
};

struct EnumerationResult {
    int attempts = 0;
    bool hitLimit = false;
    bool stopped = false;
};

class Relabeler {
public:
    explicit Relabeler(const PuzzleFile& puzzle);

    const std::vector<std::vector<int> >& pieces() const { return pieceSlots; }
    CandidateTable findCandidates(const std::vector<int>& current, const std::vector<int>& goal) const;
    EnumerationResult enumerate(const CandidateTable& table, int limit, const std::function<bool(const Perm&)>& visit) const;

private:
    int slotCount;
    std::vector<std::vector<int> > pieceSlots;
    std::vector<std::vector<Placement> > placements;
};
