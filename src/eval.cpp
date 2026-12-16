#include "eval.h"

int evaluate(const Position& pos) {
    Color us = pos.side_to_move;
    int score = 0;
    for (int pt = PAWN; pt <= QUEEN; pt++) {
        score += PIECE_VALUE[pt] * (popcount(pos.pieces(us, PieceType(pt))) -
                                    popcount(pos.pieces(~us, PieceType(pt))));
    }
    return score;
}
