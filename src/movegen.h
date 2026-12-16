#pragma once
#include <string>
#include <string_view>

#include "position.h"

struct MoveList {
    Move moves[256];  // the most pseudo-legal moves any position has is well under this
    int size = 0;
    void add(Move m) { moves[size++] = m; }
    Move* begin() { return moves; }
    Move* end() { return moves + size; }
};

// Every legal move in pos.
void generate_legal(const Position& pos, MoveList& list);

// The legal captures (en passant included) and promotions in pos.
void generate_legal_captures(const Position& pos, MoveList& list);

std::string move_to_uci(Move m);

// The legal move that `uci` names in pos, or NO_MOVE.
Move parse_uci_move(const Position& pos, std::string_view uci);
