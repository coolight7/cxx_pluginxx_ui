// 组件描述解析与序列化（JSON ↔ 规范模型）
#include "pluginxx/ui/parse.h"

#include "pluginxx/ui/client.h"
#include "pluginxx/ui/gen/blocks.g.h"

#include <utilxx_base/json.h>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace pluginxx {
namespace ui {

namespace {

using utilxx_base::Json;

/// 枚举取值个数（编译期从数组推出）
template<typename T, std::size_t N>
constexpr std::size_t countOf(const T (&)[N]) {
    return N;
}

#define PLUGINXX_UI_ENUM(values) (values), countOf(values)

/// 取字符串字段（缺失/非字符串返回空）
std::string fieldString(const Json& json, const std::string_view key) {
    const Json& value = json[key];
    return value.is_string() ? std::string(value.get_string_view()) : std::string();
}

bool fieldHas(const Json& json, const std::string_view key) {
    return json.is_object() && json.contains(key) && !json[key].is_null();
}

double fieldNumber(const Json& json, const std::string_view key, const double fallback) {
    const Json& value = json[key];
    return value.is_number() ? value.get<double>() : fallback;
}

bool fieldBool(const Json& json, const std::string_view key, const bool fallback) {
    const Json& value = json[key];
    return value.is_bool() ? value.get<bool>() : fallback;
}

/// 枚举字段：忽略大小写匹配生成表，未命中用默认值
std::string fieldEnum(const Json& json, const std::string_view key,
                      const std::string_view* values, const std::size_t count,
                      const std::string_view fallback) {
    const std::string raw = fieldString(json, key);
    if (raw.empty()) {
        return std::string(fallback);
    }
    const std::string_view normalized = detail::enumNormalize(values, count, raw);
    return normalized.empty() ? std::string(fallback) : std::string(normalized);
}

/// 客户端追加的语义色（没装定义或没追加时返回空）
///
/// 客户端可以给 `color` 追加取值（终端会追加会话角色色 `tool` / `thinking` …），
/// 这些取值对基础组件的 `color` 字段同样有效；没装定义时与基础表一致。
std::string_view clientColorNormalize(const std::string_view raw) {
    if (!hasClientDefinition()) {
        return {};
    }
    const ClientDefinition& client = clientDefinition();
    const auto              it     = client.enums.find("color");
    if (it == client.enums.end()) {
        return {};
    }
    for (const std::string& value : it->second) {
        if (detail::iequals(value, raw)) {
            return value;
        }
    }
    return {};
}

/// 语义色字段（基础取值 + 客户端追加的取值；未知取值退回 fallback）
std::string fieldColor(const Json& json, const std::string_view key,
                      const std::string_view fallback = "normal") {
    const std::string raw = fieldString(json, key);
    if (raw.empty()) {
        return std::string(fallback);
    }
    const std::string_view base = detail::enumNormalize(PLUGINXX_UI_ENUM(gen::kEnumColor), raw);
    if (!base.empty()) {
        return std::string(base);
    }
    const std::string_view extra = clientColorNormalize(raw);
    return extra.empty() ? std::string(fallback) : std::string(extra);
}

std::string clampTextBytes(const std::string_view text, const std::size_t maxBytes) {
    if (maxBytes == 0 || text.size() <= maxBytes) {
        return std::string(text);
    }
    std::size_t cut = maxBytes;
    // 不切断 UTF-8 码点：回退到首字节
    while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) {
        --cut;
    }
    return std::string(text.substr(0, cut));
}

/// 紧凑 JSON 文本（对象/数组/标量都适用；null 返回空串）
std::string jsonText(const Json& value) {
    if (value.is_null()) {
        return {};
    }
    return value.dump();
}

} // namespace

void ParseReport::warn(std::string message) {
    warnings.push_back(std::move(message));
}

// 客户端块字段的解析与回写（定义在序列化部分之后，那里能用到全部工具）
void parseClientFields(const ClientBlockMeta& meta, const Json& json, Item& item,
                       const Limits& limits, ParseReport* report, int depth);
void dumpClientFields(const ClientBlockMeta& meta, const Item& item, Json& out);

namespace {

/// 解析一个属性绑定：值写成 `{"$bind": "<表达式>"}` 或
/// `{"$bind": {"expr": …, "default": …, "follow": …, "src": …}}`
///
/// - `default` 是求值失败时的字面量；旧键 `fallback` 仍能读（同一含义，写出只写 `default`）；
/// - `src` 是旧写法（内联广播 id，已废弃），仍能解析；
/// - `follow` 不是布尔值时记一条提示并按 `true`（默认跟随）处理。
///
/// 返回 false = 这个值不是绑定（按普通字面量解析）。
bool bindingOf(const Json& value, AttrBind& out, ParseReport* report, const std::string& what) {
    if (!value.is_object() || !value.contains("$bind")) {
        return false;
    }
    const Json& bind = value["$bind"];
    if (bind.is_string()) {
        out.expr = std::string{bind.get_string_view()};
        return true;
    }
    if (bind.is_object()) {
        if (bind.contains("expr") && bind["expr"].is_string()) {
            out.expr = std::string{bind["expr"].get_string_view()};
        }
        if (bind.contains("src") && bind["src"].is_string()) {
            out.src = std::string{bind["src"].get_string_view()};
        }
        // 取不到值时的字面量：`default` 是新名字，`fallback` 只作为读别名
        if (bind.contains("default")) {
            out.fallbackJson = bind["default"].dump();
        } else if (bind.contains("fallback")) {
            out.fallbackJson = bind["fallback"].dump();
        }
        if (bind.contains("follow")) {
            if (bind["follow"].is_boolean()) {
                out.follow = bind["follow"].get<bool>();
            } else if (report != nullptr) {
                report->warn(what + " 的 follow 只能是布尔值，按 true 处理");
            }
        }
        if (out.expr.empty()) {
            if (report != nullptr) {
                report->warn(what + " 的绑定没有 expr，已忽略");
            }
            return false;
        }
        return true;
    }
    if (report != nullptr) {
        report->warn(what + " 的 $bind 只能是表达式字符串或对象，已忽略");
    }
    return false;
}

/// 收集一个非块结构（列表项 / 表格 / 键值对 / 菜单 / 树节点）上的属性绑定
///
/// 这些结构不是块，但值位置同样可以写 `{"$bind": …}`；属性名就是结构体字段名。
void collectStructBindings(
    const Json&            json,
    std::vector<AttrBind>& out,
    ParseReport*           report,
    const std::string&     what
) {
    for (auto it = json.begin(); it != json.end(); ++it) {
        AttrBind bind;
        if (!bindingOf(it.value(), bind, report, what + "." + it.key())) {
            continue;
        }
        bind.attr = it.key();
        out.push_back(std::move(bind));
    }
}

/// 文本取值：字符串 → 字面文本；对象 → {key, fallback, args}
TextValue textValueOf(const Json& value) {
    TextValue out;
    if (value.is_string()) {
        out.fallback = std::string(value.get_string_view());
        return out;
    }
    if (value.is_object()) {
        // 值位置原文（`{"var": …}` / `{"kind": …}`）：还不知道值是什么，原样带到求值那一步
        // （`$bind` 由属性绑定单独记录，这里不当原文）
        if (!fieldHas(value, "key") && !fieldHas(value, "fallback")
            && !fieldHas(value, "$bind")) {
            out.rawJson = value.dump();
            return out;
        }
        out.key      = fieldString(value, "key");
        out.fallback = fieldString(value, "fallback");
        if (fieldHas(value, "args")) {
            out.argsJson = jsonText(value["args"]);
        }
    } else if (value.is_number()) {
        out.fallback = detail::formatNumber(value.get<double>());
    } else if (value.is_bool()) {
        out.fallback = value.get<bool>() ? "true" : "false";
    }
    return out;
}

/// 值位置上是不是一个每帧值节点（`{"kind": "..."}`）
///
/// 节点与 `$bind` 是两件事：`$bind` 求值一次写回字段，节点每帧求值、不写回。
bool isValueNodeJson(const Json& value) {
    if (!value.is_object()) {
        return false;
    }
    const auto it = value.find("kind");
    return it != value.end() && it.value().is_string() && !it.value().get_string_view().empty();
}

/// 尺寸取值：数字（u）/ "auto" / {"percent": n}；负值按 0 处理并记警告
SizeValue sizeValueOf(const Json& value, ParseReport* report, const std::string& what) {
    if (isValueNodeJson(value)) {
        // 每帧值：字段保持默认值（由值运行时每帧给值），不当成非法尺寸告警
        return SizeValue::autoValue();
    }
    if (value.is_number()) {
        const double v = value.get<double>();
        if (v < 0.0) {
            if (report) {
                report->warn(what + " 给了负值 " + detail::formatNumber(v) + "，按 0 处理");
            }
            return SizeValue::of(0.0);
        }
        return SizeValue::of(v);
    }
    if (value.is_string()) {
        const std::string text = std::string(value.get_string_view());
        if (detail::iequals(text, "auto") || detail::iequals(text, "gap")) {
            return SizeValue::autoValue();
        }
        if (report) {
            report->warn(what + " 的尺寸写法 `" + text + "` 无法识别，按 auto 处理");
        }
        return SizeValue::autoValue();
    }
    if (value.is_object() && value.contains("percent")) {
        const double p = value["percent"].is_number() ? value["percent"].get<double>() : 0.0;
        if (p < 0.0) {
            if (report) {
                report->warn(what + " 的 percent 为负，按 0 处理");
            }
            return SizeValue::percent(0.0);
        }
        return SizeValue::percent(p);
    }
    return SizeValue::autoValue();
}

/// 四边数值：数字（四边相同）或 {all/horizontal/vertical/left/right/top/bottom}（越具体越优先）
Edges edgesOf(const Json& value, ParseReport* report, const std::string& what) {
    if (isValueNodeJson(value)) {
        // 每帧值：字段保持默认值
        return {};
    }
    if (value.is_number()) {
        const double v = value.get<double>();
        if (v < 0.0) {
            if (report) {
                report->warn(what + " 给了负值 " + detail::formatNumber(v) + "，按 0 处理");
            }
            return Edges::all(0.0);
        }
        return Edges::all(v);
    }
    if (!value.is_object()) {
        return {};
    }
    const auto pick = [&value, report, &what](const char* key, const double fallback) {
        if (!value.contains(key) || !value[key].is_number()) {
            return fallback;
        }
        const double v = value[key].get<double>();
        if (v < 0.0) {
            if (report) {
                report->warn(what + "." + key + " 给了负值，按 0 处理");
            }
            return 0.0;
        }
        return v;
    };
    const double all        = pick("all", 0.0);
    const double horizontal = pick("horizontal", all);
    const double vertical   = pick("vertical", all);
    return Edges{
        pick("left", horizontal),
        pick("top", vertical),
        pick("right", horizontal),
        pick("bottom", vertical),
    };
}

/// 动作：字符串短写 = call；对象按 kind
Action actionOf(const Json& value) {
    Action action;
    if (value.is_string()) {
        action.kind = Action::Kind::Call;
        action.name = std::string(value.get_string_view());
        return action;
    }
    if (!value.is_object()) {
        return action;
    }
    const std::string kind =
        fieldEnum(value, "kind", PLUGINXX_UI_ENUM(gen::kEnumActionKind), "none");
    if (kind == "call") {
        action.kind = Action::Kind::Call;
        action.name = fieldString(value, "name");
        action.timeoutMs = static_cast<int>(fieldNumber(value, "timeoutMs", 0.0));
    } else if (kind == "route") {
        action.kind  = Action::Kind::Route;
        action.route = fieldString(value, "route");
    }
    if (fieldHas(value, "args")) {
        action.argsJson = jsonText(value["args"]);
    }
    return action;
}

struct Ctx {
    const Limits* limits = nullptr;
    ParseReport*  report = nullptr;

    void warn(const std::string& message) const {
        if (report) {
            report->warn(message);
        }
    }

