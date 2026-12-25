
#include <chrono>
#include <cstdint>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../chess/include/Board.hpp"
#include "../chess/include/MoveGen.hpp"

using namespace CM4000;

using PerftResults = std::map<std::string, uint64_t>;

uint64_t count_legal_moves(Board& board, int depth)
{
    if (depth == 0)
        return 1;

    const auto moves = generate_legal_moves(board);

    uint64_t moveCount = 0;

    for (const Move& move : moves)
    {
        UndoInfo undoInfo{};

        board.move(move, &undoInfo);
        moveCount += count_legal_moves(board, depth - 1);
        board.unmake_move(move, undoInfo);
    }

    return moveCount;
}

std::string move_to_uci(const Move& move)
{
    std::string result =
        move.from.to_string() + move.to.to_string();

    if (move.has_flag(PROMOTE_TO_QUEEN)) result += 'q';
    else if (move.has_flag(PROMOTE_TO_ROOK)) result += 'r';
    else if (move.has_flag(PROMOTE_TO_BISHOP)) result += 'b';
    else if (move.has_flag(PROMOTE_TO_KNIGHT)) result += 'n';

    return result;
}

PerftResults divide_perft(Board& board, int depth)
{
    PerftResults results;

    if (depth <= 0)
        return results;

    const auto moves = generate_legal_moves(board);

    for (const Move& move : moves)
    {
        UndoInfo undoInfo{};

        board.move(move, &undoInfo);

        const uint64_t nodes =
            count_legal_moves(board, depth - 1);

        board.unmake_move(move, undoInfo);

        results[move_to_uci(move)] = nodes;
    }

    return results;
}

bool write_all(int fd, const std::string& data)
{
    size_t written = 0;

    while (written < data.size())
    {
        const ssize_t result = write(
            fd,
            data.data() + written,
            data.size() - written
        );

        if (result <= 0)
            return false;

        written += static_cast<size_t>(result);
    }

    return true;
}

bool run_stockfish_perft(
    const std::string& fen,
    int depth,
    PerftResults& results,
    uint64_t& total)
{
    int inputPipe[2];
    int outputPipe[2];

    if (pipe(inputPipe) != 0 || pipe(outputPipe) != 0)
        return false;

    const pid_t pid = fork();

    if (pid < 0)
        return false;

    if (pid == 0)
    {
        dup2(inputPipe[0], STDIN_FILENO);
        dup2(outputPipe[1], STDOUT_FILENO);
        dup2(outputPipe[1], STDERR_FILENO);

        close(inputPipe[0]);
        close(inputPipe[1]);
        close(outputPipe[0]);
        close(outputPipe[1]);

        execlp("stockfish", "stockfish", nullptr);

        _exit(127);
    }

    close(inputPipe[0]);
    close(outputPipe[1]);

    const std::string commands =
        "position fen " + fen + "\n"
        "go perft " + std::to_string(depth) + "\n"
        "quit\n";

    const bool writeSuccess = write_all(inputPipe[1], commands);

    close(inputPipe[1]);

    if (!writeSuccess)
    {
        close(outputPipe[0]);
        waitpid(pid, nullptr, 0);
        return false;
    }

    FILE* stream = fdopen(outputPipe[0], "r");

    if (!stream)
    {
        close(outputPipe[0]);
        waitpid(pid, nullptr, 0);
        return false;
    }

    char* line = nullptr;
    size_t capacity = 0;

    while (getline(&line, &capacity, stream) != -1)
    {
        const std::string text(line);
        std::istringstream input(text);

        std::string move;
        uint64_t nodes;

        if (input >> move >> nodes)
        {
            if (!move.empty() && move.back() == ':')
            {
                move.pop_back();
                results[move] = nodes;
                continue;
            }
        }

        if (text.find("Nodes searched:") != std::string::npos)
        {
            const size_t colon = text.find(':');

            if (colon != std::string::npos)
                total = std::stoull(text.substr(colon + 1));
        }
    }

    free(line);
    fclose(stream);

    int status = 0;
    waitpid(pid, &status, 0);

    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}


