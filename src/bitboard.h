#pragma once
#include "types.h"

constexpr Bitboard FILE_A = 0x0101010101010101ULL;
constexpr Bitboard FILE_H = FILE_A << 7;
constexpr Bitboard RANK_1 = 0xFFULL;
constexpr Bitboard RANK_8 = RANK_1 << 56;

constexpr Bitboard bit(Square s) { return 1ULL << s; }
constexpr Bitboard file_bb(Square s) { return FILE_A << file_of(s); }
constexpr Bitboard rank_bb(Square s) { return RANK_1 << (8 * rank_of(s)); }

inline int popcount(Bitboard b) { return __builtin_popcountll(b); }
inline Square lsb(Bitboard b) { return __builtin_ctzll(b); }  // b must be nonzero
inline Square pop_lsb(Bitboard& b) {
    Square s = lsb(b);
    b &= b - 1;
    return s;
}

// Squares attacked by a piece on each square. Pawn attacks are captures only;
// pushes come from shifting the pawn bitboard.
extern Bitboard KNIGHT_ATTACKS[64];
extern Bitboard KING_ATTACKS[64];
extern Bitboard PAWN_ATTACKS[2][64];

// Magic bitboards: (occupied & mask) * magic >> shift is a perfect index into
// that square's slice of the attack table, for every blocker arrangement.
struct Magic {
    Bitboard mask;  // squares whose occupancy can change the attacks (edges excluded)
    Bitboard magic;
    Bitboard* attacks;
    int shift;
    unsigned index(Bitboard occupied) const {
        return unsigned(((occupied & mask) * magic) >> shift);
    }
};
extern Magic ROOK_MAGICS[64];
extern Magic BISHOP_MAGICS[64];

inline Bitboard rook_attacks(Square s, Bitboard occupied) {
    const Magic& m = ROOK_MAGICS[s];
    return m.attacks[m.index(occupied)];
}
inline Bitboard bishop_attacks(Square s, Bitboard occupied) {
    const Magic& m = BISHOP_MAGICS[s];
    return m.attacks[m.index(occupied)];
}
inline Bitboard queen_attacks(Square s, Bitboard occupied) {
    return rook_attacks(s, occupied) | bishop_attacks(s, occupied);
}

// Walks each ray square by square. Used to build the magic tables, and by tests
// as the reference the magic lookups must match.
Bitboard sliding_attacks_slow(PieceType pt, Square s, Bitboard occupied);

// Fills every table above. Call once at startup, before anything else.
void init_bitboards();
