#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <sstream>
#include <iostream>
#include <charconv>
#include <algorithm>

namespace CM4000
{
    enum PieceType : uint8_t
    {
        NONE = 0,
        PAWN = 1,
        KNIGHT = 2,
        BISHOP = 3,
        ROOK = 4,
        QUEEN = 5,
        KING = 6,
    };
    enum Color : uint8_t
    {
        WHITE = 0,
        BLACK = 1,
    };
    struct Piece
    {
        uint8_t piece = 0;

        [[nodiscard]] PieceType get_piece_type() const
        {
            return static_cast<PieceType>(piece & 0b00000111);
        }

        [[nodiscard]] Color get_color() const
        {
            return static_cast<Color>((piece >> 3) & 0b00000001);
        }

        [[nodiscard]] static Piece create_piece(PieceType type, Color color)
        {
            return {
                static_cast<uint8_t>((static_cast<uint8_t>(color) << 3) |
                                     static_cast<uint8_t>(type))
            };
        }

        [[nodiscard]] static Piece empty_piece()
        {
            return Piece(0);
        }

        [[nodiscard]] bool is_empty() const
        {
            return get_piece_type() == NONE;
        }
    };

    struct Square
    {
        uint8_t tile_number = 0;

        constexpr Square() = default;

        constexpr explicit Square(uint8_t tile)
            : tile_number(tile) {}

        [[nodiscard]] constexpr uint8_t rank() const
        {
            return tile_number / 8;
        }

        [[nodiscard]] constexpr uint8_t file() const
        {
            return tile_number % 8;
        }

        [[nodiscard]] static constexpr Square from_coordinates(
            uint8_t rank, uint8_t file)
        {
            return Square(rank * 8 + file);
        }

        [[nodiscard]] static constexpr Square from_index(uint8_t tile)
        {
            return Square(tile);
        }

        [[nodiscard]] std::string to_string() const
        {
            std::string square_str;
            switch (file())
            {
            case 0:
                square_str = "a";
                break;
            case 1:
                square_str = "b";
                break;

            case 2:
                square_str = "c";
                break;
            case 3:
                square_str = "d";
                break;
            case 4:
                square_str = "e";
                break;
            case 5:
                square_str = "f";
                break;
            case 6:
                square_str = "g";
                break;
            case 7:
                square_str = "h";
                break;
            default:
                square_str = "0";
                break;
            }
            square_str += std::to_string(rank()+1);
            return square_str;
        }
    };

    enum MoveFlag
    {
        KINGSIDE_CASTLE   = 0b00000001,
        QUEENSIDE_CASTLE  = 0b00000010,
        ENPASSANT         = 0b00000100,
        PROMOTE_TO_QUEEN  = 0b00001000,
        PROMOTE_TO_ROOK   = 0b00010000,
        PROMOTE_TO_BISHOP = 0b00100000,
        PROMOTE_TO_KNIGHT = 0b01000000,
    };

    struct Move
    {
        Square from;
        Square to;
        uint8_t flags{};

        [[nodiscard]] bool has_flag(MoveFlag flag) const
        {
            return (flags & static_cast<uint8_t>(flag)) != 0;
        }

        [[nodiscard]] std::string to_string() const
        {
            return from.to_string()+to.to_string();
        }
    };


    struct BitBoard
    {
        uint64_t board = 0;

        // First bit (least value) a1; last bit (highest value) h8;
        // 0b01010101...101010101 = h8...a1

        [[nodiscard]] BitBoard operator^(const BitBoard& b) const
        {
            return {board ^ b.board};
        }

        [[nodiscard]] BitBoard operator&(const BitBoard& b) const
        {
            return {board & b.board};
        }

        [[nodiscard]] BitBoard operator|(const BitBoard& b) const
        {
            return {board | b.board};
        }

        [[nodiscard]] BitBoard operator>>(const int b) const
        {
            return {board >> b};
        }

        [[nodiscard]] BitBoard operator<<(const int b) const
        {
            return {board << b};
        }

