#ifndef REGEX_COMPILER_H
#define REGEX_COMPILER_H

#include "Automaton.h"

#include <string>

/** Разбор РВ и построение НКА по Томпсону (ε-переходы, далее — существующий конвейер НКА→ДКА). */
namespace RegexCompiler {

/**
 * Подмножество синтаксиса: конкатенация, |, *, +, ?, скобки ( ).
 * Литералы — любые символы, кроме метасимволов; экранирование через \ для | * + ? ( ) \.
 * Пустая строка — язык {ε}.
 */
bool compile(const std::string& regex, Automaton& out, std::string& error_message);

}  // namespace RegexCompiler

#endif
