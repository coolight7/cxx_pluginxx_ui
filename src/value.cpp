#include "pluginxx/ui/value.h"

#include "pluginxx/ui/client.h"
#include "pluginxx/ui/resolve.h"
#include "pluginxx/ui/value_node.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <utility>

namespace pluginxx {
namespace ui {

namespace {

using utilxx_base::Json;

/// 每帧值的节点名（与 Dart 侧 `value_runtime.dart` 的 `UiValueKinds.all` 同一份）
constexpr std::string_view kValueNodeKinds[] = {
    "const",  "source", "tween", "lfo",      "smooth",   "add",      "mul",
    "min",    "max",    "mix",   "clamp",    "remap",    "format",   "concat",
    "cmp",    "logicAnd", "logicOr", "logicNot", "select",
};

bool isNodeKind(const std::string_view kind) {
    for (const std::string_view name : kValueNodeKinds) {
        if (name == kind) {
            return true;
        }
    }
    return false;
}

/// “只含 var / default / unit 的对象”：值位置的变量写法
const Json* pureVariableOf(const Json& raw) {
    if (!raw.is_object()) {
        return nullptr;
    }
    const Json* name = nullptr;
    for (auto it = raw.begin(); it != raw.end(); ++it) {
        const std::string key = it.key();
        if (key == "var") {
            if (!it.value().is_string()) {
                return nullptr;
            }
            name = &it.value();
            continue;
        }
        if (key != "default" && key != "unit") {
            return nullptr;
        }
    }
    return name;
}

/// 值 → JSON（保持原类型：数字还是数字，布尔还是布尔）
///
/// 整数值写成整数：`72.0` 序列化成 `72`，文本位置读到的也是 `72`（与文本格式化一致）。
Json jsonOfValue(const ExprValue& value) {
    switch (value.kind()) {
        case ExprValue::Kind::Bool:
            return Json(value.asBool());
        case ExprValue::Kind::Number: {
            const double number = value.asNumber();
            if (number == std::floor(number) && std::fabs(number) < 1e15) {
                return Json(static_cast<long long>(number));
            }
            return Json(number);
        }
        case ExprValue::Kind::String:
            return Json(value.asString());
        case ExprValue::Kind::Array: {
            Json out = Json::array();
            for (const ExprValue& item : value.items()) {
                out.push_back(jsonOfValue(item));
            }
            return out;
        }
        case ExprValue::Kind::Object: {
            Json out = Json::object();
            for (const auto& [key, item] : value.members()) {
                out[key] = jsonOfValue(item);
            }
            return out;
        }
        case ExprValue::Kind::Null:
        default:
            return Json{};
    }
}

/// 文本形态（两端一致：整数不带小数点，小数最多两位且去掉尾随 0）
std::string stringifyValue(const ExprValue& value) {
    switch (value.kind()) {
        case ExprValue::Kind::String:
            return value.asString();
        case ExprValue::Kind::Bool:
            return value.asBool() ? "true" : "false";
        case ExprValue::Kind::Number: {
            const double number = value.asNumber();
            if (number == std::floor(number) && std::fabs(number) < 1e15) {
                char buffer[32];
                std::snprintf(buffer, sizeof(buffer), "%.0f", number);
                return buffer;
            }
            char        buffer[32];
            std::snprintf(buffer, sizeof(buffer), "%.2f", number);
            std::string text{buffer};
            while (!text.empty() && text.back() == '0') {
                text.pop_back();
            }
            if (!text.empty() && text.back() == '.') {
                text.pop_back();
            }
            return text;
        }
        case ExprValue::Kind::Array:
        case ExprValue::Kind::Object:
            // 复合值按紧凑 JSON 出文本（两端一致）
            return jsonOfValue(value).dump();
        case ExprValue::Kind::Null:
        default:
            return {};
    }
}

} // namespace

bool isValueId(const std::string_view name) {
    // 作用域 id：`scope:<命名空间>.…`
    if (isScopeId(name)) {
        return name.size() > 6 && name.find('.', 6) != std::string_view::npos;
    }
    if (name.starts_with("plugin.")) {
        return true;
    }
    const std::string_view host = hostNamespace();
    if (host.empty()) {
        return false;
    }
    return name.size() > host.size() && name.substr(0, host.size()) == host
        && name[host.size()] == '.';
}

bool isValueNodeKind(const std::string_view kind) {
    return isNodeKind(kind);
}

bool JsonValueReader::read(
    std::string_view id,
    const UiScope*   scope,
    ExprValue&       out
) const {
    auto value = readJson(id, scope);
    if (!value.has_value()) {
        return false;
    }
    out = ExprValue::fromJson(*value);
    return true;
}

void ValueReport::warn(std::string message) {
    warnings.push_back(std::move(message));
}

namespace {

/// 一次求值的上下文：广播表 + `local` + 取值器
class Binder {
public:
    Binder(const ValueContext& context, const BroadcastTable& table, ValueReport* report) :
        context_(context), table_(table), report_(report) {}

