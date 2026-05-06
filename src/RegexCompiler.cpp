#include "RegexCompiler.h"

#include <cctype>
#include <map>
#include <memory>
#include <queue>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace RegexCompiler {

namespace {

struct Frag {
    int start = 0;
    int end = 0;
};

enum class NodeType {
    Literal,
    Epsilon,
    Union,
    Concat,
    Star,
    Plus,
    Optional
};

struct RegexNode {
    NodeType type = NodeType::Epsilon;
    char value = '\0';
    RegexNode* left = nullptr;
    RegexNode* right = nullptr;
    int position = -1;
};

struct RegexAttrs {
    bool nullable = false;
    std::set<int> first;
    std::set<int> last;
};

class AstParser {
public:
    explicit AstParser(std::string input) : input_(std::move(input)), i_(0) {}

    RegexNode* parse(std::string& err) {
        skip_spaces();
        if (done()) {
            return make_epsilon();
        }
        RegexNode* root = parse_union(err);
        if (!err.empty()) {
            return nullptr;
        }
        skip_spaces();
        if (!done()) {
            err = "Лишний символ в позиции " + std::to_string(static_cast<unsigned long long>(i_) + 1);
            return nullptr;
        }
        return root;
    }

private:
    RegexNode* parse_union(std::string& err) {
        RegexNode* left = parse_concat(err);
        if (!err.empty()) {
            return nullptr;
        }
        while (match('|')) {
            RegexNode* right = parse_concat(err);
            if (!err.empty()) {
                return nullptr;
            }
            left = make_union(left, right);
        }
        return left;
    }

    RegexNode* parse_concat(std::string& err) {
        skip_spaces();
        if (!starts_atom()) {
            return make_epsilon();
        }
        RegexNode* left = parse_postfix(err);
        if (!err.empty()) {
            return nullptr;
        }
        while (true) {
            skip_spaces();
            if (!starts_atom()) {
                break;
            }
            RegexNode* right = parse_postfix(err);
            if (!err.empty()) {
                return nullptr;
            }
            left = make_concat(left, right);
        }
        return left;
    }

    RegexNode* parse_postfix(std::string& err) {
        RegexNode* base = parse_primary(err);
        if (!err.empty()) {
            return nullptr;
        }
        while (true) {
            if (match('*')) {
                base = make_unary(NodeType::Star, base);
            } else if (match('+')) {
                base = make_unary(NodeType::Plus, base);
            } else if (match('?')) {
                base = make_unary(NodeType::Optional, base);
            } else {
                break;
            }
        }
        return base;
    }

    RegexNode* parse_primary(std::string& err) {
        skip_spaces();
        if (done()) {
            err = "Неожиданный конец выражения";
            return nullptr;
        }
        if (match('(')) {
            RegexNode* inner = parse_union(err);
            if (!err.empty()) {
                return nullptr;
            }
            if (!match(')')) {
                err = "Ожидалась ')'";
                return nullptr;
            }
            return inner;
        }
        const char c = peek();
        if (c == ')') {
            err = "Неожиданная ')'";
            return nullptr;
        }
        char lit = '\0';
        if (c == '\\') {
            consume();
            if (done()) {
                err = "Незавершённое экранирование";
                return nullptr;
            }
            lit = take();
        } else {
            if (is_meta(c)) {
                err = "Неожиданный метасимвол в позиции " + std::to_string(static_cast<unsigned long long>(i_) + 1);
                return nullptr;
            }
            lit = take();
        }
        return make_literal(lit);
    }

    bool starts_atom() const {
        if (done()) {
            return false;
        }
        const char c = peek();
        return c != ')' && c != '|';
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

    RegexNode* make_node(NodeType type, char value = '\0', RegexNode* left = nullptr, RegexNode* right = nullptr) {
        arena_.push_back(std::make_unique<RegexNode>());
        RegexNode* n = arena_.back().get();
        n->type = type;
        n->value = value;
        n->left = left;
        n->right = right;
        return n;
    }

    RegexNode* make_literal(char c) { return make_node(NodeType::Literal, c); }
    RegexNode* make_epsilon() { return make_node(NodeType::Epsilon); }
    RegexNode* make_union(RegexNode* l, RegexNode* r) { return make_node(NodeType::Union, '\0', l, r); }
    RegexNode* make_concat(RegexNode* l, RegexNode* r) { return make_node(NodeType::Concat, '\0', l, r); }
    RegexNode* make_unary(NodeType t, RegexNode* child) { return make_node(t, '\0', child, nullptr); }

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

    std::string input_;
    size_t i_;
    std::vector<std::unique_ptr<RegexNode>> arena_;
};

class ThompsonBuilder {
public:
    explicit ThompsonBuilder(Automaton& aut) : aut_(aut) {}

