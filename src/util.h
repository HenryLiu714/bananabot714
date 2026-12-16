#pragma once
#include <cstdint>
#include <string_view>
#include <vector>

// The space-separated words of s.
inline std::vector<std::string_view> split_words(std::string_view s) {
    std::vector<std::string_view> words;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && s[i] == ' ') i++;
        size_t start = i;
        while (i < s.size() && s[i] != ' ') i++;
        if (i > start) words.push_back(s.substr(start, i - start));
    }
    return words;
}

// xorshift64*: fast, and deterministic for a fixed seed, so tables built from
// it come out the same on every run.
struct Rng {
    uint64_t state;
    uint64_t next() {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        return state * 2685821657736338717ULL;
    }
};
