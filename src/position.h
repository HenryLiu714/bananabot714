#pragma once
#include <string>
#include <string_view>

#include "bitboard.h"

constexpr std::string_view START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

// Fills the Zobrist keys. Call once at startup, with init_bitboards.
void init_zobrist();

// The full game state. by_type/by_color answer "where are the X?" with one AND;
// board answers "what is on square s?" without scanning twelve bitboards.
// put_piece/remove_piece keep the three in step.
struct Position {
    Bitboard by_type[6];
    Bitboard by_color[2];
    Piece board[64];
    Color side_to_move;
    int castling;        // WHITE_OO | WHITE_OOO | BLACK_OO | BLACK_OOO
    Square ep_square;    // square a pawn can capture onto en passant, or NO_SQUARE
    int halfmove_clock;  // plies since the last capture or pawn move (50-move rule)
    int fullmove_number;
    // Zobrist hash of everything that makes positions the same for repetition
    // and the transposition table: pieces, side to move, castling rights and
    // en passant square. Updated incrementally by put_piece, remove_piece and
    // make_move; compute_key rebuilds it from scratch.
    uint64_t key;

    // Replaces the whole position. Returns false, leaving it unchanged, if the
    // FEN is malformed.
    bool set_fen(std::string_view fen);
    std::string fen() const;
    std::string pretty() const;  // ASCII board, for debugging
    uint64_t compute_key() const;

    Bitboard pieces(PieceType pt) const { return by_type[pt]; }
    Bitboard pieces(Color c) const { return by_color[c]; }
    Bitboard pieces(Color c, PieceType pt) const { return by_color[c] & by_type[pt]; }
    Bitboard occupied() const { return by_color[WHITE] | by_color[BLACK]; }
    Piece piece_on(Square s) const { return board[s]; }
    Square king_square(Color c) const { return lsb(pieces(c, KING)); }

    // Is square s attacked by a piece of color `by`?
    bool attacked(Square s, Color by) const;
    bool in_check() const { return attacked(king_square(side_to_move), ~side_to_move); }

    // Plays m, which must be pseudo-legal in this position.
    void make_move(Move m);

    void put_piece(Piece p, Square s);
    void remove_piece(Square s);
};
