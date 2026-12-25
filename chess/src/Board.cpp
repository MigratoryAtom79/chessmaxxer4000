#include "../include/Board.hpp"
#include "../include/MoveGen.hpp"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <sstream>
#include <type_traits>

namespace CM4000
{
    namespace
    {
        struct ZobristTables
        {
            uint64_t pieces[2][7][64]{};
            uint64_t sideToMove = 0;
            uint64_t castling[16]{};
            uint64_t enPassant[64]{};

            ZobristTables()
            {
                uint64_t seed = 0x9E3779B97F4A7C15ULL;

                auto next_random = [&seed]() -> uint64_t
                {
                    seed += 0x9E3779B97F4A7C15ULL;
                    uint64_t z = seed;
                    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
                    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
                    return z ^ (z >> 31);
                };

                for (auto& color : pieces)
                    for (auto& type : color)
                        for (auto& square : type)
                            square = next_random();

                sideToMove = next_random();

                for (auto& right : castling)
                    right = next_random();

                for (auto& square : enPassant)
                    square = next_random();
            }
        };

        const ZobristTables& zobrist_tables()
        {
            static const ZobristTables tables;
            return tables;
        }
    }

    uint64_t compute_zobrist(const BoardState& state)
    {
        const ZobristTables& tables = zobrist_tables();
        uint64_t hash = 0;

        for (int square = 0; square < 64; ++square)
        {
            const Piece piece = state.board[square];

            if (piece.is_empty())
                continue;

            hash ^= tables.pieces[piece.get_color()]
                                  [piece.get_piece_type()]
                                  [square];
        }

        if (state.sideToMove == BLACK)
            hash ^= tables.sideToMove;

        hash ^= tables.castling[state.castlingRights & 0xF];

        if (state.enPassantSquare >= 0 && state.enPassantSquare < 64)
            hash ^= tables.enPassant[state.enPassantSquare];

        return hash;
    }

    char Board::piece_to_char(Piece piece)
    {
        if (piece.is_empty())
            return ' ';

        char c = '?';

        switch (piece.get_piece_type())
        {
            case PAWN:   c = 'p'; break;
            case KNIGHT: c = 'n'; break;
            case BISHOP: c = 'b'; break;
            case ROOK:   c = 'r'; break;
            case QUEEN:  c = 'q'; break;
            case KING:   c = 'k'; break;
            default: return ' ';
        }

        if (piece.get_color() == WHITE)
            c = static_cast<char>(c - 'a' + 'A');

        return c;
    }

    Piece Board::char_to_piece(char c)
    {
        const Color color =
            (c >= 'A' && c <= 'Z') ? WHITE : BLACK;

        switch (static_cast<char>(
            std::tolower(static_cast<unsigned char>(c))))
        {
            case 'p': return Piece::create_piece(PAWN, color);
            case 'n': return Piece::create_piece(KNIGHT, color);
            case 'b': return Piece::create_piece(BISHOP, color);
            case 'r': return Piece::create_piece(ROOK, color);
            case 'q': return Piece::create_piece(QUEEN, color);
            case 'k': return Piece::create_piece(KING, color);
            default:  return {};
        }
    }

    void Board::rebuild_bitboards()
    {
        for (auto& color : m_state.pieces)
            for (auto& piece : color)
                piece.board = 0;

        for (auto& [board] : m_state.occupancy)
            board = 0;

        m_state.all.board = 0;

        for (uint8_t square = 0; square < 64; ++square)
        {
            const Piece piece = m_state.board[square];

            if (piece.is_empty())
                continue;

            const Color color = piece.get_color();
            const PieceType type = piece.get_piece_type();

            const uint64_t mask = uint64_t{1} << square;

            m_state.pieces[color][type].board |= mask;
            m_state.occupancy[color].board |= mask;
            m_state.all.board |= mask;
        }

        m_state.zobrist = compute_zobrist(m_state);
    }

    Board::Board()
    {
        history.push_back(compute_zobrist(m_state));
        history.reserve(100);
    }

    const BoardState& Board::get_state() const
    {
        return m_state;
    }

    uint64_t Board::get_zobrist_hash() const
    {
        return m_state.zobrist;
    }

