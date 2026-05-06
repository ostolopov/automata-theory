# Пояснение к проекту (для преподавателя)

Этот документ кратко объясняет, где в проекте находится каждая часть логики и какие функции за что отвечают.

## 1. Общая структура

- `src/main.cpp` — точка входа, консольное меню, запуск конвейера, бенчмарки.
- `include/Automaton.h` — структура данных автомата (`states`, `alphabet`, `transitions`, `start_state`, `final_states`).
- `include/RegexCompiler.h`, `src/RegexCompiler.cpp` — трансляция РВ в автомат:
  - алгоритм Томпсона,
  - алгоритм Глушкова,
  - алгоритм МакНотона-Ямады.
- `include/AutomataProcessor.h`, `src/AutomataProcessor.cpp` — обработка автоматов:
  - удаление недостижимых состояний,
  - детерминизация,
  - минимизация (Мур/Хопкрофт),
  - приведение ДКА к полному виду (состояние-сток).
- `include/AutomataVisualizer.h`, `src/AutomataVisualizer.cpp` — экспорт автоматов в `DOT` и рендер в `PNG` через Graphviz.

## 2. Представление автомата

Файл: `include/Automaton.h`

- `const char EPSILON = '~';` — внутреннее обозначение epsilon-перехода.
- `struct Automaton`:
  - `states` — множество состояний.
  - `alphabet` — рабочий алфавит (без `EPSILON`).
  - `transitions` — переходы: ключ `(state, symbol)`, значение `set<next_state>`.
  - `start_state` — стартовое состояние.
  - `final_states` — множество допускающих состояний.
- `add_transition(int from, char symbol, int to)`:
  - добавляет переход и автоматически заносит состояния в `states`;
  - если символ не epsilon, добавляет его в `alphabet`.

## 3. Трансляция РВ (RegexCompiler)

Файл: `src/RegexCompiler.cpp`

### 3.1 Парсинг регулярного выражения

- Класс `AstParser` реализует рекурсивный спуск:
  - `parse_union`
  - `parse_concat`
  - `parse_postfix`
  - `parse_primary`
- Поддерживаемые операции:
  - объединение `|`
  - неявная конкатенация
  - `*`, `+`, `?`
  - скобки `(...)`
  - экранирование через `\`.

### 3.2 Алгоритм Томпсона

- Класс `ThompsonBuilder` строит НКА из AST.
- Внутренние методы:
  - `literal_frag`, `epsilon_frag`
  - `concat_frag`, `union_frag`
  - `star_frag`, `plus_frag`, `optional_frag`.
- Внешняя функция:
  - `compile_thompson(const std::string&, Automaton&, std::string&)`.

### 3.3 Алгоритм Глушкова

- Используются вычисления атрибутов выражения:
  - `nullable`, `first`, `last`, `follow`.
- Вспомогательные функции:
  - `assign_positions`
  - `compute_attrs`
  - `add_follow_links`.
- Внешняя функция:
  - `compile_glushkov(const std::string&, Automaton&, std::string&)`.

### 3.4 Алгоритм МакНотона-Ямады

- Расширяет РВ маркером конца слова и строит ДКА напрямую.
- Использует множество позиций и `follow`-связи.
- Внешняя функция:
  - `compile_mcnaughton_yamada(const std::string&, Automaton&, std::string&)`.

## 4. Обработка автоматов (AutomataProcessor)

Файл: `src/AutomataProcessor.cpp`

- `remove_unreachable(const Automaton&)`:
  - BFS от стартового состояния;
  - удаляет все недостижимые вершины и дуги.
- `epsilon_closure(const std::set<int>&, const Automaton&)`:
  - вычисляет epsilon-замыкание множества состояний.
- `nfa_to_dfa(const Automaton&)`:
  - алгоритм построения подмножеств;
  - каждое состояние ДКА — множество состояний НКА.
- `make_dfa_total(const Automaton&)`:
  - добавляет состояние-сток;
  - гарантирует полноту функции переходов ДКА.
- `minimize_moore(const Automaton&)`:
  - итеративное уточнение разбиения (классов эквивалентности).
- `minimize_hopcroft(const Automaton&)`:
  - минимизация через очередь сплиттеров (worklist).
- `build_minimized_automaton(...)`:
  - сборка итогового минимального ДКА по отображению `state -> class`.

## 5. Визуализация

Файл: `src/AutomataVisualizer.cpp`

- `export_to_png(const Automaton&, const std::string& filename, bool try_open)`:
  1. создает `DOT` в `graphviz_dot/`;
  2. запускает `dot -Tpng`;
  3. сохраняет изображение в `graphviz_png/`;
  4. при `try_open=true` пытается открыть PNG в системе.

Имена файлов формируются так, чтобы содержать:

- источник запуска (`user`, `tpl`, `rnd`),
- алгоритм построения (`build_thompson`, `build_glushkov`, `build_mcnaughton_yamada`),
- этап (`nfa`, `dfa`, `dfa_total`, `min_moore`, `min_hopcroft`),
- и фрагмент регулярного выражения (`regex_...`).

## 6. Что делает main.cpp

Файл: `src/main.cpp`

### 6.1 Основной запуск

- `print_menu()` — текст меню.
- `read_build_method(...)` — выбор алгоритма построения.
- `compile_and_run_regex(...)`:
  - компилирует РВ выбранным методом;
  - запускает общий конвейер `run_pipeline(...)`.
- `run_pipeline(...)` выполняет шаги:
  1. вывод информации по исходному автомату;
  2. удаление недостижимых;
  3. детерминизация;
  4. приведение к полному ДКА;
  5. минимизация Муром и Хопкрофтом;
  6. вывод времени (в миллисекундах);
  7. визуализация (для небольших автоматов).

### 6.2 Бенчмарки

- `run_benchmarks()`:
  - сценарий 1: линейный рост;
  - сценарий 2: выражения, провоцирующие взрыв состояний;
  - сравнение времен трех алгоритмов построения РВ->автомат.

### 6.3 Генерация случайных РВ

- `generate_random_regex(...)`, `random_chunk(...)`, `random_literal(...)`:
  - создают синтаксически корректные случайные регулярные выражения;
  - используются для стресс-тестов из меню.

## 7. Как быстро проверить работу

1. Собрать проект (`cmake` + `make`).
2. Запустить бинарник.
3. В меню:
  - пункт `1` — ручной ввод РВ;
  - пункт `2` — шаблонные тесты;
  - пункт `3` — бенчмарки;
  - пункт `4` — случайное РВ;
  - пункт `5` — переключение автооткрытия PNG.

