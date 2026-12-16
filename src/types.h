#pragma once
#include <cstdint>

using Bitboard = uint64_t;

// Squares are numbered a1 = 0, b1 = 1, ..., h1 = 7, a2 = 8, ..., h8 = 63,
// so bit N of a bitboard is square N.
using Square = int;
constexpr Square NO_SQUARE = 64;

constexpr int file_of(Square s) { return s & 7; }
constexpr int rank_of(Square s) { return s >> 3; }
constexpr Square make_square(int file, int rank) { return rank * 8 + file; }

enum Color { WHITE, BLACK };
constexpr Color operator~(Color c) { return Color(c ^ 1); }

enum PieceType { PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING };

// White pieces 0-5, black pieces 6-11, in PieceType order.
enum Piece : uint8_t { NO_PIECE = 12 };
constexpr Piece make_piece(Color c, PieceType pt) { return Piece(c * 6 + pt); }
constexpr Color color_of(Piece p) { return Color(p / 6); }
constexpr PieceType type_of(Piece p) { return PieceType(p % 6); }

// Castling rights, one bit each.
enum : int {
    WHITE_OO = 1,
    WHITE_OOO = 2,
    BLACK_OO = 4,
    BLACK_OOO = 8,
};

enum MoveFlag : uint8_t { NORMAL, PROMOTION, EN_PASSANT, CASTLING };

// Castling is stored as the king's two-square move, as UCI writes it.
struct Move {
    uint8_t from = 0, to = 0;
    uint8_t flag = NORMAL;
    uint8_t promotion = PAWN;  // the new PieceType when flag == PROMOTION

    constexpr Move() = default;
    constexpr Move(Square f, Square t, MoveFlag fl = NORMAL, PieceType promo = PAWN)
        : from(uint8_t(f)), to(uint8_t(t)), flag(fl), promotion(uint8_t(promo)) {}
    bool operator==(const Move&) const = default;
};
constexpr Move NO_MOVE{};
