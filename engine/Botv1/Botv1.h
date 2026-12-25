#pragma once
#include <optional>

#include "../Bot/Bot.h"

namespace CM4000
{
    struct SearchResult
    {
        std::optional<Move> best_move;
        int evaluation = 0;
        uint64_t nodes = 0;
    };

    constexpr int values[7] =
    {
        0, 100, 320, 330, 500, 900, 0
    };

    // Pawn positional bonuses.
    static constexpr int pawnTable[64] =
    {
         0,  0,  0,  0,  0,  0,  0,  0,
         5, 10, 10,-10,-10, 10, 10,  5,
         5, -5,-10,  0,  0,-10, -5,  5,
         0,  0,  0, 20, 20,  0,  0,  0,
         5,  5, 10, 25, 25, 10,  5,  5,
        10, 10, 20, 30, 30, 20, 10, 10,
        50, 50, 50, 50, 50, 50, 50, 50,
         0,  0,  0,  0,  0,  0,  0,  0
    };

    // Knights strongly prefer the center.
    static constexpr int knightTable[64] =
    {
        -50,-40,-30,-30,-30,-30,-40,-50,
        -40,-20,  0,  5,  5,  0,-20,-40,
        -30,  5, 10, 15, 15, 10,  5,-30,
        -30,  0, 15, 20, 20, 15,  0,-30,
        -30,  5, 15, 20, 20, 15,  5,-30,
        -30,  0, 10, 15, 15, 10,  0,-30,
        -40,-20,  0,  0,  0,  0,-20,-40,
        -50,-40,-30,-30,-30,-30,-40,-50
    };

    // Bishops prefer active diagonals and central squares.
    static constexpr int bishopTable[64] =
    {
        -20,-10,-10,-10,-10,-10,-10,-20,
        -10,  5,  0,  0,  0,  0,  5,-10,
        -10, 10, 10, 10, 10, 10, 10,-10,
        -10,  0, 10, 15, 15, 10,  0,-10,
        -10,  5,  5, 15, 15,  5,  5,-10,
        -10,  0,  5, 10, 10,  5,  0,-10,
        -10,  0,  0,  0,  0,  0,  0,-10,
        -20,-10,-10,-10,-10,-10,-10,-20
    };

    // Rooks prefer active ranks.
    static constexpr int rookTable[64] =
    {
         0,  0,  5, 10, 10,  5,  0,  0,
         5, 10, 10, 10, 10, 10, 10,  5,
        -5,  0,  0,  0,  0,  0,  0, -5,
        -5,  0,  0,  0,  0,  0,  0, -5,
        -5,  0,  0,  0,  0,  0,  0, -5,
        -5,  0,  0,  0,  0,  0,  0, -5,
        -5,  0,  0,  0,  0,  0,  0, -5,
         0,  0,  5, 10, 10,  5,  0,  0
    };

    // Queens prefer central activity, but avoid the edges.
    static constexpr int queenTable[64] =
    {
        -20,-10,-10, -5, -5,-10,-10,-20,
        -10,  0,  5,  0,  0,  0,  0,-10,
        -10,  5,  5,  5,  5,  5,  0,-10,
         0,  0,  5,  5,  5,  5,  0, -5,
        -5,  0,  5,  5,  5,  5,  0, -5,
        -10,  0,  5,  5,  5,  5,  0,-10,
        -10,  0,  0,  0,  0,  0,  0,-10,
        -20,-10,-10, -5, -5,-10,-10,-20
    };

    // King safety during the opening and middlegame.
    static constexpr int kingTable[64] =
    {
         20, 30, 10,  0,  0, 10, 30, 20,
         20, 20,  0,  0,  0,  0, 20, 20,
        -10,-20,-20,-20,-20,-20,-20,-10,
        -20,-30,-30,-40,-40,-30,-30,-20,
        -30,-40,-40,-50,-50,-40,-40,-30,
        -30,-40,-40,-50,-50,-40,-40,-30,
        -30,-40,-40,-50,-50,-40,-40,-30,
        -30,-40,-40,-50,-50,-40,-40,-30
    };

    constexpr const int* tables[7] =
    {
        nullptr,
        pawnTable,
        knightTable,
        bishopTable,
        rookTable,
        queenTable,
        kingTable
    };

    class Botv1 : public Bot
    {
        SearchResult search_result;
        public:

        int get_eval(Board& board) const override;

        uint16_t get_nodes_searched() const;

        static int evaluate_board(const Board &board);

        int minimax(Board &board, int depth, int alpha, int beta, Move *bestMove, uint64_t *nodes, int ply = 0);

        int quiescence(Board &board, int alpha, int beta, uint64_t *nodes);

        Move get_move(Board& board) override;
    };
}
