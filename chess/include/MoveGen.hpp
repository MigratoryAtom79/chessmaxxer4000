#pragma once

#include <vector>

#include "Board.hpp"

namespace CM4000
{
    extern BitBoard knightAttacks[64];
    extern BitBoard kingAttacks[64];
    extern BitBoard pawnAttacks[2][64];

    void initialize_attack_tables();

    [[nodiscard]] Color opponent(Color color);

    [[nodiscard]] bool is_on_board(int rank, int file);

    [[nodiscard]] Piece piece_at(
        const BoardState& state,
        int rank,
        int file
    );

    [[nodiscard]] bool is_square_attacked(
        const BoardState& state,
        Square square,
        Color byColor,
        bool only_pawns = false
    );

    void rebuild_bitboards(BoardState& state);

    [[nodiscard]] Piece promoted_piece(
        const Move& move,
        Color color
    );

    [[nodiscard]] BoardState apply_move(
        const BoardState& state,
        const Move& move
    );

    [[nodiscard]] int find_king_square(
        const BoardState& state,
        Color color
    );

    [[nodiscard]] std::vector<Move> generate_pseudo_legal_moves(
        const BoardState& state
    );

    [[nodiscard]] std::vector<Move> generate_legal_moves(
     const BoardState& state
 );

    [[nodiscard]] std::vector<Move> generate_legal_moves(
        const Board& board
    );
}