    std::string Board::get_fen() const
    {
        std::ostringstream fen;

        // Piece placement
        for (int rank = 7; rank >= 0; --rank)
        {
            int empty = 0;

            for (int file = 0; file < 8; ++file)
            {
                const Piece piece = m_state.board[rank * 8 + file];

                if (piece.is_empty())
                {
                    ++empty;
                    continue;
                }

                if (empty > 0)
                {
                    fen << empty;
                    empty = 0;
                }

                fen << piece_to_char(piece);
            }

            if (empty > 0)
                fen << empty;

            if (rank > 0)
                fen << '/';
        }

        // Active colour
        fen << ' ' << (m_state.sideToMove == WHITE ? 'w' : 'b');

        // Castling rights
        fen << ' ';

        bool hasCastling = false;

        if (m_state.castlingRights & WHITE_KINGSIDE)
        {
            fen << 'K';
            hasCastling = true;
        }

        if (m_state.castlingRights & WHITE_QUEENSIDE)
        {
            fen << 'Q';
            hasCastling = true;
        }

        if (m_state.castlingRights & BLACK_KINGSIDE)
        {
            fen << 'k';
            hasCastling = true;
        }

        if (m_state.castlingRights & BLACK_QUEENSIDE)
        {
            fen << 'q';
            hasCastling = true;
        }

        if (!hasCastling)
            fen << '-';

        // En passant
        fen << ' ';

        if (m_state.enPassantSquare == -1)
        {
            fen << '-';
        }
        else
        {
            const int square = m_state.enPassantSquare;

            fen << static_cast<char>('a' + square % 8)
                << static_cast<char>('1' + square / 8);
        }

        // Move counters
        fen << ' '
            << m_state.halfmoveClock
            << ' '
            << m_state.fullmoveNumber;

        return fen.str();
    }

    bool Board::set_fen(std::string_view fenString)
    {
        std::istringstream stream{std::string(fenString)};

        std::string placement;
        std::string activeColor;
        std::string castling;
        std::string enPassant;
        std::string halfmove;
        std::string fullmove;
        std::string extra;

        if (!(stream >> placement >> activeColor >> castling
                     >> enPassant >> halfmove >> fullmove))
            return false;

        if (stream >> extra)
            return false;

        BoardState next{};

        // Piece placement
        int rank = 7;
        int file = 0;

        for (char c : placement)
        {
            if (c == '/')
            {
                if (file != 8 || rank == 0)
                    return false;

                --rank;
                file = 0;
                continue;
            }

            if (c >= '1' && c <= '8')
            {
                file += c - '0';

                if (file > 8)
                    return false;

                continue;
            }

            const Piece piece = char_to_piece(c);

            if (piece.is_empty() || file >= 8)
                return false;

            next.board[rank * 8 + file] = piece;
            ++file;
        }

        if (rank != 0 || file != 8)
            return false;

        // Active colour
        if (activeColor == "w")
            next.sideToMove = WHITE;
        else if (activeColor == "b")
            next.sideToMove = BLACK;
        else
            return false;

        // Castling rights
        next.castlingRights = 0;

        if (castling != "-")
        {
            for (char c : castling)
            {
                uint8_t right = 0;

                switch (c)
                {
                    case 'K': right = WHITE_KINGSIDE; break;
                    case 'Q': right = WHITE_QUEENSIDE; break;
                    case 'k': right = BLACK_KINGSIDE; break;
                    case 'q': right = BLACK_QUEENSIDE; break;
                    default: return false;
                }

                if (next.castlingRights & right)
                    return false;

                next.castlingRights |= right;
            }
        }

        // En passant square
        next.enPassantSquare = -1;

        if (enPassant != "-")
        {
            if (enPassant.size() != 2 ||
                enPassant[0] < 'a' || enPassant[0] > 'h' ||
                (enPassant[1] != '3' && enPassant[1] != '6'))
                return false;

            const int fileIndex = enPassant[0] - 'a';
            const int rankIndex = enPassant[1] - '1';

            next.enPassantSquare =
                static_cast<int8_t>(rankIndex * 8 + fileIndex);
        }

        // Move counters
        auto parse_counter = []<typename T>(
            const std::string& str, T& value)
        {
            unsigned int parsed = 0;

            const auto [ptr, error] = std::from_chars(
                str.data(), str.data() + str.size(), parsed
            );

            if (error != std::errc{} ||
                ptr != str.data() + str.size() ||
                parsed > std::numeric_limits<T>::max())
                return false;

            value = static_cast<T>(parsed);
            return true;
        };

        if (!parse_counter(halfmove, next.halfmoveClock) ||
            !parse_counter(fullmove, next.fullmoveNumber) ||
            next.fullmoveNumber == 0)
            return false;

        // Commit only after successful parsing
        m_state = next;
        rebuild_bitboards();

        history.assign(1, m_state.zobrist);
        last_irreversible_move = 0;

        return true;
    }

