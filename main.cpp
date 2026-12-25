#include <chrono>

#include "chess/include/Board.hpp"
#include "chess/include/MoveGen.hpp"

using namespace CM4000;

int count_legal_moves(Board& board, int depth)
{
    auto moves = generate_legal_moves(board);
    int move_count = 0;
    if (depth == 0) return 1;
    for (auto move : moves)
    {
        UndoInfo undoInfo;
        board.move(move, &undoInfo);
        move_count += count_legal_moves(board, depth - 1);
        board.unmake_move(move, undoInfo);
    }
    return move_count;
}

int main()
{
    Board board{};
    initialize_attack_tables();
    if (board.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"))
    {
        board.print_board();
    }
    std::vector<Move> moves = generate_legal_moves(board);
    for (int i = 1; i <= 5; i++)
    {
        const auto start = std::chrono::high_resolution_clock::now();

        const uint64_t nodes = count_legal_moves(board, i);

        const auto end = std::chrono::high_resolution_clock::now();

        const auto duration = std::chrono::duration<double, std::milli>(
            end - start
        ).count();

        std::cout << "depth " << i
                  << ": " << nodes
                  << " nodes, "
                  << duration << " ms"
                  << std::endl;
    }
    return 0;
}