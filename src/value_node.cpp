/// 每帧值的求值：19 个节点（与 musicxx 的 `value_runtime.dart` 同名同参数）
///
/// 每个节点的参数都按名字从 JSON 里读，参数缺省值写在对应的 `evalXxx` 里：
/// 与 Dart 侧一致，写错/缺字段只会退化，不影响同一份声明里的其它项
/// （解析阶段已经把未知 `kind`、缺必填参数这类错误挡掉了）。
#include "pluginxx/ui/value_node.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <string>

namespace pluginxx {
namespace ui {

namespace {

using utilxx_base::Json;

/// 缓动的时长下限 / 上限（毫秒）：`tween.durationMs` / `lfo.periodMs`
constexpr double kMinDurationMs = 16.0;
constexpr double kMaxDurationMs = 3600000.0;

std::string_view textOf(const Json& json, const std::string_view key) {
    if (!json.is_object() || !json.contains(std::string(key))) {
        return {};
    }
    const Json& value = json[std::string(key)];
    return value.is_string() ? value.get_string_view() : std::string_view{};
}

/// 数字参数：数字或数字字符串；取不到用 `fallback`
double numberParam(const Json& json, const std::string_view key, const double fallback) {
    if (!json.is_object() || !json.contains(std::string(key))) {
        return fallback;
    }
    const Json& value = json[std::string(key)];
    if (value.is_number()) {
        const double raw = value.get<double>();
        return std::isfinite(raw) ? raw : fallback;
    }
    if (value.is_string()) {
        const std::string text(value.get_string_view());
        char*             end = nullptr;
        const double      raw = std::strtod(text.c_str(), &end);
        if (end != text.c_str() && std::isfinite(raw)) {
            return raw;
        }
    }
    return fallback;
}

/// 毫秒参数：钳在 [下限, 上限]
double millisParam(const Json& json, const std::string_view key, const double fallback) {
    return std::clamp(numberParam(json, key, fallback), kMinDurationMs, kMaxDurationMs);
}

/// 毫秒参数（允许 0）：`delayMs` 这类"0 有意义"的字段
double millisOrZeroParam(const Json& json, const std::string_view key, const double fallback) {
    return std::clamp(numberParam(json, key, fallback), 0.0, kMaxDurationMs);
}

/// 字面量 → 值（数字 / 布尔 / 数字数组 / 颜色串 / 数字串 / 文本 / `{"percent": n}`）
bool literalOf(const Json& raw, Value& out) {
    if (raw.is_number()) {
        out = Value::number(raw.get<double>());
        return true;
    }
    if (raw.is_boolean()) {
        out = Value::number(raw.get<bool>() ? 1.0 : 0.0);
        return true;
    }
    if (raw.is_string()) {
        const std::string text(raw.get_string_view());
        // 颜色：`#rrggbb` / `#aarrggbb`（8 位时 alpha 在前，与 Dart 一致）
        std::string hex = text;
        if (!hex.empty() && hex.front() == '#') {
            hex.erase(hex.begin());
        }
        if ((hex.size() == 6 || hex.size() == 8) &&
            std::all_of(hex.begin(), hex.end(), [](const char c) {
                return std::isxdigit(static_cast<unsigned char>(c)) != 0;
            })) {
            const unsigned long value = std::strtoul(hex.c_str(), nullptr, 16);
            const auto          rgba  = (hex.size() == 6) ? (value | 0xFF000000UL) : value;
            out = Value::vec4(static_cast<double>((rgba >> 16) & 0xFFU) / 255.0,
                              static_cast<double>((rgba >> 8) & 0xFFU) / 255.0,
                              static_cast<double>(rgba & 0xFFU) / 255.0,
                              static_cast<double>((rgba >> 24) & 0xFFU) / 255.0);
            return true;
        }
        // 数字字符串按数字处理，其余按文本
        std::string trimmed = text;
        while (!trimmed.empty() && std::isspace(static_cast<unsigned char>(trimmed.front()))) {
            trimmed.erase(trimmed.begin());
        }
        while (!trimmed.empty() && std::isspace(static_cast<unsigned char>(trimmed.back()))) {
            trimmed.pop_back();
        }
        if (!trimmed.empty()) {
            char*        end = nullptr;
            const double number = std::strtod(trimmed.c_str(), &end);
            if (end != nullptr && *end == '\0' && std::isfinite(number)) {
                out = Value::number(number);
                return true;
            }
        }
        out = Value::ofText(text);
        return true;
    }
    if (raw.is_array()) {
        std::array<double, 4> values{0.0, 0.0, 0.0, 0.0};
        std::size_t           index = 0;
        for (const Json& item : raw) {
            if (index >= values.size()) {
                break;
            }
            if (item.is_number()) {
                values[index] = item.get<double>();
            }
            ++index;
        }
        out = Value::vec4(values[0], values[1], values[2], values[3]);
        return true;
    }
    if (raw.is_object()) {
        // 无 `kind` 的字面量对象：只认 `{"percent": n}`
        if (raw.contains("percent") && raw["percent"].is_number()) {
            out = Value::number(raw["percent"].get<double>(), "percent");
            return true;
        }
        return false;
    }
    return false;
}

/// `from` / `to` / `min` / `max` 这类 4 分量参数
std::array<float, 4> vec4Param(const Json& json, const std::string_view key,
                               const std::array<float, 4>& fallback) {
    if (!json.is_object() || !json.contains(std::string(key))) {
        return fallback;
    }
    Value parsed;
    if (!literalOf(json[std::string(key)], parsed)) {
        return fallback;
    }
    return parsed.asVec4();
}

std::array<float, 4> zeros() {
    return {0.0F, 0.0F, 0.0F, 0.0F};
}

std::array<float, 4> ones() {
    return {1.0F, 1.0F, 1.0F, 1.0F};
}

std::array<float, 4> lerp4(const std::array<float, 4>& from, const std::array<float, 4>& to,
                           const double t) {
    return {
        static_cast<float>(from[0] + (to[0] - from[0]) * t),
        static_cast<float>(from[1] + (to[1] - from[1]) * t),
        static_cast<float>(from[2] + (to[2] - from[2]) * t),
        static_cast<float>(from[3] + (to[3] - from[3]) * t),
    };
}

/// 数字 → 文本：整数不带小数点，小数去掉尾随 0
std::string formatNumber(const double value) {
    if (!std::isfinite(value)) {
        return "0";
    }
    if (value == static_cast<double>(static_cast<long long>(value))) {
        return std::to_string(static_cast<long long>(value));
    }
    std::string text = std::to_string(value);
    while (!text.empty() && text.back() == '0') {
        text.pop_back();
    }
    if (!text.empty() && text.back() == '.') {
        text.pop_back();
    }
    return text;
}

/// 文本 → 数字（解析不出按 0）
double parseNumber(const std::string_view text) {
    std::string trimmed(text);
    while (!trimmed.empty() && std::isspace(static_cast<unsigned char>(trimmed.front()))) {
        trimmed.erase(trimmed.begin());
    }
    if (trimmed.empty()) {
        return 0.0;
    }
    char*        end = nullptr;
    const double value = std::strtod(trimmed.c_str(), &end);
    return (end != nullptr && end != trimmed.c_str() && std::isfinite(value)) ? value : 0.0;
}

bool isFlagText(const std::string_view text) {
    std::string lowered;
    lowered.reserve(text.size());
    for (const char c : text) {
        if (std::isspace(static_cast<unsigned char>(c)) != 0) {
            continue;
        }
        lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return !lowered.empty() && lowered != "0" && lowered != "false";
}

/// 文本里取一个子节点（`of` / `a` / `then` 这些键）
bool hasChild(const Json& node, const std::string_view key) {
    return node.is_object() && node.contains(std::string(key));
}

const Json& childOf(const Json& node, const std::string_view key) {
    return node[std::string(key)];
}

/// `of` 参数的子节点列表：数组按元素，单值当一项
std::vector<const Json*> childrenOf(const Json& node, const std::string_view key) {
    std::vector<const Json*> out;
    if (!hasChild(node, key)) {
        return out;
    }
    const Json& raw = childOf(node, key);
    if (raw.is_array()) {
        for (const Json& item : raw) {
            out.push_back(&item);
        }
    } else {
        out.push_back(&raw);
    }
    return out;
}

/// 节点上限统计（保留给后续的 `parseArgsTable` 批量校验用）
[[maybe_unused]] bool countNodes(const Json& node, int depth, int& count, std::string& error) {
    if (depth > kMaxDepth) {
        error = "表达式嵌套太深（上限 " + std::to_string(kMaxDepth) + " 层）";
        return false;
    }
    if (++count > kMaxNodes) {
        error = "表达式太大（上限 " + std::to_string(kMaxNodes) + " 个节点）";
        return false;
    }
    if (!node.is_object() || !node.contains("kind")) {
        return true; // 字面量
    }
    for (auto it = node.begin(); it != node.end(); ++it) {
        const Json& value = it.value();
        if (value.is_object() || value.is_array()) {
            const Json* items = &value;
            std::vector<const Json*> list;
            if (value.is_array()) {
                for (const Json& item : value) {
                    list.push_back(&item);
                }
            } else {
                list.push_back(items);
            }
            for (const Json* child : list) {
                if (child->is_object() && child->contains("kind")) {
                    if (!countNodes(*child, depth + 1, count, error)) {
                        return false;
                    }
                } else if (child->is_array() || child->is_object()) {
                    if (!countNodes(*child, depth + 1, count, error)) {
                        return false;
                    }
                }
            }
        }
    }
    return true;
}

} // namespace

// ===== Value =====

Value Value::number(const double value, std::string unit) {
    Value out;
    const auto v = static_cast<float>(value);
    out.vec      = {v, v, v, v};
    out.unit     = std::move(unit);
    return out;
}

Value Value::vec4(const double a, const double b, const double c, const double d) {
    Value out;
    out.vec = {static_cast<float>(a), static_cast<float>(b), static_cast<float>(c),
               static_cast<float>(d)};
    return out;
}

Value Value::ofText(std::string text, std::string unit) {
    Value out;
    out.isText = true;
    out.text   = std::move(text);
    out.unit   = std::move(unit);
    return out;
}

double Value::numberValue() const {
    return isText ? parseNumber(text) : static_cast<double>(vec[0]);
}

bool Value::flag() const {
    return isText ? isFlagText(text) : vec[0] != 0.0F;
}

std::string Value::asText() const {
    return isText ? text : formatNumber(static_cast<double>(vec[0]));
}

std::array<float, 4> Value::asVec4() const {
    if (!isText) {
        return vec;
    }
    const auto n = static_cast<float>(parseNumber(text));
    return {n, n, n, n};
}

bool Value::sameAs(const Value& other) const {
    if (isText && other.isText) {
        return text == other.text && unit == other.unit;
    }
    if (isText != other.isText) {
        return false;
    }
    return vec == other.vec && unit == other.unit;
}

// ===== 曲线表 =====

double easeApply(const std::string_view name, const double t) {
    const double x = std::clamp(t, 0.0, 1.0);
    if (name == "inQuad") {
        return x * x;
    }
    if (name == "outQuad") {
        return 1.0 - (1.0 - x) * (1.0 - x);
    }
    if (name == "inOutQuad") {
        return x < 0.5 ? 2.0 * x * x : 1.0 - 2.0 * (1.0 - x) * (1.0 - x);
    }
    if (name == "inCubic") {
        return x * x * x;
    }
    if (name == "outCubic") {
        const double m = 1.0 - x;
        return 1.0 - m * m * m;
    }
    if (name == "inOutCubic") {
        return x < 0.5 ? 4.0 * x * x * x : 1.0 - 4.0 * (1.0 - x) * (1.0 - x) * (1.0 - x);
    }
    if (name == "inSine") {
        return 1.0 - std::cos(x * 3.14159265358979323846 / 2.0);
    }
    if (name == "outSine") {
        return std::sin(x * 3.14159265358979323846 / 2.0);
    }
    if (name == "inOutSine") {
        return -(std::cos(3.14159265358979323846 * x) - 1.0) / 2.0;
    }
    if (name == "outBack") {
        constexpr double c1 = 1.70158;
        constexpr double c3 = c1 + 1.0;
        const double     m  = x - 1.0;
        return 1.0 + c3 * m * m * m + c1 * m * m;
    }
    if (name == "outElastic") {
        if (x <= 0.0) {
            return 0.0;
        }
        if (x >= 1.0) {
            return 1.0;
        }
        const double c4 = (2.0 * 3.14159265358979323846) / 3.0;
        return std::pow(2.0, -10.0 * x) * std::sin((x * 10.0 - 0.75) * c4) + 1.0;
    }
    return x; // linear 与不认识的名字
}

double lfoApply(const std::string_view shape, const double phase) {
    double t = phase - std::floor(phase);
    if (shape == "triangle") {
        return t < 0.5 ? t * 2.0 : 2.0 - t * 2.0;
    }
    if (shape == "saw") {
        return t;
    }
    if (shape == "square") {
        return t < 0.5 ? 0.0 : 1.0;
    }
    return 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979323846 * t);
}

bool isValueNodeKindName(const std::string_view kind) {
    static constexpr std::string_view kKinds[] = {
        "source",  "const",   "tween",  "lfo",     "smooth",  "add",      "mul",
        "min",     "max",     "mix",    "clamp",   "remap",   "format",   "concat",
        "cmp",     "logicAnd", "logicOr", "logicNot", "select",
    };
    for (const std::string_view name : kKinds) {
        if (name == kind) {
            return true;
        }
    }
    return false;
}

bool isPerFrameKindName(const std::string_view kind) {
    return kind == "tween" || kind == "lfo" || kind == "smooth";
}

// ===== 解析 =====

bool ValueProgram::parse(const Json& json, std::string* error) {
    valid_ = false;
    states_.clear();
    int         count = 0;
    std::string reason;
    if (!validate(json, 1, count, reason)) {
        if (error != nullptr) {
            *error = reason;
        }
        return false;
    }
    root_  = json;
    valid_ = true;
    return true;
}

bool ValueProgram::validate(const Json& node, const int depth, int& count,
                            std::string& error) const {
    if (depth > kMaxDepth) {
        error = "表达式嵌套太深（上限 " + std::to_string(kMaxDepth) + " 层）";
        return false;
    }
    if (++count > kMaxNodes) {
        error = "表达式太大（上限 " + std::to_string(kMaxNodes) + " 个节点）";
        return false;
    }
    if (!node.is_object() || !node.contains("kind")) {
        Value literal;
        if (!literalOf(node, literal)) {
            error = "值位置必须是字面量或带 kind 的节点";
            return false;
        }
        return true;
    }
    const std::string kind(textOf(node, "kind"));
    if (!isValueNodeKindName(kind)) {
        error = "未知的 kind `" + kind + "`";
        return false;
    }
    const auto hasValueChild = [&](const std::string_view key) {
        if (!hasChild(node, key)) {
            return false;
        }
        const Json& child = childOf(node, key);
        if (child.is_object() && child.contains("kind")) {
            return true; // 节点：下面的递归会继续校验
        }
        Value probe;
        return literalOf(child, probe);
    };
    if (kind == "source" && textOf(node, "name").empty()) {
        error = "source 缺少 name";
        return false;
    }
    if (kind == "const") {
        Value probe;
        if (!literalOf(childOf(node, "value"), probe)) {
            error = "const 缺少合法的 value";
            return false;
        }
    }
    if ((kind == "smooth" || kind == "clamp" || kind == "remap" || kind == "logicNot") &&
        !hasValueChild("of")) {
        error = kind + " 缺少子节点 of";
        return false;
    }
    if (kind == "format" && (!hasValueChild("value") || textOf(node, "text").empty())) {
        error = "format 需要 value 与 text（模板里用 {0} 占位）";
        return false;
    }
    if (kind == "mix" && (!hasValueChild("a") || !hasValueChild("b") || !hasChild(node, "t"))) {
        error = "mix 需要 a / b / t";
        return false;
    }
    if (kind == "cmp" && (!hasValueChild("a") || !hasValueChild("b"))) {
        error = "cmp 需要 a 与 b";
        return false;
    }
    if (kind == "select" &&
        (!hasValueChild("cond") || !hasValueChild("then") || !hasValueChild("else"))) {
        error = "select 需要 cond / then / else";
        return false;
    }
    if ((kind == "add" || kind == "mul" || kind == "min" || kind == "max" ||
         kind == "concat" || kind == "logicAnd" || kind == "logicOr") &&
        childrenOf(node, "of").empty()) {
        error = kind + " 需要至少一个子节点（of）";
        return false;
    }
    // 递归：所有看起来像节点的对象/数组都要过一遍
    for (auto it = node.begin(); it != node.end(); ++it) {
        const Json& value = it.value();
        const auto  key   = it.key();
        if (key == "value" || key == "of" || key == "a" || key == "b" || key == "t" ||
            key == "cond" || key == "then" || key == "else") {
            std::vector<const Json*> list;
            if (value.is_array()) {
                for (const Json& item : value) {
                    list.push_back(&item);
                }
            } else {
                list.push_back(&value);
            }
            for (const Json* child : list) {
                if (!validate(*child, depth + 1, count, error)) {
                    return false;
                }
            }
        }
    }
    return true;
}

// ===== 求值 =====

Value ValueProgram::evaluate(const ValueEvalContext& ctx) {
    if (!valid_) {
        return Value::number(0.0);
    }
    return eval(root_, {}, ctx);
}

void ValueProgram::reset() {
    states_.clear();
}

Value ValueProgram::eval(const Json& node, const std::string& path,
                         const ValueEvalContext& ctx) {
    if (!node.is_object() || !node.contains("kind")) {
        Value literal;
        if (literalOf(node, literal)) {
            return literal;
        }
        return Value::number(0.0);
    }
    const std::string kind(textOf(node, "kind"));
    const auto        sub  = [&](const std::string& name) { return path.empty() ? name : path + "." + name; };
    const auto        evalChild = [&](const std::string_view key) {
        if (!hasChild(node, key)) {
            return Value::number(0.0);
        }
        return eval(childOf(node, key), sub(std::string(key)), ctx);
    };

    if (kind == "const") {
        Value value;
        if (!literalOf(childOf(node, "value"), value)) {
            return Value::number(0.0);
        }
        const std::string unit(textOf(node, "unit"));
        if (!unit.empty()) {
            value.unit = unit;
        }
        if (ctx.night && hasChild(node, "night")) {
            Value night;
            if (literalOf(childOf(node, "night"), night)) {
                if (!unit.empty()) {
                    night.unit = unit;
                }
                return night;
            }
        }
        return value;
    }
    if (kind == "source") {
        const std::string name(textOf(node, "name"));
        const std::string scope = std::string(textOf(node, "scope"));
        const bool        convert = hasChild(node, "convert") && node["convert"].is_boolean() &&
                             node["convert"].get<bool>();
        // 局部通道（`scope: local`）还没有实现：只有全局来源
        if (scope != "local" && ctx.sources != nullptr) {
            if (const auto value = ctx.sources->resolveValue(name, convert)) {
                return *value;
            }
        }
        if (ctx.night && hasChild(node, "fallbackNight")) {
            Value night;
            if (literalOf(childOf(node, "fallbackNight"), night)) {
                return night;
            }
        }
        if (hasChild(node, "fallback")) {
            Value fallback;
            if (literalOf(childOf(node, "fallback"), fallback)) {
                return fallback;
            }
        }
        return Value::number(0.0);
    }
    if (kind == "smooth") {
        const std::array<float, 4> target = evalChild("of").asVec4();
        const double               both   = numberParam(node, "ms", -1.0);
        const double               attack = std::clamp(
            numberParam(node, "attackMs", both >= 0.0 ? both : 150.0), 1.0, 10000.0);
        const double release = std::clamp(
            numberParam(node, "releaseMs", both >= 0.0 ? both : 150.0), 1.0, 10000.0);
        SmoothState& state = states_[path];
        if (!state.has) {
            state.has = true;
            state.vec = target;
            return Value::vec4(target[0], target[1], target[2], target[3]);
        }
        const double dt = ctx.dtSec > 0 ? ctx.dtSec : 0.0;
        for (std::size_t i = 0; i < state.vec.size(); ++i) {
            const double to   = target[i];
            const double from = state.vec[i];
            if (to == from) {
                continue;
            }
            const double tauMs = to > from ? attack : release;
            const double k     = dt <= 0 ? 0.0 : 1.0 - std::exp(-dt * 1000.0 / tauMs);
            state.vec[i] = static_cast<float>(from + (to - from) * k);
        }
        return Value::vec4(state.vec[0], state.vec[1], state.vec[2], state.vec[3]);
    }
    if (kind == "tween") {
        const auto   from    = vec4Param(node, "from", zeros());
        const auto   to      = vec4Param(node, "to", ones());
        const double duration = millisParam(node, "durationMs", 1000.0) / 1000.0;
        const double delay    = millisOrZeroParam(node, "delayMs", 0.0) / 1000.0;
        const double phase    = numberParam(node, "phase", 0.0);
        const std::string ease(textOf(node, "ease"));
        const std::string repeat(textOf(node, "repeat"));
        double            elapsed = (ctx.timeSec - delay) / duration;
        double            t       = 0.0;
        if (repeat == "loop") {
            elapsed += phase;
            t = elapsed - std::floor(elapsed);
        } else if (repeat == "pingpong") {
            elapsed += phase;
            const double u = elapsed - std::floor(elapsed / 2.0) * 2.0;
            t = u <= 1.0 ? u : 2.0 - u;
        } else {
            t = std::clamp(elapsed, 0.0, 1.0);
        }
        const double eased = easeApply(ease, t);
        const auto   mixed = lerp4(from, to, eased);
        return Value::vec4(mixed[0], mixed[1], mixed[2], mixed[3]);
    }
    if (kind == "lfo") {
        const auto   from   = vec4Param(node, "from", zeros());
        const auto   to     = vec4Param(node, "to", ones());
        const double period = millisParam(node, "periodMs", 1000.0) / 1000.0;
        const double phase  = numberParam(node, "phase", 0.0);
        const double s      = lfoApply(textOf(node, "shape"), ctx.timeSec / period + phase);
        const auto   mixed  = lerp4(from, to, s);
        return Value::vec4(mixed[0], mixed[1], mixed[2], mixed[3]);
    }
    if (kind == "add" || kind == "mul" || kind == "min" || kind == "max") {
        const auto children = childrenOf(node, "of");
        if (children.empty()) {
            return Value::number(0.0);
        }
        std::array<float, 4> acc =
            eval(*children.front(), sub("of") + ".0", ctx).asVec4();
        for (std::size_t i = 1; i < children.size(); ++i) {
            const auto next = eval(*children[i], sub("of") + "." + std::to_string(i), ctx).asVec4();
            for (std::size_t c = 0; c < acc.size(); ++c) {
                if (kind == "add") {
                    acc[c] += next[c];
                } else if (kind == "mul") {
                    acc[c] *= next[c];
                } else if (kind == "min") {
                    acc[c] = std::min(acc[c], next[c]);
                } else {
                    acc[c] = std::max(acc[c], next[c]);
                }
            }
        }
        return Value::vec4(acc[0], acc[1], acc[2], acc[3]);
    }
    if (kind == "mix") {
        const Value a = evalChild("a");
        const Value b = evalChild("b");
        const Value t = evalChild("t");
        if (a.isText || b.isText || t.isText) {
            return t.flag() ? b : a;
        }
        const auto av = a.asVec4();
        const auto bv = b.asVec4();
        const auto tv = t.asVec4();
        return Value::vec4(av[0] + (bv[0] - av[0]) * tv[0], av[1] + (bv[1] - av[1]) * tv[1],
                           av[2] + (bv[2] - av[2]) * tv[2], av[3] + (bv[3] - av[3]) * tv[3]);
    }
    if (kind == "clamp") {
        const Value value = evalChild("of");
        if (value.isText) {
            return value;
        }
        const auto v   = value.asVec4();
        const auto min = vec4Param(node, "min", zeros());
        const auto max = vec4Param(node, "max", ones());
        return Value::vec4(std::clamp(v[0], min[0], max[0]), std::clamp(v[1], min[1], max[1]),
                           std::clamp(v[2], min[2], max[2]), std::clamp(v[3], min[3], max[3]));
    }
    if (kind == "remap") {
        const Value value = evalChild("of");
        if (value.isText) {
            return value;
        }
        const auto v      = value.asVec4();
        const auto inMin  = vec4Param(node, "inMin", zeros());
        const auto inMax  = vec4Param(node, "inMax", ones());
        const auto outMin = vec4Param(node, "outMin", zeros());
        const auto outMax = vec4Param(node, "outMax", ones());
        std::array<float, 4> out{};
        for (std::size_t i = 0; i < out.size(); ++i) {
            const double span   = static_cast<double>(inMax[i]) - inMin[i];
            const double factor = std::abs(span) < 1e-9
                                      ? 0.0
                                      : (static_cast<double>(v[i]) - inMin[i]) / span;
            out[i] = static_cast<float>(outMin[i] + (outMax[i] - outMin[i]) * factor);
        }
        return Value::vec4(out[0], out[1], out[2], out[3]);
    }
    if (kind == "format") {
        const std::string raw   = evalChild("value").asText();
        std::string       text(textOf(node, "text"));
        std::string       out;
        out.reserve(text.size() + raw.size());
        for (std::size_t i = 0; i < text.size(); ++i) {
            if (text[i] == '{' && i + 1 < text.size()) {
                if (text[i + 1] == '{') {
                    out.push_back('{');
                    ++i;
                    continue;
                }
                if (text[i + 1] == '0' && i + 2 < text.size() && text[i + 2] == '}') {
                    out += raw;
                    i += 2;
                    continue;
                }
            }
            if (text[i] == '}' && i + 1 < text.size() && text[i + 1] == '}') {
                out.push_back('}');
                ++i;
                continue;
            }
            out.push_back(text[i]);
        }
        return Value::ofText(std::move(out));
    }
    if (kind == "concat") {
        std::string out;
        std::size_t index = 0;
        for (const Json* child : childrenOf(node, "of")) {
            out += eval(*child, sub("of") + "." + std::to_string(index), ctx).asText();
            ++index;
        }
        return Value::ofText(std::move(out));
    }
    if (kind == "cmp") {
        const Value a  = evalChild("a");
        const Value b  = evalChild("b");
        const std::string op(textOf(node, "op"));
        bool        result = false;
        if (a.isText || b.isText) {
            const std::string x = a.asText();
            const std::string y = b.asText();
            const int         order = x.compare(y);
            if (op == "lt") {
                result = order < 0;
            } else if (op == "le") {
                result = order <= 0;
            } else if (op == "gt") {
                result = order > 0;
            } else if (op == "ge") {
                result = order >= 0;
            } else if (op == "ne") {
                result = order != 0;
            } else {
                result = order == 0;
            }
        } else {
            const double x = a.numberValue();
            const double y = b.numberValue();
            if (op == "lt") {
                result = x < y;
            } else if (op == "le") {
                result = x <= y;
            } else if (op == "gt") {
                result = x > y;
            } else if (op == "ge") {
                result = x >= y;
            } else if (op == "ne") {
                result = x != y;
            } else {
                result = x == y;
            }
        }
        return Value::number(result ? 1.0 : 0.0);
    }
    if (kind == "logicAnd" || kind == "logicOr") {
        bool        acc   = kind == "logicAnd";
        std::size_t index = 0;
        for (const Json* child : childrenOf(node, "of")) {
            const bool value =
                eval(*child, sub("of") + "." + std::to_string(index), ctx).flag();
            acc = kind == "logicAnd" ? (acc && value) : (acc || value);
            ++index;
        }
        return Value::number(acc ? 1.0 : 0.0);
    }
    if (kind == "logicNot") {
        return Value::number(evalChild("of").flag() ? 0.0 : 1.0);
    }
    if (kind == "select") {
        return evalChild("cond").flag() ? evalChild("then") : evalChild("else");
    }
    return Value::number(0.0);
}

} // namespace ui
} // namespace pluginxx
