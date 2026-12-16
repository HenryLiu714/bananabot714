#include "bitboard.h"

#include <cstdlib>

#include "util.h"

Bitboard KNIGHT_ATTACKS[64];
Bitboard KING_ATTACKS[64];
Bitboard PAWN_ATTACKS[2][64];
Magic ROOK_MAGICS[64];
Magic BISHOP_MAGICS[64];

namespace {

// Sum over squares of 2^popcount(mask): every blocker subset gets one slot.
Bitboard ROOK_TABLE[102400];
Bitboard BISHOP_TABLE[5248];

struct Step {
    int df, dr;
};
constexpr Step ROOK_DIRS[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
constexpr Step BISHOP_DIRS[4] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
constexpr Step KNIGHT_STEPS[8] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
constexpr Step KING_STEPS[8] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};

bool on_board(int file, int rank) { return file >= 0 && file < 8 && rank >= 0 && rank < 8; }

Bitboard step_attacks(Square s, const Step* steps, int n) {
    Bitboard b = 0;
    for (int i = 0; i < n; i++) {
        int f = file_of(s) + steps[i].df, r = rank_of(s) + steps[i].dr;
        if (on_board(f, r)) b |= bit(make_square(f, r));
    }
    return b;
}

void init_magics(PieceType pt, Magic* magics, Bitboard* table) {
    Bitboard occupancy[4096], reference[4096];
    int epoch[4096] = {};
    int attempt = 0;
    Rng rng{0x9E3779B97F4A7C15ULL};
    Bitboard* next_slot = table;

    for (Square s = 0; s < 64; s++) {
        Magic& m = magics[s];
        // Edge squares never block anything beyond themselves, so leave them out.
        Bitboard edges = ((RANK_1 | RANK_8) & ~rank_bb(s)) | ((FILE_A | FILE_H) & ~file_bb(s));
        m.mask = sliding_attacks_slow(pt, s, 0) & ~edges;
        m.shift = 64 - popcount(m.mask);
        m.attacks = next_slot;

        // Every subset of the mask (Carry-Rippler enumeration).
        int size = 0;
        Bitboard b = 0;
        do {
            occupancy[size] = b;
            reference[size] = sliding_attacks_slow(pt, s, b);
            size++;
            b = (b - m.mask) & m.mask;
        } while (b);
        next_slot += size;

        // Try random magics until one maps no two subsets with different
        // attacks to the same slot.
        for (int i = 0; i < size;) {
            // Magics with few set bits are found much faster.
            m.magic = rng.next() & rng.next() & rng.next();
            if (popcount((m.mask * m.magic) >> 56) < 6) continue;
            attempt++;
            for (i = 0; i < size; i++) {
                unsigned idx = m.index(occupancy[i]);
                if (epoch[idx] < attempt) {
                    epoch[idx] = attempt;
                    m.attacks[idx] = reference[i];
                } else if (m.attacks[idx] != reference[i]) {
                    break;
                }
            }
        }
    }
    if (next_slot - table != (pt == ROOK ? 102400 : 5248)) std::abort();
}

}  // namespace

Bitboard sliding_attacks_slow(PieceType pt, Square s, Bitboard occupied) {
    const Step* dirs = pt == ROOK ? ROOK_DIRS : BISHOP_DIRS;
    Bitboard b = 0;
    for (int i = 0; i < 4; i++) {
        int f = file_of(s), r = rank_of(s);
        while (true) {
            f += dirs[i].df;
            r += dirs[i].dr;
            if (!on_board(f, r)) break;
            Square to = make_square(f, r);
            b |= bit(to);
            if (occupied & bit(to)) break;
        }
    }
    return b;
}

void init_bitboards() {
    constexpr Step WHITE_PAWN_CAPTURES[2] = {{-1, 1}, {1, 1}};
    constexpr Step BLACK_PAWN_CAPTURES[2] = {{-1, -1}, {1, -1}};
    for (Square s = 0; s < 64; s++) {
        KNIGHT_ATTACKS[s] = step_attacks(s, KNIGHT_STEPS, 8);
        KING_ATTACKS[s] = step_attacks(s, KING_STEPS, 8);
        PAWN_ATTACKS[WHITE][s] = step_attacks(s, WHITE_PAWN_CAPTURES, 2);
        PAWN_ATTACKS[BLACK][s] = step_attacks(s, BLACK_PAWN_CAPTURES, 2);
    }
    init_magics(ROOK, ROOK_MAGICS, ROOK_TABLE);
    init_magics(BISHOP, BISHOP_MAGICS, BISHOP_TABLE);
}