    void truncate(const std::string& message) const {
        if (report) {
            report->warn(message);
            report->truncated = true;
        }
    }
};

Item parseBlockImpl(const Json& json, const Ctx& ctx, int depth);

/// 取上限（0 = 不限制）：解析规模限制已移除，`Limits` 的默认值就是 0
template <typename T>
std::size_t clampCount(const std::size_t value, const T limit) {
    if (static_cast<long long>(limit) <= 0) {
        return value;
    }
    const std::size_t maxValue = static_cast<std::size_t>(limit);
    return value <= maxValue ? value : maxValue;
}

/// 解析子块数组（带数量与层级上限；上限为 0 时不限制）
std::vector<Item> parseChildren(const Json& json, const Ctx& ctx, const int depth,
                                const std::string& what) {
    std::vector<Item> out;
    if (ctx.limits->maxDepth > 0 && depth >= ctx.limits->maxDepth) {
        ctx.truncate(what + " 超过层级上限 " + std::to_string(ctx.limits->maxDepth) + "，子块被丢弃");
        return out;
    }
    if (!json.is_array()) {
        return out;
    }
    const std::size_t total = json.size();
    const std::size_t count = clampCount(total, ctx.limits->maxItems);
    if (count < total) {
        ctx.truncate(what + " 的子块超过上限 " + std::to_string(ctx.limits->maxItems) + "，已截断");
    }
    out.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        out.push_back(parseBlockImpl(json[i], ctx, depth + 1));
    }
    return out;
}

/// 单块容器的子块（字段 [field]，模型里也存进 Item::children，最多一项）
///
/// 写成数组时按第一块处理（旧的 `children` 写法）并记一条提示；空数组与其它类型都当作没有子块。
std::vector<Item> parseSingleChildAt(const Json& json, const Ctx& ctx, const int depth,
                                    const std::string& field, const std::string& what) {
    std::vector<Item> out;
    if (!json.is_object()) {
        return out;
    }
    const Json& value = json[field];
    if (value.is_array()) {
        if (value.size() == 0) {
            return out;
        }
        if (ctx.limits->maxDepth > 0 && depth >= ctx.limits->maxDepth) {
            ctx.truncate(what + " 超过层级上限 " + std::to_string(ctx.limits->maxDepth) +
                         "，子块被丢弃");
            return out;
        }
        ctx.warn(what + " 只收一块（child），给了 " + std::to_string(value.size()) +
                 " 块，只画第一块");
        out.push_back(parseBlockImpl(value[0], ctx, depth + 1));
        return out;
    }
    if (!value.is_object()) {
        return out;
    }
    if (ctx.limits->maxDepth > 0 && depth >= ctx.limits->maxDepth) {
        ctx.truncate(what + " 超过层级上限 " + std::to_string(ctx.limits->maxDepth) + "，子块被丢弃");
        return out;
    }
    out.push_back(parseBlockImpl(value, ctx, depth + 1));
    return out;
}

/// 单块容器的子块（字段固定为 `child`）
std::vector<Item> parseSingleChild(const Json& json, const Ctx& ctx, const int depth,
                                  const std::string& what) {
    return parseSingleChildAt(json, ctx, depth, "child", what);
}

std::vector<TextValue> textListOf(const Json& value, const Ctx& ctx, const std::string& what) {    std::vector<TextValue> out;
    if (!value.is_array()) {
        return out;
    }
    const std::size_t count = clampCount(value.size(), ctx.limits->maxItems);
    if (count < value.size()) {
        ctx.truncate(what + " 的数量超过上限，已截断");
    }
    for (std::size_t i = 0; i < count; ++i) {
        out.push_back(textValueOf(value[i]));
    }
    return out;
}

std::vector<ControlOption> optionsOf(const Json& value, const Ctx& ctx, const std::string& what) {
    std::vector<ControlOption> out;
    if (!value.is_array()) {
        return out;
    }
    const std::size_t count = clampCount(value.size(), ctx.limits->maxItems);
    if (count < value.size()) {
        ctx.truncate(what + " 的候选项超过上限，已截断");
    }
    for (std::size_t i = 0; i < count; ++i) {
        const Json& node = value[i];
        ControlOption option;
        if (node.is_object()) {
            if (node.contains("value")) {
                option.valueJson = jsonText(node["value"]);
            }
            option.label = textValueOf(node["label"]);
            option.color  = fieldColor(node, "color", "");
        } else {
            option.valueJson = jsonText(node);
            option.label     = textValueOf(node);
        }
        out.push_back(std::move(option));
    }
    return out;
}

/// 列表项数组（`listItems`）：非对象元素记提示后跳过
std::vector<ListItem> listItemsOf(const Json& value, const Ctx& ctx, const std::string& what) {
    std::vector<ListItem> out;
    if (!value.is_array()) {
        return out;
    }
    const std::size_t count = clampCount(value.size(), ctx.limits->maxItems);
    if (count < value.size()) {
        ctx.truncate(what + " 的条目超过上限，已截断");
    }
    out.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const Json& node = value[i];
        if (!node.is_object()) {
            ctx.warn(what + "[" + std::to_string(i) + "] 不是对象，已跳过");
            continue;
        }
        ListItem listItem;
        listItem.id       = fieldString(node, "id");
        listItem.title    = textValueOf(node["title"]);
        listItem.subtitle = textValueOf(node["subtitle"]);
        listItem.trailing = textValueOf(node["trailing"]);
        listItem.image    = fieldString(node, "image");
        listItem.icon     = fieldString(node, "icon");
        listItem.color     = fieldColor(node, "color");
        listItem.selected = fieldBool(node, "selected", false);
        listItem.path     = fieldString(node, "path");
        listItem.isDir    = fieldBool(node, "isDir", false);
        // 属性绑定：写成 { "$bind": … } 的字段不取值，留给客户端求值
        collectStructBindings(node, listItem.binds, ctx.report,
                              what + "[" + std::to_string(i) + "]");
        // 附加数据按原文携带（客户端自己解释），与 shader 的 argsJson 同一套写法
        if (fieldHas(node, "data")) {
            listItem.dataJson = jsonText(node["data"]);
        }
        // 自定义内容算第 1 层（列表块自身是第 0 层）
        listItem.custom = parseChildren(node["custom"], ctx, 0,
                                        what + "[" + std::to_string(i) + "].custom");
        listItem.action = actionOf(node["action"]);
        out.push_back(std::move(listItem));
    }
    return out;
}

/// 菜单项数组（`menuItems`）：非对象元素记提示后跳过
std::vector<MenuItem> menuItemsOf(const Json& value, const Ctx& ctx, const std::string& what) {
    std::vector<MenuItem> out;
    if (!value.is_array()) {
        return out;
    }
    const std::size_t count = clampCount(value.size(), ctx.limits->maxItems);
    if (count < value.size()) {
        ctx.truncate(what + " 的条目超过上限，已截断");
    }
    out.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const Json& node = value[i];
        if (!node.is_object()) {
            ctx.warn(what + "[" + std::to_string(i) + "] 不是对象，已跳过");
            continue;
        }
        MenuItem menuItem;
        menuItem.title  = textValueOf(node["title"]);
        menuItem.icon   = fieldString(node, "icon");
        menuItem.action = actionOf(node["action"]);
        collectStructBindings(node, menuItem.binds, ctx.report,
                              what + "[" + std::to_string(i) + "]");
        out.push_back(std::move(menuItem));
    }
    return out;
}

std::vector<Threshold> thresholdsOf(const Json& value, const Ctx& ctx, const std::string& what) {
    std::vector<Threshold> out;
    if (!value.is_array()) {
        return out;
    }
    const std::size_t count = clampCount(value.size(), ctx.limits->maxItems);
    if (count < value.size()) {
        ctx.truncate(what + " 的阈值超过上限，已截断");
    }
    for (std::size_t i = 0; i < count; ++i) {
        const Json& node = value[i];
        if (!node.is_object()) {
            continue;
        }
        Threshold threshold;
        threshold.at   = fieldNumber(node, "at", 0.0);
        threshold.color = fieldColor(node, "color", "accent");
        out.push_back(std::move(threshold));
    }
    return out;
}

std::vector<double> numbersOf(const Json& value, const Ctx& ctx, const std::string& what) {
    std::vector<double> out;
    if (!value.is_array()) {
        return out;
    }
    const std::size_t count = clampCount(value.size(), ctx.limits->maxDataPoints);
    if (count < value.size()) {
        ctx.truncate(what + " 的数据点超过上限，已截断");
    }
    out.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        if (value[i].is_number()) {
            out.push_back(value[i].get<double>());
        }
    }
    return out;
}

std::vector<std::string> colorsOf(const Json& value, const Ctx& ctx, const std::string& what) {
    std::vector<std::string> out;
    if (!value.is_array()) {
        return out;
    }
    const std::size_t count = clampCount(value.size(), ctx.limits->maxItems);
    if (count < value.size()) {
        ctx.truncate(what + " 的配色数量超过上限，已截断");
    }
    for (std::size_t i = 0; i < count; ++i) {
        const std::string raw = value[i].is_string() ? std::string(value[i].get_string_view()) : "";
        std::string_view  normalized =
            detail::enumNormalize(PLUGINXX_UI_ENUM(gen::kEnumColor), raw);
        if (normalized.empty()) {
            normalized = clientColorNormalize(raw);
        }
        if (!normalized.empty()) {
            out.emplace_back(normalized);
        }
    }
    return out;
}

std::vector<KeyValuePair> pairsOf(const Json& value, const Ctx& ctx, const std::string& what) {
    std::vector<KeyValuePair> out;
    if (!value.is_array()) {
        return out;
    }
    const std::size_t count = clampCount(value.size(), ctx.limits->maxItems);
    if (count < value.size()) {
        ctx.truncate(what + " 的条目超过上限，已截断");
    }
    for (std::size_t i = 0; i < count; ++i) {
        const Json& node = value[i];
        if (!node.is_object()) {
            continue;
        }
        KeyValuePair pair;
        pair.key   = textValueOf(node["k"]);
        pair.value = textValueOf(node["v"]);
        pair.kColor = fieldColor(node, "kColor", "");
        pair.vColor = fieldColor(node, "vColor", "");
        collectStructBindings(node, pair.binds, ctx.report,
                              what + "[" + std::to_string(i) + "]");
        out.push_back(std::move(pair));
    }
    return out;
}

std::vector<TableColumn> columnsOf(const Json& value, const Ctx& ctx, const std::string& what) {
    std::vector<TableColumn> out;
    if (!value.is_array()) {
        return out;
    }
    const std::size_t count =
        clampCount(value.size(), ctx.limits->maxTableColumns);
    if (count < value.size()) {
        ctx.truncate(what + " 的列数超过上限 " + std::to_string(ctx.limits->maxTableColumns) +
                     "，已截断");
    }
    for (std::size_t i = 0; i < count; ++i) {
        const Json& node = value[i];
        TableColumn column;
        if (node.is_object()) {
            column.title = textValueOf(node["title"]);
            column.align = fieldEnum(node, "align", PLUGINXX_UI_ENUM(gen::kEnumAlignH), "start");
            if (fieldHas(node, "width")) {
                column.width = sizeValueOf(node["width"], ctx.report, what + "[" +
                                                                    std::to_string(i) + "].width");
            }
            column.color = fieldColor(node, "color", "");
            collectStructBindings(node, column.binds, ctx.report,
                                  what + "[" + std::to_string(i) + "]");
        } else {
            column.title = textValueOf(node);
        }
        out.push_back(std::move(column));
    }
    return out;
}

std::vector<std::vector<TableCell>> rowsOf(const Json& value, const Ctx& ctx,
                                           const std::string& what) {
    std::vector<std::vector<TableCell>> out;
    if (!value.is_array()) {
        return out;
    }
    const std::size_t count = clampCount(value.size(), ctx.limits->maxTableRows);
    if (count < value.size()) {
        ctx.truncate(what + " 的行数超过上限 " + std::to_string(ctx.limits->maxTableRows) +
                     "，已截断");
    }
    for (std::size_t i = 0; i < count; ++i) {
        const Json& row = value[i];
        std::vector<TableCell> cells;
        if (row.is_array()) {
            const std::size_t cellCount =
                clampCount(row.size(), ctx.limits->maxTableColumns);
            if (cellCount < row.size()) {
                ctx.truncate(what + "[" + std::to_string(i) + "] 的单元格超过列数上限，已截断");
            }
            for (std::size_t c = 0; c < cellCount; ++c) {
                const Json& node       = row[c];
                TableCell   cell;
                if (node.is_object()) {
                    cell.text   = textValueOf(node["text"]);
                    cell.color   = fieldColor(node, "color", "");
                    cell.action = actionOf(node["action"]);
                    collectStructBindings(
                        node,
                        cell.binds,
                        ctx.report,
                        what + "[" + std::to_string(i) + "][" + std::to_string(c) + "]"
                    );
                } else {
                    cell.text = textValueOf(node);
                }
                cells.push_back(std::move(cell));
            }
        }
        out.push_back(std::move(cells));
    }
    return out;
}

