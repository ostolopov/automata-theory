#include "AutomataProcessor.h"

#include <algorithm>
#include <queue>
#include <utility>
#include <vector>

Automaton AutomataProcessor::make_dfa_total(const Automaton& dfa) const {
    if (dfa.states.empty() || dfa.alphabet.empty()) {
        return dfa;
    }

    int max_id = 0;
    for (int s : dfa.states) {
        max_id = std::max(max_id, s);
    }
    for (const auto& [key, targets] : dfa.transitions) {
        max_id = std::max(max_id, key.first);
        for (int t : targets) {
            max_id = std::max(max_id, t);
        }
    }

    bool need_sink = false;
    for (int s : dfa.states) {
        for (char c : dfa.alphabet) {
            if (dfa.transitions.find({s, c}) == dfa.transitions.end()) {
                need_sink = true;
                break;
            }
        }
        if (need_sink) {
            break;
        }
    }
    if (!need_sink) {
        return dfa;
    }

    const int sink = max_id + 1;
    Automaton out = dfa;
    for (int s : dfa.states) {
        for (char c : dfa.alphabet) {
            if (out.transitions.find({s, c}) == out.transitions.end()) {
                out.add_transition(s, c, sink);
            }
        }
    }
    for (char c : dfa.alphabet) {
        out.add_transition(sink, c, sink);
    }
    out.states.insert(sink);
    return out;
}

Automaton AutomataProcessor::remove_unreachable(const Automaton& automaton) const {
    if (automaton.states.empty()) {
        return automaton;
    }

    std::set<int> reachable;
    std::queue<int> queue;
    queue.push(automaton.start_state);
    reachable.insert(automaton.start_state);

    while (!queue.empty()) {
        const int curr = queue.front();
        queue.pop();

        for (char c : automaton.alphabet) {
            auto it = automaton.transitions.find({curr, c});
            if (it != automaton.transitions.end()) {
                for (int next : it->second) {
                    if (!reachable.count(next)) {
                        reachable.insert(next);
                        queue.push(next);
                    }
                }
            }
        }

        auto eps_it = automaton.transitions.find({curr, EPSILON});
        if (eps_it != automaton.transitions.end()) {
            for (int next : eps_it->second) {
                if (!reachable.count(next)) {
                    reachable.insert(next);
                    queue.push(next);
                }
            }
        }
    }

    Automaton clean;
    clean.start_state = automaton.start_state;
    clean.alphabet = automaton.alphabet;

    for (int state : reachable) {
        clean.states.insert(state);
        if (automaton.final_states.count(state)) {
            clean.final_states.insert(state);
        }

        for (char c : automaton.alphabet) {
            auto it = automaton.transitions.find({state, c});
            if (it != automaton.transitions.end()) {
                for (int next : it->second) {
                    if (reachable.count(next)) {
                        clean.add_transition(state, c, next);
                    }
                }
            }
        }

        auto eps_it = automaton.transitions.find({state, EPSILON});
        if (eps_it != automaton.transitions.end()) {
            for (int next : eps_it->second) {
                if (reachable.count(next)) {
                    clean.add_transition(state, EPSILON, next);
                }
            }
        }
    }

    return clean;
}

std::set<int> AutomataProcessor::epsilon_closure(const std::set<int>& states, const Automaton& nfa) const {
    std::set<int> closure = states;
    std::queue<int> queue;
    for (int s : states) {
        queue.push(s);
    }

    while (!queue.empty()) {
        int curr = queue.front();
        queue.pop();
        auto it = nfa.transitions.find({curr, EPSILON});
        if (it == nfa.transitions.end()) {
            continue;
        }
        for (int next : it->second) {
            if (!closure.count(next)) {
                closure.insert(next);
                queue.push(next);
            }
        }
    }
    return closure;
}

Automaton AutomataProcessor::nfa_to_dfa(const Automaton& nfa) const {
    Automaton dfa;
    dfa.alphabet = nfa.alphabet;

    std::map<std::set<int>, int> dfa_state_map;
    std::queue<std::set<int>> unprocessed_states;

    std::set<int> start_closure = epsilon_closure({nfa.start_state}, nfa);
    dfa_state_map[start_closure] = 0;
    dfa.start_state = 0;
    dfa.states.insert(0);
    unprocessed_states.push(start_closure);
    int state_counter = 1;

    while (!unprocessed_states.empty()) {
        std::set<int> curr_set = unprocessed_states.front();
        unprocessed_states.pop();
        int curr_dfa_id = dfa_state_map[curr_set];

        for (int s : curr_set) {
            if (nfa.final_states.count(s)) {
                dfa.final_states.insert(curr_dfa_id);
                break;
            }
        }

        for (char symbol : nfa.alphabet) {
            std::set<int> next_set;
            for (int s : curr_set) {
                auto it = nfa.transitions.find({s, symbol});
                if (it != nfa.transitions.end()) {
                    next_set.insert(it->second.begin(), it->second.end());
                }
            }

            if (next_set.empty()) {
                continue;
            }

            std::set<int> next_closure = epsilon_closure(next_set, nfa);
            if (!dfa_state_map.count(next_closure)) {
                dfa_state_map[next_closure] = state_counter;
                dfa.states.insert(state_counter);
                unprocessed_states.push(next_closure);
                ++state_counter;
            }
            dfa.add_transition(curr_dfa_id, symbol, dfa_state_map[next_closure]);
        }
    }

    if (dfa.states.empty()) {
        dfa.states.insert(dfa.start_state);
    }
    return dfa;
}

