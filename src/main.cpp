#include "AutomataProcessor.h"
#include "AutomataVisualizer.h"
#include "Automaton.h"
#include "RegexCompiler.h"

#include <chrono>
#include <cctype>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

void print_automaton_info(const std::string& name, const Automaton& automaton) {
    std::cout << "--- " << name << " ---" << std::endl;
    std::cout << "Старт: " << automaton.start_state
              << " | Состояний: " << automaton.states.size()
              << " | Финальных: " << automaton.final_states.size() << std::endl;
    for (const auto& [key, targets] : automaton.transitions) {
        const char s = key.second;
        const std::string label = (s == EPSILON) ? "ε" : std::string(1, s);
        std::cout << "  " << key.first << " -- " << label << " --> ";
        for (int next : targets) {
            std::cout << next << " ";
        }
        std::cout << std::endl;
    }
}

std::string alphabet_to_string(const std::set<char>& alphabet) {
    if (alphabet.empty()) {
        return "{ }";
    }
    std::string out = "{ ";
    bool first = true;
    for (char c : alphabet) {
        if (!first) {
            out += ", ";
        }
        first = false;
        if (c == EPSILON) {
            out += "ε";
        } else {
            out.push_back(c);
        }
    }
    out += " }";
    return out;
}

void print_menu() {
    std::cout << "\n========== Меню ==========\n";
    std::cout << "1 — регулярное выражение → НКА (Томпсон) → ДКА → минимизация\n";
    std::cout << "    Синтаксис: конкатенация, |, *, +, ?, скобки; метасимволы: \\ | * + ? ( )\n";
    std::cout << "2 — шаблонные РВ (подобраны для наглядной минимизации)\n";
    std::cout << "0 — выход\n";
    std::cout << "Выбор: " << std::flush;
}

struct RegexTemplate {
    std::string title;
    std::string regex;
};

void run_pipeline(
    AutomataProcessor& processor,
    const Automaton& nfa_in,
    const std::string& base_name,
    const std::string& regex_formula
);

const std::vector<RegexTemplate>& get_regex_templates() {
    static const std::vector<RegexTemplate> templates = {
        {"Строки, оканчивающиеся на abb", "(a|b)*abb"},
        {"Четная длина над {a,b}", "((a|b)(a|b))*"},
        {"Содержит подстроку ab", "(a|b)*ab(a|b)*"},
        {"Только символы a и c (b запрещен)", "(a|c)*"},
        {"Ровно один символ b", "a*ba*"},
    };
    return templates;
}

bool compile_and_run_regex(
    AutomataProcessor& processor,
    const std::string& regex_line,
    const std::string& base_prefix
) {
    Automaton from_regex;
    std::string err;
    if (!RegexCompiler::compile(regex_line, from_regex, err)) {
        std::cout << "Ошибка РВ: " << err << std::endl;
        return false;
    }
    std::string safe_name;
    for (char c : regex_line) {
        if (safe_name.size() >= 48) {
            break;
        }
        if (std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_') {
            safe_name.push_back(c);
        } else if (c == ' ') {
            safe_name.push_back('_');
        }
    }
    if (safe_name.empty()) {
        safe_name = "re";
    }
    const std::string shown_regex = regex_line.empty() ? "ε" : regex_line;
    run_pipeline(processor, from_regex, base_prefix + "_" + safe_name, shown_regex);
    return true;
}

