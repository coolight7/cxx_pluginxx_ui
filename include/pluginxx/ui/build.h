#pragma once

/// 构建器：用 C++ 直接拼组件项（header-only，只用标准库）
///
/// 适合"主程序自己画界面"以及插件需要按逻辑动态决定结构时使用；跨语言复用同一套
/// 结构时优先用生成的 kit（kit.g.h / pluginxx_ui.kit）。
///
/// 用法：
/// ```cpp
/// using namespace pluginxx::ui;
/// Item card = build::card(
///     build::title("统计"),
///     build::row({build::text("切歌次数"), build::spacer(), build::badge("3")})
/// );
/// ```
#include "pluginxx/ui/gen/blocks.g.h"
#include "pluginxx/ui/item.h"

#include <utilxx_base/json.h>

#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace pluginxx {
namespace ui {
namespace build {

/// 组件名是否在生成表里（构建器的写法容错；未知组件也能构造，供客户端专属块使用）
inline bool isKnownKind(std::string_view kind) {
    for (const BlockMeta& meta : gen::kBlockTable) {
        if (detail::iequals(meta.kind, kind)) {
            return true;
        }
    }
    return false;
}

inline Item node(std::string_view kind) {
    Item item;
    item.kind.assign(kind);
    item.known = isKnownKind(kind);
    return item;
}

/// 文本类
inline Item text(std::string_view value) {
    Item item = node("Text");
    item.text = TextValue::of(value);
    return item;
}

inline Item title(std::string_view value) {
    Item item = text(value);
    item.textType = "title";
    return item;
}

inline Item caption(std::string_view value) {
    Item item = text(value);
    item.textType = "caption";
    item.color     = "hint";
    return item;
}

inline Item markdown(std::string_view source) {
    Item item = node("Markdown");
    item.markdown.assign(source);
    return item;
}

/// 布局类
inline Item divider() {
    return node("Divider");
}

inline Item gap(const double size = 0.0) {
    Item item = node("Gap");
    item.size = size > 0.0 ? SizeValue::of(size) : SizeValue::autoValue();
    return item;
}

inline Item spacer(const int flex = 1) {
    Item item = node("Spacer");
    item.flex = flex < 1 ? 1 : flex;
    return item;
}

inline Item row(std::initializer_list<Item> children, const double gapSize = 0.0) {
    Item item = node("Row");
    item.children.assign(children);
    if (gapSize > 0.0) {
        item.hasGap = true;
        item.gap    = SizeValue::of(gapSize);
    }
    return item;
}

inline Item column(std::initializer_list<Item> children, const double gapSize = 0.0) {
    Item item = node("Column");
    item.children.assign(children);
    if (gapSize > 0.0) {
        item.hasGap = true;
        item.gap    = SizeValue::of(gapSize);
    }
    return item;
}

inline Item expanded(Item child, const int flex = 1) {
    Item item = node("Expanded");
    item.flex = flex < 1 ? 1 : flex;
    item.children.push_back(std::move(child));
    return item;
}

inline Item sizedBox(const double width, const double height, Item child = {}) {
    Item item = node("SizedBox");
    if (width > 0.0) {
        item.width = SizeValue::of(width);
    }
    if (height > 0.0) {
        item.height = SizeValue::of(height);
    }
    if (!child.kind.empty()) {
        item.children.push_back(std::move(child));
    }
    return item;
}

inline Item padding(const Edges& insets, Item child) {
    Item item = node("Padding");
    item.padding    = insets;
    item.hasPadding = true;
    item.children.push_back(std::move(child));
    return item;
}

inline Item align(Item child, std::string_view horizontal = "center",
                  std::string_view vertical = "center") {
    Item item = node("Align");
    item.align.assign(horizontal);
    item.vertical.assign(vertical);
    item.children.push_back(std::move(child));
    return item;
}

inline Item stack(std::initializer_list<Item> children) {
    Item item = node("Stack");
    item.children.assign(children);
    return item;
}

/// 内容块与交互
inline Item card(Item child, std::string_view blockTitle = {}, std::string_view variant = "card") {
    Item item = node("Block");
    item.title   = TextValue::of(blockTitle);
    item.variant.assign(variant);
    if (!child.kind.empty()) {
        item.children.push_back(std::move(child));
    }
    return item;
}

inline Item button(std::string_view label, Action action = {},
                   std::string_view variant = "normal", bool highlight = false,
                   SizeValue size = {}) {
    Item item = node("Button");
    item.label = TextValue::of(label);
    item.variant.assign(variant);
    item.highlight = highlight;
    item.size = size;
    item.action = std::move(action);
    return item;
}

inline Item badge(std::string_view value, std::string_view color = "accent") {
    Item item = node("Badge");
    item.text = TextValue::of(value);
    item.color.assign(color);
    return item;
}

inline Item progress(const double value, const double total = 100.0,
                     std::string_view unit = "%") {
    Item item = node("Progress");
    item.value = value;
    item.total = total;
    item.unit.assign(unit);
    return item;
}

inline Item kv(std::vector<KeyValuePair> pairs) {
    Item item = node("KV");
    item.pairs = std::move(pairs);
    return item;
}

/// 折叠分组；`loading` 为真时由客户端把前导标记换成加载动画
inline Item collapse(
    std::string_view id,
    std::string_view title,
    Item             child,
    const bool       expanded = true,
    const bool       loading  = false
) {
    Item item = node("Collapse");
    item.id.assign(id);
    item.title = TextValue::of(title);
    item.expanded = expanded;
    item.loading  = loading;
    if (!child.kind.empty()) {
        item.children.push_back(std::move(child));
    }
    return item;
}

/// 加载动画的一帧（帧由客户端动画时钟推进；不支持的客户端不画）
inline Item spinner(
    std::string_view color      = "hint",
    const bool       active     = true,
    const int        intervalMs = 0
) {
    Item item = node("Spinner");
    item.color.assign(color);
    item.active     = active;
    item.intervalMs = intervalMs;
    return item;
}

/// 属性绑定：value 求值后写回 attr（属性名与 schema 字段名一致）
///
/// - `src` 是内联广播 id（旧写法，已废弃）；新写法先在文档的 `broadcasts` 里起名字；
/// - `follow` 为假时这条广播变化不触发重算（不冻结取值）。
///
/// ```cpp
/// Item header = build::text("+");
/// header.binds.push_back(build::bind("text", "", "vol.value"));
/// ```
inline AttrBind bind(
    std::string_view attr,
    std::string_view src,
    std::string_view expr,
    std::string_view fallbackJson = {},
    const bool       follow       = true
) {
    AttrBind out;
    out.attr.assign(attr);
    out.src.assign(src);
    out.expr.assign(expr);
    out.fallbackJson.assign(fallbackJson);
    out.follow = follow;
    return out;
}

// ===== 值位置（JSON 形态的四个快捷构造）=====
//
// 手写 `{"var": …}` / `{"$bind": …}` 容易写错键名，而且四种写法在文档里只差一层形状；
// 这四个函数生成的就是解析器认识的那几种。名字带 `value` 前缀，与 kit 里同名的
// 组件构建器（`kit::varValue` 等）区分开。

/// `{"var": id}`；`fallback` 不是 null 时带 `default`（取不到值就用它）
inline utilxx_base::Json valueVar(std::string_view id, utilxx_base::Json fallback = {}) {
    utilxx_base::Json out = utilxx_base::Json::object();
    out["var"]            = std::string{id};
    if (!fallback.is_null()) {
        out["default"] = std::move(fallback);
    }
    return out;
}

/// 字符串插值（`"第 {song.index} 首"`）：只有一个字符串，与写字面量一样
inline utilxx_base::Json valueText(std::string text) {
    return utilxx_base::Json(std::move(text));
}

/// `{"$bind": …}`（JSON 形态）：`fallback` 不是 null 时用对象形态，`follow` 为假时显式写出
///
/// 与属性绑定的 `bind(attr, src, expr, …)` 区分：那个写 C++ 模型的 `AttrBind`，这个直接进文档 JSON。
inline utilxx_base::Json valueBind(
    std::string_view expr,
    utilxx_base::Json fallback = {},
    const bool       follow   = true
) {
    if (follow && fallback.is_null()) {
        utilxx_base::Json out = utilxx_base::Json::object();
        out["$bind"]          = std::string{expr};
        return out;
    }
    utilxx_base::Json spec = utilxx_base::Json::object();
    spec["expr"]           = std::string{expr};
    if (!fallback.is_null()) {
        spec["default"] = std::move(fallback);
    }
    if (!follow) {
        spec["follow"] = false;
    }
    utilxx_base::Json out = utilxx_base::Json::object();
    out["$bind"]          = std::move(spec);
    return out;
}

/// `{"kind": …}` 每帧值节点（JSON 形态）：`params` 的成员平铺在同一对象里
///
/// 与组件构建器 `node(kind)` 的区别：那个返回 `Item` 模型，这个返回可直接放进文档的 JSON。
inline utilxx_base::Json valueNode(std::string_view kind, utilxx_base::Json params = {}) {
    utilxx_base::Json out = utilxx_base::Json::object();
    if (params.is_object()) {
        out = std::move(params);
    }
    out["kind"] = std::string{kind};
    return out;
}

inline Item icon(std::string_view name, std::string_view glyph) {
    Item item = node("Icon");
    item.icon.assign(name);
    item.glyph.assign(glyph);
    return item;
}

inline Item image(std::string_view source, std::string_view src, std::string_view alt = {}) {
    Item item = node("Image");
    item.source.assign(source);
    item.src.assign(src);
    item.alt = TextValue::of(alt);
    return item;
}

/// 控件：值变化时客户端派发 `action`，并在参数里补 `{"id":…,"value":…}`
inline Item control(std::string_view form, std::string_view controlId, TextValue label = {},
                    Action action = {}, std::string_view valueJson = {}) {
    Item item = node("Control");
    item.control.assign(form);
    item.id.assign(controlId);
    item.label       = std::move(label);
    item.action      = std::move(action);
    item.valueJson.assign(valueJson);
    return item;
}

/// 动作快捷构造
///
/// `call` 的能力名按前缀决定谁处理：短名回自己、`plugin.<插件id>.<名字>` 找那个插件、
/// `<客户端>.*` 找应用。[timeoutMs] > 0 时是这次调用的等待上限（0 = 由应用声明与实现者决定）。
inline Action call(std::string_view name, std::string_view argsJson = "{}",
                   const int timeoutMs = 0) {
    Action action;
    action.kind = Action::Kind::Call;
    action.name.assign(name);
    action.argsJson.assign(argsJson);
    action.timeoutMs = timeoutMs;
    return action;
}

inline Action route(std::string_view target) {
    Action action;
    action.kind = Action::Kind::Route;
    action.route.assign(target);
    return action;
}

} // namespace build
} // namespace ui
} // namespace pluginxx