    /// 求值一个值位置；返回空 = 这个键 / 这一项要被删掉
    std::optional<Json> apply(const Json& raw) {
        if (raw.is_string()) {
            // 注意用圆括号：`Json{std::string}` 会选中初始化列表构造而变成数组
            return Json(interpolateNow(raw.get_string_view()));
        }
        if (raw.is_array()) {
            Json out = Json::array();
            for (const Json& item : raw) {
                if (auto value = apply(item)) {
                    out.push_back(std::move(*value));
                }
            }
            return out;
        }
        if (!raw.is_object()) {
            return raw;
        }
        // 1. 每帧节点：原样保留（内部的值由渲染端每帧读）
        const Json* kind = kindOf(raw);
        if (kind != nullptr && isNodeKind(kind->get_string_view())) {
            return raw;
        }
        // 2. 表达式
        if (raw.contains("$bind")) {
            return applyBind(raw);
        }
        // 3. 变量
        if (const Json* name = pureVariableOf(raw)) {
            return applyVariable(raw, name->get_string_view());
        }
        // 4. 其余对象逐个成员走一遍
        Json out = Json::object();
        for (auto it = raw.begin(); it != raw.end(); ++it) {
            if (auto value = apply(it.value())) {
                out[it.key()] = std::move(*value);
            }
        }
        return out;
    }

    /// 取一个名字的当前值（作用域 id / 广播表短名 / 全 id）
    bool resolveName(const std::string_view name, ExprValue& out) {
        if (isScopeId(name)) {
            if (readScopeValue(context_.scope, name, out)) {
                return true;
            }
            // `scope:demo.data.song.title` 这类写法：先找出能被认出来的作用域 id，
            // 再把后面几段当成员逐层取
            return readScopePath(name, out);
        }
        const auto it = table_.find(name);
        if (it != table_.end()) {
            return readId(it->second, out);
        }
        if (isValueId(name)) {
            return readId(name, out);
        }
        return false;
    }

    /// 表达式里可用的名字：广播表里的每个名字 + `local` + 作用域的三段
    ///
    /// 作用域只给出三段固定名字（与 Dart 侧一致）：
    /// - `args`：主程序给这份界面的参数对象（工具行是 `args.tool`）；
    /// - `data`：插件自己带的常量数据；
    /// - `values`：主程序按完整 id 填的作用域变量（`values["scope:<命名空间>.x"]`）。
    ///
    /// 广播短名与这三个名字重合时，广播表优先（同 `local`）。
    std::vector<std::pair<std::string, ExprValue>>& expressionVars() {
        if (varsBuilt_) {
            return vars_;
        }
        varsBuilt_ = true;
        for (const auto& [name, id] : table_) {
            ExprValue value;
            vars_.emplace_back(name, readId(id, value) ? value : ExprValue{});
        }
        vars_.emplace_back("local", ExprValue::fromJson(context_.local));
        if (context_.scope != nullptr) {
            vars_.emplace_back("args", ExprValue::fromJson(context_.scope->args));
            vars_.emplace_back("data", ExprValue::fromJson(context_.scope->data));
            vars_.emplace_back("values", ExprValue::fromJson(context_.scope->values));
        }
        return vars_;
    }

