#include "AutomataTemplates.h"

namespace AutomataTemplates {

Automaton nfa_abb() {
    Automaton n;
    n.start_state = 0;
    n.add_transition(0, EPSILON, 1);
    n.add_transition(0, EPSILON, 2);
    n.add_transition(1, 'a', 1);
    n.add_transition(1, 'b', 3);
    n.add_transition(2, 'a', 2);
    n.add_transition(2, 'b', 4);
    n.add_transition(3, 'a', 5);
    n.add_transition(3, 'b', 5);
    n.add_transition(4, 'a', 5);
    n.add_transition(4, 'b', 5);
    n.add_transition(5, 'a', 5);
    n.add_transition(5, 'b', 5);
    // Недостижимый кусок, чтобы шаг remove_unreachable был наглядным.
    n.add_transition(9, 'a', 9);
    n.final_states.insert(3);
    n.final_states.insert(4);
    return n;
}

Automaton nfa_epsilon_before_a() {
    Automaton n;
    n.start_state = 0;
    n.add_transition(0, EPSILON, 1);
    n.add_transition(0, EPSILON, 2);
    n.add_transition(1, 'a', 3);
    n.add_transition(2, 'b', 3);
    n.add_transition(3, 'a', 4);
    n.add_transition(4, 'a', 4);
    n.add_transition(8, 'b', 8);  // недостижимое
    n.final_states.insert(4);
    return n;
}

Automaton nfa_even_count_a() {
    Automaton n;
    n.start_state = 0;
    n.add_transition(0, EPSILON, 1);
    n.add_transition(0, EPSILON, 2);
    n.add_transition(1, 'a', 3);
    n.add_transition(1, 'b', 1);
    n.add_transition(1, 'c', 5);
    n.add_transition(2, 'a', 4);
    n.add_transition(2, 'b', 2);
    n.add_transition(2, 'c', 6);
    n.add_transition(3, 'b', 7);
    n.add_transition(4, 'b', 7);
    n.add_transition(5, 'a', 7);
    n.add_transition(6, 'a', 7);
    n.add_transition(7, 'a', 7);
    n.add_transition(7, 'b', 7);
    n.add_transition(7, 'c', 7);
    n.add_transition(11, 'c', 11);  // недостижимое
    n.final_states.insert(3);
    n.final_states.insert(4);
    return n;
}

Automaton nfa_branch_merge() {
    // Две симметричные ветки с эквивалентными финалами.
    Automaton n;
    n.start_state = 0;
    n.add_transition(0, EPSILON, 1);
    n.add_transition(0, EPSILON, 2);
    n.add_transition(1, 'a', 3);
    n.add_transition(2, 'a', 4);
    n.add_transition(3, 'b', 5);
    n.add_transition(4, 'b', 6);
    n.add_transition(5, 'a', 7);
    n.add_transition(6, 'a', 7);
    n.add_transition(7, 'a', 7);
    n.add_transition(7, 'b', 7);
    n.add_transition(12, 'a', 12);  // недостижимое
    n.final_states.insert(5);
    n.final_states.insert(6);
    return n;
}

}  // namespace AutomataTemplates
