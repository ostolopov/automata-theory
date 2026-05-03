#include "RegexCompiler.h"

#include <cctype>

namespace RegexCompiler {

namespace {

struct Frag {
    int start = 0;
    int end = 0;
};

class Parser {
public:
    Parser(std::string input, Automaton& aut) : input_(input), aut_(aut), next_(0), i_(0) {}

    Frag parse_root(std::string& err) {
        skip_spaces();
        if (done()) {
            const Frag e = epsilon_frag();
            aut_.start_state = e.start;
            aut_.final_states.insert(e.end);
            return e;
        }
        Frag f = parse_union(err);
        if (!err.empty()) {
            return {};
        }
        skip_spaces();
        if (!done()) {
            err = "Лишний символ в позиции " + std::to_string(static_cast<unsigned long long>(i_) + 1);
            return {};
        }
        aut_.start_state = f.start;
        aut_.final_states.insert(f.end);
        return f;
    }

private:
    Frag parse_union(std::string& err) {
        skip_spaces();
        Frag left;
        if (done() || peek() == '|') {
            left = epsilon_frag();
        } else {
            left = parse_concat(err);
            if (!err.empty()) {
                return {};
            }
        }
        while (match('|')) {
            skip_spaces();
            Frag right;
            if (done() || peek() == ')' || peek() == '|') {
                right = epsilon_frag();
            } else {
                right = parse_concat(err);
                if (!err.empty()) {
                    return {};
                }
            }
            left = union_frag(left, right);
        }
        return left;
    }

    Frag parse_concat(std::string& err) {
        Frag left = parse_postfix(err);
        if (!err.empty()) {
            return {};
        }
        for (;;) {
            skip_spaces();
            if (done() || peek() == ')' || peek() == '|') {
                break;
            }
            Frag right = parse_postfix(err);
            if (!err.empty()) {
                return {};
            }
            left = concat_frag(left, right);
        }
        return left;
    }

    Frag parse_postfix(std::string& err) {
        Frag base = parse_primary(err);
        if (!err.empty()) {
            return {};
        }
        for (;;) {
            if (match('*')) {
                base = star_frag(base);
            } else if (match('+')) {
                base = plus_frag(base);
            } else if (match('?')) {
                base = optional_frag(base);
            } else {
                break;
            }
        }
        return base;
    }

    Frag parse_primary(std::string& err) {
        skip_spaces();
        if (done()) {
            err = "Неожиданный конец выражения";
            return {};
        }
        const char c = peek();
        if (c == ')') {
            err = "Неожиданная ')'";
            return {};
        }
        if (match('(')) {
            Frag inner = parse_union(err);
            if (!err.empty()) {
                return {};
            }
            if (!match(')')) {
                err = "Ожидалась ')'";
                return {};
            }
            return inner;
        }
        char lit = {};
        if (c == '\\') {
            consume();
            if (done()) {
                err = "Незавершённое экранирование";
                return {};
            }
            lit = static_cast<char>(take());
        } else {
            if (is_meta(c)) {
                err = "Неожиданный метасимвол в позиции " + std::to_string(static_cast<unsigned long long>(i_) + 1);
                return {};
            }
            lit = static_cast<char>(take());
        }
        return literal_frag(lit);
    }

    static bool is_meta(char c) {
        switch (c) {
            case '|':
            case '*':
            case '+':
            case '?':
            case '(':
            case ')':
                return true;
            default:
                return false;
        }
    }

    void skip_spaces() {
        while (!done() && std::isspace(static_cast<unsigned char>(peek()))) {
            ++i_;
        }
    }

    bool done() const { return i_ >= input_.size(); }

    char peek() const { return input_[i_]; }

    char take() { return input_[i_++]; }

    bool match(char c) {
        skip_spaces();
        if (!done() && peek() == c) {
            ++i_;
            return true;
        }
        return false;
    }

    void consume() { ++i_; }

    int new_state() { return next_++; }

    Frag literal_frag(char c) {
        const int a = new_state();
        const int b = new_state();
        aut_.add_transition(a, c, b);
        return {a, b};
    }

    Frag epsilon_frag() {
        const int a = new_state();
        const int b = new_state();
        aut_.add_transition(a, EPSILON, b);
        return {a, b};
    }

    Frag concat_frag(const Frag& A, const Frag& B) {
        aut_.add_transition(A.end, EPSILON, B.start);
        return {A.start, B.end};
    }

    Frag union_frag(const Frag& A, const Frag& B) {
        const int s = new_state();
        const int e = new_state();
        aut_.add_transition(s, EPSILON, A.start);
        aut_.add_transition(s, EPSILON, B.start);
        aut_.add_transition(A.end, EPSILON, e);
        aut_.add_transition(B.end, EPSILON, e);
        return {s, e};
    }

    Frag star_frag(const Frag& A) {
        const int s = new_state();
        const int e = new_state();
        aut_.add_transition(s, EPSILON, A.start);
        aut_.add_transition(s, EPSILON, e);
        aut_.add_transition(A.end, EPSILON, A.start);
        aut_.add_transition(A.end, EPSILON, e);
        return {s, e};
    }

    Frag plus_frag(const Frag& A) {
        const int s = new_state();
        const int e = new_state();
        aut_.add_transition(s, EPSILON, A.start);
        aut_.add_transition(A.end, EPSILON, A.start);
        aut_.add_transition(A.end, EPSILON, e);
        return {s, e};
    }

    Frag optional_frag(const Frag& A) {
        const int s = new_state();
        const int e = new_state();
        aut_.add_transition(s, EPSILON, A.start);
        aut_.add_transition(s, EPSILON, e);
        aut_.add_transition(A.end, EPSILON, e);
        return {s, e};
    }

    std::string input_;
    Automaton& aut_;
    int next_;
    size_t i_;
};

}  // namespace

bool compile(const std::string& regex, Automaton& out, std::string& error_message) {
    error_message.clear();
    out = Automaton();
    Parser p(regex, out);
    p.parse_root(error_message);
    if (!error_message.empty()) {
        out = Automaton();
    }
    return error_message.empty();
}

}  // namespace RegexCompiler