    /// 绑定一段文本里的 `{…}`
    ///
    /// 认不出的占位原样保留：`{n}` 这类写法留给 `TextValue` 的 `args` 替换。
    std::string interpolateNow(const std::string_view text) {
        if (text.empty()
            || (text.find('{') == std::string_view::npos
                && text.find('\\') == std::string_view::npos)) {
            return std::string{text};
        }
        std::string out;
        out.reserve(text.size());
        std::size_t index = 0;
        while (index < text.size()) {
            const char ch = text[index];
            if (ch == '\\' && index + 1 < text.size()) {
                const char next = text[index + 1];
                if (next == '{' || next == '\\') {
                    out.push_back(next);
                    index += 2;
                    continue;
                }
                out.push_back(ch);
                ++index;
                continue;
            }
            if (ch != '{') {
                out.push_back(ch);
                ++index;
                continue;
            }
            const std::size_t close = text.find('}', index + 1);
            if (close == std::string_view::npos) {
                out.append(text.substr(index));
                break;
            }
            const std::string_view name = text.substr(index + 1, close - index - 1);
            if (!name.empty()) {
                ExprValue value;
                if (resolveName(name, value)) {
                    out += stringifyValue(value);
                    index = close + 1;
                    continue;
                }
                if (isValueId(name)) {
                    // 值 id 取不到：换成空串并记一条，插件据此发现自己写错了名字
                    noteMissing(name);
                    index = close + 1;
                    continue;
                }
            }
            // 不是值 id：原样保留（`{n}` 这类由 TextValue 的 args 替换）
            out.append(text.substr(index, close - index + 1));
            index = close + 1;
        }
        return out;
    }

private:
    static const Json* kindOf(const Json& raw) {
        if (!raw.is_object()) {
            return nullptr;
        }
        const auto it = raw.find("kind");
        if (it == raw.end() || !it.value().is_string()) {
            return nullptr;
        }
        return &it.value();
    }

    bool readId(const std::string_view id, ExprValue& out) {
        if (context_.reader == nullptr) {
            return false;
        }
        return context_.reader->read(id, context_.scope, out);
    }

    /// `scope:<命名空间>.data.song.title` 这类带成员路径的写法
    ///
    /// 从右往左找能被认出来的作用域 id（最长的能读到的那个），再把后面几段
    /// 当成员逐层取；取不到给 false，调用方按缺值处理。
    bool readScopePath(const std::string_view name, ExprValue& out) {
        std::size_t pos = name.size();
        while (pos > 1) {
            pos = name.rfind('.', pos - 1);
            if (pos == std::string_view::npos || pos == 0) {
                return false;
            }
            ExprValue value;
            if (!readScopeValue(context_.scope, name.substr(0, pos), value)) {
                continue;
            }
            std::string_view rest = name.substr(pos + 1);
            while (true) {
                const std::size_t      dot = rest.find('.');
                const std::string_view key = rest.substr(0, dot);
                if (key.empty()) {
                    return false;
                }
                value = value.at(key);
                if (dot == std::string_view::npos) {
                    out = value;
                    return true;
                }
                rest = rest.substr(dot + 1);
            }
        }
        return false;
    }

    std::optional<Json> applyVariable(const Json& raw, const std::string_view name) {
        ExprValue value;
        if (!resolveName(name, value)) {
            if (raw.contains("default")) {
                return unitOf(raw["default"], raw);
            }
            noteMissing(name);
            return std::nullopt;
        }
        return unitOf(jsonOfValue(value), raw);
    }