TreeNode parseTreeNode(const Json& node, const Ctx& ctx, const int depth,
                       std::size_t* budget) {
    TreeNode out;
    if (!node.is_object() || *budget == 0) {
        return out;
    }
    --(*budget);
    out.label    = textValueOf(node["label"]);
    out.color     = fieldColor(node, "color", "");
    out.action   = actionOf(node["action"]);
    collectStructBindings(node, out.binds, ctx.report, "树节点");
    if (node.contains("children") && node["children"].is_array() &&
        (ctx.limits->maxDepth <= 0 || depth < ctx.limits->maxDepth)) {
        const std::size_t count =
            clampCount(node["children"].size(), ctx.limits->maxItems);
        if (count < node["children"].size()) {
            ctx.truncate("树节点的子节点超过上限，已截断");
        }
        for (std::size_t i = 0; i < count; ++i) {
            out.children.push_back(parseTreeNode(node["children"][i], ctx, depth + 1, budget));
        }
    }
    return out;
}

std::vector<TreeNode> nodesOf(const Json& value, const Ctx& ctx, const std::string& what) {
    std::vector<TreeNode> out;
    if (!value.is_array()) {
        return out;
    }
    /// 节点总数上限：0 = 不限制
    std::size_t budget = ctx.limits->maxTreeNodes > 0
                             ? ctx.limits->maxTreeNodes
                             : (std::numeric_limits<std::size_t>::max)();
    const std::size_t count = clampCount(value.size(), ctx.limits->maxItems);
    if (count < value.size()) {
        ctx.truncate(what + " 的节点超过上限，已截断");
    }
    for (std::size_t i = 0; i < count && budget > 0; ++i) {
        out.push_back(parseTreeNode(value[i], ctx, 0, &budget));
    }
    if (budget == 0) {
        ctx.truncate(what + " 的节点总数超过上限 " + std::to_string(ctx.limits->maxTreeNodes) +
                     "，已截断");
    }
    return out;
}

/// 每帧值的值位置（第一版支持的属性名，就是 schema 字段名）
///
/// 不按块类型区分：写了节点就记下来，客户端支持哪些字段由渲染层决定
/// （不支持的字段求到值也不用）。
constexpr std::string_view kNodeAttrs[] = {
    "value",   "text",  "color",  "visible", "width",
    "height",  "size",  "gap",    "opacity", "blur",
};

/// 收集一个块上的每帧值（节点原文原样保存，构建期不解析内部）
void collectNodes(const Json& json, Item& item) {
    for (const std::string_view attr : kNodeAttrs) {
        const std::string key(attr);
        if (!json.contains(key)) {
            continue;
        }
        const Json& value = json[key];
        if (!isValueNodeJson(value)) {
            continue;
        }
        item.valueNodes.push_back(AttrNode{key, value.dump()});
    }
}

/// 收集一个块上的属性绑定（任意 kind 都可写，与字段名一致）
void collectBindings(const Json& json, Item& item, ParseReport* report) {    for (auto it = json.begin(); it != json.end(); ++it) {
        AttrBind bind;
        if (!bindingOf(it.value(), bind, report, std::string{item.kind} + "." + it.key())) {
            continue;
        }
        bind.attr = it.key();
        item.binds.push_back(std::move(bind));
    }
}

