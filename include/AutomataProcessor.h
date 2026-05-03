#ifndef AUTOMATA_PROCESSOR_H
#define AUTOMATA_PROCESSOR_H

#include "Automaton.h"

#include <map>
#include <set>

class AutomataProcessor {
public:
    Automaton remove_unreachable(const Automaton& automaton) const;
    std::set<int> epsilon_closure(const std::set<int>& states, const Automaton& nfa) const;
    Automaton nfa_to_dfa(const Automaton& nfa) const;
    Automaton minimize_moore(const Automaton& dfa) const;
    Automaton minimize_hopcroft(const Automaton& dfa) const;

    /** Полнота ДКА: добавляет состояние-сток и дуги для «дырок». Нужен для согласованной минимизации. */
    Automaton make_dfa_total(const Automaton& dfa) const;

private:
    Automaton build_minimized_automaton(const Automaton& dfa, const std::map<int, int>& state_to_class) const;
};

#endif