    Frag build(RegexNode* node) {
        if (node == nullptr) {
            return epsilon_frag();
        }
        switch (node->type) {
            case NodeType::Literal:
                return literal_frag(node->value);
            case NodeType::Epsilon:
                return epsilon_frag();
            case NodeType::Union:
                return union_frag(build(node->left), build(node->right));
            case NodeType::Concat:
                return concat_frag(build(node->left), build(node->right));
            case NodeType::Star:
                return star_frag(build(node->left));
            case NodeType::Plus:
                return plus_frag(build(node->left));
            case NodeType::Optional:
                return optional_frag(build(node->left));
        }
        return epsilon_frag();
    }

private:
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

    Automaton& aut_;
    int next_ = 0;
};

void assign_positions(RegexNode* node, int& next_pos, std::map<int, char>& pos_to_symbol) {
    if (node == nullptr) {
        return;
    }
    assign_positions(node->left, next_pos, pos_to_symbol);
    assign_positions(node->right, next_pos, pos_to_symbol);
    if (node->type == NodeType::Literal) {
        node->position = next_pos++;
        pos_to_symbol[node->position] = node->value;
    }
}

std::set<int> set_union_copy(const std::set<int>& a, const std::set<int>& b) {
    std::set<int> out = a;
    out.insert(b.begin(), b.end());
    return out;
}

void add_follow_links(const std::set<int>& from, const std::set<int>& to, std::map<int, std::set<int>>& follow) {
    for (int p : from) {
        follow[p].insert(to.begin(), to.end());
    }
}

RegexAttrs compute_attrs(RegexNode* node, std::map<int, std::set<int>>& follow) {
    if (node == nullptr) {
        return {};
    }
    switch (node->type) {
        case NodeType::Literal: {
            RegexAttrs a;
            a.nullable = false;
            a.first.insert(node->position);
            a.last.insert(node->position);
            return a;
        }
        case NodeType::Epsilon: {
            RegexAttrs a;
            a.nullable = true;
            return a;
        }
        case NodeType::Union: {
            const RegexAttrs l = compute_attrs(node->left, follow);
            const RegexAttrs r = compute_attrs(node->right, follow);
            RegexAttrs a;
            a.nullable = l.nullable || r.nullable;
            a.first = set_union_copy(l.first, r.first);
            a.last = set_union_copy(l.last, r.last);
            return a;
        }
        case NodeType::Concat: {
            const RegexAttrs l = compute_attrs(node->left, follow);
            const RegexAttrs r = compute_attrs(node->right, follow);
            add_follow_links(l.last, r.first, follow);
            RegexAttrs a;
            a.nullable = l.nullable && r.nullable;
            a.first = l.nullable ? set_union_copy(l.first, r.first) : l.first;
            a.last = r.nullable ? set_union_copy(l.last, r.last) : r.last;
            return a;
        }
        case NodeType::Star: {
            const RegexAttrs c = compute_attrs(node->left, follow);
            add_follow_links(c.last, c.first, follow);
            RegexAttrs a;
            a.nullable = true;
            a.first = c.first;
            a.last = c.last;
            return a;
        }
        case NodeType::Plus: {
            const RegexAttrs c = compute_attrs(node->left, follow);
            add_follow_links(c.last, c.first, follow);
            RegexAttrs a;
            a.nullable = c.nullable;
            a.first = c.first;
            a.last = c.last;
            return a;
        }
        case NodeType::Optional: {
            const RegexAttrs c = compute_attrs(node->left, follow);
            RegexAttrs a;
            a.nullable = true;
            a.first = c.first;
            a.last = c.last;
            return a;
        }
    }
    return {};
}

bool parse_ast_and_attrs(
    const std::string& regex,
    std::string& error_message,
    std::map<int, char>& pos_to_symbol,
    std::map<int, std::set<int>>& follow,
    RegexAttrs& attrs
) {
    AstParser parser(regex);
    RegexNode* root = parser.parse(error_message);
    if (!error_message.empty() || root == nullptr) {
        return false;
    }
    int next_pos = 1;
    assign_positions(root, next_pos, pos_to_symbol);
    attrs = compute_attrs(root, follow);
    return true;
}

}  // namespace

bool compile_thompson(const std::string& regex, Automaton& out, std::string& error_message) {
    error_message.clear();
    out = Automaton();

    AstParser parser(regex);
    RegexNode* root = parser.parse(error_message);
    if (!error_message.empty() || root == nullptr) {
        out = Automaton();
        return false;
    }

    ThompsonBuilder builder(out);
    const Frag f = builder.build(root);
    out.start_state = f.start;
    out.final_states.insert(f.end);
    return true;
}

bool compile_glushkov(const std::string& regex, Automaton& out, std::string& error_message) {
    error_message.clear();
    out = Automaton();

    std::map<int, char> pos_to_symbol;
    std::map<int, std::set<int>> follow;
    RegexAttrs attrs;
    if (!parse_ast_and_attrs(regex, error_message, pos_to_symbol, follow, attrs)) {
        out = Automaton();
        return false;
    }
    out.start_state = 0;
    out.states.insert(0);

    for (const auto& [pos, symbol] : pos_to_symbol) {
        out.states.insert(pos);
        out.alphabet.insert(symbol);
    }

    if (attrs.nullable) {
        out.final_states.insert(0);
    }
    out.final_states.insert(attrs.last.begin(), attrs.last.end());

    for (int p : attrs.first) {
        auto it = pos_to_symbol.find(p);
        if (it != pos_to_symbol.end()) {
            out.add_transition(0, it->second, p);
        }
    }

    for (const auto& [from_pos, to_set] : follow) {
        for (int to_pos : to_set) {
            auto it = pos_to_symbol.find(to_pos);
            if (it != pos_to_symbol.end()) {
                out.add_transition(from_pos, it->second, to_pos);
            }
        }
    }

    return true;
}

bool compile_mcnaughton_yamada(const std::string& regex, Automaton& out, std::string& error_message) {
    error_message.clear();
    out = Automaton();

    static constexpr char END_MARKER = '\x1D';
    const std::string augmented = "(" + regex + ")" + END_MARKER;

    std::map<int, char> pos_to_symbol;
    std::map<int, std::set<int>> follow;
    RegexAttrs attrs;
    if (!parse_ast_and_attrs(augmented, error_message, pos_to_symbol, follow, attrs)) {
        out = Automaton();
        return false;
    }
    int marker_pos = -1;
    std::set<char> alphabet;
    for (const auto& [pos, symbol] : pos_to_symbol) {
        if (symbol == END_MARKER) {
            marker_pos = pos;
        } else {
            alphabet.insert(symbol);
        }
    }
    if (marker_pos == -1) {
        error_message = "Внутренняя ошибка: не найден маркер конца в алгоритме МакНотона-Ямады.";
        out = Automaton();
        return false;
    }

    std::map<std::set<int>, int> set_to_state;
    std::queue<std::set<int>> q;
    int next_state = 0;

    const std::set<int> start_set = attrs.first;
    set_to_state[start_set] = next_state++;
    q.push(start_set);

    out.start_state = 0;
    out.states.insert(0);
    out.alphabet = alphabet;
    if (start_set.find(marker_pos) != start_set.end()) {
        out.final_states.insert(0);
    }

    while (!q.empty()) {
        const std::set<int> current_set = q.front();
        q.pop();
        const int from_state = set_to_state[current_set];

        for (char a : alphabet) {
            std::set<int> next_set;
            for (int p : current_set) {
                auto pit = pos_to_symbol.find(p);
                if (pit == pos_to_symbol.end() || pit->second != a) {
                    continue;
                }
                auto fit = follow.find(p);
                if (fit != follow.end()) {
                    next_set.insert(fit->second.begin(), fit->second.end());
                }
            }

            if (next_set.empty()) {
                continue;
            }

            int to_state = -1;
            auto it = set_to_state.find(next_set);
            if (it == set_to_state.end()) {
                to_state = next_state++;
                set_to_state[next_set] = to_state;
                q.push(next_set);
                out.states.insert(to_state);
                if (next_set.find(marker_pos) != next_set.end()) {
                    out.final_states.insert(to_state);
                }
            } else {
                to_state = it->second;
            }

            out.add_transition(from_state, a, to_state);
        }
    }

    return true;
}

}  // namespace RegexCompiler
