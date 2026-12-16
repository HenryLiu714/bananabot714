#include <cstdio>
#include <string>

#include "../src/bitboard.h"
#include "../src/movegen.h"
#include "../src/position.h"

static int failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::fprintf(stderr, "%s:%d: FAILED: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                      \
        }                                                                    \
    } while (0)

constexpr Square sq(const char* name) { return make_square(name[0] - 'a', name[1] - '1'); }

// Every blocker arrangement on every square: the magic lookup must agree with
// walking the rays.
static void test_magics_match_slow_attacks() {
    int mismatches = 0;
    for (PieceType pt : {ROOK, BISHOP}) {
        const Magic* magics = pt == ROOK ? ROOK_MAGICS : BISHOP_MAGICS;
        for (Square s = 0; s < 64; s++) {
            Bitboard mask = magics[s].mask, b = 0;
            do {
                Bitboard fast = pt == ROOK ? rook_attacks(s, b) : bishop_attacks(s, b);
                if (fast != sliding_attacks_slow(pt, s, b)) mismatches++;
                b = (b - mask) & mask;
            } while (b);
        }
    }
    CHECK(mismatches == 0);
    // Squares outside the mask (edges, other pieces) must not change the answer.
    CHECK(rook_attacks(sq("a1"), ~0ULL) == (bit(sq("a2")) | bit(sq("b1"))));
    CHECK(popcount(rook_attacks(sq("d4"), 0)) == 14);
    CHECK(popcount(bishop_attacks(sq("d4"), 0)) == 13);
    CHECK(popcount(queen_attacks(sq("d4"), 0)) == 27);
}

static void test_fen_round_trip() {
    const char* fens[] = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "rnbqkbnr/ppp1p1pp/8/3pPp2/8/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 3",
        "4k3/8/8/8/3pP3/8/8/4K3 b - e3 0 1",
        "r3k2r/8/8/8/8/8/8/R3K2R b Kq - 17 42",
    };
    for (const char* fen : fens) {
        Position p;
        CHECK(p.set_fen(fen));
        if (p.fen() != fen) {
            std::fprintf(stderr, "round trip:\n  in:  %s\n  out: %s\n", fen, p.fen().c_str());
            failures++;
        }
    }
}

static void test_fen_counters_optional() {
    Position p;
    CHECK(p.set_fen("4k3/8/8/8/8/8/8/4K3 w - -"));
    CHECK(p.fen() == "4k3/8/8/8/8/8/8/4K3 w - - 0 1");
}

static uint64_t perft(const Position& pos, int depth) {
    MoveList moves;
    generate_legal(pos, moves);
    if (depth == 1) return moves.size;
    uint64_t total = 0;
    for (Move m : moves) {
        Position next = pos;
        next.make_move(m);
        total += perft(next, depth - 1);
    }
    return total;
}

// Leaf counts from the Chess Programming Wiki's "Perft Results" page. Together
// these positions cover castling, en passant, promotion, pins and checks.
static void test_perft() {
    struct Case {
        const char* fen;
        int depth;
        uint64_t nodes;
    };
    const Case cases[] = {
        {"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 4, 197281},
        {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 3, 97862},
        {"8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624},
        {"r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333},
        {"rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 3, 62379},
    };
    for (const Case& c : cases) {
        Position p;
        CHECK(p.set_fen(c.fen));
        uint64_t got = perft(p, c.depth);
        if (got != c.nodes) {
            std::fprintf(stderr, "perft %d of %s: got %llu, want %llu\n", c.depth, c.fen,
                         (unsigned long long)got, (unsigned long long)c.nodes);
            failures++;
        }
    }
}

// generate_legal_captures must give exactly the captures and promotions that
// generate_legal does, in every position of a few small perft trees.
static int captures_mismatches(const Position& pos, int depth) {
    MoveList all, captures;
    generate_legal(pos, all);
    generate_legal_captures(pos, captures);
    int expected = 0;
    for (Move m : all)
        if (pos.piece_on(m.to) != NO_PIECE || m.flag == EN_PASSANT || m.flag == PROMOTION) expected++;
    int mismatches = expected != captures.size;
    for (Move m : captures) {
        bool found = false;
        for (Move a : all) found |= a == m;
        mismatches += !found;
    }
    if (depth > 1) {
        for (Move m : all) {
            Position next = pos;
            next.make_move(m);
            mismatches += captures_mismatches(next, depth - 1);
        }
    }
    return mismatches;
}

static void test_captures_match_full_generation() {
    const char* fens[] = {
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
    };
    for (const char* fen : fens) {
        Position p;
        CHECK(p.set_fen(fen));
        CHECK(captures_mismatches(p, 3) == 0);
    }
}

// The incrementally updated key must equal one computed from scratch, in every
// position of a few perft trees (castling, en passant and promotions included).
static int key_mismatches(const Position& pos, int depth) {
    int mismatches = pos.key != pos.compute_key();
    if (depth == 0) return mismatches;
    MoveList moves;
    generate_legal(pos, moves);
    for (Move m : moves) {
        Position next = pos;
        next.make_move(m);
        mismatches += key_mismatches(next, depth - 1);
    }
    return mismatches;
}

static void test_zobrist() {
    const char* fens[] = {
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
    };
    for (const char* fen : fens) {
        Position p;
        CHECK(p.set_fen(fen));
        CHECK(key_mismatches(p, 3) == 0);
    }

    // The same position by two move orders has the same key.
    Position a, b;
    a.set_fen(START_FEN);
    b.set_fen(START_FEN);
    for (const char* m : {"g1f3", "g8f6", "b1c3"}) a.make_move(parse_uci_move(a, m));
    for (const char* m : {"b1c3", "g8f6", "g1f3"}) b.make_move(parse_uci_move(b, m));
    CHECK(a.key == b.key);
}

int main() {
    init_bitboards();
    init_zobrist();
    test_magics_match_slow_attacks();
    test_fen_round_trip();
    test_fen_counters_optional();
    test_perft();
    test_captures_match_full_generation();
    test_zobrist();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("all tests passed\n");
    return 0;
}