    /// `unit = "percent"` 且值是数字 → `{"percent": 值}`
    Json unitOf(Json value, const Json& raw) {
        const std::string unit = raw.value("unit", "");
        if (unit != "percent" || !value.is_number()) {
            return value;
        }
        return Json::object({{"percent", std::move(value)}});
    }

    std::optional<Json> applyBind(const Json& raw) {
        const Json& spec = raw["$bind"];
        std::string  exprText;
        bool         follow = true;
        std::string  src;
        const Json*  fallback = nullptr;
        if (spec.is_string()) {
            exprText = std::string{spec.get_string_view()};
        } else if (spec.is_object()) {
            if (spec.contains("expr") && spec["expr"].is_string()) {
                exprText = std::string{spec["expr"].get_string_view()};
            }
            if (spec.contains("follow") && spec["follow"].is_boolean()) {
                follow = spec["follow"].get<bool>();
            }
            if (spec.contains("src") && spec["src"].is_string()) {
                src = std::string{spec["src"].get_string_view()};
            }
            if (spec.contains("default")) {
                fallback = &spec["default"];
            } else if (spec.contains("fallback")) {
                fallback = &spec["fallback"];
            }
        } else {
            noteWarning("`$bind` 只能是表达式字符串或对象，已忽略");
            return raw;
        }
        (void)follow;

        std::string error;
        const Expr  expr = Expr::parse(exprText, error);
        if (!expr.valid()) {
            noteWarning("绑定表达式有误：" + error);
            return fallback != nullptr ? std::optional<Json>{*fallback}
                                       : std::optional<Json>{Json{}};
        }
        std::vector<std::pair<std::string, ExprValue>> vars = expressionVars();
        // `local` 是旧保留名: 主程序不再填它时表达式只得到 null, 提醒改成作用域写法
        if (context_.local.is_null() || (context_.local.is_object() && context_.local.empty())) {
            for (const std::string& name : expr.rootNames()) {
                if (name == "local") {
                    noteWarning("表达式里的 `local` 不再取值，改用 `scope:<命名空间>.*`");
                    break;
                }
            }
        }
        if (!src.empty()) {
            // 旧写法（内联广播 id）：表达式里叫 `payload`
            ExprValue value;
            vars.emplace_back("payload", readId(src, value) ? value : ExprValue{});
        }
        const ExprValue value = expr.eval(vars);
        if (value.isNull()) {
            if (fallback != nullptr) {
                return *fallback;
            }
            return std::nullopt;
        }
        return jsonOfValue(value);
    }

    void noteMissing(const std::string_view name) {
        if (report_ == nullptr) {
            return;
        }
        const std::string text{name};
        if (std::find(report_->missing.begin(), report_->missing.end(), text)
            == report_->missing.end()) {
            report_->missing.push_back(text);
        }
    }

    void noteWarning(std::string message) {
        if (report_ != nullptr) {
            report_->warn(std::move(message));
        }
    }

    const ValueContext&   context_;
    const BroadcastTable& table_;
    ValueReport*          report_    = nullptr;
    bool                  varsBuilt_ = false;
    std::vector<std::pair<std::string, ExprValue>> vars_;
};

} // namespace

utilxx_base::Json applyValues(
    const utilxx_base::Json& raw,
    const ValueContext&      context,
    const BroadcastTable&    table,
    ValueReport*             report
) {
    Binder binder{context, table, report};
    if (auto value = binder.apply(raw)) {
        return std::move(*value);
    }
    return Json{};
}

std::string interpolateText(
    const std::string_view    text,
    const ValueContext&       context,
    const BroadcastTable&     table,
    const bool                keepUnknown,
    std::vector<std::string>* missing
) {
    ValueReport       report;
    Binder            binder{context, table, &report};
    const std::string out = binder.interpolateNow(text);
    (void)keepUnknown; // 认不出的占位一律原样保留（`{n}` 由 TextValue 自己替换）
    if (missing != nullptr) {
        for (const std::string& name : report.missing) {
            if (std::find(missing->begin(), missing->end(), name) == missing->end()) {
                missing->push_back(name);
            }
        }
    }
    return out;
}

// ===== 引用收集 =====

namespace {

/// 名字 → 广播 id：短名先查表，再按全 id 判断（作用域值不参与订阅）
bool idOfName(const std::string_view name, const BroadcastTable& table, std::string& out) {
    if (isScopeId(name)) {
        return false;
    }
    const auto it = table.find(name);
    if (it != table.end()) {
        out = it->second;
        return true;
    }
    if (isValueId(name)) {
        out = std::string{name};
        return true;
    }
    return false;
}

class RefWalker {
public:
    RefWalker(const BroadcastTable& table, ValueRefs& out) : table_(table), out_(out) {}

