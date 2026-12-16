#include "search.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "eval.h"

namespace {

using Clock = std::chrono::steady_clock;

// MVV-LVA (most valuable victim, least valuable attacker): captures first,
// biggest victim first, and among equal victims the cheapest attacker first,
// since it loses least if the piece is recaptured. A king capture sorts as
// the cheapest attacker, which is right: a legal king move is never into a
// recapture. Promotions add the new piece's value. Quiet moves score 0 and
// keep their generated order.
int order_score(const Position& pos, Move m) {
    int score = 0;
    Piece victim = pos.piece_on(m.to);
    if (victim != NO_PIECE || m.flag == EN_PASSANT) {
        int victim_value = m.flag == EN_PASSANT ? PIECE_VALUE[PAWN] : PIECE_VALUE[type_of(victim)];
        score = 10 * victim_value - PIECE_VALUE[type_of(pos.piece_on(m.from))];
    }
    if (m.flag == PROMOTION) score += PIECE_VALUE[m.promotion];
    return score;
}

void order_moves(const Position& pos, MoveList& moves) {
    std::stable_sort(moves.begin(), moves.end(), [&](Move a, Move b) {
        return order_score(pos, a) > order_score(pos, b);
    });
}

struct Searcher {
    Clock::time_point start, deadline;
    long long nodes = 0;
    bool stopped = false;
    bool print_info = true;

    int elapsed_ms() const {
        return int(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count());
    }

    // Reading the clock costs more than a node, so look only every 1024 nodes.
    bool out_of_time() {
        if ((++nodes & 1023) == 0 && Clock::now() >= deadline) stopped = true;
        return stopped;
    }

    // Searches captures until the position is quiet, so a score is never
    // taken in the middle of an exchange (the horizon effect). The side to
    // move may also stop capturing and keep the static evaluation ("stand
    // pat"), except in check, where every legal reply is searched instead
    // and none means checkmate.
    int quiesce(const Position& pos, int ply, int alpha, int beta) {
        if (out_of_time()) return 0;

        MoveList moves;
        int best;
        if (pos.in_check()) {
            generate_legal(pos, moves);
            if (moves.size == 0) return -(MATE - ply);
            best = -MATE;
        } else {
            best = evaluate(pos);
            if (best >= beta) return best;
            if (best > alpha) alpha = best;
            generate_legal_captures(pos, moves);
        }

        order_moves(pos, moves);
        for (Move m : moves) {
            Position next = pos;
            next.make_move(m);
            int score = -quiesce(next, ply + 1, -beta, -alpha);
            if (stopped) return 0;
            if (score > best) best = score;
            if (score > alpha) alpha = score;
            if (alpha >= beta) break;
        }
        return best;
    }

    // Minimax in negamax form with alpha-beta pruning. Scores are from the
    // side to move's view, so a child's score is negated. alpha is the score
    // we are already guaranteed elsewhere, beta the most the opponent will
    // allow; once a move reaches beta the opponent avoids this position, so
    // the remaining moves are skipped. Returns 0 once stopped; callers must
    // discard it.
    int alphabeta(const Position& pos, int depth, int ply, int alpha, int beta) {
        if (out_of_time()) return 0;
        if (pos.halfmove_clock >= 100) return 0;  // 50-move rule
        if (depth == 0) return quiesce(pos, ply, alpha, beta);

        MoveList moves;
        generate_legal(pos, moves);
        if (moves.size == 0) return pos.in_check() ? -(MATE - ply) : 0;  // mated, or stalemate

        order_moves(pos, moves);
        int best = -MATE;
        for (Move m : moves) {
            Position next = pos;
            next.make_move(m);
            int score = -alphabeta(next, depth - 1, ply + 1, -beta, -alpha);
            if (stopped) return 0;
            if (score > best) best = score;
            if (score > alpha) alpha = score;
            if (alpha >= beta) break;
        }
        return best;
    }

    void report(int depth, int score, Move m) {
        if (!print_info) return;
        std::string s;
        if (std::abs(score) >= MATE - MAX_PLY) {
            int moves_to_mate = (MATE - std::abs(score) + 1) / 2;
            s = "mate " + std::to_string(score > 0 ? moves_to_mate : -moves_to_mate);
        } else {
            s = "cp " + std::to_string(score);
        }
        std::printf("info depth %d score %s nodes %lld time %d pv %s\n", depth, s.c_str(), nodes,
                    elapsed_ms(), move_to_uci(m).c_str());
        std::fflush(stdout);
    }

    // One fixed-depth alpha-beta search from the root, trying `first` before
    // the other moves, which follow in MVV-LVA order. Returns the best move
    // among those fully searched, or NO_MOVE if time ran out before the first
    // one finished, with its score in best_score.
    Move search(const Position& pos, int depth, Move first, int& best_score) {
        MoveList moves;
        generate_legal(pos, moves);
        order_moves(pos, moves);
        Move* it = std::find(moves.begin(), moves.end(), first);
        if (it != moves.end()) std::rotate(moves.begin(), it, it + 1);

        Move best = NO_MOVE;
        best_score = -MATE - 1;
        for (Move m : moves) {
            Position next = pos;
            next.make_move(m);
            // Only a move that beats the best so far matters here, so the
            // best score so far is alpha.
            int score = -alphabeta(next, depth - 1, 1, -MATE - 1, -best_score);
            if (stopped) break;
            if (score > best_score) {
                best_score = score;
                best = m;
                report(depth, score, m);
            }
        }
        return best;
    }
};

}  // namespace

SearchResult search_with_time(const Position& pos, const SearchLimits& limits) {
    Searcher s;
    s.start = Clock::now();
    s.deadline = s.start + std::chrono::milliseconds(limits.time_ms);
    s.print_info = limits.print_info;

    // Any legal move, in case time runs out before depth 1 finishes.
    MoveList moves;
    generate_legal(pos, moves);
    SearchResult result{moves.moves[0], 0, 0, 0};

    for (int depth = 1; depth <= limits.depth && !s.stopped; depth++) {
        // The previous best is searched first, so a move that beat it in this
        // unfinished depth is better at this depth too: keep it either way.
        int score;
        Move m = s.search(pos, depth, result.best, score);
        result.depth = depth;
        if (m != NO_MOVE) {
            result.best = m;
            result.score = score;
        }
    }
    result.nodes = s.nodes;
    return result;
}