    void Board::print_board() const
    {
        std::cout << '\n';

        for (int rank = 7; rank >= 0; --rank)
        {
            std::cout << rank + 1 << " | ";

            for (int file = 0; file < 8; ++file)
            {
                const Piece piece = m_state.board[rank * 8 + file];
                std::cout << piece_to_char(piece) << ' ';
            }

            std::cout << '\n';
        }

        std::cout << "    ----------------\n    a b c d e f g h\n\n";
    }

    void Board::move(const Move move, UndoInfo* undo)
    {
        last_irreversible_move += 1;

        const int from = move.from.tile_number;
        const int to = move.to.tile_number;

        if (from >= 64 || to >= 64 || from == to)
            return;

        const Piece movingPiece = m_state.board[from];
        const Piece capturedPiece = m_state.board[to];

        if (movingPiece.is_empty())
            return;

        if (!capturedPiece.is_empty()) last_irreversible_move = 0;

        const Color color = movingPiece.get_color();
        const Color enemy = opponent(color);
        const PieceType type = movingPiece.get_piece_type();

        if (type == PAWN) last_irreversible_move = 0;

        if (undo != nullptr)
        {
            UndoInfo info{};
            info.capturedPiece = capturedPiece;
            info.castlingRights = m_state.castlingRights;
            info.enPassantSquare = m_state.enPassantSquare;
            info.halfmoveClock = m_state.halfmoveClock;
            info.fullmoveNumber = m_state.fullmoveNumber;
            info.zobrist = m_state.zobrist;
            info.lastIrreversibleMove = last_irreversible_move;

            if (move.has_flag(ENPASSANT))
            {
                const int capturedSquare =
                    color == WHITE ? to - 8 : to + 8;

                info.capturedPiece = m_state.board[capturedSquare];
            }

            *undo = info;
        }

        const bool isCapture =
            !capturedPiece.is_empty() || move.has_flag(ENPASSANT);

        auto add_piece = [&](int square, Piece piece)
        {
            const Color pieceColor = piece.get_color();
            const PieceType pieceType = piece.get_piece_type();

            m_state.board[square] = piece;
            m_state.pieces[pieceColor][pieceType].set_bit(square);
            m_state.occupancy[pieceColor].set_bit(square);
            m_state.all.set_bit(square);
        };

        auto remove_piece = [&](int square)
        {
            const Piece piece = m_state.board[square];

            if (piece.is_empty())
                return;

            const Color pieceColor = piece.get_color();
            const PieceType pieceType = piece.get_piece_type();

            m_state.board[square] = Piece::empty_piece();
            m_state.pieces[pieceColor][pieceType].clear_bit(square);
            m_state.occupancy[pieceColor].clear_bit(square);
            m_state.all.clear_bit(square);
        };

        auto move_piece = [&](int fromSquare, int toSquare)
        {
            const Piece piece = m_state.board[fromSquare];

            remove_piece(toSquare);
            remove_piece(fromSquare);
            add_piece(toSquare, piece);
        };

        auto remove_rook_right = [&](int square)
        {
            switch (square)
            {
                case 0:  m_state.castlingRights &= ~WHITE_QUEENSIDE; break;
                case 7:  m_state.castlingRights &= ~WHITE_KINGSIDE; break;
                case 56: m_state.castlingRights &= ~BLACK_QUEENSIDE; break;
                case 63: m_state.castlingRights &= ~BLACK_KINGSIDE; break;
            }
        };

        if (!capturedPiece.is_empty() &&
            capturedPiece.get_piece_type() == ROOK)
            remove_rook_right(to);

        if (type == KING)
        {
            if (color == WHITE)
                m_state.castlingRights &= ~(WHITE_KINGSIDE | WHITE_QUEENSIDE);
            else
                m_state.castlingRights &= ~(BLACK_KINGSIDE | BLACK_QUEENSIDE);
        }
        else if (type == ROOK)
        {
            remove_rook_right(from);
        }

        m_state.enPassantSquare = -1;

        if (move.has_flag(ENPASSANT))
        {
            const int capturedSquare = color == WHITE ? to - 8 : to + 8;
            remove_piece(capturedSquare);
        }

        remove_piece(from);
        remove_piece(to);

        Piece resultingPiece = movingPiece;

        if (move.has_flag(PROMOTE_TO_QUEEN))
            resultingPiece = Piece::create_piece(QUEEN, color);
        else if (move.has_flag(PROMOTE_TO_ROOK))
            resultingPiece = Piece::create_piece(ROOK, color);
        else if (move.has_flag(PROMOTE_TO_BISHOP))
            resultingPiece = Piece::create_piece(BISHOP, color);
        else if (move.has_flag(PROMOTE_TO_KNIGHT))
            resultingPiece = Piece::create_piece(KNIGHT, color);

        add_piece(to, resultingPiece);

        if (move.has_flag(KINGSIDE_CASTLE))
        {
            const int rookFrom = color == WHITE ? 7 : 63;
            const int rookTo = color == WHITE ? 5 : 61;

            move_piece(rookFrom, rookTo);
            last_irreversible_move = 0;
        }
        else if (move.has_flag(QUEENSIDE_CASTLE))
        {
            const int rookFrom = color == WHITE ? 0 : 56;
            const int rookTo = color == WHITE ? 3 : 59;

            move_piece(rookFrom, rookTo);
            last_irreversible_move = 0;
        }

        if (type == PAWN && std::abs(to - from) == 16)
        {
            m_state.enPassantSquare = static_cast<int8_t>(
                (from + to) / 2
            );
        }

        if (type == PAWN || isCapture)
            m_state.halfmoveClock = 0;
        else if (m_state.halfmoveClock < UINT16_MAX)
            ++m_state.halfmoveClock;

        if (color == BLACK && m_state.fullmoveNumber < UINT16_MAX)
            ++m_state.fullmoveNumber;

        m_state.sideToMove = enemy;
        uint64_t zobrist = compute_zobrist(m_state);
        m_state.zobrist = zobrist;
        history.push_back(zobrist);
    }

