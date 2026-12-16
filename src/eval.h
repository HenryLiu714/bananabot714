#pragma once
#include "position.h"

// Indexed by PieceType, in centipawns. The king is 0: both sides always have one.
constexpr int PIECE_VALUE[6] = {100, 300, 300, 500, 900, 0};

// Score in centipawns from the side to move's point of view: positive means
// the side to move is ahead.
int evaluate(const Position& pos);
