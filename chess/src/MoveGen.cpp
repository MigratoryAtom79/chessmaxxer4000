#include "../include/MoveGen.hpp"

#include <cstdint>

#include "../include/Board.hpp"

namespace CM4000
{
    Color opponent(Color color)
    {
        return color == WHITE ? BLACK : WHITE;
    }

    bool is_on_board(int rank, int file)
    {
        return rank >= 0 && rank < 8 && file >= 0 && file < 8;
    }

    Piece piece_at(const BoardState& state, int rank, int file)
    {
        if (!is_on_board(rank, file))
            return {};

        return state.board[Square::from_coordinates(
            static_cast<uint8_t>(rank),
            static_cast<uint8_t>(file)
        ).tile_number];
    }

    BitBoard knightAttacks[64]{};
    BitBoard kingAttacks[64]{};
    BitBoard pawnAttacks[2][64]{};

    void initialize_attack_tables()
    {
        static constexpr int knightOffsets[8][2] =
        {
            { 2,  1}, { 2, -1},
            {-2,  1}, {-2, -1},
            { 1,  2}, { 1, -2},
            {-1,  2}, {-1, -2}
        };

        static constexpr int kingOffsets[8][2] =
        {
            { 1,  0}, {-1,  0},
            { 0,  1}, { 0, -1},
            { 1,  1}, { 1, -1},
            {-1,  1}, {-1, -1}
        };

        for (int square = 0; square < 64; ++square)
        {
            const int rank = square / 8;
            const int file = square % 8;

            for (const auto& offset : knightOffsets)
            {
                const int r = rank + offset[0];
                const int f = file + offset[1];

                if (r >= 0 && r < 8 && f >= 0 && f < 8)
                    knightAttacks[square].set_bit(r * 8 + f);
            }

            for (const auto& offset : kingOffsets)
            {
                const int r = rank + offset[0];
                const int f = file + offset[1];

                if (r >= 0 && r < 8 && f >= 0 && f < 8)
                    kingAttacks[square].set_bit(r * 8 + f);
            }

            // White pawns attack towards increasing ranks.
            if (rank < 7)
            {
                if (file > 0)
                    pawnAttacks[WHITE][square].set_bit((rank + 1) * 8 + file - 1);

                if (file < 7)
                    pawnAttacks[WHITE][square].set_bit((rank + 1) * 8 + file + 1);
            }

            // Black pawns attack towards decreasing ranks.
            if (rank > 0)
            {
                if (file > 0)
                    pawnAttacks[BLACK][square].set_bit((rank - 1) * 8 + file - 1);

                if (file < 7)
                    pawnAttacks[BLACK][square].set_bit((rank - 1) * 8 + file + 1);
            }
        }
    }

    [[nodiscard]] bool is_square_attacked(
    const BoardState& state,
    Square square,
    Color byColor,
    bool only_sliders)
    {
        const int index = square.tile_number;
        const int rank = square.rank();
        const int file = square.file();

        // Check sliding pieces.
        static constexpr int directions[8][2] =
        {
            { 1,  1}, { 1, -1},
            {-1,  1}, {-1, -1},
            { 1,  0}, {-1,  0},
            { 0,  1}, { 0, -1}
        };

        for (int i = 0; i < 8; ++i)
        {
            const int dr = directions[i][0];
            const int df = directions[i][1];

            int r = rank + dr;
            int f = file + df;

            const bool diagonal = i < 4;
            const PieceType slider = diagonal ? BISHOP : ROOK;

            while (r >= 0 && r < 8 && f >= 0 && f < 8)
            {
                const Piece piece = state.board[r * 8 + f];

                if (!piece.is_empty())
                {
                    if (piece.get_color() == byColor)
                    {
                        const PieceType type = piece.get_piece_type();

                        if (type == slider || type == QUEEN)
                            return true;
                    }

                    break;
                }

                r += dr;
                f += df;
            }
        }

        if (only_sliders)
            return false;

        const uint64_t knights = state.pieces[byColor][KNIGHT].board;
        if (knightAttacks[index].board & knights)
            return true;

        const uint64_t kings = state.pieces[byColor][KING].board;
        if (kingAttacks[index].board & kings)
            return true;

        const uint64_t pawns = state.pieces[byColor][PAWN].board;
        if (pawnAttacks[opponent(byColor)][index].board & pawns)
            return true;

        return false;
    }

