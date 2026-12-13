#include "pluginxx/ui/expr.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace pluginxx {
namespace ui {

namespace {

char32_t readHex4(std::string_view text, std::size_t& pos) {
    char32_t value = 0;
    for (int i = 0; i < 4 && pos < text.size(); ++i) {
        const char c = text[pos];
        char32_t digit = 0;
        if (c >= '0' && c <= '9') {
            digit = static_cast<char32_t>(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            digit = static_cast<char32_t>(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            digit = static_cast<char32_t>(c - 'A' + 10);
        } else {
            break;
        }
        value = value * 16 + digit;
        ++pos;
    }
    return value;
}

void appendUtf8(std::string& out, char32_t code) {
    if (code <= 0x7F) {
        out.push_back(static_cast<char>(code));
    } else if (code <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (code >> 6)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else if (code <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (code >> 12)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (code >> 18)));
        out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    }
}

/// 数字转文本（整数不带小数点）
std::string numberText(double value) {
    if (std::isfinite(value) && value == std::floor(value) && std::fabs(value) < 1e15) {
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%.0f", value);
        return buffer;
    }
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.6g", value);
    return buffer;
}

} // namespace

ExprValue ExprValue::null() {
    return ExprValue{};
}

ExprValue ExprValue::ofBool(const bool value) {
    ExprValue out;
    out.kind_ = Kind::Bool;
    out.bool_ = value;
    return out;
}

ExprValue ExprValue::ofNumber(const double value) {
    ExprValue out;
    out.kind_   = Kind::Number;
    out.number_ = value;
    return out;
}

ExprValue ExprValue::ofString(std::string value) {
    ExprValue out;
    out.kind_   = Kind::String;
    out.string_ = std::move(value);
    return out;
}

ExprValue ExprValue::ofArray(std::vector<ExprValue> items) {
    ExprValue out;
    out.kind_  = Kind::Array;
    out.items_ = std::move(items);
    return out;
}

ExprValue ExprValue::ofObject(std::vector<std::pair<std::string, ExprValue>> members) {
    ExprValue out;
    out.kind_    = Kind::Object;
    out.members_ = std::move(members);
    return out;
}

ExprValue ExprValue::fromJson(const utilxx_base::Json& json) {
    if (json.is_boolean()) {
        return ofBool(json.get<bool>());
    }
    if (json.is_number()) {
        return ofNumber(json.get<double>());
    }
    if (json.is_string()) {
        return ofString(json.get<std::string>());
    }
    if (json.is_array()) {
        std::vector<ExprValue> items;
        items.reserve(json.size());
        for (const auto& item : json) {
            items.push_back(fromJson(item));
        }
        return ofArray(std::move(items));
    }
    if (json.is_object()) {
        std::vector<std::pair<std::string, ExprValue>> members;
        for (auto it = json.begin(); it != json.end(); ++it) {
            members.emplace_back(it.key(), fromJson(it.value()));
        }
        return ofObject(std::move(members));
    }
    return null();
}

utilxx_base::Json ExprValue::toJson() const {
    switch (kind_) {
        case Kind::Null:
            return utilxx_base::Json();
        case Kind::Bool:
            return utilxx_base::Json(bool_);
        case Kind::Number:
            return utilxx_base::Json(number_);
        case Kind::String:
            return utilxx_base::Json(string_);
        case Kind::Array: {
            utilxx_base::Json out = utilxx_base::Json::array();
            for (const auto& item : items_) {
                out.push_back(item.toJson());
            }
            return out;
        }
        case Kind::Object: {
            utilxx_base::Json out = utilxx_base::Json::object();
            for (const auto& [key, value] : members_) {
                out[key] = value.toJson();
            }
            return out;
        }
    }
    return utilxx_base::Json();
}

bool ExprValue::truthy() const noexcept {
    switch (kind_) {
        case Kind::Null:
            return false;
        case Kind::Bool:
            return bool_;
        case Kind::Number:
            return number_ != 0.0;
        case Kind::String:
            return !string_.empty();
        case Kind::Array:
            return !items_.empty();
        case Kind::Object:
            return !members_.empty();
    }
    return false;
}

const ExprValue& ExprValue::at(const std::string_view key) const {
    static const ExprValue kNull{};
    if (kind_ != Kind::Object) {
        return kNull;
    }
    for (const auto& member : members_) {
        if (member.first == key) {
            return member.second;
        }
    }
    return kNull;
}

const ExprValue& ExprValue::atIndex(const std::size_t index) const {
    static const ExprValue kNull{};
    if (kind_ != Kind::Array || index >= items_.size()) {
        return kNull;
    }
    return items_[index];
}

const ExprValue& ExprValue::firstOrNull(const std::vector<ExprValue>& items) {
    static const ExprValue kNull{};
    return items.empty() ? kNull : items.front();
}

/* ==================== 语法树 ==================== */

struct Node {
    enum class Kind {
        Literal,
        Var,
        Field,
        Index,
        Unary,
        Binary,
        Call,
    };

