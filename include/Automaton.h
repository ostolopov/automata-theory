#ifndef AUTOMATON_H
#define AUTOMATON_H

#include <map>
#include <set>
#include <string>
#include <utility>

const char EPSILON = '~';

struct Automaton {
    std::set<int> states;
    std::set<char> alphabet;
    std::map<std::pair<int, char>, std::set<int>> transitions;
    int start_state = 0;
    std::set<int> final_states;

    void add_transition(int from, char symbol, int to) {
        transitions[{from, symbol}].insert(to);
        states.insert(from);
        states.insert(to);
        if (symbol != EPSILON) {
            alphabet.insert(symbol);
        }
    }
};

#endif
