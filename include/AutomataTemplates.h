#ifndef AUTOMATA_TEMPLATES_H
#define AUTOMATA_TEMPLATES_H

#include "Automaton.h"

// Готовые НДКА, подобранные так, чтобы этапы были наглядными:
// удаление недостижимых -> детерминизация -> полнота ДКА -> минимизация.
namespace AutomataTemplates {

// Ветвление через epsilon + эквивалентные классы (минимизация даёт слияние).
Automaton nfa_abb();

// Смешанный epsilon/NFA пример с добавлением состояния-стока в полном ДКА.
Automaton nfa_epsilon_before_a();

// Пример на {a,b,c} с заметным ростом ДКА и последующим упрощением.
Automaton nfa_even_count_a();

// Ещё один ветвящийся НДКА с эквивалентными финальными ветками.
Automaton nfa_branch_merge();
}

#endif
