#include <emscripten/bind.h>
#include "WebEngine.hpp"

using namespace emscripten;

EMSCRIPTEN_BINDINGS(chess_engine)
{
    register_vector<std::string>("StringVector");

    class_<WebEngine>("WebEngine")
        .constructor<>()
        .function("set_position", &WebEngine::set_position)
        .function("get_position", &WebEngine::get_position)
        .function("make_move", &WebEngine::make_move)
        .function("get_legal_moves", &WebEngine::get_legal_moves)
        .function("is_checkmate", &WebEngine::is_checkmate)
        .function("is_check", &WebEngine::is_check)
        .function("is_stalemate", &WebEngine::is_stalemate)
        .function("is_insufficient_material", &WebEngine::is_insufficient_material)
        .function("is_3fold_repetition", &WebEngine::is_3fold_repetition)
        .function("get_eval", &WebEngine::get_eval)
        .function("play_move", &WebEngine::play_move)
        .function("get_nodes", &WebEngine::get_nodes)
        .function("is_draw", &WebEngine::is_draw);
}