#include "position.h"

#include <cstdlib>

#include "util.h"

namespace {

constexpr std::string_view PIECE_CHARS = "PNBRQKpnbrqk";

// Random keys XORed together into Position::key. Filled at startup, so they
// cost no space in the binary.
struct {
    uint64_t piece[12][64];
    uint64_t castling[16];  // one per combination of rights
    uint64_t ep_file[8];
    uint64_t black_to_move;
} ZOBRIST;

// Square s is only a real en passant target if a pawn of `them` could
// capture onto it; otherwise it is not part of the position, so identical
// positions always get identical keys.
Square ep_target(const Position& pos, Square s, Color them) {
    return (PAWN_ATTACKS[~them][s] & pos.pieces(them, PAWN)) ? s : NO_SQUARE;
}

// A whole non-negative number, or -1.
int parse_count(std::string_view s) {
    if (s.empty() || s.size() > 6) return -1;
    int n = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return -1;
        n = n * 10 + (c - '0');
    }
    return n;
}

// Castling rights that survive a move touching each square: moving the king or
// a rook, or capturing a rook, loses the matching rights.
constexpr int castling_keep(Square s) {
    switch (s) {
        case 4: return ~(WHITE_OO | WHITE_OOO);
        case 7: return ~WHITE_OO;
        case 0: return ~WHITE_OOO;
        case 60: return ~(BLACK_OO | BLACK_OOO);
        case 63: return ~BLACK_OO;
        case 56: return ~BLACK_OOO;
        default: return ~0;
    }
}

std::string square_name(Square s) {
    return {char('a' + file_of(s)), char('1' + rank_of(s))};
}

}  // namespace

void init_zobrist() {
    Rng rng{0xD1B54A32D192ED03ULL};
    for (auto& squares : ZOBRIST.piece)
        for (uint64_t& k : squares) k = rng.next();
    for (uint64_t& k : ZOBRIST.castling) k = rng.next();
    for (uint64_t& k : ZOBRIST.ep_file) k = rng.next();
    ZOBRIST.black_to_move = rng.next();
}

uint64_t Position::compute_key() const {
    uint64_t k = 0;
    for (Square s = 0; s < 64; s++)
        if (board[s] != NO_PIECE) k ^= ZOBRIST.piece[board[s]][s];
    k ^= ZOBRIST.castling[castling];
    if (ep_square != NO_SQUARE) k ^= ZOBRIST.ep_file[file_of(ep_square)];
    if (side_to_move == BLACK) k ^= ZOBRIST.black_to_move;
    return k;
}

void Position::put_piece(Piece p, Square s) {
    key ^= ZOBRIST.piece[p][s];
    board[s] = p;
    by_type[type_of(p)] |= bit(s);
    by_color[color_of(p)] |= bit(s);
}

void Position::remove_piece(Square s) {
    Piece p = board[s];
    key ^= ZOBRIST.piece[p][s];
    board[s] = NO_PIECE;
    by_type[type_of(p)] &= ~bit(s);
    by_color[color_of(p)] &= ~bit(s);
}

bool Position::set_fen(std::string_view fen) {
    std::vector<std::string_view> f = split_words(fen);
    // The move counters are optional: some tools leave them out.
    if (f.size() != 4 && f.size() != 6) return false;

    Position p{};
    for (Piece& sq : p.board) sq = NO_PIECE;

    // Placement: ranks 8 down to 1, separated by '/', digits for empty runs.
    int file = 0, rank = 7;
    for (char c : f[0]) {
        if (c == '/') {
            if (file != 8 || rank == 0) return false;
            file = 0;
            rank--;
        } else if (c >= '1' && c <= '8') {
            file += c - '0';
            if (file > 8) return false;
        } else {
            size_t idx = PIECE_CHARS.find(c);
            if (idx == std::string_view::npos || file >= 8) return false;
            p.put_piece(Piece(idx), make_square(file, rank));
            file++;
        }
    }
    if (file != 8 || rank != 0) return false;
    if (popcount(p.pieces(WHITE, KING)) != 1 || popcount(p.pieces(BLACK, KING)) != 1) return false;
    if (p.pieces(PAWN) & (RANK_1 | RANK_8)) return false;

    if (f[1] == "w") p.side_to_move = WHITE;
    else if (f[1] == "b") p.side_to_move = BLACK;
    else return false;

    if (f[2] != "-") {
        for (char c : f[2]) {
            switch (c) {
                case 'K': p.castling |= WHITE_OO; break;
                case 'Q': p.castling |= WHITE_OOO; break;
                case 'k': p.castling |= BLACK_OO; break;
                case 'q': p.castling |= BLACK_OOO; break;
                default: return false;
            }
        }
    }

    // Keep only rights whose king and rook are on their home squares, so
    // make_move can always find the rook it moves.
    Piece wk = make_piece(WHITE, KING), wr = make_piece(WHITE, ROOK);
    Piece bk = make_piece(BLACK, KING), br = make_piece(BLACK, ROOK);
    if (p.board[4] != wk || p.board[7] != wr) p.castling &= ~WHITE_OO;
    if (p.board[4] != wk || p.board[0] != wr) p.castling &= ~WHITE_OOO;
    if (p.board[60] != bk || p.board[63] != br) p.castling &= ~BLACK_OO;
    if (p.board[60] != bk || p.board[56] != br) p.castling &= ~BLACK_OOO;

    p.ep_square = NO_SQUARE;
    if (f[3] != "-") {
        // Only rank 6 (white to move) or rank 3 (black to move) can be an
        // en passant target.
        char want_rank = p.side_to_move == WHITE ? '6' : '3';
        if (f[3].size() != 2 || f[3][0] < 'a' || f[3][0] > 'h' || f[3][1] != want_rank) return false;
        p.ep_square = ep_target(p, make_square(f[3][0] - 'a', f[3][1] - '1'), p.side_to_move);
    }

    p.halfmove_clock = 0;
    p.fullmove_number = 1;
    if (f.size() == 6) {
        p.halfmove_clock = parse_count(f[4]);
        p.fullmove_number = parse_count(f[5]);
        if (p.halfmove_clock < 0 || p.fullmove_number < 1) return false;
    }

    p.key = p.compute_key();
    *this = p;
    return true;
}

