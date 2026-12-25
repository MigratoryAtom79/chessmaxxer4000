#pragma once

#include "../../chess/include/Board.hpp"

namespace CM4000
{


    class Bot
    {
    public:
        virtual ~Bot() = default;

        [[nodiscard]] virtual Move get_move(Board& board) = 0;
        [[nodiscard]] virtual int get_eval(Board& board) const = 0;


    };

}