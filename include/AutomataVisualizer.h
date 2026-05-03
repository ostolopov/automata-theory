#ifndef AUTOMATA_VISUALIZER_H
#define AUTOMATA_VISUALIZER_H

#include "Automaton.h"

#include <string>

class AutomataVisualizer {
public:
    /** filename — имя без пути/расширения; .dot пишутся в graphviz_dot/, .png — в graphviz_png/. */
    static bool export_to_png(const Automaton& automaton, const std::string& filename, bool try_open = true);
};

#endif