Automaton AutomataProcessor::minimize_moore(const Automaton& dfa) const {
    if (dfa.states.empty()) {
        return dfa;
    }

    const Automaton total = make_dfa_total(dfa);

    std::map<int, int> state_to_class;
    std::set<int> non_final;
    for (int s : total.states) {
        if (total.final_states.count(s)) {
            state_to_class[s] = 0;
        } else {
            state_to_class[s] = 1;
            non_final.insert(s);
        }
    }

    bool changed = true;

    while (changed) {
        changed = false;
        std::map<std::pair<int, std::map<char, int>>, int> new_classes_map;
        std::map<int, int> next_state_to_class;
        int class_counter = 0;

        for (int s : total.states) {
            std::map<char, int> transition_classes;
            for (char c : total.alphabet) {
                auto it = total.transitions.find({s, c});
                transition_classes[c] = (it != total.transitions.end()) ? state_to_class.at(*it->second.begin()) : -1;
            }

            auto signature = std::make_pair(state_to_class.at(s), transition_classes);
            if (!new_classes_map.count(signature)) {
                new_classes_map[signature] = class_counter++;
            }
            next_state_to_class[s] = new_classes_map[signature];
        }

        bool partition_changed = false;
        for (int s : total.states) {
            if (state_to_class.at(s) != next_state_to_class.at(s)) {
                partition_changed = true;
                break;
            }
        }
        if (partition_changed) {
            state_to_class = std::move(next_state_to_class);
            changed = true;
        }
    }

    return build_minimized_automaton(total, state_to_class);
}

Automaton AutomataProcessor::minimize_hopcroft(const Automaton& dfa) const {
    if (dfa.states.empty()) {
        return dfa;
    }

    const Automaton total = make_dfa_total(dfa);

    std::vector<std::set<int>> partition;
    std::set<int> finals = total.final_states;
    std::set<int> non_finals;
    for (int s : total.states) {
        if (!finals.count(s)) {
            non_finals.insert(s);
        }
    }

    if (!finals.empty()) {
        partition.push_back(finals);
    }
    if (!non_finals.empty()) {
        partition.push_back(non_finals);
    }
    if (partition.empty()) {
        return total;
    }

    std::vector<int> state_to_block(*total.states.rbegin() + 1, -1);
    for (int i = 0; i < static_cast<int>(partition.size()); ++i) {
        for (int s : partition[i]) {
            state_to_block[s] = i;
        }
    }

    std::queue<int> worklist;
    std::vector<bool> in_worklist(partition.size(), true);
    for (int i = 0; i < static_cast<int>(partition.size()); ++i) {
        worklist.push(i);
    }

    while (!worklist.empty()) {
        int a_index = worklist.front();
        worklist.pop();
        if (a_index >= static_cast<int>(partition.size())) {
            continue;
        }
        in_worklist[a_index] = false;
        const std::set<int> a_block = partition[a_index];

        for (char c : total.alphabet) {
            std::set<int> x;
            for (int state : total.states) {
                auto it = total.transitions.find({state, c});
                if (it != total.transitions.end() && a_block.count(*it->second.begin())) {
                    x.insert(state);
                }
            }

            if (x.empty()) {
                continue;
            }

            const int original_blocks = static_cast<int>(partition.size());
            for (int y_index = 0; y_index < original_blocks; ++y_index) {
                std::set<int> intersection;
                std::set<int> difference;
                for (int state : partition[y_index]) {
                    if (x.count(state)) {
                        intersection.insert(state);
                    } else {
                        difference.insert(state);
                    }
                }

                if (intersection.empty() || difference.empty()) {
                    continue;
                }

                partition[y_index] = std::move(intersection);
                partition.push_back(std::move(difference));
                in_worklist.push_back(false);
                const int new_index = static_cast<int>(partition.size()) - 1;

                for (int state : partition[y_index]) {
                    state_to_block[state] = y_index;
                }
                for (int state : partition[new_index]) {
                    state_to_block[state] = new_index;
                }

                if (in_worklist[y_index]) {
                    worklist.push(new_index);
                    in_worklist[new_index] = true;
                } else if (partition[y_index].size() <= partition[new_index].size()) {
                    worklist.push(y_index);
                    in_worklist[y_index] = true;
                } else {
                    worklist.push(new_index);
                    in_worklist[new_index] = true;
                }
            }
        }
    }

    std::map<int, int> class_map;
    for (int i = 0; i < static_cast<int>(partition.size()); ++i) {
        for (int s : partition[i]) {
            class_map[s] = i;
        }
    }

    return build_minimized_automaton(total, class_map);
}

Automaton AutomataProcessor::build_minimized_automaton(const Automaton& dfa, const std::map<int, int>& state_to_class) const {
    Automaton min_dfa;
    min_dfa.alphabet = dfa.alphabet;

    std::map<int, int> class_to_new_id;
    int id_gen = 0;
    for (const auto& [state, class_id] : state_to_class) {
        (void)state;
        if (!class_to_new_id.count(class_id)) {
            class_to_new_id[class_id] = id_gen++;
        }
    }

    min_dfa.start_state = class_to_new_id.at(state_to_class.at(dfa.start_state));
    min_dfa.states.insert(min_dfa.start_state);

    for (int s : dfa.states) {
        int from_id = class_to_new_id.at(state_to_class.at(s));
        min_dfa.states.insert(from_id);
        if (dfa.final_states.count(s)) {
            min_dfa.final_states.insert(from_id);
        }
        for (char c : dfa.alphabet) {
            auto it = dfa.transitions.find({s, c});
            if (it == dfa.transitions.end()) {
                continue;
            }
            int to = *it->second.begin();
            int to_id = class_to_new_id.at(state_to_class.at(to));
            min_dfa.add_transition(from_id, c, to_id);
        }
    }

    return min_dfa;
}
