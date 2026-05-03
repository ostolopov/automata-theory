#include "AutomataVisualizer.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {
constexpr const char* kDotOutDir = "graphviz_dot";
constexpr const char* kPngOutDir = "graphviz_png";
}  // namespace

bool AutomataVisualizer::export_to_png(const Automaton& automaton, const std::string& filename, bool try_open) {
    std::error_code ec;
    std::filesystem::create_directories(kDotOutDir, ec);
    std::filesystem::create_directories(kPngOutDir, ec);

    const std::string base = std::filesystem::path(filename).filename().string();
    if (base.empty()) {
        std::cerr << "[Ошибка] Пустое имя файла для визуализации." << std::endl;
        return false;
    }

    const std::filesystem::path dot_path = std::filesystem::path(kDotOutDir) / (base + ".dot");
    const std::filesystem::path png_path = std::filesystem::path(kPngOutDir) / (base + ".png");
    const std::string dot_file = dot_path.string();
    const std::string png_file = png_path.string();

    std::ofstream out(dot_file);
    if (!out.is_open()) {
        std::cerr << "[Ошибка] Не удалось создать файл: " << dot_file << std::endl;
        return false;
    }

    out << "digraph finite_state_machine {\n";
    out << "    rankdir=LR;\n";
    out << "    node [fontname=\"Helvetica\", shape=circle];\n";
    out << "    edge [fontname=\"Helvetica\"];\n";

    if (!automaton.final_states.empty()) {
        out << "    node [shape = doublecircle];";
        for (int state : automaton.final_states) {
            out << " " << state;
        }
        out << ";\n";
    }

    out << "    node [shape = circle];\n";
    out << "    start_node [style=invisible, width=0];\n";
    out << "    start_node -> " << automaton.start_state << " [label=\"start\"];\n";

    for (const auto& [key, targets] : automaton.transitions) {
        for (int to : targets) {
            std::string label = (key.second == EPSILON) ? "ε" : std::string(1, key.second);
            out << "    " << key.first << " -> " << to << " [label=\"" << label << "\"];\n";
        }
    }
    out << "}\n";
    out.close();

    const std::string dot_cmd = "/opt/homebrew/bin/dot -Tpng \"" + dot_file + "\" -o \"" + png_file +
                                "\" || dot -Tpng \"" + dot_file + "\" -o \"" + png_file + "\"";
    if (std::system(dot_cmd.c_str()) != 0) {
        std::cerr << "[Ошибка] Graphviz не найден. Установите его: brew install graphviz" << std::endl;
        return false;
    }

    std::cout << "[Визуализация] DOT: " << dot_file << " | PNG: " << png_file << std::endl;

#ifdef __APPLE__
    if (try_open) {
        const std::string open_cmd = "open \"" + png_file + "\"";
        std::system(open_cmd.c_str());
    }
#else
    (void)try_open;
#endif

    return true;
}
