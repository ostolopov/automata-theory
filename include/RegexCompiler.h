#ifndef REGEX_COMPILER_H
#define REGEX_COMPILER_H

#include "Automaton.h"

#include <string>

namespace RegexCompiler {

/**
 * Подмножество синтаксиса: конкатенация, |, *, +, ?, скобки ( ).
 * Литералы — любые символы, кроме метасимволов; экранирование через \ для | * + ? ( ) \.
 * Пустая строка — язык {ε}.
 */
bool compile_thompson(const std::string& regex, Automaton& out, std::string& error_message);

// Построение позиционного автомата (НКА без ε-переходов) по алгоритму Глушкова.
bool compile_glushkov(const std::string& regex, Automaton& out, std::string& error_message);

 // Построение ДКА напрямую по регулярному выражению по алгоритму МакНотона-Ямады.
bool compile_mcnaughton_yamada(const std::string& regex, Automaton& out, std::string& error_message);

}  // namespace RegexCompiler

#endif
