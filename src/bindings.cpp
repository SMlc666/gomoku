#include <pybind11/pybind11.h>
#include <pybind11/stl.h> // 用于自动转换STL容器，如vector, map
#include "GomokuGame.h"

namespace py = pybind11;

// PYBIND11_MODULE宏创建了一个名为gomoku_core的Python模块
PYBIND11_MODULE(gomoku_core, m) {
    // 模块的描述文档
    m.doc() = "Gomoku game core logic implemented in C++";

    // 绑定Point结构体
    py::class_<Point>(m, "Point")
        .def(py::init<>())
        .def_readwrite("row", &Point::row)
        .def_readwrite("col", &Point::col);

    // 绑定Move结构体
    py::class_<Move>(m, "Move")
        .def(py::init<>())
        .def_readwrite("point", &Move::point)
        // 我们需要告诉pybind如何处理Player枚举
        .def_property("player",
            [](const Move &m) {
                if (m.player == Player::BLACK) return "black";
                if (m.player == Player::WHITE) return "white";
                return "none";
            },
            [](Move &m, const std::string &s) {
                if (s == "black") m.player = Player::BLACK;
                else if (s == "white") m.player = Player::WHITE;
                else m.player = Player::NONE;
            }
        );

    // 绑定AIDebugInfo结构体
    py::class_<AIDebugInfo>(m, "AIDebugInfo")
        .def(py::init<>())
        .def_readwrite("point", &AIDebugInfo::point)
        .def_readwrite("score", &AIDebugInfo::score);

    // 绑定EvaluationEntry结构体
    py::class_<EvaluationEntry>(m, "EvaluationEntry")
        .def(py::init<>())
        .def_readwrite("black_score", &EvaluationEntry::black_score)
        .def_readwrite("white_score", &EvaluationEntry::white_score);

    // 绑定GomokuGame类
    py::class_<GomokuGame>(m, "GomokuGame")
        // 绑定构造函数
        .def(py::init<>())
        // 绑定所有公共方法
        .def("start_game", &GomokuGame::start_game, 
             py::arg("mode"), py::arg("player_color_str"))
        .def("make_move", &GomokuGame::make_move, py::arg("row"), py::arg("col"))
        .def("set_board", &GomokuGame::set_board, py::arg("board"), py::arg("next_player"))
        .def("undo_move", &GomokuGame::undo_move)
        .def("get_board", &GomokuGame::get_board)
        .def("get_current_turn", &GomokuGame::get_current_turn)
        .def("is_game_over", &GomokuGame::is_game_over)
        .def("get_winner", &GomokuGame::get_winner)
        .def("get_winning_line", &GomokuGame::get_winning_line)
        .def("get_last_move", &GomokuGame::get_last_move)
        .def("get_move_history", &GomokuGame::get_move_history)
        .def("get_ai_debug_info", &GomokuGame::get_ai_debug_info)
        .def("get_evaluation_history", &GomokuGame::get_evaluation_history)
        .def("trigger_ai_move", &GomokuGame::trigger_ai_move);
}