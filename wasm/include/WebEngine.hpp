#pragma once

#include <string>
#include <vector>

#include "../../chess/include/Board.hpp"
#include "../../engine/Botv1/Botv1.h"
#include "../../chess/include/MoveGen.hpp"

class WebEngine
{
private:
    CM4000::Board m_board;
    CM4000::Botv1 m_engine;



    static bool parse_square(const std::string& text, CM4000::Square& square)
    {
        if (text.size() != 2 ||
            text[0] < 'a' || text[0] > 'h' ||
            text[1] < '1' || text[1] > '8')
            return false;

        const auto file = static_cast<uint8_t>(text[0] - 'a');
        const auto rank = static_cast<uint8_t>(text[1] - '1');

        square = CM4000::Square::from_coordinates(rank, file);
        return true;
    }

    static bool parse_promotion(
        const std::string& text, CM4000::MoveFlag& flag)
    {
        if (text.size() != 1)
            return false;

        switch (text[0])
        {
        case 'q': flag = CM4000::PROMOTE_TO_QUEEN; return true;
        case 'r': flag = CM4000::PROMOTE_TO_ROOK; return true;
        case 'b': flag = CM4000::PROMOTE_TO_BISHOP; return true;
        case 'n': flag = CM4000::PROMOTE_TO_KNIGHT; return true;
        default: return false;
        }
    }

    static std::string parse_uci();

public:
    WebEngine()
    {
        CM4000::initialize_attack_tables();
    }

    bool set_position(const std::string& fen)
    {
        return m_board.set_fen(fen);
    }

    bool make_move(
        const std::string& from,
        const std::string& to,
        const std::string& promotion = "")
    {
        CM4000::Square fromSquare;
        CM4000::Square toSquare;

        if (!parse_square(from, fromSquare) ||
            !parse_square(to, toSquare))
            return false;

        CM4000::MoveFlag promotionFlag = CM4000::PROMOTE_TO_QUEEN;
        const bool wantsPromotion = !promotion.empty();

        if (wantsPromotion && !parse_promotion(promotion, promotionFlag))
            return false;

        const auto moves = CM4000::generate_legal_moves(
            m_board.get_state());

        for (const auto& move : moves)
        {
            if (move.from.tile_number != fromSquare.tile_number ||
                move.to.tile_number != toSquare.tile_number)
                continue;

            const bool isPromotion =
                move.has_flag(CM4000::PROMOTE_TO_QUEEN) ||
                move.has_flag(CM4000::PROMOTE_TO_ROOK) ||
                move.has_flag(CM4000::PROMOTE_TO_BISHOP) ||
                move.has_flag(CM4000::PROMOTE_TO_KNIGHT);

            if (wantsPromotion)
            {
                if (!move.has_flag(promotionFlag))
                    continue;
            }
            else if (isPromotion)
            {
                continue;
            }

            m_board.move(move);
            return true;
        }

        return false;
    }

    [[nodiscard]] std::string get_position() const
    {
        return m_board.get_fen();
    }

    [[nodiscard]] std::vector<std::string> get_legal_moves() const
    {
        std::vector<std::string> result;

        const auto moves = generate_legal_moves(m_board.get_state());

        for (const auto& move : moves)
        {
            std::string uci = move.from.to_string() + move.to.to_string();

            if (move.has_flag(CM4000::PROMOTE_TO_QUEEN))
                uci += 'q';
            else if (move.has_flag(CM4000::PROMOTE_TO_ROOK))
                uci += 'r';
            else if (move.has_flag(CM4000::PROMOTE_TO_BISHOP))
                uci += 'b';
            else if (move.has_flag(CM4000::PROMOTE_TO_KNIGHT))
                uci += 'n';

            result.push_back(std::move(uci));
        }

        return result;
    }

    [[nodiscard]] bool is_check() const
    {
        return m_board.is_check();
    }

    [[nodiscard]] bool is_checkmate() const
    {
        return m_board.is_checkmate();
    }

    [[nodiscard]] bool is_stalemate() const
    {
        return m_board.is_stalemate();
    }

    [[nodiscard]] bool is_insufficient_material() const
    {
        return m_board.is_insufficient_material();
    }

    [[nodiscard]] bool is_3fold_repetition() const
    {
        return m_board.is_3fold_repetition();
    }

    [[nodiscard]] bool is_draw() const
    {
        return m_board.is_draw();
    }

    [[nodiscard]] int get_eval()
    {
        return m_engine.get_eval(m_board);
    }

    void play_move()
    {
        m_board.move(m_engine.get_move(m_board));
    }

    double get_nodes() const {
        return static_cast<double>(m_engine.get_nodes_searched());
    }
};