/// 解析一个块
Item parseBlockImpl(const Json& json, const Ctx& ctx, const int depth) {
    Item item;
    if (!json.is_object()) {
        // 非对象既不是块也不是文本：返回未识别的空块（客户端跳过）
        item.kind  = "Text";
        item.known = false;
        return item;
    }

    const std::string rawKind(fieldString(json, "kind"));
    const ClientDefinition& client = clientDefinition();
    const ClientBlockMeta* clientMeta = client.metaOf(rawKind);
    const std::string_view canonical =
        clientMeta != nullptr ? clientMeta->kind : canonicalKind(rawKind);
    if (canonical.empty()) {
        item.kind     = rawKind.empty() ? "Text" : rawKind;
        item.known    = false;
        // 别的客户端的块：整块忽略（不是“本客户端不支持”），不参与降级
        item.foreign  = client.isForeign(rawKind);
        item.fallback = fieldString(json, "fallback");
        return item;
    }
    item.kind = std::string(canonical);

    // 每帧值：值位置写成节点时记下来（字段照常解析，保持字面量或默认值）
    collectNodes(json, item);

    item.id       = fieldString(json, "id");
    item.fallback = fieldString(json, "fallback");
    item.action   = actionOf(json["action"]);
    // 公共字段 `visible`：只取字面量；写成绑定（{"$bind": …}）时由 collectBindings 记下，
    // 字段保持默认值，客户端求值后写回
    item.visible = fieldBool(json, "visible", true);
    // 属性绑定与 kind 无关：凡是值写成 {"$bind": …} 的键都记下来，字段保持默认值
    collectBindings(json, item, ctx.report);

    if (fieldHas(json, "text")) {
        const Json& raw = json["text"];
        if (raw.is_string()) {
            item.text.fallback = clampTextBytes(raw.get_string_view(), ctx.limits->maxTextBytes);
        } else {
            item.text = textValueOf(raw);
        }
    }
    if (ctx.limits->maxTextBytes > 0 &&
        item.text.fallback.size() > ctx.limits->maxTextBytes) {
        item.text.fallback = clampTextBytes(item.text.fallback, ctx.limits->maxTextBytes);
        ctx.truncate("文本超过长度上限，已截断");
    }

    // 客户端专属块：公共字段已经写好，其余字段按定义里的字段表解析
    if (clientMeta != nullptr) {
        parseClientFields(*clientMeta, json, item, *ctx.limits, ctx.report, depth);
        return item;
    }

    if (canonical == "Text") {
        item.textType = fieldEnum(json, "type", PLUGINXX_UI_ENUM(gen::kEnumTextType), "body");
        item.color     = fieldColor(json, "color");
        item.bold     = fieldBool(json, "bold", false);
        item.dim      = fieldBool(json, "dim", false);
        item.mono     = fieldBool(json, "mono", false);
        item.wrap     = fieldBool(json, "wrap", true);
        item.maxLines = static_cast<int>(fieldNumber(json, "maxLines", 0.0));
        item.align    = fieldEnum(json, "align", PLUGINXX_UI_ENUM(gen::kEnumAlignH), "start");
        return item;
    }
    if (canonical == "Divider") {
        return item;
    }
    if (canonical == "Gap") {
        item.size = fieldHas(json, "size")
                        ? sizeValueOf(json["size"], ctx.report, "Gap.size")
                        : SizeValue::autoValue();
        return item;
    }
    if (canonical == "Button") {
        item.label     = textValueOf(json["label"]);
        item.variant   = fieldEnum(json, "variant", PLUGINXX_UI_ENUM(gen::kEnumButtonVariant),
                                   "normal");
        item.highlight = fieldBool(json, "highlight", false);
        item.icon      = fieldString(json, "icon");
        item.glyph     = fieldString(json, "glyph");
        // 不写 color 就是空串（按主题取色）；写了就用它当内容色
        item.color     = fieldColor(json, "color", "");
        item.size      = fieldHas(json, "size")
                             ? sizeValueOf(json["size"], ctx.report, "Button.size")
                             : SizeValue::autoValue();
        item.disabled  = fieldBool(json, "disabled", false);
        return item;
    }
    if (canonical == "Block") {
        item.title   = textValueOf(json["title"]);
        item.variant = fieldEnum(json, "variant", PLUGINXX_UI_ENUM(gen::kEnumBlockVariant), "card");
        if (fieldHas(json, "padding")) {
            item.padding    = edgesOf(json["padding"], ctx.report, "Block.padding");
            item.hasPadding = true;
        }
        if (fieldHas(json, "margin")) {
            item.margin    = edgesOf(json["margin"], ctx.report, "Block.margin");
            item.hasMargin = true;
        }
        item.children = parseSingleChild(json, ctx, depth, "Block.child");
        return item;
    }
    if (canonical == "Row" || canonical == "Column") {
        if (fieldHas(json, "gap")) {
            item.gap    = sizeValueOf(json["gap"], ctx.report, item.kind + ".gap");
            item.hasGap = true;
        }
        item.main     = fieldEnum(json, "main", PLUGINXX_UI_ENUM(gen::kEnumMainAxis), "start");
        item.cross    = fieldEnum(json, "cross", PLUGINXX_UI_ENUM(gen::kEnumAlignHV), "start");
        item.children = parseChildren(json["children"], ctx, depth, item.kind + ".children");
        return item;
    }
    if (canonical == "Expanded" || canonical == "Spacer") {
        item.flex = static_cast<int>(fieldNumber(json, "flex", 1.0));
        if (item.flex < 1) {
            ctx.warn(item.kind + ".flex 小于 1 没有意义，按 1 处理");
            item.flex = 1;
        }
        if (canonical == "Expanded") {
            item.children = parseSingleChild(json, ctx, depth, "Expanded.child");
        }
        return item;
    }
    if (canonical == "SizedBox") {
        if (fieldHas(json, "width")) {
            item.width = sizeValueOf(json["width"], ctx.report, "SizedBox.width");
        }
        if (fieldHas(json, "height")) {
            item.height = sizeValueOf(json["height"], ctx.report, "SizedBox.height");
        }
        item.aspect   = fieldNumber(json, "aspect", 0.0);
        item.children = parseSingleChild(json, ctx, depth, "SizedBox.child");
        return item;
    }
    if (canonical == "Padding") {
        item.padding    = edgesOf(json["padding"], ctx.report, "Padding.padding");
        item.hasPadding = true;
        item.children   = parseSingleChild(json, ctx, depth, "Padding.child");
        return item;
    }
    if (canonical == "Align") {
        item.align    = fieldEnum(json, "align", PLUGINXX_UI_ENUM(gen::kEnumAlignHV), "center");
        item.vertical = fieldEnum(json, "vertical", PLUGINXX_UI_ENUM(gen::kEnumAlignHV), "center");
        item.children = parseSingleChild(json, ctx, depth, "Align.child");
        return item;
    }
    if (canonical == "Collapse") {
        item.title    = textValueOf(json["title"]);
        item.expanded = fieldBool(json, "expanded", true);
        item.loading  = fieldBool(json, "loading", false);
        item.children = parseSingleChild(json, ctx, depth, "Collapse.child");
        return item;
    }
    if (canonical == "Spinner") {
        item.active     = fieldBool(json, "active", true);
        item.intervalMs = static_cast<int>(fieldNumber(json, "intervalMs", 0.0));
        item.color      = fieldColor(json, "color", "hint");
        return item;
    }
    if (canonical == "ThemeScope") {
        // data 的意思由客户端定义（客户端的配色规格在它自己的仓库里）
        if (fieldHas(json, "data")) {
            item.themeDataJson = jsonText(json["data"]);
        }
        item.children = parseSingleChild(json, ctx, depth, "ThemeScope.child");
        return item;
    }
    if (canonical == "ValueScope") {
        // 值的意思由客户端解释（可写值的状态与写入动作都在客户端）
        if (fieldHas(json, "values")) {
            item.valueScopeValuesJson = jsonText(json["values"]);
        }
        item.children = parseSingleChild(json, ctx, depth, "ValueScope.child");
        return item;
    }
    if (canonical == "GestureDetector") {
        item.behavior      = fieldEnum(json, "behavior", PLUGINXX_UI_ENUM(gen::kEnumHitTestBehavior),
                                       "opaque");
        item.onTapDown     = actionOf(json["onTapDown"]);
        item.onTapUp       = actionOf(json["onTapUp"]);
        item.onTapCancel   = actionOf(json["onTapCancel"]);
        item.onTap         = actionOf(json["onTap"]);
        item.onDoubleTapDown   = actionOf(json["onDoubleTapDown"]);
        item.onDoubleTapCancel = actionOf(json["onDoubleTapCancel"]);
        item.onDoubleTap       = actionOf(json["onDoubleTap"]);
        item.onLongPressDown       = actionOf(json["onLongPressDown"]);
        item.onLongPressCancel     = actionOf(json["onLongPressCancel"]);
        item.onLongPressStart      = actionOf(json["onLongPressStart"]);
        item.onLongPressMoveUpdate = actionOf(json["onLongPressMoveUpdate"]);
        item.onLongPressUp         = actionOf(json["onLongPressUp"]);
        item.onLongPressEnd        = actionOf(json["onLongPressEnd"]);
        item.onLongPress           = actionOf(json["onLongPress"]);
        item.onSecondaryTapDown   = actionOf(json["onSecondaryTapDown"]);
        item.onSecondaryTapUp     = actionOf(json["onSecondaryTapUp"]);
        item.onSecondaryTapCancel = actionOf(json["onSecondaryTapCancel"]);
        item.onSecondaryTap       = actionOf(json["onSecondaryTap"]);
        item.onTapMove                      = actionOf(json["onTapMove"]);
        item.onTertiaryTapDown              = actionOf(json["onTertiaryTapDown"]);
        item.onTertiaryTapUp                = actionOf(json["onTertiaryTapUp"]);
        item.onTertiaryTapCancel            = actionOf(json["onTertiaryTapCancel"]);
        item.onSecondaryLongPressDown       = actionOf(json["onSecondaryLongPressDown"]);
        item.onSecondaryLongPressCancel     = actionOf(json["onSecondaryLongPressCancel"]);
        item.onSecondaryLongPressStart      = actionOf(json["onSecondaryLongPressStart"]);
        item.onSecondaryLongPressMoveUpdate = actionOf(json["onSecondaryLongPressMoveUpdate"]);
        item.onSecondaryLongPressUp         = actionOf(json["onSecondaryLongPressUp"]);
        item.onSecondaryLongPressEnd        = actionOf(json["onSecondaryLongPressEnd"]);
        item.onSecondaryLongPress           = actionOf(json["onSecondaryLongPress"]);
        item.onTertiaryLongPressDown        = actionOf(json["onTertiaryLongPressDown"]);
        item.onTertiaryLongPressCancel      = actionOf(json["onTertiaryLongPressCancel"]);
        item.onTertiaryLongPressStart       = actionOf(json["onTertiaryLongPressStart"]);
        item.onTertiaryLongPressMoveUpdate  = actionOf(json["onTertiaryLongPressMoveUpdate"]);
        item.onTertiaryLongPressUp          = actionOf(json["onTertiaryLongPressUp"]);
        item.onTertiaryLongPressEnd         = actionOf(json["onTertiaryLongPressEnd"]);
        item.onTertiaryLongPress            = actionOf(json["onTertiaryLongPress"]);
        item.onVerticalDragDown             = actionOf(json["onVerticalDragDown"]);
        item.onVerticalDragStart            = actionOf(json["onVerticalDragStart"]);
        item.onVerticalDragUpdate           = actionOf(json["onVerticalDragUpdate"]);
        item.onVerticalDragEnd              = actionOf(json["onVerticalDragEnd"]);
        item.onVerticalDragCancel           = actionOf(json["onVerticalDragCancel"]);
        item.onHorizontalDragDown           = actionOf(json["onHorizontalDragDown"]);
        item.onHorizontalDragStart          = actionOf(json["onHorizontalDragStart"]);
        item.onHorizontalDragUpdate         = actionOf(json["onHorizontalDragUpdate"]);
        item.onHorizontalDragEnd            = actionOf(json["onHorizontalDragEnd"]);
        item.onHorizontalDragCancel         = actionOf(json["onHorizontalDragCancel"]);
        item.onPanDown                      = actionOf(json["onPanDown"]);
        item.onPanStart                     = actionOf(json["onPanStart"]);
        item.onPanUpdate                    = actionOf(json["onPanUpdate"]);
        item.onPanEnd                       = actionOf(json["onPanEnd"]);
        item.onPanCancel                    = actionOf(json["onPanCancel"]);
        item.onScaleStart                   = actionOf(json["onScaleStart"]);
        item.onScaleUpdate                  = actionOf(json["onScaleUpdate"]);
        item.onScaleEnd                     = actionOf(json["onScaleEnd"]);
        item.onForcePressStart              = actionOf(json["onForcePressStart"]);
        item.onForcePressPeak               = actionOf(json["onForcePressPeak"]);
        item.onForcePressUpdate             = actionOf(json["onForcePressUpdate"]);
        item.onForcePressEnd                = actionOf(json["onForcePressEnd"]);
        item.children = parseSingleChild(json, ctx, depth, "GestureDetector.child");
        return item;
    }
    if (canonical == "GestureListener") {
        item.behavior = fieldEnum(json, "behavior", PLUGINXX_UI_ENUM(gen::kEnumHitTestBehavior),
                                  "opaque");
        item.onPointerDown           = actionOf(json["onPointerDown"]);
        item.onPointerMove           = actionOf(json["onPointerMove"]);
        item.onPointerUp             = actionOf(json["onPointerUp"]);
        item.onPointerCancel         = actionOf(json["onPointerCancel"]);
        item.onPointerHover          = actionOf(json["onPointerHover"]);
        item.onPointerSignal         = actionOf(json["onPointerSignal"]);
        item.onPointerPanZoomStart   = actionOf(json["onPointerPanZoomStart"]);
        item.onPointerPanZoomUpdate  = actionOf(json["onPointerPanZoomUpdate"]);
        item.onPointerPanZoomEnd     = actionOf(json["onPointerPanZoomEnd"]);
        item.children = parseSingleChild(json, ctx, depth, "GestureListener.child");
        return item;
    }
    if (canonical == "MouseRegion") {
        item.cursor  = fieldEnum(json, "cursor", PLUGINXX_UI_ENUM(gen::kEnumMouseCursor), "defer");
        item.opaque  = fieldBool(json, "opaque", true);
        item.onEnter = actionOf(json["onEnter"]);
        item.onExit  = actionOf(json["onExit"]);
        item.onHover = actionOf(json["onHover"]);
        item.children = parseSingleChild(json, ctx, depth, "MouseRegion.child");
        return item;
    }
    if (canonical == "KV") {
        item.pairs    = pairsOf(json["pairs"], ctx, "KV.pairs");
        item.sep      = fieldHas(json, "sep") ? fieldString(json, "sep") : std::string(" : ");
        item.keyWidth = fieldHas(json, "keyWidth")
                            ? sizeValueOf(json["keyWidth"], ctx.report, "KV.keyWidth")
                            : SizeValue::autoValue();
        return item;
    }
    if (canonical == "Table") {
        item.header  = fieldBool(json, "header", true);
        item.columns = columnsOf(json["columns"], ctx, "Table.columns");
        item.rows    = rowsOf(json["rows"], ctx, "Table.rows");
        return item;
    }
    if (canonical == "Tree") {
        item.connector = fieldBool(json, "connector", true);
        item.nodes     = nodesOf(json["nodes"], ctx, "Tree.nodes");
        return item;
    }
    if (canonical == "Progress") {
        item.value     = fieldNumber(json, "value", 0.0);
        item.total     = fieldNumber(json, "total", 100.0);
        item.label     = textValueOf(json["label"]);
        item.unit      = fieldHas(json, "unit") ? fieldString(json, "unit") : std::string("%");
        item.showValue = fieldBool(json, "showValue", true);
        item.color      = fieldColor(json, "color", "accent");
        item.thresholds = thresholdsOf(json["thresholds"], ctx, "Progress.thresholds");
        if (fieldHas(json, "width")) {
            item.width = sizeValueOf(json["width"], ctx.report, "Progress.width");
        }
        return item;
    }
    if (canonical == "Badge") {
        item.color = fieldColor(json, "color", "accent");
        return item;
    }
    if (canonical == "Control") {
        item.control   = fieldEnum(json, "control", PLUGINXX_UI_ENUM(gen::kEnumControlKind), "");
        item.label     = textValueOf(json["label"]);
        item.help      = textValueOf(json["help"]);
        item.options   = optionsOf(json["options"], ctx, "Control.options");
        item.valueJson = fieldHas(json, "value") ? jsonText(json["value"]) : std::string();
        item.disabled  = fieldBool(json, "disabled", false);
        item.integer   = fieldBool(json, "integer", false);
        item.multiline = fieldBool(json, "multiline", false);
        if (fieldHas(json, "min")) {
            item.hasMin   = true;
            item.minValue = fieldNumber(json, "min", 0.0);
        }
        if (fieldHas(json, "max")) {
            item.hasMax   = true;
            item.maxValue = fieldNumber(json, "max", 0.0);
        }
        if (fieldHas(json, "step")) {
            item.hasStep = true;
            item.step    = fieldNumber(json, "step", 0.0);
        }
        return item;
    }
    if (canonical == "Markdown") {
        const std::string_view source =
            json["text"].is_string() ? json["text"].get_string_view() : std::string_view{};
        item.markdown = clampTextBytes(source, ctx.limits->maxTextBytes);
        if (item.markdown.size() < source.size()) {
            ctx.truncate("Markdown 文本超过长度上限，已截断");
        }
        return item;
    }
    if (canonical == "Icon") {
        item.icon  = fieldString(json, "name");
        item.glyph = fieldString(json, "glyph");
        item.color  = fieldColor(json, "color");
        item.alt   = textValueOf(json["alt"]);
        if (fieldHas(json, "size")) {
            item.size = sizeValueOf(json["size"], ctx.report, "Icon.size");
        }
        return item;
    }
    if (canonical == "Stack") {
        item.align    = fieldEnum(json, "align", PLUGINXX_UI_ENUM(gen::kEnumAlignHV), "start");
        item.vertical = fieldEnum(json, "vertical", PLUGINXX_UI_ENUM(gen::kEnumAlignHV), "start");
        item.children = parseChildren(json["children"], ctx, depth, "Stack.children");
        return item;
    }
    if (canonical == "Image") {
        item.source   = fieldHas(json, "source") ? fieldString(json, "source") : std::string("file");
        item.src      = fieldString(json, "src");
        item.aspect   = fieldNumber(json, "aspect", 0.0);
        item.radius   = fieldNumber(json, "radius", 0.0);
        // 模糊与不透明度：写错值只退化成边界值（NaN 与负数按 0、超过上限按上限）
        const double blurValue = fieldNumber(json, "blur", 0.0);
        item.blur    = (blurValue >= 0.0) ? ((blurValue <= 64.0) ? blurValue : 64.0) : 0.0;
        const double opacityValue = fieldNumber(json, "opacity", 1.0);
        item.opacity = (opacityValue >= 0.0) ? ((opacityValue <= 1.0) ? opacityValue : 1.0) : 0.0;
        item.fit      = fieldEnum(json, "fit", PLUGINXX_UI_ENUM(gen::kEnumImageFit), "contain");
        item.alt      = textValueOf(json["alt"]);
        if (fieldHas(json, "width")) {
            item.width = sizeValueOf(json["width"], ctx.report, "Image.width");
        }
        if (fieldHas(json, "height")) {
            item.height = sizeValueOf(json["height"], ctx.report, "Image.height");
        }
        return item;
    }
    if (canonical == "Sparkline") {
        item.data       = numbersOf(json["data"], ctx, "Sparkline.data");
        item.glyphHeight = static_cast<int>(fieldNumber(json, "height", 1.0));
        item.glyphStyle = fieldEnum(json, "glyphStyle", PLUGINXX_UI_ENUM(gen::kEnumSparkStyle),
                                    "block");
        item.color       = fieldColor(json, "color", "accent");
        item.showLast   = fieldBool(json, "showLast", true);
        item.colors     = colorsOf(json["colors"], ctx, "Sparkline.colors");
        if (fieldHas(json, "min")) {
            item.hasMin   = true;
            item.minValue = fieldNumber(json, "min", 0.0);
        }
        if (fieldHas(json, "max")) {
            item.hasMax   = true;
            item.maxValue = fieldNumber(json, "max", 0.0);
        }
        return item;
    }
    if (canonical == "ListViewBase" || canonical == "ListView") {
        item.items     = listItemsOf(json["items"], ctx, item.kind + ".items");
        item.layout    = fieldEnum(json, "layout", PLUGINXX_UI_ENUM(gen::kEnumListLayout), "auto");
        item.variant   = fieldEnum(json, "variant", PLUGINXX_UI_ENUM(gen::kEnumListVariant), "card");
        if (fieldHas(json, "height")) {
            item.height = sizeValueOf(json["height"], ctx.report, item.kind + ".height");
        }
        if (fieldHas(json, "padding")) {
            item.padding    = edgesOf(json["padding"], ctx.report, item.kind + ".padding");
            item.hasPadding = true;
        }
        item.headerBlocks = parseChildren(json["header"], ctx, depth, item.kind + ".header");
        item.footerBlocks = parseChildren(json["footer"], ctx, depth, item.kind + ".footer");
        item.emptyText    = textValueOf(json["emptyText"]);
        item.itemAction   = actionOf(json["itemAction"]);
        if (canonical == "ListView") {
            item.toolbar = parseChildren(json["toolbar"], ctx, depth, "ListView.toolbar");
            item.menu     = menuItemsOf(json["menu"], ctx, "ListView.menu");
            item.itemMenu = menuItemsOf(json["itemMenu"], ctx, "ListView.itemMenu");
            item.editAction           = actionOf(json["editAction"]);
            item.saveAction           = actionOf(json["saveAction"]);
            item.addAction            = actionOf(json["addAction"]);
            item.removeAction         = actionOf(json["removeAction"]);
            item.removeCheckedAction  = actionOf(json["removeCheckedAction"]);
            item.positionAction       = actionOf(json["positionAction"]);
            item.refreshAction        = actionOf(json["refreshAction"]);
            item.loadMoreAction       = actionOf(json["loadMoreAction"]);
            item.removeTipTitle       = textValueOf(json["removeTipTitle"]);
            item.enableCheck          = fieldBool(json, "enableCheck", true);
            item.enableDrop           = fieldBool(json, "enableDrop", true);
            item.showCount            = fieldBool(json, "showCount", false);
        }
        return item;
    }
    if (canonical == "UISlot") {
        item.slot = fieldString(json, "slot");
        if (item.slot.empty()) {
            ctx.warn("UISlot 缺少 slot（插槽 id），这一块不渲染");
        }
        if (fieldHas(json, "args")) {
            item.slotArgsJson = jsonText(json["args"]);
        }
        // `fallback` 是一块（不是文本）：没有内容时画它
        item.slotFallback = parseSingleChildAt(json, ctx, depth, "fallback", "UISlot.fallback");
        return item;
    }
    return item;
}

} // namespace