    void rebuild_bitboards(BoardState& state)
    {
        for (auto& color : state.pieces)
            for (auto& piece : color)
                piece.board = 0;

        for (auto& occupancy : state.occupancy)
            occupancy.board = 0;

        state.all.board = 0;

        for (uint8_t square = 0; square < 64; ++square)
        {
            const Piece piece = state.board[square];

            if (piece.is_empty())
                continue;

            const Color color = piece.get_color();
            const PieceType type = piece.get_piece_type();
            const uint64_t mask = uint64_t{1} << square;

            state.pieces[color][type].board |= mask;
            state.occupancy[color].board |= mask;
            state.all.board |= mask;
        }

        state.zobrist = compute_zobrist(state);
    }

    Piece promoted_piece(const Move& move, Color color)
    {
        if (move.has_flag(PROMOTE_TO_QUEEN))
            return Piece::create_piece(QUEEN, color);

        if (move.has_flag(PROMOTE_TO_ROOK))
            return Piece::create_piece(ROOK, color);

        if (move.has_flag(PROMOTE_TO_BISHOP))
            return Piece::create_piece(BISHOP, color);

        if (move.has_flag(PROMOTE_TO_KNIGHT))
            return Piece::create_piece(KNIGHT, color);

        return {};
    }

    [[nodiscard]] BoardState apply_move(const BoardState& state, const Move& move)
    {
        BoardState next = state;

        const Color us = state.sideToMove;
        const Color them = opponent(us);
        const int from = move.from.tile_number;
        const int to = move.to.tile_number;
        const Piece moving = state.board[from];
        const PieceType movingType = moving.get_piece_type();
        const bool isPawn = movingType == PAWN;
        const bool isCastle = move.has_flag(KINGSIDE_CASTLE) ||
                              move.has_flag(QUEENSIDE_CASTLE);
        const bool isEnPassant = move.has_flag(ENPASSANT);
        const bool isCapture = !state.board[to].is_empty() || isEnPassant;

        if (isCastle)
        {
            next.board[to] = moving;
            next.board[from] = {};

            if (move.has_flag(KINGSIDE_CASTLE))
            {
                const int rookFrom = us == WHITE ? 7 : 63;
                const int rookTo = us == WHITE ? 5 : 61;
                next.board[rookTo] = next.board[rookFrom];
                next.board[rookFrom] = {};
            }
            else
            {
                const int rookFrom = us == WHITE ? 0 : 56;
                const int rookTo = us == WHITE ? 3 : 59;
                next.board[rookTo] = next.board[rookFrom];
                next.board[rookFrom] = {};
            }
        }
        else
        {
            next.board[from] = {};

            if (isEnPassant)
            {
                const int capturedSquare = to + (us == WHITE ? -8 : 8);
                next.board[capturedSquare] = {};
            }

            Piece placed = moving;
            if (isPawn)
            {
                const Piece promoted = promoted_piece(move, us);
                if (!promoted.is_empty())
                    placed = promoted;
            }

            next.board[to] = placed;
        }

        if (movingType == KING)
        {
            next.castlingRights &= us == WHITE
                ? static_cast<uint8_t>(~(WHITE_KINGSIDE | WHITE_QUEENSIDE))
                : static_cast<uint8_t>(~(BLACK_KINGSIDE | BLACK_QUEENSIDE));
        }
        else if (movingType == ROOK)
        {
            if (from == 0)
                next.castlingRights &= static_cast<uint8_t>(~WHITE_QUEENSIDE);
            else if (from == 7)
                next.castlingRights &= static_cast<uint8_t>(~WHITE_KINGSIDE);
            else if (from == 56)
                next.castlingRights &= static_cast<uint8_t>(~BLACK_QUEENSIDE);
            else if (from == 63)
                next.castlingRights &= static_cast<uint8_t>(~BLACK_KINGSIDE);
        }

        if (isCapture)
        {
            if (to == 0)
                next.castlingRights &= static_cast<uint8_t>(~WHITE_QUEENSIDE);
            else if (to == 7)
                next.castlingRights &= static_cast<uint8_t>(~WHITE_KINGSIDE);
            else if (to == 56)
                next.castlingRights &= static_cast<uint8_t>(~BLACK_QUEENSIDE);
            else if (to == 63)
                next.castlingRights &= static_cast<uint8_t>(~BLACK_KINGSIDE);
        }

        next.enPassantSquare = -1;

        const int delta = to - from;
        if (isPawn && (delta == 16 || delta == -16))
            next.enPassantSquare = static_cast<int8_t>((from + to) / 2);

        if (isPawn || isCapture)
            next.halfmoveClock = 0;
        else
            ++next.halfmoveClock;

        if (us == BLACK)
            ++next.fullmoveNumber;

        next.sideToMove = them;
        rebuild_bitboards(next);

        return next;
    }