void run_pipeline(
    AutomataProcessor& processor,
    const Automaton& nfa_in,
    const std::string& base_name,
    const std::string& regex_formula = ""
) {
    std::cout << "\n========== " << base_name << " ==========\n";
    if (!regex_formula.empty()) {
        std::cout << "РВ: " << regex_formula << std::endl;
    }
    std::cout << "Алфавит: " << alphabet_to_string(nfa_in.alphabet) << std::endl;
    print_automaton_info("НДКА (исходный)", nfa_in);
    const Automaton nfa = processor.remove_unreachable(nfa_in);
    if (nfa.states.size() != nfa_in.states.size()) {
        std::cout << "Удалены недостижимые: " << (nfa_in.states.size() - nfa.states.size()) << " состояний.\n";
    } else {
        std::cout << "Недостижимых состояний нет.\n";
    }
    print_automaton_info("НДКА (без недостижимых)", nfa);

    const auto t0 = std::chrono::high_resolution_clock::now();
    const Automaton dfa = processor.nfa_to_dfa(nfa);
    const auto t1 = std::chrono::high_resolution_clock::now();
    print_automaton_info("ДКА (подмножества)", dfa);
    std::cout << "Время детерминизации: " << std::chrono::duration<double>(t1 - t0).count() << " с\n";

    const Automaton dfa_total = processor.make_dfa_total(dfa);
    print_automaton_info("ДКА (полный)", dfa_total);
    if (dfa_total.states.size() > dfa.states.size()) {
        std::cout << "Полный ДКА: добавлено состояние-сток (|Q| было " << dfa.states.size() << " → теперь "
                  << dfa_total.states.size() << ").\n";
    } else {
        std::cout << "ДКА уже полон (у каждой пары (состояние, символ) ровно один переход).\n";
    }

    const auto t2 = std::chrono::high_resolution_clock::now();
    const Automaton min_moore = processor.minimize_moore(dfa);
    const auto t3 = std::chrono::high_resolution_clock::now();
    const auto t4 = std::chrono::high_resolution_clock::now();
    const Automaton min_hopcroft = processor.minimize_hopcroft(dfa);
    const auto t5 = std::chrono::high_resolution_clock::now();

    print_automaton_info("Минимум (алгоритм Мура)", min_moore);
    print_automaton_info("Минимум (Хопкрофт)", min_hopcroft);

    std::cout << "Время Мура: " << std::chrono::duration<double>(t3 - t2).count() << " с\n";
    std::cout << "Время Хопкрофта: " << std::chrono::duration<double>(t5 - t4).count() << " с\n";
    std::cout << "Число состояний: Мур = " << min_moore.states.size() << ", Хопкрофт = " << min_hopcroft.states.size();
    if (min_moore.states.size() == min_hopcroft.states.size()) {
        std::cout << " (обычно совпадает при одном и том же полном ДКА).\n";
    } else {
        std::cout << " (редкий случай — стоит проверить, что исходный ДКА был детерминированен).\n";
    }

    const std::string p = "out_" + base_name;
    AutomataVisualizer::export_to_png(nfa, p + "_nfa");
    AutomataVisualizer::export_to_png(dfa, p + "_dfa");
    AutomataVisualizer::export_to_png(dfa_total, p + "_dfa_total");
    AutomataVisualizer::export_to_png(min_moore, p + "_min_moore");
    AutomataVisualizer::export_to_png(min_hopcroft, p + "_min_hopcroft");
    std::cout << "Файлы: graphviz_dot/" << p << "_*.dot и graphviz_png/" << p << "_*.png\n";
}

}  // namespace

int main() {
    AutomataProcessor processor;
    int choice = -1;
    while (choice != 0) {
        print_menu();
        if (!(std::cin >> choice)) {
            return 0;
        }
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');

        if (choice == 1) {
            std::cout << "Строка РВ (как в курсе: РВ → НКА → ДКА), Enter — пустое слово {ε}: ";
            std::string regex_line;
            std::getline(std::cin, regex_line);
            compile_and_run_regex(processor, regex_line, "user");
        } else if (choice == 2) {
            const auto& templates = get_regex_templates();
            std::cout << "\nШаблоны РВ:\n";
            for (size_t i = 0; i < templates.size(); ++i) {
                std::cout << (i + 1) << " — " << templates[i].title << " | РВ: " << templates[i].regex << '\n';
            }
            std::cout << "Выберите шаблон (1-" << templates.size() << "): ";
            int t_choice = 1;
            if (!(std::cin >> t_choice)) {
                std::cin.clear();
                std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
                std::cout << "Некорректный ввод.\n";
                continue;
            }
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            if (t_choice < 1 || t_choice > static_cast<int>(templates.size())) {
                std::cout << "Нет такого шаблона.\n";
                continue;
            }
            const RegexTemplate& t = templates[static_cast<size_t>(t_choice - 1)];
            compile_and_run_regex(processor, t.regex, "tpl");
        } else if (choice == 0) {
            break;
        } else {
            std::cout << "Неизвестный пункт.\n";
        }
    }
    return 0;
}