        BitBoard& operator^=(const BitBoard& b)
        {
            board ^= b.board;
            return *this;
        }

        BitBoard& operator&=(const BitBoard& b)
        {
            board &= b.board;
            return *this;
        }

        BitBoard& operator|=(const BitBoard& b)
        {
            board |= b.board;
            return *this;
        }

        BitBoard& operator>>=(const int b)
        {
            board >>= b;
            return *this;
        }

        BitBoard& operator<<=(const int b)
        {
            board <<= b;
            return *this;
        }

        [[nodiscard]] bool get_bit(const Square square) const
        {
            return (board & (uint64_t{1} << square.tile_number)) != 0;
        }

        void set_bit(Square square)
        {
            board |= uint64_t{1} << square.tile_number;
        }

        void clear_bit(Square square)
        {
            board &= ~(uint64_t{1} << square.tile_number);
        }

        void toggle_bit(Square square)
        {
            board ^= uint64_t{1} << square.tile_number;
        }

        [[nodiscard]] bool empty() const
        {
            return board == 0;
        }

        [[nodiscard]] int count() const
        {
            return std::popcount(board);
        }

        [[nodiscard]] int pop_lsb()
        {
            if (board == 0)
                return -1;

            const int square = std::countr_zero(board);
            board &= board - 1;

            return square;
        }
    };
    struct BoardState
    {
        // Board state
        Piece board[64] = {};
        // Individual piece positions
        BitBoard pieces[2][7] = {};

        // Occupancy
        BitBoard occupancy[2] = {};
        BitBoard all = {};

        // Game state
        Color sideToMove = WHITE;

        uint8_t castlingRights = 0;
        int8_t enPassantSquare = -1;

        uint16_t halfmoveClock = 0;
        uint16_t fullmoveNumber = 1;

    };
    enum CASTLING_RIGHTS : uint8_t
    {
        WHITE_KINGSIDE  = 0b0001,
        WHITE_QUEENSIDE = 0b0010,
        BLACK_KINGSIDE  = 0b0100,
        BLACK_QUEENSIDE = 0b1000
    };
    class Board
    {
    private:

        static char piece_to_char(Piece piece)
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

        static Piece char_to_piece(char c)
        {
            Color color = (c >= 'A' && c <= 'Z') ? WHITE : BLACK;

            switch (static_cast<char>(std::tolower(static_cast<unsigned char>(c))))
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

        void rebuild_bitboards()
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
        }

    public:
        BoardState m_state;
        Board() = default;

        [[nodiscard]] const BoardState& get_state() const
        {
            return m_state;
        }

        [[nodiscard]] std::string get_fen() const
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

        [[nodiscard]] bool set_fen(std::string_view fenString)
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
            auto parse_counter = []<typename T0>(const std::string& str, T0& value)
            {
                unsigned int parsed = 0;

                const auto [ptr, error] = std::from_chars(
                    str.data(), str.data() + str.size(), parsed
                );

                using ValueType = std::remove_reference_t<T0>;

                if (error != std::errc{} ||
                    ptr != str.data() + str.size() ||
                    parsed > std::numeric_limits<ValueType>::max())
                    return false;

                value = static_cast<ValueType>(parsed);
                return true;
            };

            if (!parse_counter(halfmove, next.halfmoveClock) ||
                !parse_counter(fullmove, next.fullmoveNumber) ||
                next.fullmoveNumber == 0)
                return false;

            // Commit the new position only after successful parsing
            m_state = next;
            rebuild_bitboards();

            return true;
        }

        void print_board() const
        {
            std::cout << "\n";

            for (int rank = 7; rank >= 0; --rank)
            {
                std::cout << rank + 1 << " | ";

                for (int file = 0; file < 8; ++file)
                {
                    const Piece piece = m_state.board[rank * 8 + file];

                    std::cout << piece_to_char(piece) << " ";
                }

                std::cout << '\n';
            }

            std::cout << "    ----------------\n    a b c d e f g h\n\n";
        }