const BlockMeta* findBlockMeta(const std::string_view kind) {
    if (kind.empty()) {
        return nullptr;
    }
    for (const BlockMeta& meta : gen::kBlockTable) {
        if (detail::iequals(meta.kind, kind)) {
            return &meta;
        }
    }
    return nullptr;
}

bool isKnownBlock(const std::string_view kind) {
    return findBlockMeta(kind) != nullptr;
}

std::string_view canonicalKind(const std::string_view kind) {
    if (kind.empty()) {
        return {};
    }
    // 客户端块优先（它由客户端定义提供）
    if (const ClientBlockMeta* client = clientDefinition().metaOf(kind); client != nullptr) {
        return client->kind;
    }
    const BlockMeta* meta = findBlockMeta(kind);
    return meta != nullptr ? meta->kind : std::string_view{};
}

Item parseBlock(const Json& json, const Limits& limits, ParseReport* report) {
    const Ctx ctx{&limits, report};
    return parseBlockImpl(json, ctx, 0);
}

std::vector<Item> parseBlocks(const Json& json, const Limits& limits, ParseReport* report) {
    const Ctx ctx{&limits, report};
    const Json* array = &json;
    if (json.is_object() && json.contains("blocks")) {
        array = &json["blocks"];
    }
    // 顶层块的父层记为 -1（顶层块自身算第 1 层）
    return parseChildren(*array, ctx, -1, "blocks");
}

Document parseDocument(const Json& json, const Limits& limits, ParseReport* report) {
    Document doc;
    const Ctx ctx{&limits, report};
    if (json.is_array()) {
        doc.blocks = parseChildren(json, ctx, -1, "blocks");
        return doc;
    }
    if (!json.is_object()) {
        return doc;
    }
    // 文档大小上限（按紧凑 JSON 的字节数计）
    if (limits.maxDocumentBytes > 0) {
        const std::string text = json.dump();
        if (text.size() > limits.maxDocumentBytes) {
            ctx.truncate("界面描述超过大小上限 " + std::to_string(limits.maxDocumentBytes) +
                         " 字节，已按上限解析");
        }
    }
    doc.title    = textValueOf(json["title"]);
    doc.subtitle = textValueOf(json["subtitle"]);
    // 广播表：名字 → 广播 id（绑定表达式里直接用这些名字）
    // - `broadcasts` 是新写法；`vars` 是旧键，仍能解析但记一条提示
    // - `local` 是保留名（主程序填的这份界面的信息），写了忽略
    const char* broadcastKey = nullptr;
    if (json.contains("broadcasts")) {
        broadcastKey = "broadcasts";
    } else if (json.contains("vars")) {
        broadcastKey = "vars";
        if (report != nullptr) {
            report->warn("界面顶层用了旧键 `vars`，已按 `broadcasts` 解析");
        }
    }
    if (broadcastKey != nullptr && json[broadcastKey].is_object()) {
        for (auto it = json[broadcastKey].begin(); it != json[broadcastKey].end(); ++it) {
            if (it.key() == "local") {
                if (report != nullptr) {
                    report->warn("broadcasts.local 是保留名（主程序填的界面信息），已忽略");
                }
                continue;
            }
            if (it.key().empty()) {
                if (report != nullptr) {
                    report->warn("broadcasts 里有空名字，已忽略");
                }
                continue;
            }
            if (it.value().is_string() && !it.value().get_string_view().empty()) {
                doc.broadcasts[it.key()] = std::string{it.value().get_string_view()};
            } else if (report != nullptr) {
                report->warn(
                    std::string{broadcastKey} + "." + it.key() +
                    " 应是广播 id（非空字符串），已忽略"
                );
            }
        }
    }
    if (json.contains("blocks")) {
        doc.blocks = parseChildren(json["blocks"], ctx, -1, "blocks");
    }
    return doc;
}

// ===== 序列化 =====

