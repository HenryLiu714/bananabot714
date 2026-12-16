#pragma once
#include "movegen.h"

// Scores at or beyond MATE - MAX_PLY are "mate in N"; nearer mates score higher.
constexpr int MATE = 100000;
constexpr int MAX_PLY = 256;

struct SearchLimits {
    int time_ms = 1 << 30;  // effectively no limit
    int depth = MAX_PLY - 1;
    bool print_info = true;  // a UCI info line each time a root move beats the best so far
};

struct SearchResult {
    Move best;
    int score;  // of `best`, from the deepest depth that found it
    int depth;  // deepest depth started
    long long nodes;
};

// Iterative deepening alpha-beta: searches depth 1, 2, 3, ... until the time
// or depth limit, then returns the best move found. pos must have at least
// one legal move.
SearchResult search_with_time(const Position& pos, const SearchLimits& limits);
