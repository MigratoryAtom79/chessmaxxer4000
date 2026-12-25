#include "Botv1.h"

#include <climits>
#include "../../chess/include/Board.hpp"
#include "../../chess/include/MoveGen.hpp"

namespace CM4000
{

    Move Botv1::get_move(Board& board) {
        search_result.nodes = 0;

        Move bestMove{};

        search_result.evaluation = minimax(
            board,
            4,
            INT_MIN,
            INT_MAX,
            &bestMove,
            &search_result.nodes
        );

        if (!board.is_checkmate() &&
            !board.is_draw() &&
            !generate_legal_moves(board.get_state()).empty())
        {
            search_result.best_move = bestMove;
        }

        return search_result.best_move.value();
    }

    int Botv1::get_eval(Board& board) const
    {
        return search_result.evaluation;
    }

    uint16_t Botv1::get_nodes_searched() const
    {
        return search_result.nodes;
    }

    inline int Botv1::evaluate_board(const Board& board)
    {
        const BoardState& state = board.get_state();

        constexpr int MATE_SCORE = 100000;

        if (board.is_checkmate())
            return state.sideToMove == WHITE
                ? -MATE_SCORE
                : MATE_SCORE;

        if (board.is_draw())
            return 0;



        int eval = 0;

        for (int piece = PAWN; piece <= KING; ++piece)
        {
            for (Color color : { WHITE, BLACK })
            {
                uint64_t pieces = state.pieces[color][piece].board;

                while (pieces)
                {
                    const int square = std::countr_zero(pieces);
                    pieces &= pieces - 1;

                    const int rank = square / 8;
                    const int file = square % 8;

                    // Mirror Black's table vertically.
                    const int tableSquare = color == WHITE
                        ? square
                        : (7 - rank) * 8 + file;

                    const int score =
                        values[piece] + tables[piece][tableSquare];

                    eval += color == WHITE ? score : -score;
                }
            }
        }

        return eval;
    }

    static int get_move_score(const BoardState& state, const Move& move)
    {
        constexpr int pieceValues[7] =
        {
            0, 100, 320, 330, 500, 900, 20000
        };

        const Piece attacker = state.board[move.from.tile_number];
        Piece victim = state.board[move.to.tile_number];

        int score = 0;

        // En passant captures a pawn instead of the destination square.
        if (move.has_flag(ENPASSANT))
            victim = Piece::create_piece(PAWN, opponent(attacker.get_color()));

        // MVV-LVA capture scoring.
        if (!victim.is_empty())
        {
            const int victimValue = pieceValues[victim.get_piece_type()];
            const int attackerValue = pieceValues[attacker.get_piece_type()];

            score += 10000 + victimValue * 10 - attackerValue;
        }

        // Prioritize promotions.
        if (move.has_flag(PROMOTE_TO_QUEEN))
            score += 9000;
        else if (move.has_flag(PROMOTE_TO_ROOK))
            score += 5000;
        else if (move.has_flag(PROMOTE_TO_BISHOP))
            score += 3300;
        else if (move.has_flag(PROMOTE_TO_KNIGHT))
            score += 3200;

        return score;
    }



    int Botv1::minimax(
        Board& board,
        int depth,
        int alpha,
        int beta,
        Move* bestMove,
        uint64_t* nodes,
        int ply)
    {
        ++nodes;

        constexpr int MATE_SCORE = 100000;

        // Handle terminal positions before the depth cutoff.
        if (board.is_checkmate())
        {
            return board.get_state().sideToMove == WHITE
                ? -MATE_SCORE + ply
                : MATE_SCORE - ply;
        }

        if (board.is_draw())
            return 0;

        if (depth == 0)
            return quiescence(board, alpha, beta, nodes);

        const BoardState& state = board.get_state();
        const bool maximizing = state.sideToMove == WHITE;

        auto moves = generate_legal_moves(state);

        if (moves.empty())
            return evaluate_board(board);

        // Score moves before searching.
        std::sort(
            moves.begin(),
            moves.end(),
            [&state](const Move& a, const Move& b)
            {
                return get_move_score(state, a) >
                       get_move_score(state, b);
            }
        );

        int bestScore = maximizing ? -INT_MAX : INT_MAX;

        for (const Move& move : moves)
        {
            UndoInfo undo{};

            board.move(move, &undo);

            const int score = minimax(
                board,
                depth - 1,
                alpha,
                beta,
                nullptr,
                nodes, ply + 1
            );

            board.unmake_move(move, undo);

            if (maximizing)
            {
                if (score > bestScore)
                {
                    bestScore = score;

                    if (bestMove)
                        *bestMove = move;
                }

                alpha = std::max(alpha, bestScore);
            }
            else
            {
                if (score < bestScore)
                {
                    bestScore = score;

                    if (bestMove)
                        *bestMove = move;
                }

                beta = std::min(beta, bestScore);
            }

            if (beta <= alpha)
                break;
        }

        return bestScore;
    }


    int Botv1::quiescence(Board& board, int alpha, int beta, uint64_t* nodes)
    {
        ++nodes;

        if (board.is_checkmate())
            return -100000;

        if (board.is_draw())
            return 0;

        const BoardState& state = board.get_state();
        const bool maximizing = state.sideToMove == WHITE;

        const int standPat = evaluate_board(board);

        if (maximizing)
        {
            if (standPat >= beta)
                return beta;

            alpha = std::max(alpha, standPat);
        }
        else
        {
            if (standPat <= alpha)
                return alpha;

            beta = std::min(beta, standPat);
        }

        auto moves = generate_legal_moves(state);

        // Keep only captures and promotions.
        std::erase_if(moves, [&state](const Move& move)
        {
            const Piece victim = state.board[move.to.tile_number];

            return victim.is_empty()
                && !move.has_flag(ENPASSANT)
                && !move.has_flag(PROMOTE_TO_QUEEN)
                && !move.has_flag(PROMOTE_TO_ROOK)
                && !move.has_flag(PROMOTE_TO_BISHOP)
                && !move.has_flag(PROMOTE_TO_KNIGHT);
        });

        std::sort(
            moves.begin(),
            moves.end(),
            [&state](const Move& a, const Move& b)
            {
                return get_move_score(state, a) >
                       get_move_score(state, b);
            }
        );

        for (const Move& move : moves)
        {
            UndoInfo undo{};

            board.move(move, &undo);

            const int score = quiescence(board, alpha, beta, nodes);

            board.unmake_move(move, undo);

            if (maximizing)
            {
                alpha = std::max(alpha, score);
            }
            else
            {
                beta = std::min(beta, score);
            }

            if (beta <= alpha)
                break;
        }

        return maximizing ? alpha : beta;
    }
}
