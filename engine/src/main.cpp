#include "../include/Board.hpp"
#include "../include/MoveGen.hpp"

using namespace CM4000;

int count_legal_moves(const Board& board, int depth)
{
    auto moves = generate_legal_moves(board);
    int move_count = 0;
    if (depth == 0) return moves.size();
    for (auto move : moves)
    {
        move_count += count_legal_moves(board.move(move), depth - 1);
    }
    return move_count;
}

int main()
{
    Board board{};
    if (board.set_fen("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8"))
    {
        board.print_board();
    }
    std::vector<Move> moves = generate_legal_moves(board);
    for (int i = 0; i < 4; i++) std::cout << "depth " << i+1 << ": " << count_legal_moves(board, i) << std::endl;
    return 0;
}