std::string Position::fen() const {
    std::string s;
    for (int rank = 7; rank >= 0; rank--) {
        int empty = 0;
        for (int file = 0; file < 8; file++) {
            Piece p = board[make_square(file, rank)];
            if (p == NO_PIECE) {
                empty++;
                continue;
            }
            if (empty) s += char('0' + empty);
            empty = 0;
            s += PIECE_CHARS[p];
        }
        if (empty) s += char('0' + empty);
        if (rank) s += '/';
    }
    s += side_to_move == WHITE ? " w " : " b ";
    if (!castling) s += '-';
    if (castling & WHITE_OO) s += 'K';
    if (castling & WHITE_OOO) s += 'Q';
    if (castling & BLACK_OO) s += 'k';
    if (castling & BLACK_OOO) s += 'q';
    s += ' ';
    s += ep_square == NO_SQUARE ? "-" : square_name(ep_square);
    s += ' ' + std::to_string(halfmove_clock) + ' ' + std::to_string(fullmove_number);
    return s;
}

std::string Position::pretty() const {
    std::string s;
    for (int rank = 7; rank >= 0; rank--) {
        s += char('1' + rank);
        for (int file = 0; file < 8; file++) {
            Piece p = board[make_square(file, rank)];
            s += ' ';
            s += p == NO_PIECE ? '.' : PIECE_CHARS[p];
        }
        s += '\n';
    }
    s += "  a b c d e f g h\n" + fen() + '\n';
    return s;
}

bool Position::attacked(Square s, Color by) const {
    Bitboard occ = occupied();
    Bitboard diagonal = pieces(by, BISHOP) | pieces(by, QUEEN);
    Bitboard straight = pieces(by, ROOK) | pieces(by, QUEEN);
    return (PAWN_ATTACKS[~by][s] & pieces(by, PAWN)) || (KNIGHT_ATTACKS[s] & pieces(by, KNIGHT)) ||
           (KING_ATTACKS[s] & pieces(by, KING)) || (bishop_attacks(s, occ) & diagonal) ||
           (rook_attacks(s, occ) & straight);
}

void Position::make_move(Move m) {
    Color us = side_to_move;
    Piece moved = board[m.from];
    bool capture = board[m.to] != NO_PIECE || m.flag == EN_PASSANT;
    halfmove_clock = (type_of(moved) == PAWN || capture) ? 0 : halfmove_clock + 1;

    if (m.flag == EN_PASSANT) remove_piece(m.to + (us == WHITE ? -8 : 8));
    else if (board[m.to] != NO_PIECE) remove_piece(m.to);
    remove_piece(m.from);
    put_piece(m.flag == PROMOTION ? make_piece(us, PieceType(m.promotion)) : moved, m.to);

    if (m.flag == CASTLING) {
        bool kingside = m.to > m.from;
        Square rook_from = kingside ? m.from + 3 : m.from - 4;
        Square rook_to = kingside ? m.from + 1 : m.from - 1;
        Piece rook = board[rook_from];
        remove_piece(rook_from);
        put_piece(rook, rook_to);
    }

    int old_castling = castling;
    castling &= castling_keep(m.from) & castling_keep(m.to);
    key ^= ZOBRIST.castling[old_castling] ^ ZOBRIST.castling[castling];

    if (ep_square != NO_SQUARE) key ^= ZOBRIST.ep_file[file_of(ep_square)];
    ep_square = NO_SQUARE;
    if (type_of(moved) == PAWN && std::abs(m.to - m.from) == 16)
        ep_square = ep_target(*this, (m.from + m.to) / 2, ~us);
    if (ep_square != NO_SQUARE) key ^= ZOBRIST.ep_file[file_of(ep_square)];

    if (us == BLACK) fullmove_number++;
    side_to_move = ~us;
    key ^= ZOBRIST.black_to_move;
}