void diagnose_perft(
    Board& board,
    int depth,
    const std::string& path = "")
{
    if (depth <= 0)
        return;

    const std::string fen = board.get_fen();

    const PerftResults ours = divide_perft(board, depth);

    PerftResults stockfish;
    uint64_t stockfishTotal = 0;

    if (!run_stockfish_perft(
        fen, depth, stockfish, stockfishTotal))
    {
        std::cerr << "Stockfish failed at: "
                  << (path.empty() ? "root" : path) << '\n';
        return;
    }

    uint64_t ourTotal = 0;

    for (const auto& [move, nodes] : ours)
        ourTotal += nodes;

    if (ourTotal == stockfishTotal)
        return;

    std::cout << "\nMismatch at position: "
              << (path.empty() ? "root" : path)
              << "\nDepth: " << depth
              << "\nFEN: " << fen
              << "\nYour nodes: " << ourTotal
              << "\nStockfish: " << stockfishTotal
              << "\n";

    const auto moves = generate_legal_moves(board);

    bool foundMismatch = false;

    for (const Move& move : moves)
    {
        const std::string uci = move_to_uci(move);

        const auto ourIt = ours.find(uci);
        const auto sfIt = stockfish.find(uci);

        if (ourIt == ours.end() || sfIt == stockfish.end())
            continue;

        if (ourIt->second == sfIt->second)
            continue;

        foundMismatch = true;

        std::cout << "\nIncorrect branch: "
                  << uci
                  << " | Yours: " << ourIt->second
                  << " | Stockfish: " << sfIt->second
                  << '\n';

        if (depth == 1)
        {
            std::cout << "Different legal move lists at leaf.\n";
            continue;
        }

        UndoInfo undoInfo{};

        board.move(move, &undoInfo);

        diagnose_perft(
            board,
            depth - 1,
            path.empty() ? uci : path + " " + uci
        );

        board.unmake_move(move, undoInfo);
    }

    if (!foundMismatch)
    {
        std::cout << "The root move lists differ.\n";

        for (const auto& [move, nodes] : ours)
        {
            if (!stockfish.contains(move))
                std::cout << "Extra move: " << move << '\n';
        }

        for (const auto& [move, nodes] : stockfish)
        {
            if (!ours.contains(move))
                std::cout << "Missing move: " << move << '\n';
        }
    }
}


void compare_perft(
    const PerftResults& ours,
    const PerftResults& stockfish,
    uint64_t ourTotal,
    uint64_t stockfishTotal)
{
    std::cout << "\n--- Per-move comparison ---\n";

    std::map<std::string, bool> allMoves;

    for (const auto& [move, nodes] : ours)
        allMoves[move] = true;

    for (const auto& [move, nodes] : stockfish)
        allMoves[move] = true;

    bool correct = true;

    for (const auto& [move, ignored] : allMoves)
    {
        const auto ourIt = ours.find(move);
        const auto sfIt = stockfish.find(move);

        const bool existsOurs = ourIt != ours.end();
        const bool existsStockfish = sfIt != stockfish.end();

        const uint64_t ourNodes =
            existsOurs ? ourIt->second : 0;

        const uint64_t sfNodes =
            existsStockfish ? sfIt->second : 0;

        if (!existsOurs || !existsStockfish || ourNodes != sfNodes)
        {
            correct = false;

            std::cout << "[MISMATCH] " << move
                      << " | Yours: ";

            if (existsOurs)
                std::cout << ourNodes;
            else
                std::cout << "MISSING";

            std::cout << " | Stockfish: ";

            if (existsStockfish)
                std::cout << sfNodes;
            else
                std::cout << "MISSING";

            std::cout << '\n';
        }
    }

    std::cout << "\n--- Total comparison ---\n";

    std::cout << "Your engine: " << ourTotal << '\n';
    std::cout << "Stockfish:  " << stockfishTotal << '\n';

    if (ourTotal != stockfishTotal)
        correct = false;

    if (correct)
        std::cout << "\nPERFT MATCHES STOCKFISH\n";
    else
        std::cout << "\nPERFT MISMATCH DETECTED\n";
}

int main()
{
    Board board{};

    initialize_attack_tables();

    if (!board.set_fen(
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"))
    {
        std::cerr << "Failed to load FEN.\n";
        return 1;
    }

    const std::string fen = board.get_fen();

    board.print_board();

    constexpr int depth = 4;

    std::cout << "\nRunning your perft...\n";

    const auto start = std::chrono::steady_clock::now();

    const PerftResults ours = divide_perft(board, depth);

    uint64_t ourTotal = 0;

    for (const auto& [move, nodes] : ours)
        ourTotal += nodes;

    const auto end = std::chrono::steady_clock::now();

    const double duration =
        std::chrono::duration<double, std::milli>(
            end - start
        ).count();

    std::cout << "Your total: " << ourTotal
              << " nodes (" << duration << " ms)\n";

    std::cout << "\nRunning Stockfish...\n";

    PerftResults stockfish;
    uint64_t stockfishTotal = 0;

    if (!run_stockfish_perft(
        fen,
        depth,
        stockfish,
        stockfishTotal))
    {
        std::cerr << "Failed to run Stockfish.\n";
        std::cerr << "Check that Stockfish is installed and "
                     "available in PATH.\n";
        return 1;
    }

    std::cout << "\nStarting recursive diagnosis...\n";

    diagnose_perft(board, 4);

    return 0;
}