    void Board::unmake_move(const Move& move, const UndoInfo& undo)
    {
        BoardState& state = m_state;

        const int from = move.from.tile_number;
        const int to = move.to.tile_number;

        if (from >= 64 || to >= 64 || from == to)
            return;

        const Piece movedPiece = state.board[to];

        if (movedPiece.is_empty())
            return;

        const Color color = opponent(state.sideToMove);

        auto add_piece = [&](int square, Piece piece)
        {
            const Color pieceColor = piece.get_color();
            const PieceType pieceType = piece.get_piece_type();

            state.board[square] = piece;
            state.pieces[pieceColor][pieceType].set_bit(square);
            state.occupancy[pieceColor].set_bit(square);
            state.all.set_bit(square);
        };

        auto remove_piece = [&](int square)
        {
            const Piece piece = state.board[square];

            if (piece.is_empty())
                return;

            const Color pieceColor = piece.get_color();
            const PieceType pieceType = piece.get_piece_type();

            state.board[square] = Piece::empty_piece();
            state.pieces[pieceColor][pieceType].clear_bit(square);
            state.occupancy[pieceColor].clear_bit(square);
            state.all.clear_bit(square);
        };

        auto move_piece = [&](int fromSquare, int toSquare)
        {
            const Piece piece = state.board[fromSquare];

            remove_piece(toSquare);
            remove_piece(fromSquare);
            add_piece(toSquare, piece);
        };

        const bool isPromotion =
            move.has_flag(PROMOTE_TO_QUEEN) ||
            move.has_flag(PROMOTE_TO_ROOK) ||
            move.has_flag(PROMOTE_TO_BISHOP) ||
            move.has_flag(PROMOTE_TO_KNIGHT);

        const PieceType originalType =
            isPromotion ? PAWN : movedPiece.get_piece_type();

        const Piece originalPiece =
            Piece::create_piece(originalType, color);

        remove_piece(to);
        add_piece(from, originalPiece);

        if (move.has_flag(ENPASSANT))
        {
            const int capturedSquare =
                color == WHITE ? to - 8 : to + 8;

            add_piece(capturedSquare, undo.capturedPiece);
        }
        else if (!undo.capturedPiece.is_empty())
        {
            add_piece(to, undo.capturedPiece);
        }

        if (move.has_flag(KINGSIDE_CASTLE))
        {
            const int rookFrom = color == WHITE ? 7 : 63;
            const int rookTo = color == WHITE ? 5 : 61;

            move_piece(rookTo, rookFrom);
        }
        else if (move.has_flag(QUEENSIDE_CASTLE))
        {
            const int rookFrom = color == WHITE ? 0 : 56;
            const int rookTo = color == WHITE ? 3 : 59;

            move_piece(rookTo, rookFrom);
        }

        state.castlingRights = undo.castlingRights;
        state.enPassantSquare = undo.enPassantSquare;
        state.halfmoveClock = undo.halfmoveClock;
        state.fullmoveNumber = undo.fullmoveNumber;
        state.sideToMove = color;
        state.zobrist = undo.zobrist;

        last_irreversible_move = undo.lastIrreversibleMove;

        if (!history.empty())
            history.pop_back();
    }

