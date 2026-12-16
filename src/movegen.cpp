#include "movegen.h"

namespace {

void add_pawn_move(MoveList& list, Square from, Square to) {
    if (rank_of(to) == 7 || rank_of(to) == 0) {
        for (PieceType pt : {QUEEN, ROOK, BISHOP, KNIGHT}) list.add(Move(from, to, PROMOTION, pt));
    } else {
        list.add(Move(from, to));
    }
}

Bitboard piece_attacks(PieceType pt, Square s, Bitboard occupied) {
    switch (pt) {
        case KNIGHT: return KNIGHT_ATTACKS[s];
        case BISHOP: return bishop_attacks(s, occupied);
        case ROOK: return rook_attacks(s, occupied);
        case QUEEN: return queen_attacks(s, occupied);
        case KING: return KING_ATTACKS[s];
        default: return 0;
    }
}

// Moves that follow piece movement rules but may leave our king in check.
// With captures_only: captures, en passant and promotions.
void generate_pseudo_legal(const Position& pos, MoveList& list, bool captures_only) {
    Color us = pos.side_to_move;
    Bitboard own = pos.pieces(us), enemy = pos.pieces(~us), occupied = pos.occupied();

    int up = us == WHITE ? 8 : -8;
    int start_rank = us == WHITE ? 1 : 6;
    Bitboard pawns = pos.pieces(us, PAWN);
    while (pawns) {
        Square from = pop_lsb(pawns);
        Square to = from + up;
        bool promotes = rank_of(to) == 7 || rank_of(to) == 0;
        if (!(occupied & bit(to)) && (promotes || !captures_only)) {
            add_pawn_move(list, from, to);
            if (rank_of(from) == start_rank && !(occupied & bit(to + up))) list.add(Move(from, to + up));
        }
        Bitboard captures = PAWN_ATTACKS[us][from] & enemy;
        while (captures) add_pawn_move(list, from, pop_lsb(captures));
        if (pos.ep_square != NO_SQUARE && (PAWN_ATTACKS[us][from] & bit(pos.ep_square)))
            list.add(Move(from, pos.ep_square, EN_PASSANT));
    }

    Bitboard allowed = captures_only ? enemy : ~own;
    for (PieceType pt : {KNIGHT, BISHOP, ROOK, QUEEN, KING}) {
        Bitboard pieces = pos.pieces(us, pt);
        while (pieces) {
            Square from = pop_lsb(pieces);
            Bitboard targets = piece_attacks(pt, from, occupied) & allowed;
            while (targets) list.add(Move(from, pop_lsb(targets)));
        }
    }

    // set_fen and make_move keep a castling right only while its king and
    // rook are home. The king may not castle out of or through check; landing
    // in check is caught by the legality filter like any other move.
    Square king = us == WHITE ? 4 : 60;
    int oo = us == WHITE ? WHITE_OO : BLACK_OO;
    int ooo = us == WHITE ? WHITE_OOO : BLACK_OOO;
    if (!captures_only && (pos.castling & (oo | ooo)) && !pos.in_check()) {
        if ((pos.castling & oo) && !(occupied & (bit(king + 1) | bit(king + 2))) &&
            !pos.attacked(king + 1, ~us))
            list.add(Move(king, king + 2, CASTLING));
        if ((pos.castling & ooo) && !(occupied & (bit(king - 1) | bit(king - 2) | bit(king - 3))) &&
            !pos.attacked(king - 1, ~us))
            list.add(Move(king, king - 2, CASTLING));
    }
}

void filter_legal(const Position& pos, const MoveList& pseudo, MoveList& list) {
    Color us = pos.side_to_move;
    for (int i = 0; i < pseudo.size; i++) {
        Move m = pseudo.moves[i];
        Position next = pos;
        next.make_move(m);
        if (!next.attacked(next.king_square(us), ~us)) list.add(m);
    }
}

}  // namespace

void generate_legal(const Position& pos, MoveList& list) {
    MoveList pseudo;
    generate_pseudo_legal(pos, pseudo, false);
    filter_legal(pos, pseudo, list);
}

void generate_legal_captures(const Position& pos, MoveList& list) {
    MoveList pseudo;
    generate_pseudo_legal(pos, pseudo, true);
    filter_legal(pos, pseudo, list);
}

std::string move_to_uci(Move m) {
    std::string s = {char('a' + file_of(m.from)), char('1' + rank_of(m.from)),
                     char('a' + file_of(m.to)), char('1' + rank_of(m.to))};
    if (m.flag == PROMOTION) s += "pnbrqk"[m.promotion];
    return s;
}

Move parse_uci_move(const Position& pos, std::string_view uci) {
    MoveList legal;
    generate_legal(pos, legal);
    for (Move m : legal)
        if (move_to_uci(m) == uci) return m;
    return NO_MOVE;
}