namespace {

Json textValueToJson(const TextValue& value) {
    // 还没求值的值位置：原样写回（主程序求值时再换）
    if (!value.rawJson.empty()) {
        try {
            return Json::parse(value.rawJson);
        } catch (...) {
            return Json(value.rawJson);
        }
    }
    const bool hasKey  = !value.key.empty();
    const bool hasArgs = !value.argsJson.empty();
    if (!hasKey && !hasArgs) {
        return Json(value.fallback);
    }
    Json out = Json::object();
    if (hasKey) {
        out["key"] = value.key;
    }
    if (!value.fallback.empty()) {
        out["fallback"] = value.fallback;
    }
    if (hasArgs) {
        try {
            out["args"] = Json::parse(value.argsJson);
        } catch (...) {
            // 参数文本不合法时忽略（解析阶段已经保证它是合法 JSON 的 dump）
        }
    }
    return out;
}

Json sizeValueToJson(const SizeValue& size) {
    switch (size.mode) {
        case SizeValue::Mode::Value:
            return Json(size.value);
        case SizeValue::Mode::Percent:
            return Json::object({{"percent", Json(size.value)}});
        case SizeValue::Mode::Auto:
        default:
            return Json("auto");
    }
}

Json edgesToJson(const Edges& edges) {
    return Json::object({
        {"left",   Json(edges.left)},
        {"top",    Json(edges.top)},
        {"right",  Json(edges.right)},
        {"bottom", Json(edges.bottom)},
    });
}

Json actionToJson(const Action& action) {
    switch (action.kind) {
        case Action::Kind::Call: {
            if (action.argsJson.empty() && action.timeoutMs <= 0) {
                return Json(action.name);
            }
            Json out = Json::object({{"kind", Json("call")}, {"name", Json(action.name)}});
            if (!action.argsJson.empty()) {
                try {
                    out["args"] = Json::parse(action.argsJson);
                } catch (...) {
                }
            }
            if (action.timeoutMs > 0) {
                out["timeoutMs"] = Json(action.timeoutMs);
            }
            return out;
        }
        case Action::Kind::Route:
            return Json::object({{"kind", Json("route")}, {"route", Json(action.route)}});
        case Action::Kind::None:
        default:
            return Json();
    }
}

Json dumpBlockImpl(const Item& item);

/// 属性绑定回写：属性名 → `{"$bind": {expr, fallback?, follow?, src?}}`
///
/// 块与列表项 / 表格 / 键值对这些非块结构共用同一种写法（客户端拿到 JSON 后仍需
/// 自己求值）。`follow` 为真、`src` 为空时不写，保持输出紧凑。
void dumpBindsInto(Json& out, const std::vector<AttrBind>& binds) {
    for (const AttrBind& bind : binds) {
        Json spec    = Json::object();
        spec["expr"] = bind.expr;
        if (!bind.src.empty()) {
            spec["src"] = bind.src;
        }
        if (!bind.fallbackJson.empty()) {
            try {
                spec["default"] = Json::parse(bind.fallbackJson);
            } catch (...) {
                // 字面量不是合法 JSON: 丢掉它（表达式才是主路，没有它也能用）
            }
        }
        if (!bind.follow) {
            spec["follow"] = false;
        }
        out[bind.attr] = Json::object({{"$bind", std::move(spec)}});
    }
}

/// 列表项 → JSON（没给的可选字段不输出）
Json dumpListItemImpl(const ListItem& listItem) {
    Json out     = Json::object();
    if (!listItem.id.empty()) {
        out["id"] = listItem.id;
    }
    out["title"] = textValueToJson(listItem.title);
    if (!listItem.subtitle.empty()) {
        out["subtitle"] = textValueToJson(listItem.subtitle);
    }
    if (!listItem.trailing.empty()) {
        out["trailing"] = textValueToJson(listItem.trailing);
    }
    if (!listItem.image.empty()) {
        out["image"] = listItem.image;
    }
    if (!listItem.icon.empty()) {
        out["icon"] = listItem.icon;
    }
    if (listItem.color != "normal") {
        out["color"] = listItem.color;
    }
    if (listItem.selected) {
        out["selected"] = true;
    }
    if (!listItem.path.empty()) {
        out["path"] = listItem.path;
    }
    if (listItem.isDir) {
        out["isDir"] = true;
    }
    if (!listItem.dataJson.empty()) {
        // 附加数据：原文解析回 JSON 后原样写回（解析不了就不写，不影响其余字段）
        try {
            out["data"] = Json::parse(listItem.dataJson);
        } catch (...) {
        }
    }
    if (!listItem.custom.empty()) {
        Json custom = Json::array();
        for (const Item& child : listItem.custom) {
            custom.push_back(dumpBlockImpl(child));
        }
        out["custom"] = std::move(custom);
    }
    if (!listItem.action.empty()) {
        out["action"] = actionToJson(listItem.action);
    }
    dumpBindsInto(out, listItem.binds);
    return out;
}

/// 菜单项 → JSON
Json dumpMenuItemImpl(const MenuItem& menuItem) {
    Json out     = Json::object();
    out["title"] = textValueToJson(menuItem.title);
    if (!menuItem.icon.empty()) {
        out["icon"] = menuItem.icon;
    }
    if (!menuItem.action.empty()) {
        out["action"] = actionToJson(menuItem.action);
    }
    dumpBindsInto(out, menuItem.binds);
    return out;
}

/// 树节点（递归）
Json dumpTreeNodeImpl(const TreeNode& node) {
    Json out      = Json::object();
    out["label"]  = textValueToJson(node.label);
    if (!node.color.empty()) {
        out["color"] = node.color;
    }
    if (!node.action.empty()) {
        out["action"] = actionToJson(node.action);
    }
    if (!node.children.empty()) {
        Json children = Json::array();
        for (const TreeNode& child : node.children) {
            children.push_back(dumpTreeNodeImpl(child));
        }
        out["children"] = children;
    }
    dumpBindsInto(out, node.binds);
    return out;
}

/// 单槽容器的子块（无子块时不输出）
void putChildren(Json& out, const std::vector<Item>& children) {
    if (children.empty()) {
        return;
    }
    Json array = Json::array();
    for (const Item& child : children) {
        array.push_back(dumpBlockImpl(child));
    }
    out["children"] = array;
}

/// 单块容器：子块写在 `child`（模型里的 Item::children 最多一项）
void putChild(Json& out, const std::vector<Item>& children) {
    if (children.empty()) {
        return;
    }
    out["child"] = dumpBlockImpl(children.front());
}

/// 手势块的动作字段（字段名 → 动作；空动作不写，与其它动作字段一致）
///
/// 三个手势块加起来有几十个回调字段，逐个写太啰嗦，这里用一张表统一输出。
void putActionFields(Json& out,
                     const std::vector<std::pair<std::string_view, const Action*>>& fields) {
    for (const auto& field : fields) {
        if (field.second->empty()) {
            continue;
        }
        out[std::string(field.first)] = actionToJson(*field.second);
    }
}

Json dumpBlockImpl(const Item& item) {
    Json out = Json::object();
    out["kind"] = item.kind;

    if (!item.known && !item.fallback.empty()) {
        out["fallback"] = item.fallback;
        return out;
    }
    if (!item.id.empty()) {
        out["id"] = item.id;
    }
    // 公共字段 `visible`：只在为假时输出（绑定的写法由 binds 原样回写）
    if (!item.visible) {
        out["visible"] = false;
    }

    const auto putText = [&out](const TextValue& value) {
        if (!value.empty()) {
            out["text"] = textValueToJson(value);
        }
    };
    const auto putLabel = [&out](const TextValue& value) {
        if (!value.empty()) {
            out["label"] = textValueToJson(value);
        }
    };

    // 客户端专属块：字段按定义里的字段表回写
    if (const ClientBlockMeta* meta = clientDefinition().metaOf(item.kind); meta != nullptr) {
        dumpClientFields(*meta, item, out);
    } else if (item.kind == "Text") {
        putText(item.text);
        out["type"] = item.textType;
        out["color"] = item.color;
        if (item.bold) {
            out["bold"] = true;
        }
        if (item.dim) {
            out["dim"] = true;
        }
        if (item.mono) {
            out["mono"] = true;
        }
        out["wrap"] = item.wrap;
        if (item.maxLines > 0) {
            out["maxLines"] = item.maxLines;
        }
        out["align"] = item.align;
    } else if (item.kind == "Gap") {
        out["size"] = sizeValueToJson(item.size);
    } else if (item.kind == "Button") {
        putLabel(item.label);
        out["variant"] = item.variant;
        if (!item.icon.empty()) {
            out["icon"] = item.icon;
        }
        if (!item.glyph.empty()) {
            out["glyph"] = item.glyph;
        }
        if (!item.color.empty()) {
            out["color"] = item.color;
        }
        if (!item.size.isAuto()) {
            out["size"] = sizeValueToJson(item.size);
        }
        if (item.highlight) {
            out["highlight"] = true;
        }
        if (item.disabled) {
            out["disabled"] = true;
        }
    } else if (item.kind == "Block") {
        if (!item.title.empty()) {
            out["title"] = textValueToJson(item.title);
        }
        out["variant"] = item.variant;
        if (item.hasPadding) {
            out["padding"] = edgesToJson(item.padding);
        }
        if (item.hasMargin) {
            out["margin"] = edgesToJson(item.margin);
        }
        putChild(out, item.children);
    } else if (item.kind == "Row" || item.kind == "Column") {
        if (item.hasGap) {
            out["gap"] = sizeValueToJson(item.gap);
        }
        out["main"]  = item.main;
        out["cross"] = item.cross;
        putChildren(out, item.children);
    } else if (item.kind == "Expanded" || item.kind == "Spacer") {
        out["flex"] = item.flex;
        if (item.kind == "Expanded") {
            putChild(out, item.children);
        }
    } else if (item.kind == "SizedBox") {
        if (!item.width.isAuto()) {
            out["width"] = sizeValueToJson(item.width);
        }
        if (!item.height.isAuto()) {
            out["height"] = sizeValueToJson(item.height);
        }
        if (item.aspect > 0.0) {
            out["aspect"] = item.aspect;
        }
        putChild(out, item.children);
    } else if (item.kind == "Padding") {
        out["padding"] = edgesToJson(item.padding);
        putChild(out, item.children);
    } else if (item.kind == "Align") {
        out["align"]    = item.align;
        out["vertical"] = item.vertical;
        putChild(out, item.children);
    } else if (item.kind == "Collapse") {
        if (!item.title.empty()) {
            out["title"] = textValueToJson(item.title);
        }
        out["expanded"] = item.expanded;
        if (item.loading) {
            out["loading"] = true;
        }
        putChild(out, item.children);
    } else if (item.kind == "Spinner") {
        if (!item.active) {
            out["active"] = false;
        }
        if (item.intervalMs > 0) {
            out["intervalMs"] = item.intervalMs;
        }
        if (item.color != "normal" && !item.color.empty()) {
            out["color"] = item.color;
        }
    } else if (item.kind == "ThemeScope") {
        if (!item.themeDataJson.empty()) {
            try {
                out["data"] = Json::parse(item.themeDataJson);
            } catch (...) {
            }
        }
        putChild(out, item.children);
    } else if (item.kind == "ValueScope") {
        if (!item.valueScopeValuesJson.empty()) {
            try {
                out["values"] = Json::parse(item.valueScopeValuesJson);
            } catch (...) {
            }
        }
        putChild(out, item.children);
    } else if (item.kind == "GestureDetector") {
        if (item.behavior != "opaque") {
            out["behavior"] = item.behavior;
        }
        putActionFields(out, {
            {"onTapDown", &item.onTapDown},
            {"onTapUp", &item.onTapUp},
            {"onTapCancel", &item.onTapCancel},
            {"onTap", &item.onTap},
            {"onDoubleTapDown", &item.onDoubleTapDown},
            {"onDoubleTapCancel", &item.onDoubleTapCancel},
            {"onDoubleTap", &item.onDoubleTap},
            {"onLongPressDown", &item.onLongPressDown},
            {"onLongPressCancel", &item.onLongPressCancel},
            {"onLongPressStart", &item.onLongPressStart},
            {"onLongPressMoveUpdate", &item.onLongPressMoveUpdate},
            {"onLongPressUp", &item.onLongPressUp},
            {"onLongPressEnd", &item.onLongPressEnd},
            {"onLongPress", &item.onLongPress},
            {"onSecondaryTapDown", &item.onSecondaryTapDown},
            {"onSecondaryTapUp", &item.onSecondaryTapUp},
            {"onSecondaryTapCancel", &item.onSecondaryTapCancel},
            {"onSecondaryTap", &item.onSecondaryTap},
            {"onTapMove", &item.onTapMove},
            {"onTertiaryTapDown", &item.onTertiaryTapDown},
            {"onTertiaryTapUp", &item.onTertiaryTapUp},
            {"onTertiaryTapCancel", &item.onTertiaryTapCancel},
            {"onSecondaryLongPressDown", &item.onSecondaryLongPressDown},
            {"onSecondaryLongPressCancel", &item.onSecondaryLongPressCancel},
            {"onSecondaryLongPressStart", &item.onSecondaryLongPressStart},
            {"onSecondaryLongPressMoveUpdate", &item.onSecondaryLongPressMoveUpdate},
            {"onSecondaryLongPressUp", &item.onSecondaryLongPressUp},
            {"onSecondaryLongPressEnd", &item.onSecondaryLongPressEnd},
            {"onSecondaryLongPress", &item.onSecondaryLongPress},
            {"onTertiaryLongPressDown", &item.onTertiaryLongPressDown},
            {"onTertiaryLongPressCancel", &item.onTertiaryLongPressCancel},
            {"onTertiaryLongPressStart", &item.onTertiaryLongPressStart},
            {"onTertiaryLongPressMoveUpdate", &item.onTertiaryLongPressMoveUpdate},
            {"onTertiaryLongPressUp", &item.onTertiaryLongPressUp},
            {"onTertiaryLongPressEnd", &item.onTertiaryLongPressEnd},
            {"onTertiaryLongPress", &item.onTertiaryLongPress},
            {"onVerticalDragDown", &item.onVerticalDragDown},
            {"onVerticalDragStart", &item.onVerticalDragStart},
            {"onVerticalDragUpdate", &item.onVerticalDragUpdate},
            {"onVerticalDragEnd", &item.onVerticalDragEnd},
            {"onVerticalDragCancel", &item.onVerticalDragCancel},
            {"onHorizontalDragDown", &item.onHorizontalDragDown},
            {"onHorizontalDragStart", &item.onHorizontalDragStart},
            {"onHorizontalDragUpdate", &item.onHorizontalDragUpdate},
            {"onHorizontalDragEnd", &item.onHorizontalDragEnd},
            {"onHorizontalDragCancel", &item.onHorizontalDragCancel},
            {"onPanDown", &item.onPanDown},
            {"onPanStart", &item.onPanStart},
            {"onPanUpdate", &item.onPanUpdate},
            {"onPanEnd", &item.onPanEnd},
            {"onPanCancel", &item.onPanCancel},
            {"onScaleStart", &item.onScaleStart},
            {"onScaleUpdate", &item.onScaleUpdate},
            {"onScaleEnd", &item.onScaleEnd},
            {"onForcePressStart", &item.onForcePressStart},
            {"onForcePressPeak", &item.onForcePressPeak},
            {"onForcePressUpdate", &item.onForcePressUpdate},
            {"onForcePressEnd", &item.onForcePressEnd},
        });
        putChild(out, item.children);
    } else if (item.kind == "GestureListener") {
        if (item.behavior != "opaque") {
            out["behavior"] = item.behavior;
        }
        putActionFields(out, {
            {"onPointerDown", &item.onPointerDown},
            {"onPointerMove", &item.onPointerMove},
            {"onPointerUp", &item.onPointerUp},
            {"onPointerCancel", &item.onPointerCancel},
            {"onPointerHover", &item.onPointerHover},
            {"onPointerSignal", &item.onPointerSignal},
            {"onPointerPanZoomStart", &item.onPointerPanZoomStart},
            {"onPointerPanZoomUpdate", &item.onPointerPanZoomUpdate},
            {"onPointerPanZoomEnd", &item.onPointerPanZoomEnd},
        });
        putChild(out, item.children);
    } else if (item.kind == "MouseRegion") {
        if (item.cursor != "defer") {
            out["cursor"] = item.cursor;
        }
        if (!item.opaque) {
            out["opaque"] = false;
        }
        putActionFields(out, {
            {"onEnter", &item.onEnter},
            {"onExit", &item.onExit},
            {"onHover", &item.onHover},
        });
        putChild(out, item.children);
    } else if (item.kind == "KV") {
        Json pairs = Json::array();
        for (const KeyValuePair& pair : item.pairs) {
            Json node = Json::object();
            node["k"] = textValueToJson(pair.key);
            node["v"] = textValueToJson(pair.value);
            if (!pair.kColor.empty()) {
                node["kColor"] = pair.kColor;
            }
            if (!pair.vColor.empty()) {
                node["vColor"] = pair.vColor;
            }
            dumpBindsInto(node, pair.binds);
            pairs.push_back(node);
        }
        out["pairs"]    = pairs;
        out["keyWidth"] = sizeValueToJson(item.keyWidth);
        out["sep"]      = item.sep;
    } else if (item.kind == "Table") {
        out["header"] = item.header;
        Json columns  = Json::array();
        for (const TableColumn& column : item.columns) {
            Json node = Json::object();
            if (!column.title.empty()) {
                node["title"] = textValueToJson(column.title);
            }
            node["align"] = column.align;
            if (!column.width.isAuto()) {
                node["width"] = sizeValueToJson(column.width);
            }
            if (!column.color.empty()) {
                node["color"] = column.color;
            }
            dumpBindsInto(node, column.binds);
            columns.push_back(node);
        }
        out["columns"] = columns;
        Json rows      = Json::array();
        for (const std::vector<TableCell>& row : item.rows) {
            Json cells = Json::array();
            for (const TableCell& cell : row) {
                if (cell.color.empty() && cell.action.empty() && cell.binds.empty()) {
                    cells.push_back(textValueToJson(cell.text));
                } else {
                    Json node = Json::object();
                    node["text"] = textValueToJson(cell.text);
                    if (!cell.color.empty()) {
                        node["color"] = cell.color;
                    }
                    if (!cell.action.empty()) {
                        node["action"] = actionToJson(cell.action);
                    }
                    dumpBindsInto(node, cell.binds);
                    cells.push_back(node);
                }
            }
            rows.push_back(cells);
        }
        out["rows"] = rows;
    } else if (item.kind == "Tree") {
        out["connector"] = item.connector;
        Json nodes       = Json::array();
        for (const TreeNode& treeNode : item.nodes) {
            nodes.push_back(dumpTreeNodeImpl(treeNode));
        }
        out["nodes"] = nodes;
    } else if (item.kind == "Progress") {
        out["value"] = item.value;
        out["total"] = item.total;
        if (!item.label.empty()) {
            out["label"] = textValueToJson(item.label);
        }
        out["unit"]      = item.unit;
        out["showValue"] = item.showValue;
        out["color"]      = item.color;
        Json thresholds  = Json::array();
        for (const Threshold& threshold : item.thresholds) {
            thresholds.push_back(
                Json::object({{"at", Json(threshold.at)}, {"color", Json(threshold.color)}})
            );
        }
        if (!item.thresholds.empty()) {
            out["thresholds"] = thresholds;
        }
        if (!item.width.isAuto()) {
            out["width"] = sizeValueToJson(item.width);
        }
    } else if (item.kind == "Badge") {
        putText(item.text);
        out["color"] = item.color;
    } else if (item.kind == "Control") {
        out["control"] = item.control;
        if (!item.label.empty()) {
            out["label"] = textValueToJson(item.label);
        }
        if (!item.help.empty()) {
            out["help"] = textValueToJson(item.help);
        }
        Json options = Json::array();
        for (const ControlOption& option : item.options) {
            Json node = Json::object();
            try {
                node["value"] = Json::parse(option.valueJson);
            } catch (...) {
                node["value"] = option.valueJson;
            }
            node["label"] = textValueToJson(option.label);
            if (!option.color.empty()) {
                node["color"] = option.color;
            }
            options.push_back(node);
        }
        if (!item.options.empty()) {
            out["options"] = options;
        }
        if (!item.valueJson.empty()) {
            try {
                out["value"] = Json::parse(item.valueJson);
            } catch (...) {
            }
        }
        if (item.disabled) {
            out["disabled"] = true;
        }
        if (item.integer) {
            out["integer"] = true;
        }
        if (item.multiline) {
            out["multiline"] = true;
        }
        if (item.hasMin) {
            out["min"] = item.minValue;
        }
        if (item.hasMax) {
            out["max"] = item.maxValue;
        }
        if (item.hasStep) {
            out["step"] = item.step;
        }
    } else if (item.kind == "Markdown") {
        out["text"] = item.markdown;
    } else if (item.kind == "Icon") {
        if (!item.icon.empty()) {
            out["name"] = item.icon;
        }
        if (!item.glyph.empty()) {
            out["glyph"] = item.glyph;
        }
        if (!item.size.isAuto()) {
            out["size"] = sizeValueToJson(item.size);
        }
        out["color"] = item.color;
    } else if (item.kind == "Stack") {
        out["align"]    = item.align;
        out["vertical"] = item.vertical;
        putChildren(out, item.children);
    } else if (item.kind == "Image") {
        out["source"] = item.source;
        out["src"]    = item.src;
        if (!item.width.isAuto()) {
            out["width"] = sizeValueToJson(item.width);
        }
        if (!item.height.isAuto()) {
            out["height"] = sizeValueToJson(item.height);
        }
        if (item.aspect > 0.0) {
            out["aspect"] = item.aspect;
        }
        if (item.radius > 0.0) {
            out["radius"] = item.radius;
        }
        if (item.blur > 0.0) {
            out["blur"] = item.blur;
        }
        if (item.opacity < 1.0) {
            out["opacity"] = item.opacity;
        }
        out["fit"] = item.fit;
        if (!item.alt.empty()) {
            out["alt"] = textValueToJson(item.alt);
        }
    } else if (item.kind == "Sparkline") {
        Json data = Json::array();
        for (const double v : item.data) {
            data.push_back(Json(v));
        }
        out["data"]       = data;
        out["height"]     = item.glyphHeight;
        out["glyphStyle"] = item.glyphStyle;
        if (item.hasMin) {
            out["min"] = item.minValue;
        }
        if (item.hasMax) {
            out["max"] = item.maxValue;
        }
        out["color"]     = item.color;
        out["showLast"] = item.showLast;
        if (!item.colors.empty()) {
            Json colors = Json::array();
            for (const std::string& color : item.colors) {
                colors.push_back(Json(color));
            }
            out["colors"] = colors;
        }
    } else if (item.kind == "ListViewBase" || item.kind == "ListView") {
        Json items = Json::array();
        for (const ListItem& listItem : item.items) {
            items.push_back(dumpListItemImpl(listItem));
        }
        out["items"]   = items;
        out["layout"]  = item.layout;
        out["variant"] = item.variant;
        if (!item.height.isAuto()) {
            out["height"] = sizeValueToJson(item.height);
        }
        if (item.hasPadding) {
            out["padding"] = edgesToJson(item.padding);
        }
        if (!item.headerBlocks.empty()) {
            out["header"] = dumpBlocks(item.headerBlocks);
        }
        if (!item.footerBlocks.empty()) {
            out["footer"] = dumpBlocks(item.footerBlocks);
        }
        if (!item.emptyText.empty()) {
            out["emptyText"] = textValueToJson(item.emptyText);
        }
        if (!item.itemAction.empty()) {
            out["itemAction"] = actionToJson(item.itemAction);
        }
        if (item.kind == "ListView") {
            if (!item.toolbar.empty()) {
                out["toolbar"] = dumpBlocks(item.toolbar);
            }
            if (!item.menu.empty()) {
                Json menu = Json::array();
                for (const MenuItem& menuItem : item.menu) {
                    menu.push_back(dumpMenuItemImpl(menuItem));
                }
                out["menu"] = menu;
            }
            if (!item.itemMenu.empty()) {
                Json itemMenu = Json::array();
                for (const MenuItem& menuItem : item.itemMenu) {
                    itemMenu.push_back(dumpMenuItemImpl(menuItem));
                }
                out["itemMenu"] = itemMenu;
            }
            const auto putAction = [&out](const char* key, const Action& action) {
                if (!action.empty()) {
                    out[key] = actionToJson(action);
                }
            };
            putAction("editAction", item.editAction);
            putAction("saveAction", item.saveAction);
            putAction("addAction", item.addAction);
            putAction("removeAction", item.removeAction);
            putAction("removeCheckedAction", item.removeCheckedAction);
            putAction("positionAction", item.positionAction);
            putAction("refreshAction", item.refreshAction);
            putAction("loadMoreAction", item.loadMoreAction);
            if (!item.removeTipTitle.empty()) {
                out["removeTipTitle"] = textValueToJson(item.removeTipTitle);
            }
            out["enableCheck"] = item.enableCheck;
            out["enableDrop"]  = item.enableDrop;
            out["showCount"]   = item.showCount;
        }
    } else if (item.kind == "UISlot") {
        out["slot"] = item.slot;
        if (!item.slotArgsJson.empty()) {
            try {
                out["args"] = Json::parse(item.slotArgsJson);
            } catch (...) {
            }
        }
        if (!item.slotFallback.empty()) {
            out["fallback"] = dumpBlockImpl(item.slotFallback.front());
        }
    }

    if (!item.action.empty()) {
        out["action"] = actionToJson(item.action);
    }
    // 属性绑定原样回写（客户端拿到 JSON 后仍需自己求值）
    dumpBindsInto(out, item.binds);
    // 每帧值原样回写（求值由客户端的值运行时做，解析不改字段）
    for (const AttrNode& node : item.valueNodes) {
        if (node.attr.empty() || node.nodeJson.empty()) {
            continue;
        }
        try {
            out[node.attr] = Json::parse(node.nodeJson);
        } catch (...) {
            // 原文不可解析（不该发生）：宁可不回写，也不要打断整块的输出
        }
    }
    return out;
}

} // namespace