    bool Board::is_check() const
    {
        BitBoard kings = m_state.pieces[m_state.sideToMove][KING];

        if (kings.empty())
            return false;

        const Square kingSquare(kings.pop_lsb());

        return is_square_attacked(
            m_state,
            kingSquare,
            opponent(m_state.sideToMove)
        );
    }

    bool Board::is_checkmate() const
    {
        return is_check() && generate_legal_moves(m_state).empty();
    }

    bool Board::is_checkmate(const std::vector<Move>& legal_moves) const
    {
        return is_check() && legal_moves.empty();
    }

    bool Board::is_stalemate() const
    {
        return !is_check() && generate_legal_moves(m_state).empty();
    }

    bool Board::is_stalemate(const std::vector<Move>& legal_moves) const
    {
        return !is_check() && legal_moves.empty();
    }

    bool Board::is_insufficient_material() const
    {
        const BitBoard& whitePawns = m_state.pieces[WHITE][PAWN];
        const BitBoard& blackPawns = m_state.pieces[BLACK][PAWN];

        const BitBoard& whiteRooks = m_state.pieces[WHITE][ROOK];
        const BitBoard& blackRooks = m_state.pieces[BLACK][ROOK];

        const BitBoard& whiteQueens = m_state.pieces[WHITE][QUEEN];
        const BitBoard& blackQueens = m_state.pieces[BLACK][QUEEN];

        // Pawns, rooks and queens mean sufficient material.
        if (!whitePawns.empty() || !blackPawns.empty() ||
            !whiteRooks.empty() || !blackRooks.empty() ||
            !whiteQueens.empty() || !blackQueens.empty())
            return false;

        const int whiteKnights = m_state.pieces[WHITE][KNIGHT].count();
        const int blackKnights = m_state.pieces[BLACK][KNIGHT].count();

        const BitBoard& whiteBishops = m_state.pieces[WHITE][BISHOP];
        const BitBoard& blackBishops = m_state.pieces[BLACK][BISHOP];

        const int whiteBishopCount = whiteBishops.count();
        const int blackBishopCount = blackBishops.count();

        const int whiteMinors = whiteKnights + whiteBishopCount;
        const int blackMinors = blackKnights + blackBishopCount;

        // King versus king.
        if (whiteMinors == 0 && blackMinors == 0)
            return true;

        // King and one minor versus king.
        if (whiteMinors == 1 && blackMinors == 0)
            return true;

        if (blackMinors == 1 && whiteMinors == 0)
            return true;

        // King and bishop versus king and bishop.
        if (whiteKnights == 0 && blackKnights == 0 &&
            whiteBishopCount == 1 && blackBishopCount == 1)
        {
            constexpr uint64_t LIGHT_SQUARES = 0x55AA55AA55AA55AA;
            constexpr uint64_t DARK_SQUARES = ~LIGHT_SQUARES;

            const bool whiteLight =
                (whiteBishops.board & LIGHT_SQUARES) != 0;

            const bool blackLight =
                (blackBishops.board & LIGHT_SQUARES) != 0;

            return whiteLight == blackLight;
        }

        return false;
    }

    [[nodiscard]] bool Board::is_3fold_repetition() const
    {
        if (history.empty())
            return false;

        const size_t window = std::min<size_t>(
            history.size(),
            static_cast<size_t>(last_irreversible_move) + 1
        );

        int occurrences = 0;

        for (size_t i = history.size() - window; i < history.size(); ++i)
        {
            if (history[i] != m_state.zobrist)
                continue;

            if (++occurrences >= 3)
                return true;
        }

        return false;
    }

    bool Board::is_draw() const
    {
        return is_stalemate() ||
               is_insufficient_material() ||
               is_3fold_repetition();
    }
}