    [[nodiscard]] Board move(const Move move) const
    {
        Board result;
        result.m_state = m_state;

        BoardState& state = result.m_state;

        const int from = move.from.tile_number;
        const int to = move.to.tile_number;

        if (from >= 64 || to >= 64 || from == to)
            return result;

        const Piece movingPiece = state.board[from];
        const Piece capturedPiece = state.board[to];

        if (movingPiece.is_empty())
            return result;

        const Color color = movingPiece.get_color();
        const PieceType type = movingPiece.get_piece_type();

        const bool isCapture =
            !capturedPiece.is_empty() || move.has_flag(ENPASSANT);

        // Remove castling rights associated with a rook's starting square.
        auto remove_rook_right = [&](int square)
        {
            switch (square)
            {
                case 0:  state.castlingRights &= ~WHITE_QUEENSIDE; break;
                case 7:  state.castlingRights &= ~WHITE_KINGSIDE; break;
                case 56: state.castlingRights &= ~BLACK_QUEENSIDE; break;
                case 63: state.castlingRights &= ~BLACK_KINGSIDE; break;
            }
        };

        // Update castling rights for captured rooks.
        if (!capturedPiece.is_empty() &&
            capturedPiece.get_piece_type() == ROOK)
        {
            remove_rook_right(to);
        }

        // Update castling rights for moving pieces.
        if (type == KING)
        {
            if (color == WHITE)
                state.castlingRights &= ~(WHITE_KINGSIDE | WHITE_QUEENSIDE);
            else
                state.castlingRights &= ~(BLACK_KINGSIDE | BLACK_QUEENSIDE);
        }
        else if (type == ROOK)
        {
            remove_rook_right(from);
        }

        // Clear the previous en passant target.
        state.enPassantSquare = -1;

        // Move the piece.
        state.board[to] = movingPiece;
        state.board[from] = Piece::empty_piece();

        // En passant capture.
        if (move.has_flag(ENPASSANT))
        {
            const int capturedSquare = color == WHITE ? to - 8 : to + 8;
            state.board[capturedSquare] = Piece::empty_piece();
        }

        // Pawn promotion.
        if (move.has_flag(PROMOTE_TO_QUEEN))
            state.board[to] = Piece::create_piece(QUEEN, color);
        else if (move.has_flag(PROMOTE_TO_ROOK))
            state.board[to] = Piece::create_piece(ROOK, color);
        else if (move.has_flag(PROMOTE_TO_BISHOP))
            state.board[to] = Piece::create_piece(BISHOP, color);
        else if (move.has_flag(PROMOTE_TO_KNIGHT))
            state.board[to] = Piece::create_piece(KNIGHT, color);

        // Castling: move the rook.
        if (move.has_flag(KINGSIDE_CASTLE))
        {
            const int rookFrom = color == WHITE ? 7 : 63;
            const int rookTo = color == WHITE ? 5 : 61;

            state.board[rookTo] = state.board[rookFrom];
            state.board[rookFrom] = Piece::empty_piece();
        }
        else if (move.has_flag(QUEENSIDE_CASTLE))
        {
            const int rookFrom = color == WHITE ? 0 : 56;
            const int rookTo = color == WHITE ? 3 : 59;

            state.board[rookTo] = state.board[rookFrom];
            state.board[rookFrom] = Piece::empty_piece();
        }

        // Set the en passant target after a double pawn push.
        if (type == PAWN && std::abs(to - from) == 16)
        {
            state.enPassantSquare = static_cast<int8_t>(
                (from + to) / 2
            );
        }

        // Update the halfmove clock.
        if (type == PAWN || isCapture)
            state.halfmoveClock = 0;
        else if (state.halfmoveClock < UINT16_MAX)
            ++state.halfmoveClock;

        // Update the fullmove number after Black's move.
        if (color == BLACK && state.fullmoveNumber < UINT16_MAX)
            ++state.fullmoveNumber;

        // Switch sides.
        state.sideToMove = color == WHITE ? BLACK : WHITE;

        // Rebuild the bitboards.
        result.rebuild_bitboards();

        return result;
    }

    };
}