    [[nodiscard]] int find_king_square(const BoardState& state, Color color)
    {
        BitBoard kings = state.pieces[color][KING];
        return kings.pop_lsb();
    }

    [[nodiscard]] std::vector<Move> generate_pseudo_legal_moves(
        const BoardState& state)
    {
        std::vector<Move> moves;
        moves.reserve(218);
        const Color us = state.sideToMove;
        const Color them = opponent(us);
        const int pawnDirection = us == WHITE ? 1 : -1;
        const int startRank = us == WHITE ? 1 : 6;
        const int promotionRank = us == WHITE ? 7 : 0;

        auto add_move = [&](int from, int to, uint8_t flags = 0)
        {
            moves.push_back({
                Square::from_index(static_cast<uint8_t>(from)),
                Square::from_index(static_cast<uint8_t>(to)),
                flags
            });
        };

        auto add_pawn_move = [&](int from, int to, bool isPromotion, uint8_t flags)
        {
            if (!isPromotion)
            {
                add_move(from, to, flags);
                return;
            }

            add_move(from, to, static_cast<uint8_t>(flags | PROMOTE_TO_QUEEN));
            add_move(from, to, static_cast<uint8_t>(flags | PROMOTE_TO_ROOK));
            add_move(from, to, static_cast<uint8_t>(flags | PROMOTE_TO_BISHOP));
            add_move(from, to, static_cast<uint8_t>(flags | PROMOTE_TO_KNIGHT));
        };

        static constexpr int knightOffsets[8][2] = {
            {2, 1}, {2, -1}, {-2, 1}, {-2, -1},
            {1, 2}, {1, -2}, {-1, 2}, {-1, -2}
        };

        static constexpr int kingOffsets[8][2] = {
            {1, 0}, {-1, 0}, {0, 1}, {0, -1},
            {1, 1}, {1, -1}, {-1, 1}, {-1, -1}
        };

        static constexpr int bishopDirections[4][2] = {
            {1, 1}, {1, -1}, {-1, 1}, {-1, -1}
        };

        static constexpr int rookDirections[4][2] = {
            {1, 0}, {-1, 0}, {0, 1}, {0, -1}
        };

        auto add_step_moves = [&](int from, int rank, int file,
                                  const auto& offsets)
        {
            for (const auto& offset : offsets)
            {
                const int r = rank + offset[0];
                const int f = file + offset[1];

                if (!is_on_board(r, f))
                    continue;

                const Piece target = piece_at(state, r, f);
                if (!target.is_empty() && target.get_color() == us)
                    continue;

                add_move(from, r * 8 + f);
            }
        };

        auto add_sliding_moves = [&](int from, int rank, int file,
                             const auto& directions)
        {
            for (const auto& direction : directions)
            {
                const int dr = direction[0];
                const int df = direction[1];

                int r = rank + dr;
                int f = file + df;

                while (is_on_board(r, f))
                {
                    const int targetSquare = r * 8 + f;
                    const Piece target = state.board[targetSquare];

                    if (!target.is_empty() && target.get_color() == us)
                        break;

                    add_move(from, targetSquare);

                    if (!target.is_empty())
                        break;

                    r += dr;
                    f += df;
                }
            }
        };

        for (int square = 0; square < 64; ++square)
        {
            const Piece piece = state.board[square];

            if (piece.is_empty() || piece.get_color() != us)
                continue;

            const int rank = square / 8;
            const int file = square % 8;

            switch (piece.get_piece_type())
            {
                case PAWN:
                {
                    const int oneRank = rank + pawnDirection;

                    if (is_on_board(oneRank, file))
                    {
                        const int one = oneRank * 8 + file;

                        if (state.board[one].is_empty())
                        {
                            add_pawn_move(square, one, oneRank == promotionRank, 0);

                            const int twoRank = rank + 2 * pawnDirection;
                            if (rank == startRank && is_on_board(twoRank, file))
                            {
                                const int two = twoRank * 8 + file;
                                if (state.board[two].is_empty())
                                    add_move(square, two);
                            }
                        }

                        for (const int fileOffset : {-1, 1})
                        {
                            const int captureFile = file + fileOffset;
                            if (!is_on_board(oneRank, captureFile))
                                continue;

                            const int captureSquare = oneRank * 8 + captureFile;
                            const Piece target = state.board[captureSquare];

                            if (!target.is_empty() && target.get_color() == them)
                            {
                                add_pawn_move(
                                    square,
                                    captureSquare,
                                    oneRank == promotionRank,
                                    0
                                );
                            }
                            else if (state.enPassantSquare == captureSquare)
                            {
                                add_move(square, captureSquare, ENPASSANT);
                            }
                        }
                    }
                    break;
                }
                case KNIGHT:
                    add_step_moves(square, rank, file, knightOffsets);
                    break;
                case BISHOP:
                    add_sliding_moves(square, rank, file, bishopDirections);
                    break;
                case ROOK:
                    add_sliding_moves(square, rank, file, rookDirections);
                    break;
                case QUEEN:
                    add_sliding_moves(square, rank, file, bishopDirections);
                    add_sliding_moves(square, rank, file, rookDirections);
                    break;
                case KING:
                    add_step_moves(square, rank, file, kingOffsets);
                    break;
                default:
                    break;
            }
        }

        const int kingSquare = us == WHITE ? 4 : 60;
        const Piece king = state.board[kingSquare];

        if (!king.is_empty() &&
            king.get_color() == us &&
            king.get_piece_type() == KING)
        {
            const int rookKingSide = us == WHITE ? 7 : 63;
            const int rookQueenSide = us == WHITE ? 0 : 56;
            const uint8_t kingSideRight = us == WHITE
                ? WHITE_KINGSIDE : BLACK_KINGSIDE;
            const uint8_t queenSideRight = us == WHITE
                ? WHITE_QUEENSIDE : BLACK_QUEENSIDE;

            auto clear_path = [&](int from, int to)
            {
                for (int square = from; square <= to; ++square)
                {
                    if (!state.board[square].is_empty())
                        return false;
                }
                return true;
            };

            auto safe_squares = [&](int first, int last)
            {
                for (int square = first; square <= last; ++square)
                {
                    if (is_square_attacked(
                            state,
                            Square::from_index(static_cast<uint8_t>(square)),
                            them))
                        return false;
                }
                return true;
            };

            const int kingSideStart = us == WHITE ? 5 : 61;
            const int kingSideEnd = us == WHITE ? 6 : 62;
            const int queenSideStart = us == WHITE ? 1 : 57;
            const int queenSidePathEnd = us == WHITE ? 3 : 59;
            const int queenSideKingEnd = us == WHITE ? 2 : 58;

            if ((state.castlingRights & kingSideRight) &&
                !state.board[rookKingSide].is_empty() &&
                state.board[rookKingSide].get_color() == us &&
                state.board[rookKingSide].get_piece_type() == ROOK &&
                clear_path(kingSideStart, kingSideEnd) &&
                safe_squares(kingSquare, kingSideEnd))
            {
                add_move(kingSquare, kingSideEnd, KINGSIDE_CASTLE);
            }

            if ((state.castlingRights & queenSideRight) &&
                !state.board[rookQueenSide].is_empty() &&
                state.board[rookQueenSide].get_color() == us &&
                state.board[rookQueenSide].get_piece_type() == ROOK &&
                clear_path(queenSideStart, queenSidePathEnd) &&
                safe_squares(queenSideKingEnd, kingSquare))
            {
                add_move(kingSquare, queenSideKingEnd, QUEENSIDE_CASTLE);
            }
        }

        return moves;
    }

    [[nodiscard]] std::vector<Move> generate_legal_moves(
        const BoardState& state)
    {
        std::vector<Move> legalMoves;
        legalMoves.reserve(218);
        const std::vector<Move> pseudoLegalMoves =
            generate_pseudo_legal_moves(state);

        const Color us = state.sideToMove;
        const Color them = opponent(us);

        for (const Move& move : pseudoLegalMoves)
        {
            const BoardState next = apply_move(state, move);
            const int kingSquare = find_king_square(next, us);


            if (kingSquare != -1 &&
                is_square_attacked(
                    next,
                    Square::from_index(static_cast<uint8_t>(kingSquare)),
                    them))
                continue;

            legalMoves.push_back(move);
        }

        return legalMoves;
    }

    [[nodiscard]] std::vector<Move> generate_legal_moves(
        const Board& board)
    {
        return generate_legal_moves(board.get_state());
    }
}