// ===== 客户端块字段（按定义里的字段表） =====

namespace {

/// 枚举取值（vector 形态的 `fieldEnum`）
std::string enumOfValues(const Json& json, const std::string_view key,
                         const std::vector<std::string>& values,
                         const std::string_view fallback) {
    std::vector<std::string_view> views;
    views.reserve(values.size());
    for (const std::string& value : values) {
        views.push_back(value);
    }
    return fieldEnum(json, key, views.data(), views.size(), fallback);
}

} // namespace

void parseClientFields(const ClientBlockMeta& meta, const Json& json, Item& item,
                       const Limits& limits, ParseReport* report, const int depth) {
    const Ctx ctx{&limits, report};
    const ClientDefinition& client = clientDefinition();
    for (std::size_t i = 0; i < meta.fieldCount; ++i) {
        const ClientFieldMeta& field = meta.fields[i];
        const std::string name(field.name);
        const std::string what = std::string(meta.kind) + "." + name;
        const std::string_view type = field.type;
        ClientField out;
        if (type == "text") {
            out.type = ClientFieldType::Text;
            out.text = textValueOf(json[field.name]);
        } else if (type == "string") {
            out.type = ClientFieldType::String;
            out.str  = fieldString(json, field.name);
        } else if (type == "color") {
            out.type = ClientFieldType::String;
            out.str  = enumOfValues(json, field.name,
                                    client.enumValues("color", baseEnumValues("color")),
                                    field.def.empty() ? "normal" : field.def);
        } else if (type.rfind("enum:", 0) == 0) {
            const std::string enumName(type.substr(5));
            out.type = ClientFieldType::String;
            out.str  = enumOfValues(json, field.name,
                                    client.enumValues(enumName, baseEnumValues(enumName)),
                                    field.def);
        } else if (type == "bool") {
            out.type = ClientFieldType::Bool;
            out.flag = fieldBool(json, field.name, field.def == "true");
        } else if (type == "int" || type == "float") {
            out.type   = ClientFieldType::Number;
            out.number = fieldNumber(json, field.name,
                                     std::strtod(std::string(field.def).c_str(), nullptr));
        } else if (type == "size") {
            if (!json.contains(field.name)) {
                continue;
            }
            out.type = ClientFieldType::Size;
            out.size = sizeValueOf(json[field.name], ctx.report, what);
        } else if (type == "edges") {
            if (!json.contains(field.name)) {
                continue;
            }
            out.type  = ClientFieldType::Edges;
            out.edges = edgesOf(json[field.name], ctx.report, what);
        } else if (type == "action") {
            out.type   = ClientFieldType::Action;
            out.action = actionOf(json[field.name]);
        } else if (type == "value" || type == "json") {
            if (!json.contains(field.name)) {
                continue;
            }
            out.type = type == "value" ? ClientFieldType::Value : ClientFieldType::Json;
            out.str  = jsonText(json[field.name]);
        } else if (type == "items") {
            out.type   = ClientFieldType::Blocks;
            out.blocks = parseChildren(json[field.name], ctx, depth, what);
        } else if (type == "item") {
            out.type   = ClientFieldType::Blocks;
            out.blocks = parseSingleChildAt(json, ctx, depth, name, what);
        } else if (type == "listItems") {
            out.type      = ClientFieldType::ListItems;
            out.listItems = listItemsOf(json[field.name], ctx, what);
        } else if (type == "menuItems") {
            out.type      = ClientFieldType::MenuItems;
            out.menuItems = menuItemsOf(json[field.name], ctx, what);
        } else {
            ctx.warn("客户端块 " + what + " 的字段类型 `" + std::string(type) +
                     "` 不认识，已忽略");
            continue;
        }
        item.client[name] = std::move(out);
    }
}

