#include "relabeler.hpp"

#include <algorithm>
#include <set>

Relabeler::Relabeler(const PuzzleFile& puzzle) : slotCount(puzzle.slots), pieceSlots(puzzle.pieces) {
    std::vector<int> pieceOfSlot(slotCount, 0);
    for (size_t p = 0; p < pieceSlots.size(); p++) {
        for (size_t k = 0; k < pieceSlots[p].size(); k++) {
            pieceOfSlot[pieceSlots[p][k]] = (int)p;
        }
    }
    for (size_t p = 0; p < pieceSlots.size(); p++) {
        std::vector<Placement> found;
        std::set<std::vector<int> > seen;
        std::vector<std::vector<int> > frontier;

        Placement start;
        start.piece = (int)p;
        start.slots = pieceSlots[p];
        found.push_back(start);
        seen.insert(start.slots);
        frontier.push_back(start.slots);

        while (!frontier.empty()) {
            std::vector<std::vector<int> > next;
            for (size_t f = 0; f < frontier.size(); f++) {
                for (size_t m = 0; m < puzzle.perms.size(); m++) {
                    std::vector<int> moved;
                    for (size_t k = 0; k < frontier[f].size(); k++) {
                        moved.push_back(puzzle.perms[m][frontier[f][k]]);
                    }
                    if (seen.count(moved) == 0) {
                        seen.insert(moved);
                        Placement placement;
                        placement.piece = pieceOfSlot[moved[0]];
                        placement.slots = moved;
                        found.push_back(placement);
                        next.push_back(moved);
                    }
                }
            }
            frontier = next;
        }
        placements.push_back(found);
    }
}

CandidateTable Relabeler::findCandidates(const std::vector<int>& current, const std::vector<int>& goal) const {
    CandidateTable table;
    for (size_t p = 0; p < pieceSlots.size(); p++) {
        std::vector<Placement> matches;
        for (size_t i = 0; i < placements[p].size(); i++) {
            const Placement& placement = placements[p][i];
            bool allMatch = true;
            for (size_t k = 0; k < pieceSlots[p].size(); k++) {
                if (current[placement.slots[k]] != goal[pieceSlots[p][k]]) {
                    allMatch = false;
                    break;
                }
            }
            if (allMatch) {
                matches.push_back(placement);
            }
        }
        if (matches.empty()) {
            table.piecesWithoutCandidates.push_back((int)p);
        }
        table.perPiece.push_back(matches);
    }
    return table;
}

namespace {

struct Search {
    const std::vector<std::vector<int> >& pieceSlots;
    const CandidateTable& table;
    int slotCount;
    int limit;
    const std::function<bool(const Perm&)>& visit;
    std::vector<int> order;
    std::vector<const Placement*> chosen;
    std::set<int> usedPieces;
    EnumerationResult result;

    Search(const std::vector<std::vector<int> >& slots, const CandidateTable& candidateTable, int count, int maxAttempts,
           const std::function<bool(const Perm&)>& callback)
        : pieceSlots(slots), table(candidateTable), slotCount(count), limit(maxAttempts), visit(callback) {}

    void go(size_t position) {
        if (result.stopped || result.hitLimit) {
            return;
        }
        if (position == order.size()) {
            Perm g(slotCount, 0);
            for (size_t p = 0; p < pieceSlots.size(); p++) {
                for (size_t k = 0; k < pieceSlots[p].size(); k++) {
                    g[pieceSlots[p][k]] = chosen[p]->slots[k];
                }
            }
            result.attempts++;
            if (visit(g)) {
                result.stopped = true;
            } else if (result.attempts >= limit) {
                result.hitLimit = true;
            }
            return;
        }
        int piece = order[position];
        const std::vector<Placement>& options = table.perPiece[piece];
        for (size_t i = 0; i < options.size(); i++) {
            if (usedPieces.count(options[i].piece) > 0) {
                continue;
            }
            usedPieces.insert(options[i].piece);
            chosen[piece] = &options[i];
            go(position + 1);
            usedPieces.erase(options[i].piece);
            if (result.stopped || result.hitLimit) {
                return;
            }
        }
    }
};

}

EnumerationResult Relabeler::enumerate(const CandidateTable& table, int limit, const std::function<bool(const Perm&)>& visit) const {
    Search search(pieceSlots, table, slotCount, limit, visit);
    for (size_t p = 0; p < pieceSlots.size(); p++) {
        search.order.push_back((int)p);
    }
    std::stable_sort(search.order.begin(), search.order.end(), [&table](int a, int b) {
        return table.perPiece[a].size() < table.perPiece[b].size();
    });
    search.chosen.assign(pieceSlots.size(), nullptr);
    search.go(0);
    return search.result;
}