    void walk(const Json& node) {
        if (node.is_string()) {
            walkText(node.get_string_view());
            return;
        }
        if (node.is_array()) {
            for (const Json& child : node) {
                walk(child);
            }
            return;
        }
        if (!node.is_object()) {
            return;
        }
        // 每帧节点：内部的 `name` / `source` 只算"要读"，不算"要重算"
        const auto kindIt = node.find("kind");
        if (kindIt != node.end() && kindIt.value().is_string()
            && isNodeKind(kindIt.value().get_string_view())) {
            walkNode(node);
            return;
        }
        if (node.contains("$bind")) {
            walkBind(node["$bind"]);
            return;
        }
        if (const Json* name = pureVariableOf(node)) {
            std::string id;
            if (idOfName(name->get_string_view(), table_, id)) {
                addAll(id);
                addLive(id);
            }
            return;
        }
        for (auto it = node.begin(); it != node.end(); ++it) {
            walk(it.value());
        }
    }

private:
    void walkNode(const Json& node) {
        if (node.is_array()) {
            for (const Json& child : node) {
                walkNode(child);
            }
            return;
        }
        if (!node.is_object()) {
            return;
        }
        for (auto it = node.begin(); it != node.end(); ++it) {
            const std::string key = it.key();
            if ((key == "name" || key == "source") && it.value().is_string()) {
                std::string id;
                if (idOfName(it.value().get_string_view(), table_, id)) {
                    addAll(id);
                }
                continue;
            }
            walkNode(it.value());
        }
    }

    void walkBind(const Json& spec) {
        std::string text;
        bool        follow = true;
        std::string src;
        if (spec.is_string()) {
            text = std::string{spec.get_string_view()};
        } else if (spec.is_object()) {
            text   = spec.value("expr", "");
            follow = !spec.contains("follow") || !spec["follow"].is_boolean()
                || spec["follow"].get<bool>();
            src = spec.value("src", "");
        }
        if (!src.empty()) {
            addAll(src);
            if (follow) {
                addLive(src);
            }
        }
        if (text.empty()) {
            return;
        }
        std::string error;
        const Expr  expr = Expr::parse(text, error);
        if (!expr.valid()) {
            return;
        }
        for (const std::string& name : expr.rootNames()) {
            if (name == "local" || name == "payload") {
                continue;
            }
            std::string id;
            if (idOfName(name, table_, id)) {
                addAll(id);
                if (follow) {
                    addLive(id);
                }
            }
        }
    }

    void walkText(const std::string_view text) {
        if (text.find('{') == std::string_view::npos) {
            return;
        }
        std::size_t index = 0;
        while (index < text.size()) {
            if (text[index] == '\\') {
                index += 2;
                continue;
            }
            if (text[index] != '{') {
                ++index;
                continue;
            }
            const std::size_t close = text.find('}', index + 1);
            if (close == std::string_view::npos) {
                return;
            }
            const std::string_view name = text.substr(index + 1, close - index - 1);
            std::string            id;
            if (!name.empty() && idOfName(name, table_, id)) {
                addAll(id);
                addLive(id);
            }
            index = close + 1;
        }
    }

