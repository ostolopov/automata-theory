#include "AutomataProcessor.h"
#include "AutomataVisualizer.h"
#include "Automaton.h"
#include "RegexCompiler.h"

#include <chrono>
#include <cctype>
#include <iostream>
#include <limits>
#include <random>
#include <string>
#include <vector>

namespace {

bool g_auto_open_images = true;

void print_automaton_info(const std::string& name, const Automaton& automaton) {
    std::cout << "--- " << name << " ---" << std::endl;
    std::cout << "Старт: " << automaton.start_state
              << " | Состояний: " << automaton.states.size()
              << " | Финальных: " << automaton.final_states.size() << std::endl;
    
    // Не выводим переходы для автоматов больше 15 состояний, чтобы не засорять экран
    if (automaton.states.size() <= 15) {
        for (const auto& [key, targets] : automaton.transitions) {
            const char s = key.second;
            const std::string label = (s == EPSILON) ? "ε" : std::string(1, s);
            std::cout << "  " << key.first << " -- " << label << " --> ";
            for (int next : targets) {
                std::cout << next << " ";
            }
            std::cout << std::endl;
        }
    } else {
        std::cout << "  (Граф большой: переходы скрыты, чтобы не засорять экран)\n";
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
    std::cout << "1 — регулярное выражение → построение автомата (Томпсон/Глушков/МакНотон-Ямада) → минимизация\n";
    std::cout << "    Синтаксис: конкатенация, |, *, +, ?, скобки; метасимволы: \\ | * + ? ( )\n";
    std::cout << "2 — шаблонные РВ (подобраны для наглядной минимизации)\n";
    std::cout << "3 — запустить бенчмарки (анализ производительности алгоритмов)\n";
    std::cout << "4 — сгенерировать случайное РВ и запустить конвейер\n";
    std::cout << "5 — автооткрытие PNG: " << (g_auto_open_images ? "ВКЛ" : "ВЫКЛ") << "\n";
    std::cout << "0 — выход\n";
    std::cout << "Выбор: " << std::flush;
}

struct RegexTemplate {
    std::string title;
    std::string regex;
};

enum class BuildMethod {
    Thompson = 1,
    Glushkov = 2,
    McNaughtonYamada = 3
};

bool read_build_method(BuildMethod& out_method) {
    std::cout << "Алгоритм построения:\n";
    std::cout << "  1 — Томпсон (НКА с ε-переходами)\n";
    std::cout << "  2 — Глушков (позиционный НКА без ε-переходов)\n";
    std::cout << "  3 — МакНотон-Ямада (прямое построение ДКА)\n";
    std::cout << "Ваш выбор: ";

    int method_int = 1;
    if (!(std::cin >> method_int)) {
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "Некорректный ввод.\n";
        return false;
    }
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    if (method_int < 1 || method_int > 3) {
        std::cout << "Нет такого алгоритма.\n";
        return false;
    }
    out_method = static_cast<BuildMethod>(method_int);
    return true;
}

void run_pipeline(
    AutomataProcessor& processor,
    const Automaton& nfa_in,
    const std::string& base_name,
    const std::string& regex_formula,
    const std::string& regex_tag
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

char random_literal(std::mt19937& rng) {
    static const std::string alphabet = "abcde";
    std::uniform_int_distribution<int> pick(0, static_cast<int>(alphabet.size() - 1));
    return alphabet[static_cast<size_t>(pick(rng))];
}

std::string random_chunk(std::mt19937& rng) {
    std::uniform_int_distribution<int> kind(0, 5);
    std::uniform_int_distribution<int> postfix_pick(0, 9);
    const int t = kind(rng);

    std::string chunk;
    if (t == 0) {
        // Литерал
        chunk.push_back(random_literal(rng));
    } else if (t == 1) {
        // Объединение из двух литералов
        chunk = "(";
        chunk.push_back(random_literal(rng));
        chunk += "|";
        chunk.push_back(random_literal(rng));
        chunk += ")";
    } else if (t == 2) {
        // Небольшая конкатенация
        chunk.push_back(random_literal(rng));
        chunk.push_back(random_literal(rng));
    } else if (t == 3) {
        // Объединение + конкатенация
        chunk = "(";
        chunk.push_back(random_literal(rng));
        chunk += "|";
        chunk.push_back(random_literal(rng));
        chunk += ")";
        chunk.push_back(random_literal(rng));
    } else if (t == 4) {
        // Две группы в скобках (корректная вложенность)
        chunk = "((";
        chunk.push_back(random_literal(rng));
        chunk += "|";
        chunk.push_back(random_literal(rng));
        chunk += ")(";
        chunk.push_back(random_literal(rng));
        chunk += "|";
        chunk.push_back(random_literal(rng));
        chunk += "))";
    } else {
        // Скобочная группа с конкатенацией внутри
        chunk = "(";
        chunk.push_back(random_literal(rng));
        chunk.push_back(random_literal(rng));
        chunk += "|";
        chunk.push_back(random_literal(rng));
        chunk += ")";
    }

    // Постфиксные операторы с небольшой вероятностью
    const int p = postfix_pick(rng);
    if (p == 0) {
        chunk += "*";
    } else if (p == 1) {
        chunk += "+";
    } else if (p == 2) {
        chunk += "?";
    }

    return chunk;
}

std::string generate_random_regex(size_t target_len, std::mt19937& rng) {
    if (target_len == 0) {
        return "";
    }

    std::string out;
    while (out.size() < target_len) {
        std::string chunk = random_chunk(rng);

        // Не обрезаем строку в середине — добавляем только целые валидные куски.
        if (!out.empty() && out.size() + chunk.size() > target_len) {
            if (target_len - out.size() >= 1) {
                out.push_back(random_literal(rng));
            }
            break;
        }
        out += chunk;
    }

    // Если вдруг ничего не собрали — гарантируем валидный литерал.
    if (out.empty()) {
        out.push_back(random_literal(rng));
    }
    return out;
}

bool compile_and_run_regex(
    AutomataProcessor& processor,
    const std::string& regex_line,
    const std::string& base_prefix,
    BuildMethod method
) {
    Automaton from_regex;
    std::string err;
    bool ok = false;
    std::string method_suffix;
    if (method == BuildMethod::Thompson) {
        ok = RegexCompiler::compile_thompson(regex_line, from_regex, err);
        method_suffix = "build_thompson";
    } else if (method == BuildMethod::Glushkov) {
        ok = RegexCompiler::compile_glushkov(regex_line, from_regex, err);
        method_suffix = "build_glushkov";
    } else {
        ok = RegexCompiler::compile_mcnaughton_yamada(regex_line, from_regex, err);
        method_suffix = "build_mcnaughton_yamada";
    }

    if (!ok) {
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
    run_pipeline(processor, from_regex, base_prefix + "_" + method_suffix, shown_regex, safe_name);
    return true;
}

void run_pipeline(
    AutomataProcessor& processor,
    const Automaton& nfa_in,
    const std::string& base_name,
    const std::string& regex_formula = "",
    const std::string& regex_tag = "re"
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
    std::cout << "Время детерминизации: " << std::chrono::duration<double, std::milli>(t1 - t0).count() << " мс\n";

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

    std::cout << "Время Мура: " << std::chrono::duration<double, std::milli>(t3 - t2).count() << " мс\n";
    std::cout << "Время Хопкрофта: " << std::chrono::duration<double, std::milli>(t5 - t4).count() << " мс\n";
    std::cout << "Число состояний: Мур = " << min_moore.states.size() << ", Хопкрофт = " << min_hopcroft.states.size();
    if (min_moore.states.size() == min_hopcroft.states.size()) {
        std::cout << " (обычно совпадает при одном и том же полном ДКА).\n";
    } else {
        std::cout << " (редкий случай — стоит проверить, что исходный ДКА был детерминированен).\n";
    }

    const std::string p = "out_" + base_name;
    if (min_moore.states.size() <= 50) {
        AutomataVisualizer::export_to_png(nfa, p + "_nfa_regex_" + regex_tag, g_auto_open_images);
        AutomataVisualizer::export_to_png(dfa, p + "_dfa_regex_" + regex_tag, g_auto_open_images);
        AutomataVisualizer::export_to_png(dfa_total, p + "_dfa_total_regex_" + regex_tag, g_auto_open_images);
        AutomataVisualizer::export_to_png(min_moore, p + "_min_moore_regex_" + regex_tag, g_auto_open_images);
        AutomataVisualizer::export_to_png(min_hopcroft, p + "_min_hopcroft_regex_" + regex_tag, g_auto_open_images);
        std::cout << "Файлы: graphviz_dot/" << p << "_*_regex_" << regex_tag << ".dot и graphviz_png/" << p
                  << "_*_regex_" << regex_tag << ".png\n";
    } else {
        std::cout << "Автомат очень большой (|Q| > 50). Визуализация отключена для экономии времени.\n";
    }
}

void run_benchmarks() {
    std::cout << "\n========== БЕНЧМАРКИ (Анализ производительности) ==========\n";
    std::cout << "--- Сценарий 1: Линейный рост состояний ДКА ---\n";
    std::vector<int> lengths1 = {80, 400, 800, 1600, 4000};
    std::cout << "Длина РВ\tТомпсон (мс)\tГлушков (мс)\tМакНотон-Ямада (мс)\n";
    std::cout << "----------------------------------------------------------------\n";
    for (int n : lengths1) {
        std::string re = "";
        for(int i=0; i<n/8; ++i) re += "a(b|c)d*";
        
        Automaton aut;
        std::string err;
        int iters = 5;
        
        auto t0 = std::chrono::high_resolution_clock::now();
        for(int i=0; i<iters; ++i) RegexCompiler::compile_thompson(re, aut, err);
        auto t1 = std::chrono::high_resolution_clock::now();
        double th = std::chrono::duration<double, std::milli>(t1 - t0).count() / iters;
        
        t0 = std::chrono::high_resolution_clock::now();
        for(int i=0; i<iters; ++i) RegexCompiler::compile_glushkov(re, aut, err);
        t1 = std::chrono::high_resolution_clock::now();
        double gl = std::chrono::duration<double, std::milli>(t1 - t0).count() / iters;
        
        t0 = std::chrono::high_resolution_clock::now();
        for(int i=0; i<iters; ++i) RegexCompiler::compile_mcnaughton_yamada(re, aut, err);
        t1 = std::chrono::high_resolution_clock::now();
        double my = std::chrono::duration<double, std::milli>(t1 - t0).count() / iters;
        
        std::cout << n << "\t\t" << th << "\t\t" << gl << "\t\t" << my << "\n";
    }

    std::cout << "\n--- Сценарий 2: Экспоненциальный взрыв состояний ДКА ---\n";
    std::vector<int> lengths2 = {2, 5, 8, 10, 12};
    std::cout << "РВ вида (a|b)*a(a|b){N}\n";
    std::cout << "N\tТомпсон (мс)\tГлушков (мс)\tМакНотон-Ямада (мс)\n";
    std::cout << "----------------------------------------------------------------\n";
    for (int n : lengths2) {
        std::string re = "(a|b)*a";
        for(int i=0; i<n; ++i) re += "(a|b)";
        
        Automaton aut;
        std::string err;
        int iters = 5;
        
        auto t0 = std::chrono::high_resolution_clock::now();
        for(int i=0; i<iters; ++i) RegexCompiler::compile_thompson(re, aut, err);
        auto t1 = std::chrono::high_resolution_clock::now();
        double th = std::chrono::duration<double, std::milli>(t1 - t0).count() / iters;
        
        t0 = std::chrono::high_resolution_clock::now();
        for(int i=0; i<iters; ++i) RegexCompiler::compile_glushkov(re, aut, err);
        t1 = std::chrono::high_resolution_clock::now();
        double gl = std::chrono::duration<double, std::milli>(t1 - t0).count() / iters;
        
        t0 = std::chrono::high_resolution_clock::now();
        for(int i=0; i<iters; ++i) RegexCompiler::compile_mcnaughton_yamada(re, aut, err);
        t1 = std::chrono::high_resolution_clock::now();
        double my = std::chrono::duration<double, std::milli>(t1 - t0).count() / iters;
        
        std::cout << n << "\t" << th << "\t\t" << gl << "\t\t" << my << "\n";
    }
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
            std::cout << "Строка РВ (как в курсе: РВ -> автомат), Enter — пустое слово {ε}: ";
            std::string regex_line;
            std::getline(std::cin, regex_line);
            BuildMethod method = BuildMethod::Thompson;
            if (!read_build_method(method)) {
                continue;
            }
            compile_and_run_regex(processor, regex_line, "user", method);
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
            BuildMethod method = BuildMethod::Thompson;
            if (!read_build_method(method)) {
                continue;
            }
            compile_and_run_regex(processor, t.regex, "tpl", method);
        } else if (choice == 4) {
            std::cout << "Желаемая длина случайного РВ (например, 30): ";
            int len = 30;
            if (!(std::cin >> len) || len < 1) {
                std::cin.clear();
                std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
                std::cout << "Некорректная длина.\n";
                continue;
            }
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');

            BuildMethod method = BuildMethod::Thompson;
            if (!read_build_method(method)) {
                continue;
            }

            static std::mt19937 rng(std::random_device{}());
            const std::string random_re = generate_random_regex(static_cast<size_t>(len), rng);
            std::cout << "Сгенерированное РВ: " << random_re << "\n";
            compile_and_run_regex(processor, random_re, "rnd", method);
        } else if (choice == 5) {
            g_auto_open_images = !g_auto_open_images;
            std::cout << "Автооткрытие PNG: " << (g_auto_open_images ? "ВКЛ" : "ВЫКЛ") << "\n";
        } else if (choice == 3) {
            run_benchmarks();
        } else if (choice == 0) {
            break;
        } else {
            std::cout << "Неизвестный пункт.\n";
        }
    }
    return 0;
}
