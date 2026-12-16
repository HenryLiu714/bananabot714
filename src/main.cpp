#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>

#include "movegen.h"
#include "search.h"
#include "util.h"

namespace {

// `position startpos|fen <FEN> [moves m1 m2 ...]`. On a bad FEN or move,
// reports it on stderr and keeps the previous position.
void handle_position(Position& pos, const std::vector<std::string_view>& words) {
    Position next;
    size_t i = 1;
    if (i < words.size() && words[i] == "startpos") {
        next.set_fen(START_FEN);
        i++;
    } else if (i < words.size() && words[i] == "fen") {
        std::string fen;
        for (i++; i < words.size() && words[i] != "moves"; i++) {
            fen += words[i];
            fen += ' ';
        }
        if (!next.set_fen(fen)) {
            std::fprintf(stderr, "bad FEN: %s\n", fen.c_str());
            return;
        }
    } else {
        std::fprintf(stderr, "position needs startpos or fen\n");
        return;
    }
    if (i < words.size() && words[i] == "moves") {
        for (i++; i < words.size(); i++) {
            Move m = parse_uci_move(next, words[i]);
            if (m == NO_MOVE) {
                std::fprintf(stderr, "illegal move: %.*s\n", int(words[i].size()), words[i].data());
                return;
            }
            next.make_move(m);
        }
    }
    pos = next;
}

// Limits for `go`. The bridge sends `go movetime 10000` for our first move,
// before the clock starts, and `go wtime W btime B winc 0 binc 0` after that.
// `go depth N` searches to depth N with no time limit.
SearchLimits go_limits(const Position& pos, const std::vector<std::string_view>& words) {
    int movetime = -1, wtime = -1, btime = -1, depth = -1;
    for (size_t i = 1; i + 1 < words.size(); i++) {
        int value = std::atoi(std::string(words[i + 1]).c_str());
        if (words[i] == "movetime") movetime = value;
        else if (words[i] == "wtime") wtime = value;
        else if (words[i] == "btime") btime = value;
        else if (words[i] == "depth") depth = value;
    }
    SearchLimits limits;
    int ours = pos.side_to_move == WHITE ? wtime : btime;
    // The first move doesn't need all 10 s: two is plenty.
    if (movetime >= 0) limits.time_ms = movetime < 2000 ? movetime : 2000;
    // No increment, so spread what's left over roughly 30 more moves.
    else if (ours >= 0) limits.time_ms = ours / 30;
    else if (depth < 0) limits.time_ms = 1000;
    if (depth > 0) limits.depth = depth < MAX_PLY - 1 ? depth : MAX_PLY - 1;
    return limits;
}

// A fixed-depth search of fixed positions. The node total is a fingerprint of
// the search's behavior: a pure speedup leaves it unchanged, and anything that
// changes what the search does changes it.
void bench() {
    const char* fens[] = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3",
        "r1bq1rk1/ppp2ppp/2np1n2/2b1p3/2B1P3/2NP1N2/PPP2PPP/R1BQ1RK1 w - - 0 7",
        "r2q1rk1/pp2bppp/2n1pn2/3p4/3P4/2NBPN2/PP3PPP/R2Q1RK1 b - - 3 10",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "6k1/5pp1/7p/8/8/1r5P/5PP1/3R2K1 w - - 0 35",
        "8/8/4k3/8/2p5/8/B2K4/8 w - - 0 1",
    };
    constexpr int BENCH_DEPTH = 7;
    SearchLimits limits;
    limits.depth = BENCH_DEPTH;
    limits.print_info = false;

    long long nodes = 0;
    auto start = std::chrono::steady_clock::now();
    for (const char* fen : fens) {
        Position pos;
        pos.set_fen(fen);
        nodes += search_with_time(pos, limits).nodes;
    }
    double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::printf("bench depth %d: %lld nodes, %.2f s, %.0f nodes/s\n", BENCH_DEPTH, nodes, seconds,
                nodes / seconds);
}

}  // namespace

int main(int argc, char** argv) {
    init_bitboards();
    init_zobrist();
    if (argc > 1 && std::strcmp(argv[1], "bench") == 0) {
        bench();
        return 0;
    }
    Position pos;
    pos.set_fen(START_FEN);

    char line[1 << 16];  // `position startpos moves ...` gets long late in a game
    while (std::fgets(line, sizeof line, stdin)) {
        line[std::strcspn(line, "\r\n")] = '\0';
        std::vector<std::string_view> words = split_words(line);
        if (words.empty()) continue;
        std::string_view cmd = words[0];

        if (cmd == "uci") {
            std::printf("id name bananabot714\nid author HenryLiu714\nuciok\n");
        } else if (cmd == "isready") {
            std::printf("readyok\n");
        } else if (cmd == "ucinewgame") {
            pos.set_fen(START_FEN);
        } else if (cmd == "position") {
            handle_position(pos, words);
        } else if (cmd == "go") {
            MoveList legal;
            generate_legal(pos, legal);
            if (legal.size == 0) {
                std::fprintf(stderr, "go: no legal moves in this position\n");
                std::printf("bestmove 0000\n");
            } else {
                Move m = search_with_time(pos, go_limits(pos, words)).best;
                std::printf("bestmove %s\n", move_to_uci(m).c_str());
            }
        } else if (cmd == "bench") {
            bench();
        } else if (cmd == "quit") {
            break;
        }
        std::fflush(stdout);
    }
    return 0;
}