    void addAll(const std::string& id) {
        if (!id.empty()) {
            all_.push_back(id);
        }
    }

    void addLive(const std::string& id) {
        if (!id.empty()) {
            live_.push_back(id);
        }
    }

public:
    void finish() {
        auto sortUnique = [](std::vector<std::string>& values) {
            std::sort(values.begin(), values.end());
            values.erase(std::unique(values.begin(), values.end()), values.end());
        };
        sortUnique(all_);
        sortUnique(live_);
        out_.all  = std::move(all_);
        out_.live = std::move(live_);
    }

private:
    const BroadcastTable&    table_;
    ValueRefs&               out_;
    std::vector<std::string> all_;
    std::vector<std::string> live_;
};

} // namespace

ValueRefs collectValueRefs(const utilxx_base::Json& raw, const BroadcastTable& table) {
    ValueRefs out;
    RefWalker walker{table, out};
    walker.walk(raw);
    walker.finish();
    return out;
}

BroadcastTable broadcastTableOfJson(const utilxx_base::Json& raw, std::vector<std::string>* notes) {
    BroadcastTable table;
    if (!raw.is_object()) {
        return table;
    }
    const utilxx_base::Json* source = nullptr;
    if (raw.contains("broadcasts")) {
        source = &raw["broadcasts"];
    } else if (raw.contains("vars")) { // 旧键
        source = &raw["vars"];
    }
    if (source == nullptr) {
        return table;
    }
    if (!source->is_object()) {
        if (notes != nullptr) {
            notes->emplace_back("broadcasts 必须是对象，已忽略");
        }
        return table;
    }
    for (auto it = source->begin(); it != source->end(); ++it) {
        // `local` 是表达式里的固定名字，不是广播短名（`applyValues` 里也是先认它）
        if (it.key() == "local") {
            if (notes != nullptr) {
                notes->emplace_back("broadcasts.local 是保留名，已忽略");
            }
            continue;
        }
        if (it.key().empty() || !it.value().is_string()) {
            if (notes != nullptr) {
                notes->emplace_back(
                    "broadcasts." + it.key() + " 必须是广播 id（字符串），已忽略"
                );
            }
            continue;
        }
        const std::string id{it.value().get_string_view()};
        if (id.empty()) {
            if (notes != nullptr) {
                notes->emplace_back(
                    "broadcasts." + it.key() + " 必须是广播 id（字符串），已忽略"
                );
            }
            continue;
        }
        table[it.key()] = id;
    }
    return table;
}

utilxx_base::Json blocksOf(const utilxx_base::Json& payload) {
    if (payload.is_array()) {
        return payload;
    }
    if (!payload.is_object()) {
        return utilxx_base::Json::array();
    }
    if (payload.contains("blocks") && payload["blocks"].is_array()) {
        return payload["blocks"];
    }
    // 单个块对象也接受（等价于一块的数组）
    if (payload.contains("kind")) {
        utilxx_base::Json one = utilxx_base::Json::array();
        one.push_back(payload);
        return one;
    }
    return utilxx_base::Json::array();
}

utilxx_base::Json dataOf(const utilxx_base::Json& payload) {
    if (payload.is_object() && payload.contains("data") && payload["data"].is_object()) {
        return payload["data"];
    }
    return utilxx_base::Json::object();
}

bool hasPerFrameValues(const Item& item) {
    if (!item.valueNodes.empty()) {
        return true;
    }
    for (const Item& child : item.children) {
        if (hasPerFrameValues(child)) {
            return true;
        }
    }
    return false;
}

bool hasPerFrameValues(const std::vector<Item>& items) {
    for (const Item& item : items) {
        if (hasPerFrameValues(item)) {
            return true;
        }
    }
    return false;
}

const AttrNode* nodeOf(const Item& item, const std::string_view attr) {
    for (const AttrNode& node : item.valueNodes) {
        if (node.attr == attr) {
            return &node;
        }
    }
    return nullptr;
}

// ===== 文档求值（保持原文形态）=====

bool hasValuePositions(const utilxx_base::Json& node) {
    if (node.is_string()) {
        const std::string_view text = node.get_string_view();
        std::size_t            index = 0;
        while ((index = text.find('{', index)) != std::string_view::npos) {
            const std::size_t close = text.find('}', index + 1);
            if (close == std::string_view::npos) {
                return false;
            }
            const std::string_view name = text.substr(index + 1, close - index - 1);
            if (isValueId(name)) {
                return true;
            }
            index = close + 1;
        }
        return false;
    }
    if (node.is_array()) {
        for (const utilxx_base::Json& child : node) {
            if (hasValuePositions(child)) {
                return true;
            }
        }
        return false;
    }
    if (!node.is_object()) {
        return false;
    }
    if (node.contains("$bind")) {
        return true;
    }
    // 变量写法：`{"var": "<id>"}`
    if (node.contains("var") && node["var"].is_string()) {
        return true;
    }
    for (auto it = node.begin(); it != node.end(); ++it) {
        if (hasValuePositions(it.value())) {
            return true;
        }
    }
    return false;
}

utilxx_base::Json applyDocumentValues(
    const utilxx_base::Json& raw,
    const ValueContext&      context,
    const BroadcastTable&    table,
    ValueReport*             report
) {
    // 没有值位置：原文就是结果（保留字段顺序与未知字段，不做多余的序列化）
    if (!hasValuePositions(raw)) {
        return raw;
    }
    utilxx_base::Json resolved = applyValues(raw, context, table, report);
    // 文档对象的广播表是输入，不是展示内容：求值后的结果里去掉
    if (raw.is_object() && resolved.is_object()) {
        resolved.erase("broadcasts");
        resolved.erase("vars");
    }
    return resolved;
}

namespace {

/// 把一份求值报告里的告警与缺值逐条交给日志回调
void logValueReport(const ValueReport& report, const ValueLog& log) {
    if (!log) {
        return;
    }
    for (const std::string& warning : report.warnings) {
        log(warning);
    }
    if (!report.missing.empty()) {
        std::string text = "取不到值的名字:";
        for (const std::string& id : report.missing) {
            text += ' ';
            text += id;
        }
        log(text);
    }
}

/// 读一份文档自己的广播表（并入 `inherited`），忽略原因交给日志回调
BroadcastTable documentTableOfLogging(
    const utilxx_base::Json& raw,
    const BroadcastTable&    inherited,
    const ValueLog&          log
) {
    std::vector<std::string> notes;
    const BroadcastTable     own = broadcastTableOfJson(raw, &notes);
    if (log) {
        for (const std::string& note : notes) {
            log(note);
        }
    }
    return mergeBroadcasts(inherited, own);
}

} // namespace

utilxx_base::Json applyValuesLogging(
    const utilxx_base::Json& raw,
    const ValueContext&      context,
    const BroadcastTable&    table,
    const ValueLog&          log
) {
    if (!hasValuePositions(raw)) {
        return raw;
    }
    ValueReport       report;
    utilxx_base::Json resolved = applyValues(raw, context, table, &report);
    logValueReport(report, log);
    return resolved;
}

utilxx_base::Json applyDocumentValuesLogging(
    const utilxx_base::Json& raw,
    const ValueContext&      context,
    const BroadcastTable&    inherited,
    const ValueLog&          log
) {
    const BroadcastTable table = documentTableOfLogging(raw, inherited, log);
    ValueReport          report;
    utilxx_base::Json    resolved = applyDocumentValues(raw, context, table, &report);
    logValueReport(report, log);
    return resolved;
}

ValueRefs collectDocumentValueRefs(
    const utilxx_base::Json& raw,
    const BroadcastTable&    inherited,
    const ValueLog&          log
) {
    // 文档自己的广播表并进继承的那张表（与求值时同一套规则），忽略原因交给日志
    const BroadcastTable table = documentTableOfLogging(raw, inherited, log);
    return collectValueRefs(raw, table);
}

// ===== 随时间变化的内容 =====

namespace {

/// 块树里有没有随时间变化的内容（每帧值 / 加载动画）
bool itemRunsAnimation(const Item& item) {
    if (!item.valueNodes.empty()) {
        return true; // 每帧值（tween / lfo / smooth…）
    }
    if (item.kind == "Spinner" && item.active) {
        return true;
    }
    if (item.kind == "Collapse" && item.loading) {
        return true;
    }
    for (const Item& child : item.children) {
        if (itemRunsAnimation(child)) {
            return true;
        }
    }
    for (const Item& child : item.headerBlocks) {
        if (itemRunsAnimation(child)) {
            return true;
        }
    }
    for (const Item& child : item.footerBlocks) {
        if (itemRunsAnimation(child)) {
            return true;
        }
    }
    for (const Item& child : item.toolbar) {
        if (itemRunsAnimation(child)) {
            return true;
        }
    }
    for (const Item& child : item.slotFallback) {
        if (itemRunsAnimation(child)) {
            return true;
        }
    }
    for (const auto& listItem : item.items) {
        for (const Item& child : listItem.custom) {
            if (itemRunsAnimation(child)) {
                return true;
            }
        }
    }
    for (const auto& entry : item.client) {
        for (const Item& child : entry.second.blocks) {
            if (itemRunsAnimation(child)) {
                return true;
            }
        }
        for (const auto& listItem : entry.second.listItems) {
            for (const Item& child : listItem.custom) {
                if (itemRunsAnimation(child)) {
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace

bool runsAnimation(const utilxx_base::Json& node) {
    if (node.is_array()) {
        for (const utilxx_base::Json& child : node) {
            if (runsAnimation(child)) {
                return true;
            }
        }
        return false;
    }
    if (!node.is_object()) {
        return false;
    }
    if (node.contains("kind") && node["kind"].is_string()) {
        // 每帧值：`tween` / `lfo` / `smooth` 会随时间变，其它节点只看广播
        if (isPerFrameKindName(node["kind"].get_string_view())) {
            return true;
        }
        const std::string kind = node["kind"].get<std::string>();
        if (kind == "Spinner") {
            // 没写 `active` 时按默认 true 算（与解析规则一致）
            if (!node.contains("active") || !node["active"].is_boolean()
                || node["active"].get<bool>()) {
                return true;
            }
        }
        if (kind == "Collapse" && node.contains("loading") && node["loading"].is_boolean()
            && node["loading"].get<bool>()) {
            return true;
        }
    }
    for (const char* key :
         {"blocks", "child", "children", "custom", "header", "footer", "toolbar", "fallback"}) {
        if (node.contains(key) && runsAnimation(node[key])) {
            return true;
        }
    }
    // 客户端专属块的块字段：字段名由客户端定义，类型为块数组，逐个值看
    if (node.contains("client")) {
        const auto& client = node["client"];
        if (client.is_object()) {
            for (auto it = client.begin(); it != client.end(); ++it) {
                if (runsAnimation(it.value())) {
                    return true;
                }
            }
        }
    }
    // 每帧值可以写在任意值位置（`visible` / `width` / `value` …）：把剩下的成员也看一眼
    for (auto it = node.begin(); it != node.end(); ++it) {
        const utilxx_base::Json& value = it.value();
        if (value.is_object() || value.is_array()) {
            if (runsAnimation(value)) {
                return true;
            }
        }
    }
    return false;
}

bool runsAnimation(const Document& document) {
    for (const Item& block : document.blocks) {
        if (itemRunsAnimation(block)) {
            return true;
        }
    }
    return false;
}

} // namespace ui
} // namespace pluginxx