    Kind                                     kind = Kind::Literal;
    ExprValue                                literal;
    std::string                              name; ///< Var 名 / 运算符 / 函数名
    std::vector<std::unique_ptr<Node>>       args;
};

struct Expr::Impl {
    std::unique_ptr<Node>    root;
    std::size_t              nodes = 0;
    bool                     valid = false;
    std::vector<std::string> roots;
};

namespace {

/* ---------- 词法 ---------- */

enum class Tok : unsigned char {
    End,
    Number,
    String,
    Name,
    Punct,
};

struct Token {
    Tok         kind = Tok::End;
    std::string text;   ///< Name / Punct 原文
    double      number = 0.0;
    std::string string; ///< 已解转义
    std::size_t pos = 0; ///< 起始下标（报错用）
};

class Lexer {
public:
    explicit Lexer(const std::string_view text) : text_(text) {}

    bool next(Token& out, std::string& error) {
        skipSpace();
        out.pos = pos_;
        if (pos_ >= text_.size()) {
            out.kind = Tok::End;
            return true;
        }
        const char c = text_[pos_];
        if ((c >= '0' && c <= '9') || (c == '.' && pos_ + 1 < text_.size()
                                       && text_[pos_ + 1] >= '0' && text_[pos_ + 1] <= '9')) {
            return readNumber(out, error);
        }
        if (c == '"' || c == '\'') {
            return readString(out, error);
        }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') {
            const std::size_t begin = pos_;
            while (pos_ < text_.size()) {
                const char ch = text_[pos_];
                if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9')
                    || ch == '_') {
                    ++pos_;
                } else {
                    break;
                }
            }
            out.kind = Tok::Name;
            out.text = std::string{text_.substr(begin, pos_ - begin)};
            return true;
        }
        // 双字符运算符优先
        if (pos_ + 1 < text_.size()) {
            const std::string_view two = text_.substr(pos_, 2);
            if (two == "&&" || two == "||" || two == "==" || two == "!=" || two == "<="
                || two == ">=") {
                out.kind = Tok::Punct;
                out.text = std::string{two};
                pos_ += 2;
                return true;
            }
        }
        static constexpr std::string_view kSingle = "()[].,!<>+-*/%";
        if (kSingle.find(c) != std::string_view::npos) {
            out.kind = Tok::Punct;
            out.text = std::string(1, c);
            ++pos_;
            return true;
        }
        error = std::string{"表达式里有不认识的字符 '"} + c + "'";
        return false;
    }

private:
    void skipSpace() {
        while (pos_ < text_.size()) {
            const char c = text_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    bool readNumber(Token& out, std::string& error) {
        const std::size_t begin = pos_;
        bool              seenDot = false;
        while (pos_ < text_.size()) {
            const char c = text_[pos_];
            if (c >= '0' && c <= '9') {
                ++pos_;
            } else if (c == '.' && !seenDot) {
                seenDot = true;
                ++pos_;
            } else if ((c == 'e' || c == 'E') && pos_ + 1 < text_.size()) {
                ++pos_;
                if (text_[pos_] == '+' || text_[pos_] == '-') {
                    ++pos_;
                }
            } else {
                break;
            }
        }
        const std::string text{text_.substr(begin, pos_ - begin)};
        char*             end = nullptr;
        const double      value = std::strtod(text.c_str(), &end);
        if (end == nullptr || *end != '\0') {
            error = "表达式里的数字不合法: " + text;
            return false;
        }
        out.kind   = Tok::Number;
        out.number = value;
        return true;
    }

    bool readString(Token& out, std::string& error) {
        const char quote = text_[pos_++];
        std::string value;
        while (pos_ < text_.size()) {
            const char c = text_[pos_++];
            if (c == quote) {
                out.kind   = Tok::String;
                out.string = std::move(value);
                return true;
            }
            if (c != '\\') {
                value.push_back(c);
                continue;
            }
            if (pos_ >= text_.size()) {
                break;
            }
            const char esc = text_[pos_++];
            switch (esc) {
                case 'n':
                    value.push_back('\n');
                    break;
                case 't':
                    value.push_back('\t');
                    break;
                case 'r':
                    value.push_back('\r');
                    break;
                case '\\':
                    value.push_back('\\');
                    break;
                case '"':
                    value.push_back('"');
                    break;
                case '\'':
                    value.push_back('\'');
                    break;
                case 'u': {
                    const char32_t code = readHex4(text_, pos_);
                    appendUtf8(value, code);
                    break;
                }
                default:
                    value.push_back(esc);
                    break;
            }
        }
        error = "表达式里的字符串没有结束引号";
        return false;
    }

    std::string_view text_;
    std::size_t      pos_ = 0;
};

/* ---------- 语法 ---------- */

class Parser {
public:
    Parser(const std::string_view text, Expr::Impl& impl) : lexer_(text), impl_(impl) {}

    std::unique_ptr<Node> parse(std::string& error) {
        if (!advance(error)) {
            return nullptr;
        }
        auto root = parseOr(error);
        if (root == nullptr) {
            return nullptr;
        }
        if (token_.kind != Tok::End) {
            error = "表达式在 '" + token_.text + "' 处多余";
            return nullptr;
        }
        return root;
    }

private:
    bool advance(std::string& error) {
        if (!lexer_.next(token_, error)) {
            return false;
        }
        return true;
    }

    std::unique_ptr<Node> make(const Node::Kind kind, std::string name = {}) {
        if (impl_.nodes >= kExprMaxNodes) {
            return nullptr;
        }
        ++impl_.nodes;
        auto node  = std::make_unique<Node>();
        node->kind = kind;
        node->name = std::move(name);
        return node;
    }

    std::unique_ptr<Node> parseOr(std::string& error) {
        auto left = parseAnd(error);
        while (left != nullptr && token_.kind == Tok::Punct && token_.text == "||") {
            if (!advance(error)) {
                return nullptr;
            }
            auto right = parseAnd(error);
            if (right == nullptr) {
                return nullptr;
            }
            auto node = make(Node::Kind::Binary, "||");
            if (node == nullptr) {
                error = "表达式太长";
                return nullptr;
            }
            node->args.push_back(std::move(left));
            node->args.push_back(std::move(right));
            left = std::move(node);
        }
        return left;
    }

    std::unique_ptr<Node> parseAnd(std::string& error) {
        auto left = parseEquality(error);
        while (left != nullptr && token_.kind == Tok::Punct && token_.text == "&&") {
            if (!advance(error)) {
                return nullptr;
            }
            auto right = parseEquality(error);
            if (right == nullptr) {
                return nullptr;
            }
            auto node = make(Node::Kind::Binary, "&&");
            if (node == nullptr) {
                error = "表达式太长";
                return nullptr;
            }
            node->args.push_back(std::move(left));
            node->args.push_back(std::move(right));
            left = std::move(node);
        }
        return left;
    }

    std::unique_ptr<Node> parseEquality(std::string& error) {
        auto left = parseRelational(error);
        while (left != nullptr && token_.kind == Tok::Punct
               && (token_.text == "==" || token_.text == "!=")) {
            const std::string op = token_.text;
            if (!advance(error)) {
                return nullptr;
            }
            auto right = parseRelational(error);
            if (right == nullptr) {
                return nullptr;
            }
            auto node = make(Node::Kind::Binary, op);
            if (node == nullptr) {
                error = "表达式太长";
                return nullptr;
            }
            node->args.push_back(std::move(left));
            node->args.push_back(std::move(right));
            left = std::move(node);
        }
        return left;
    }

    std::unique_ptr<Node> parseRelational(std::string& error) {
        auto left = parseAdditive(error);
        while (left != nullptr && token_.kind == Tok::Punct
               && (token_.text == "<" || token_.text == "<=" || token_.text == ">"
                   || token_.text == ">=")) {
            const std::string op = token_.text;
            if (!advance(error)) {
                return nullptr;
            }
            auto right = parseAdditive(error);
            if (right == nullptr) {
                return nullptr;
            }
            auto node = make(Node::Kind::Binary, op);
            if (node == nullptr) {
                error = "表达式太长";
                return nullptr;
            }
            node->args.push_back(std::move(left));
            node->args.push_back(std::move(right));
            left = std::move(node);
        }
        return left;
    }

    std::unique_ptr<Node> parseAdditive(std::string& error) {
        auto left = parseMultiplicative(error);
        while (left != nullptr && token_.kind == Tok::Punct
               && (token_.text == "+" || token_.text == "-")) {
            const std::string op = token_.text;
            if (!advance(error)) {
                return nullptr;
            }
            auto right = parseMultiplicative(error);
            if (right == nullptr) {
                return nullptr;
            }
            auto node = make(Node::Kind::Binary, op);
            if (node == nullptr) {
                error = "表达式太长";
                return nullptr;
            }
            node->args.push_back(std::move(left));
            node->args.push_back(std::move(right));
            left = std::move(node);
        }
        return left;
    }

    std::unique_ptr<Node> parseMultiplicative(std::string& error) {
        auto left = parseUnary(error);
        while (left != nullptr && token_.kind == Tok::Punct
               && (token_.text == "*" || token_.text == "/" || token_.text == "%")) {
            const std::string op = token_.text;
            if (!advance(error)) {
                return nullptr;
            }
            auto right = parseUnary(error);
            if (right == nullptr) {
                return nullptr;
            }
            auto node = make(Node::Kind::Binary, op);
            if (node == nullptr) {
                error = "表达式太长";
                return nullptr;
            }
            node->args.push_back(std::move(left));
            node->args.push_back(std::move(right));
            left = std::move(node);
        }
        return left;
    }

    std::unique_ptr<Node> parseUnary(std::string& error) {
        if (token_.kind == Tok::Punct && (token_.text == "!" || token_.text == "-")) {
            const std::string op = token_.text;
            if (!advance(error)) {
                return nullptr;
            }
            auto operand = parseUnary(error);
            if (operand == nullptr) {
                return nullptr;
            }
            auto node = make(Node::Kind::Unary, op);
            if (node == nullptr) {
                error = "表达式太长";
                return nullptr;
            }
            node->args.push_back(std::move(operand));
            return node;
        }
        return parsePostfix(error);
    }

    std::unique_ptr<Node> parsePostfix(std::string& error) {
        auto value = parsePrimary(error);
        while (value != nullptr) {
            if (token_.kind == Tok::Punct && token_.text == ".") {
                if (!advance(error)) {
                    return nullptr;
                }
                if (token_.kind != Tok::Name) {
                    error = "表达式的 '.' 后面要跟字段名";
                    return nullptr;
                }
                auto node = make(Node::Kind::Field, token_.text);
                if (node == nullptr) {
                    error = "表达式太长";
                    return nullptr;
                }
                node->args.push_back(std::move(value));
                value = std::move(node);
                if (!advance(error)) {
                    return nullptr;
                }
                continue;
            }
            if (token_.kind == Tok::Punct && token_.text == "[") {
                if (!advance(error)) {
                    return nullptr;
                }
                auto index = parseOr(error);
                if (index == nullptr) {
                    return nullptr;
                }
                if (token_.kind != Tok::Punct || token_.text != "]") {
                    error = "表达式少了 ']'";
                    return nullptr;
                }
                auto node = make(Node::Kind::Index);
                if (node == nullptr) {
                    error = "表达式太长";
                    return nullptr;
                }
                node->args.push_back(std::move(value));
                node->args.push_back(std::move(index));
                value = std::move(node);
                if (!advance(error)) {
                    return nullptr;
                }
                continue;
            }
            break;
        }
        return value;
    }

    std::unique_ptr<Node> parsePrimary(std::string& error) {
        if (token_.kind == Tok::Number) {
            auto node    = make(Node::Kind::Literal);
            if (node == nullptr) {
                error = "表达式太长";
                return nullptr;
            }
            node->literal = ExprValue::ofNumber(token_.number);
            if (!advance(error)) {
                return nullptr;
            }
            return node;
        }
        if (token_.kind == Tok::String) {
            auto node    = make(Node::Kind::Literal);
            if (node == nullptr) {
                error = "表达式太长";
                return nullptr;
            }
            node->literal = ExprValue::ofString(token_.string);
            if (!advance(error)) {
                return nullptr;
            }
            return node;
        }
        if (token_.kind == Tok::Name) {
            const std::string name = token_.text;
            if (!advance(error)) {
                return nullptr;
            }
            if (token_.kind == Tok::Punct && token_.text == "(") {
                auto call = make(Node::Kind::Call, name);
                if (call == nullptr) {
                    error = "表达式太长";
                    return nullptr;
                }
                if (!advance(error)) { // 吃掉 '('
                    return nullptr;
                }
                if (token_.kind == Tok::Punct && token_.text == ")") {
                    if (!advance(error)) {
                        return nullptr;
                    }
                    return call;
                }
                for (;;) {
                    auto arg = parseOr(error);
                    if (arg == nullptr) {
                        return nullptr;
                    }
                    call->args.push_back(std::move(arg));
                    if (token_.kind == Tok::Punct && token_.text == ",") {
                        if (!advance(error)) {
                            return nullptr;
                        }
                        continue;
                    }
                    if (token_.kind == Tok::Punct && token_.text == ")") {
                        if (!advance(error)) {
                            return nullptr;
                        }
                        break;
                    }
                    error = "表达式的函数参数少了 ')'";
                    return nullptr;
                }
                return call;
            }
            if (name == "true" || name == "false" || name == "null") {
                auto node = make(Node::Kind::Literal);
                if (node == nullptr) {
                    error = "表达式太长";
                    return nullptr;
                }
                node->literal = name == "true"    ? ExprValue::ofBool(true)
                                : name == "false" ? ExprValue::ofBool(false)
                                                  : ExprValue::null();
                return node;
            }
            auto node = make(Node::Kind::Var, name);
            if (node == nullptr) {
                error = "表达式太长";
                return nullptr;
            }
            return node;
        }
        if (token_.kind == Tok::Punct && token_.text == "(") {
            if (!advance(error)) {
                return nullptr;
            }
            auto inner = parseOr(error);
            if (inner == nullptr) {
                return nullptr;
            }
            if (token_.kind != Tok::Punct || token_.text != ")") {
                error = "表达式少了 ')'";
                return nullptr;
            }
            if (!advance(error)) {
                return nullptr;
            }
            return inner;
        }
        error = "表达式缺少数值或名字";
        return nullptr;
    }

    Lexer       lexer_;
    Expr::Impl& impl_;
    Token       token_;
};

/* ---------- 求值 ---------- */

class Evaluator {
public:
    explicit Evaluator(const std::vector<std::pair<std::string, ExprValue>>& vars) : vars_(vars) {}

    ExprValue eval(const Node& node) {
        if (++visited_ > kEvalMaxVisits) {
            return ExprValue::null();
        }
        switch (node.kind) {
            case Node::Kind::Literal:
                return node.literal;
            case Node::Kind::Var:
                return var(node.name);
            case Node::Kind::Field:
                return eval(*node.args[0]).at(node.name);
            case Node::Kind::Index: {
                const ExprValue base  = eval(*node.args[0]);
                const ExprValue index = eval(*node.args[1]);
                if (base.kind() == ExprValue::Kind::Array) {
                    if (index.kind() == ExprValue::Kind::Number) {
                        const double raw = index.asNumber();
                        if (raw < 0) {
                            return ExprValue::null();
                        }
                        return base.atIndex(static_cast<std::size_t>(raw));
                    }
                    if (index.kind() == ExprValue::Kind::String) {
                        return base.at(index.asString());
                    }
                    return ExprValue::null();
                }
                if (index.kind() == ExprValue::Kind::String) {
                    return base.at(index.asString());
                }
                return ExprValue::null();
            }
            case Node::Kind::Unary:
                return unary(node);
            case Node::Kind::Binary:
                return binary(node);
            case Node::Kind::Call:
                return call(node);
        }
        return ExprValue::null();
    }

private:
    static constexpr int kEvalMaxVisits = 100000;

    ExprValue var(const std::string& name) const {
        for (const auto& entry : vars_) {
            if (entry.first == name) {
                return entry.second;
            }
        }
        return ExprValue::null();
    }

    ExprValue unary(const Node& node) {
        const ExprValue value = eval(*node.args[0]);
        if (node.name == "!") {
            return ExprValue::ofBool(!value.truthy());
        }
        if (node.name == "-") {
            return ExprValue::ofNumber(-value.asNumber());
        }
        return ExprValue::null();
    }

    static bool equals(const ExprValue& a, const ExprValue& b) {
        if (a.isNull() || b.isNull()) {
            return a.isNull() && b.isNull();
        }
        if (a.kind() == ExprValue::Kind::Number && b.kind() == ExprValue::Kind::Number) {
            return a.asNumber() == b.asNumber();
        }
        if (a.kind() == ExprValue::Kind::Bool && b.kind() == ExprValue::Kind::Bool) {
            return a.asBool() == b.asBool();
        }
        if (a.kind() == ExprValue::Kind::String && b.kind() == ExprValue::Kind::String) {
            return a.asString() == b.asString();
        }
        return false;
    }

    ExprValue binary(const Node& node) {
        const std::string& op = node.name;
        if (op == "&&") {
            const ExprValue left = eval(*node.args[0]);
            if (!left.truthy()) {
                return ExprValue::ofBool(false);
            }
            return ExprValue::ofBool(eval(*node.args[1]).truthy());
        }
        if (op == "||") {
            const ExprValue left = eval(*node.args[0]);
            if (left.truthy()) {
                return ExprValue::ofBool(true);
            }
            return ExprValue::ofBool(eval(*node.args[1]).truthy());
        }
        const ExprValue left  = eval(*node.args[0]);
        const ExprValue right = eval(*node.args[1]);
        if (op == "==") {
            return ExprValue::ofBool(equals(left, right));
        }
        if (op == "!=") {
            return ExprValue::ofBool(!equals(left, right));
        }
        if (op == "<" || op == "<=" || op == ">" || op == ">=") {
            double a = 0.0;
            double b = 0.0;
            if (left.kind() == ExprValue::Kind::Number && right.kind() == ExprValue::Kind::Number) {
                a = left.asNumber();
                b = right.asNumber();
            } else if (left.kind() == ExprValue::Kind::String
                       && right.kind() == ExprValue::Kind::String) {
                const int cmp = left.asString().compare(right.asString());
                a             = static_cast<double>(cmp);
                b             = 0.0;
            } else {
                return ExprValue::ofBool(false);
            }
            if (op == "<") {
                return ExprValue::ofBool(a < b);
            }
            if (op == "<=") {
                return ExprValue::ofBool(a <= b);
            }
            if (op == ">") {
                return ExprValue::ofBool(a > b);
            }
            return ExprValue::ofBool(a >= b);
        }
        if (op == "+") {
            if (left.kind() == ExprValue::Kind::String || right.kind() == ExprValue::Kind::String) {
                return ExprValue::ofString(textOf(left) + textOf(right));
            }
            return ExprValue::ofNumber(left.asNumber() + right.asNumber());
        }
        if (op == "-") {
            return ExprValue::ofNumber(left.asNumber() - right.asNumber());
        }
        if (op == "*") {
            return ExprValue::ofNumber(left.asNumber() * right.asNumber());
        }
        if (op == "/") {
            const double divisor = right.asNumber();
            if (divisor == 0.0) {
                return ExprValue::null();
            }
            return ExprValue::ofNumber(left.asNumber() / divisor);
        }
        if (op == "%") {
            const double divisor = right.asNumber();
            if (divisor == 0.0) {
                return ExprValue::null();
            }
            return ExprValue::ofNumber(std::fmod(left.asNumber(), divisor));
        }
        return ExprValue::null();
    }

    static std::string textOf(const ExprValue& value) {
        switch (value.kind()) {
            case ExprValue::Kind::String:
                return value.asString();
            case ExprValue::Kind::Number:
                return numberText(value.asNumber());
            case ExprValue::Kind::Bool:
                return value.asBool() ? "true" : "false";
            case ExprValue::Kind::Null:
                return {};
            default:
                return {};
        }
    }

    ExprValue call(const Node& node) {
        const std::string& name = node.name;
        if (name == "len") {
            if (node.args.size() != 1) {
                return ExprValue::null();
            }
            const ExprValue value = eval(*node.args[0]);
            switch (value.kind()) {
                case ExprValue::Kind::String:
                    return ExprValue::ofNumber(static_cast<double>(value.asString().size()));
                case ExprValue::Kind::Array:
                    return ExprValue::ofNumber(static_cast<double>(value.items().size()));
                case ExprValue::Kind::Object:
                    return ExprValue::ofNumber(static_cast<double>(value.members().size()));
                default:
                    return ExprValue::ofNumber(0.0);
            }
        }
        if (name == "lookup") {
            if (node.args.size() != 3) {
                return ExprValue::null();
            }
            const ExprValue list = eval(*node.args[0]);
            const ExprValue key  = eval(*node.args[1]);
            const ExprValue want = eval(*node.args[2]);
            if (list.kind() != ExprValue::Kind::Array
                || key.kind() != ExprValue::Kind::String) {
                return ExprValue::null();
            }
            for (const auto& item : list.items()) {
                if (equals(item.at(key.asString()), want)) {
                    return item;
                }
            }
            return ExprValue::null();
        }
        if (name == "coalesce") {
            for (const auto& arg : node.args) {
                ExprValue value = eval(*arg);
                if (!value.isNull()) {
                    return value;
                }
            }
            return ExprValue::null();
        }
        if (name == "str") {
            if (node.args.size() != 1) {
                return ExprValue::null();
            }
            return ExprValue::ofString(textOf(eval(*node.args[0])));
        }
        if (name == "num") {
            if (node.args.size() != 1) {
                return ExprValue::ofNumber(0.0);
            }
            const ExprValue value = eval(*node.args[0]);
            if (value.kind() == ExprValue::Kind::Number) {
                return value;
            }
            if (value.kind() == ExprValue::Kind::String) {
                char*        end = nullptr;
                const double n   = std::strtod(value.asString().c_str(), &end);
                return ExprValue::ofNumber((end != nullptr && *end == '\0') ? n : 0.0);
            }
            if (value.kind() == ExprValue::Kind::Bool) {
                return ExprValue::ofNumber(value.asBool() ? 1.0 : 0.0);
            }
            return ExprValue::ofNumber(0.0);
        }
        if (name == "contains") {
            if (node.args.size() != 2) {
                return ExprValue::ofBool(false);
            }
            const ExprValue text = eval(*node.args[0]);
            const ExprValue sub  = eval(*node.args[1]);
            if (text.kind() != ExprValue::Kind::String) {
                return ExprValue::ofBool(false);
            }
            return ExprValue::ofBool(text.asString().find(textOf(sub)) != std::string::npos);
        }
        if (name == "has") {
            if (node.args.size() != 2) {
                return ExprValue::ofBool(false);
            }
            const ExprValue object = eval(*node.args[0]);
            const ExprValue key    = eval(*node.args[1]);
            if (object.kind() != ExprValue::Kind::Object
                || key.kind() != ExprValue::Kind::String) {
                return ExprValue::ofBool(false);
            }
            return ExprValue::ofBool(!object.at(key.asString()).isNull());
        }
        return ExprValue::null();
    }

    const std::vector<std::pair<std::string, ExprValue>>& vars_;
    int                                                   visited_ = 0;
};

void collectRoots(const Node& node, std::vector<std::string>& out) {
    if (node.kind == Node::Kind::Var) {
        out.push_back(node.name);
    }
    for (const auto& child : node.args) {
        if (child != nullptr) {
            collectRoots(*child, out);
        }
    }
}

} // namespace

/* ==================== Expr ==================== */

Expr::Expr() = default;
Expr::~Expr() = default;
Expr::Expr(const Expr&) = default;
Expr& Expr::operator=(const Expr&) = default;
Expr::Expr(Expr&&) noexcept = default;
Expr& Expr::operator=(Expr&&) noexcept = default;

Expr Expr::parse(const std::string_view text, std::string& error) {
    Expr      out;
    auto      impl = std::make_shared<Impl>();
    Parser    parser(text, *impl);
    auto      root = parser.parse(error);
    if (root == nullptr) {
        Expr failed;
        auto bad  = std::make_shared<Impl>();
        bad->valid = false;
        failed.impl_ = std::move(bad);
        return failed;
    }
    impl->root  = std::move(root);
    impl->valid = true;
    std::vector<std::string> roots;
    collectRoots(*impl->root, roots);
    std::sort(roots.begin(), roots.end());
    roots.erase(std::unique(roots.begin(), roots.end()), roots.end());
    impl->roots = std::move(roots);
    out.impl_   = std::move(impl);
    return out;
}

bool Expr::valid() const noexcept {
    return impl_ != nullptr && impl_->valid;
}

ExprValue Expr::eval(const std::vector<std::pair<std::string, ExprValue>>& vars) const {
    if (impl_ == nullptr || impl_->root == nullptr) {
        return ExprValue::null();
    }
    Evaluator evaluator(vars);
    return evaluator.eval(*impl_->root);
}

std::vector<std::string> Expr::rootNames() const {
    if (impl_ == nullptr) {
        return {};
    }
    return impl_->roots;
}

} // namespace ui
} // namespace pluginxx