void dumpClientFields(const ClientBlockMeta& meta, const Item& item, Json& out) {
    for (std::size_t i = 0; i < meta.fieldCount; ++i) {
        const ClientFieldMeta& field = meta.fields[i];
        const std::string name(field.name);
        const std::string_view type = field.type;
        const auto it = item.client.find(field.name);
        if (it == item.client.end()) {
            continue;
        }
        const ClientField& value = it->second;
        if (type == "text") {
            if (!value.text.empty()) {
                out[name] = textValueToJson(value.text);
            }
        } else if (type == "string" || type == "color" || type.rfind("enum:", 0) == 0) {
            if (!value.str.empty() && value.str != field.def) {
                out[name] = value.str;
            }
        } else if (type == "bool") {
            const bool def = field.def == "true";
            if (value.flag != def) {
                out[name] = value.flag;
            }
        } else if (type == "int" || type == "float") {
            const double def = std::strtod(std::string(field.def).c_str(), nullptr);
            if (value.number != def) {
                out[name] = value.number;
            }
        } else if (type == "size") {
            if (!value.size.isAuto()) {
                out[name] = sizeValueToJson(value.size);
            }
        } else if (type == "edges") {
            out[name] = edgesToJson(value.edges);
        } else if (type == "action") {
            if (!value.action.empty()) {
                out[name] = actionToJson(value.action);
            }
        } else if (type == "value" || type == "json") {
            if (!value.str.empty()) {
                try {
                    out[name] = Json::parse(value.str);
                } catch (...) {
                }
            }
        } else if (type == "items") {
            if (!value.blocks.empty()) {
                out[name] = dumpBlocks(value.blocks);
            }
        } else if (type == "item") {
            if (!value.blocks.empty()) {
                out[name] = dumpBlockImpl(value.blocks.front());
            }
        } else if (type == "listItems") {
            if (!value.listItems.empty()) {
                Json array = Json::array();
                for (const ListItem& listItem : value.listItems) {
                    array.push_back(dumpListItemImpl(listItem));
                }
                out[name] = std::move(array);
            }
        } else if (type == "menuItems") {
            if (!value.menuItems.empty()) {
                Json array = Json::array();
                for (const MenuItem& menuItem : value.menuItems) {
                    array.push_back(dumpMenuItemImpl(menuItem));
                }
                out[name] = std::move(array);
            }
        }
    }
}

Json dumpItem(const Item& item) {
    return dumpBlockImpl(item);
}

Json dumpBlocks(const std::vector<Item>& items) {
    Json out = Json::array();
    for (const Item& item : items) {
        out.push_back(dumpBlockImpl(item));
    }
    return out;
}

Json dumpDocument(const Document& doc) {
    Json out = Json::object();
    if (!doc.title.empty()) {
        out["title"] = textValueToJson(doc.title);
    }
    if (!doc.subtitle.empty()) {
        out["subtitle"] = textValueToJson(doc.subtitle);
    }
    if (!doc.broadcasts.empty()) {
        Json table = Json::object();
        for (const auto& [name, id] : doc.broadcasts) {
            table[name] = id;
        }
        out["broadcasts"] = std::move(table);
    }
    out["blocks"] = dumpBlocks(doc.blocks);
    return out;
}

// ===== 能力段 =====

Json capabilitiesToJson(const Capabilities& caps) {
    Json out = Json::object();
    out["apiVersion"] = caps.apiVersion;
    out["kind"]       = caps.kind;

    Json blocks = Json::array();
    for (const std::string& name : caps.blocks) {
        blocks.push_back(Json(name));
    }
    out["blocks"] = blocks;

    Json controls = Json::array();
    for (const std::string& name : caps.controls) {
        controls.push_back(Json(name));
    }
    out["controls"] = controls;

    if (caps.kind == "tui") {
        out["cell"] = Json::object({
            {"width",  Json(caps.cell.width)},
            {"height", Json(caps.cell.height)}
        });
    }
    out["gap"] = caps.gap;
    if (!caps.icons.empty()) {
        Json icons = Json::array();
        for (const std::string& name : caps.icons) {
            icons.push_back(Json(name));
        }
        out["icons"] = icons;
    }
    out["percent"] = caps.percent;
    out["aspect"]  = caps.aspect;
    out["bind"]    = caps.bind;

    // 值写法（细粒度）与插槽能力：新客户端只读这两段，旧的 `bind` 保留
    Json values = Json::object();
    values["var"]           = caps.values.var;
    values["bind"]          = caps.values.bind;
    values["interpolation"] = caps.values.interpolation;
    values["expressions"]   = caps.values.expressions;
    Json kinds = Json::array();
    for (const std::string& name : caps.values.kinds) {
        kinds.push_back(Json(name));
    }
    values["kinds"] = std::move(kinds);
    out["values"]   = std::move(values);

    Json slots = Json::object();
    Json slotKinds = Json::array();
    for (const std::string& name : caps.slots.kinds) {
        slotKinds.push_back(Json(name));
    }
    slots["kinds"]      = std::move(slotKinds);
    slots["args"]       = caps.slots.args;
    slots["fallback"]   = caps.slots.fallback;
    slots["declare"]    = caps.slots.declare;
    slots["maxNesting"] = caps.slots.maxNesting;
    out["slots"]        = std::move(slots);
    out["limits"]  = Json::object({
        {"maxDepth",         Json(caps.limits.maxDepth)},
        {"maxItems",         Json(caps.limits.maxItems)},
        {"maxTextBytes",     Json(caps.limits.maxTextBytes)},
        {"maxDocumentBytes", Json(caps.limits.maxDocumentBytes)},
        {"maxTableRows",     Json(caps.limits.maxTableRows)},
        {"maxTableColumns",  Json(caps.limits.maxTableColumns)},
        {"maxTreeNodes",     Json(caps.limits.maxTreeNodes)},
        {"maxDataPoints",    Json(caps.limits.maxDataPoints)},
    });
    return out;
}

Capabilities capabilitiesFromJson(const Json& json) {
    Capabilities caps;
    if (!json.is_object()) {
        return caps;
    }
    caps.apiVersion = static_cast<int>(fieldNumber(json, "apiVersion", gen::kUiApiVersion));
    if (json.contains("kind") && json["kind"].is_string()) {
        const std::string kind = std::string(json["kind"].get_string_view());
        caps.kind = detail::iequals(kind, "tui") ? "tui" : "gui";
    }
    if (json.contains("blocks") && json["blocks"].is_array()) {
        caps.blocks.clear();
        for (const Json& value : json["blocks"]) {
            if (value.is_string()) {
                caps.blocks.emplace_back(value.get_string_view());
            }
        }
    } else {
        caps.blocks = Capabilities::full().blocks;
    }
    if (json.contains("controls") && json["controls"].is_array()) {
        caps.controls.clear();
        for (const Json& value : json["controls"]) {
            if (value.is_string()) {
                caps.controls.emplace_back(value.get_string_view());
            }
        }
    } else {
        caps.controls = Capabilities::full().controls;
    }
    if (json.contains("cell") && json["cell"].is_object()) {
        caps.cell.width  = fieldNumber(json["cell"], "width", gen::kDefaultCellWidth);
        caps.cell.height = fieldNumber(json["cell"], "height", gen::kDefaultCellHeight);
    }
    caps.gap     = fieldNumber(json, "gap", gen::kDefaultGap);
    caps.percent = fieldBool(json, "percent", true);
    caps.aspect  = fieldBool(json, "aspect", true);
    caps.bind    = fieldBool(json, "bind", false);

    // 值写法：细分字段优先；没有 `values` 段时折回粗粒度的 `bind`
    {
        // 旧写法把 `$bind` 叫 `bindings`，读时也认
        bool coarse = caps.bind;
        if (json.contains("values") && json["values"].is_object()
            && json["values"].contains("bindings")) {
            coarse = fieldBool(json["values"], "bindings", coarse);
        }
        caps.values.var           = coarse;
        caps.values.bind          = coarse;
        caps.values.interpolation = coarse;
        if (json.contains("values") && json["values"].is_object()) {
            const Json& values = json["values"];
            caps.values.var           = fieldBool(values, "var", caps.values.var);
            caps.values.bind          = fieldBool(values, "bind", caps.values.bind);
            caps.values.interpolation = fieldBool(values, "interpolation", caps.values.interpolation);
            caps.values.expressions   = fieldBool(values, "expressions", false);
            caps.values.kinds.clear();
            if (values.contains("kinds") && values["kinds"].is_array()) {
                for (const Json& value : values["kinds"]) {
                    if (value.is_string()) {
                        caps.values.kinds.emplace_back(value.get_string_view());
                    }
                }
            }
        }
    }
    if (json.contains("slots") && json["slots"].is_object()) {
        const Json& slots = json["slots"];
        caps.slots.kinds.clear();
        if (slots.contains("kinds") && slots["kinds"].is_array()) {
            for (const Json& value : slots["kinds"]) {
                if (value.is_string()) {
                    caps.slots.kinds.emplace_back(value.get_string_view());
                }
            }
        }
        caps.slots.args       = fieldBool(slots, "args", false);
        caps.slots.fallback   = fieldBool(slots, "fallback", false);
        caps.slots.declare    = fieldBool(slots, "declare", true);
        caps.slots.maxNesting = static_cast<int>(fieldNumber(slots, "maxNesting", 0.0));
    }
    if (json.contains("icons") && json["icons"].is_array()) {
        caps.icons.clear();
        for (const Json& value : json["icons"]) {
            if (value.is_string()) {
                caps.icons.emplace_back(value.get_string_view());
            }
        }
    }
    if (json.contains("limits") && json["limits"].is_object()) {
        const Json& limits = json["limits"];
        // 上限用 double 字段传递，这里按需转回整数类型
        caps.limits.maxDepth =
            static_cast<int>(fieldNumber(limits, "maxDepth", static_cast<double>(caps.limits.maxDepth)));
        caps.limits.maxItems = static_cast<std::size_t>(
            fieldNumber(limits, "maxItems", static_cast<double>(caps.limits.maxItems))
        );
        caps.limits.maxTextBytes = static_cast<std::size_t>(
            fieldNumber(limits, "maxTextBytes", static_cast<double>(caps.limits.maxTextBytes))
        );
        caps.limits.maxDocumentBytes = static_cast<std::size_t>(
            fieldNumber(limits, "maxDocumentBytes", static_cast<double>(caps.limits.maxDocumentBytes))
        );
        caps.limits.maxTableRows = static_cast<std::size_t>(
            fieldNumber(limits, "maxTableRows", static_cast<double>(caps.limits.maxTableRows))
        );
        caps.limits.maxTableColumns = static_cast<int>(
            fieldNumber(limits, "maxTableColumns", static_cast<double>(caps.limits.maxTableColumns))
        );
        caps.limits.maxTreeNodes = static_cast<std::size_t>(
            fieldNumber(limits, "maxTreeNodes", static_cast<double>(caps.limits.maxTreeNodes))
        );
        caps.limits.maxDataPoints = static_cast<std::size_t>(
            fieldNumber(limits, "maxDataPoints", static_cast<double>(caps.limits.maxDataPoints))
        );
    }
    return caps;
}

Capabilities fullCapabilities() {
    Capabilities caps;
    caps.kind = "gui";
    // 完整能力：四种值写法都支持（`expressions` 也包含在内）
    caps.bind                  = true;
    caps.values.var            = true;
    caps.values.bind           = true;
    caps.values.interpolation  = true;
    caps.values.expressions    = true;
    caps.blocks.reserve(gen::kBlockCount);
    for (const BlockMeta& meta : gen::kBlockTable) {
        caps.blocks.emplace_back(meta.kind);
    }
    caps.controls.reserve(countOf(gen::kControlKinds));
    for (const std::string_view control : gen::kControlKinds) {
        caps.controls.emplace_back(control);
    }
    return caps;
}

Capabilities minimalCapabilities() {
    Capabilities caps;
    caps.kind     = "gui";
    caps.blocks   = {"Text"};
    caps.controls = {};
    caps.percent  = false;
    caps.aspect   = false;
    caps.bind     = false;
    caps.values   = {};
    caps.slots    = {};
    return caps;
}

Capabilities Capabilities::full() {
    return fullCapabilities();
}

Capabilities Capabilities::minimal() {
    return minimalCapabilities();
}

/// 动作描述 → 规范模型（块字段与客户端扩展点共用同一套解析）
Action parseAction(const utilxx_base::Json& json) {
    return actionOf(json);
}

/// 动作 → JSON（空动作输出 null）
utilxx_base::Json dumpAction(const Action& action) {
    return actionToJson(action);
}

// ===== 值 → JSON（客户端回写自己的块时用） =====

utilxx_base::Json dumpTextValue(const TextValue& value) {
    return textValueToJson(value);
}

utilxx_base::Json dumpSizeValue(const SizeValue& value) {
    return sizeValueToJson(value);
}

utilxx_base::Json dumpEdges(const Edges& edges) {
    return edgesToJson(edges);
}

utilxx_base::Json dumpListItem(const ListItem& listItem) {
    return dumpListItemImpl(listItem);
}

utilxx_base::Json dumpMenuItem(const MenuItem& menuItem) {
    return dumpMenuItemImpl(menuItem);
}

} // namespace ui
} // namespace pluginxx
