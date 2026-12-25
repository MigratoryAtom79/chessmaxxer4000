#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <sstream>
#include <iostream>
#include <vector>
#include <charconv>
#include <algorithm>
#include <bit>
#include <vector>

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
            return Piece{};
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

        bool operator==(const Square& square) const
        {
            return square.tile_number == tile_number;
        };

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

        void set_bit(const int tile_number)
        {
            board |= uint64_t{1} << tile_number;
        }

        void clear_bit(Square square)
        {
            board &= ~(uint64_t{1} << square.tile_number);
        }

        void clear_bit(const int tile_number)
        {
            board &= ~(uint64_t{1} << tile_number);
        }

        void toggle_bit(Square square)
        {
            board ^= uint64_t{1} << square.tile_number;
        }

        void toggle_bit(const int tile_number)
        {
            board ^= uint64_t{1} << tile_number;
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

        // Zobrist hash of the position
        uint64_t zobrist = 0;

    };

    [[nodiscard]] uint64_t compute_zobrist(const BoardState& state);
    enum CASTLING_RIGHTS : uint8_t
    {
        WHITE_KINGSIDE  = 0b0001,
        WHITE_QUEENSIDE = 0b0010,
        BLACK_KINGSIDE  = 0b0100,
        BLACK_QUEENSIDE = 0b1000
    };
    struct UndoInfo
    {
        Piece capturedPiece;
        uint8_t castlingRights = 0;
        int8_t enPassantSquare = -1;
        uint16_t halfmoveClock = 0;
        uint16_t fullmoveNumber = 1;
        uint64_t zobrist = 0;
        unsigned int lastIrreversibleMove = 0;
    };
    class Board
    {
    private:
        static char piece_to_char(Piece piece);
        static Piece char_to_piece(char c);

        void rebuild_bitboards();
        std::vector<uint64_t> history;
        unsigned int last_irreversible_move = 0;

    public:
        BoardState m_state;

        Board();

        [[nodiscard]] const BoardState& get_state() const;

        [[nodiscard]] std::string get_fen() const;
        [[nodiscard]] bool set_fen(std::string_view fenString);

        void print_board() const;

        void move(Move move, UndoInfo* undo = nullptr);
        void unmake_move(const Move& move, const UndoInfo& undo);
        [[nodiscard]] uint64_t get_zobrist_hash() const;

        [[nodiscard]] bool is_check() const;
        [[nodiscard]] bool is_checkmate() const;
        [[nodiscard]] bool is_checkmate(const std::vector<Move>& legal_moves) const;
        [[nodiscard]] bool is_stalemate() const;
        [[nodiscard]] bool is_stalemate(const std::vector<Move>& legal_moves) const;
        [[nodiscard]] bool is_insufficient_material() const;
        [[nodiscard]] bool is_3fold_repetition() const;
        [[nodiscard]] bool is_draw() const;
    };
}
