#pragma once

/// 构建器：用 C++ 直接拼组件项（header-only，只用标准库）
///
/// 适合"主程序自己画界面"以及插件需要按逻辑动态决定结构时使用；跨语言复用同一套
/// 结构时优先用生成的 kit（kit.g.h / pluginxx_ui.kit）。
///
/// 每个构建器返回 `ItemPtr`（按 kind 拆分的子类，见 gen/model.g.h），容器把子块
/// 以参数形式收下（`std::unique_ptr` 不能放进 `initializer_list`）。
///
/// 用法：
/// ```cpp
/// using namespace pluginxx::ui;
/// ItemPtr card = build::card(
///     build::withGap(build::row(
///         build::text("切歌次数"), build::spacer(), build::badge("3")), 8),
///     "统计"
/// );
/// ```
#include "pluginxx/ui/client.h"
#include "pluginxx/ui/gen/blocks.g.h"
#include "pluginxx/ui/gen/model.g.h"
#include "pluginxx/ui/item.h"

#include <utilxx_base/json.h>

#include <memory>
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

/// 按名字建一个块：内置块给对应子类，客户端定义的块给 ClientItem，认不出给 UnknownItem
inline ItemPtr node(std::string_view kind) {
    if (kind.empty()) {
        return std::make_unique<UnknownItem>();
    }
    for (const BlockMeta& meta : gen::kBlockTable) {
        if (detail::iequals(meta.kind, kind)) {
            return makeItem(static_cast<BlockKind>(&meta - gen::kBlockTable));
        }
    }
    if (clientDefinition().metaOf(kind) != nullptr) {
        auto item       = std::make_unique<ClientItem>();
        item->kindText  = std::string(kind);
        return item;
    }
    auto item      = std::make_unique<UnknownItem>();
    item->kindText = std::string(kind);
    return item;
}

/// 把一个或多个子块收进容器的 children
template <typename... Args>
inline void appendChildren(std::vector<ItemPtr>& out, Args&&... args) {
    (out.push_back(std::forward<Args>(args)), ...);
}

/// 文本类
inline ItemPtr text(std::string_view value) {
    auto item  = std::make_unique<TextItem>();
    item->text = TextValue::of(value);
    return item;
}

inline ItemPtr title(std::string_view value) {
    auto item  = std::make_unique<TextItem>();
    item->text = TextValue::of(value);
    item->type = "title";
    return item;
}

inline ItemPtr caption(std::string_view value) {
    auto item   = std::make_unique<TextItem>();
    item->text  = TextValue::of(value);
    item->type  = "caption";
    item->color = "hint";
    return item;
}

inline ItemPtr markdown(std::string_view source) {
    auto item  = std::make_unique<MarkdownItem>();
    item->text = std::string(source);
    return item;
}

/// 布局类
inline ItemPtr divider() {
    return std::make_unique<DividerItem>();
}

inline ItemPtr gap(const double size = 0.0) {
    auto item  = std::make_unique<GapItem>();
    item->size = size > 0.0 ? SizeValue::of(size) : SizeValue::autoValue();
    return item;
}

inline ItemPtr spacer(const int flex = 1) {
    auto item  = std::make_unique<SpacerItem>();
    item->flex = flex < 1 ? 1 : flex;
    return item;
}

/// Row / Column 的间距（`gapSize` <= 0 不改）
inline ItemPtr withGap(ItemPtr item, const double gapSize) {
    if (item == nullptr || gapSize <= 0.0) {
        return item;
    }
    if (auto* row = as<RowItem>(*item)) {
        row->hasGap = true;
        row->gap    = SizeValue::of(gapSize);
    } else if (auto* column = as<ColumnItem>(*item)) {
        column->hasGap = true;
        column->gap    = SizeValue::of(gapSize);
    }
    return item;
}

template <typename... Args>
inline ItemPtr row(Args&&... children) {
    auto item = std::make_unique<RowItem>();
    appendChildren(item->children, std::forward<Args>(children)...);
    return item;
}

template <typename... Args>
inline ItemPtr column(Args&&... children) {
    auto item = std::make_unique<ColumnItem>();
    appendChildren(item->children, std::forward<Args>(children)...);
    return item;
}

inline ItemPtr expanded(ItemPtr child, const int flex = 1) {
    auto item  = std::make_unique<ExpandedItem>();
    item->flex = flex < 1 ? 1 : flex;
    if (child != nullptr) {
        item->children.push_back(std::move(child));
    }
    return item;
}

inline ItemPtr sizedBox(const double width, const double height, ItemPtr child = nullptr) {
    auto item = std::make_unique<SizedBoxItem>();
    if (width > 0.0) {
        item->width = SizeValue::of(width);
    }
    if (height > 0.0) {
        item->height = SizeValue::of(height);
    }
    if (child != nullptr) {
        item->children.push_back(std::move(child));
    }
    return item;
}

inline ItemPtr padding(const Edges& insets, ItemPtr child) {
    auto item       = std::make_unique<PaddingItem>();
    item->padding   = insets;
    item->hasPadding = true;
    if (child != nullptr) {
        item->children.push_back(std::move(child));
    }
    return item;
}

inline ItemPtr align(ItemPtr child, std::string_view horizontal = "center",
                     std::string_view vertical = "center") {
    auto item      = std::make_unique<AlignItem>();
    item->align    = std::string(horizontal);
    item->vertical = std::string(vertical);
    if (child != nullptr) {
        item->children.push_back(std::move(child));
    }
    return item;
}

template <typename... Args>
inline ItemPtr stack(Args&&... children) {
    auto item = std::make_unique<StackItem>();
    appendChildren(item->children, std::forward<Args>(children)...);
    return item;
}

/// 内容块与交互
inline ItemPtr card(ItemPtr child, std::string_view blockTitle = {},
                    std::string_view variant = "card") {
    auto item     = std::make_unique<BlockItem>();
    item->title   = TextValue::of(blockTitle);
    item->variant = std::string(variant);
    if (child != nullptr) {
        item->children.push_back(std::move(child));
    }
    return item;
}

inline ItemPtr button(std::string_view label, Action action = {},
                      std::string_view variant = "normal", bool highlight = false,
                      SizeValue size = {}) {
    auto item       = std::make_unique<ButtonItem>();
    item->label     = TextValue::of(label);
    item->variant   = std::string(variant);
    item->highlight = highlight;
    item->size      = size;
    item->action    = std::move(action);
    return item;
}

inline ItemPtr badge(std::string_view value, std::string_view color = "accent") {
    auto item   = std::make_unique<BadgeItem>();
    item->text  = TextValue::of(value);
    item->color = std::string(color);
    return item;
}

inline ItemPtr progress(const double value, const double total = 100.0,
                        std::string_view unit = "%") {
    auto item     = std::make_unique<ProgressItem>();
    item->value   = value;
    item->total   = total;
    item->unit    = std::string(unit);
    return item;
}

inline ItemPtr kv(std::vector<KeyValuePair> pairs) {
    auto item   = std::make_unique<KVItem>();
    item->pairs = std::move(pairs);
    return item;
}

/// 折叠分组；`loading` 为真时由客户端把前导标记换成加载动画
inline ItemPtr collapse(
    std::string_view id,
    std::string_view title,
    ItemPtr          child,
    const bool       expanded = true,
    const bool       loading  = false
) {
    auto item       = std::make_unique<CollapseItem>();
    item->id        = std::string(id);
    item->title     = TextValue::of(title);
    item->expanded  = expanded;
    item->loading   = loading;
    if (child != nullptr) {
        item->children.push_back(std::move(child));
    }
    return item;
}

/// 加载动画的一帧（帧由客户端动画时钟推进；不支持的客户端不画）
inline ItemPtr spinner(
    std::string_view color      = "hint",
    const bool       active     = true,
    const int        intervalMs = 0
) {
    auto item          = std::make_unique<SpinnerItem>();
    item->color        = std::string(color);
    item->active       = active;
    item->intervalMs   = intervalMs;
    return item;
}

/// 属性绑定：value 求值后写回 attr（属性名与 schema 字段名一致）
///
/// - `src` 是内联广播 id（旧写法，已废弃）；新写法先在文档的 `broadcasts` 里起名字；
/// - `follow` 为假时这条广播变化不触发重算（不冻结取值）。
///
/// ```cpp
/// ItemPtr header = build::text("+");
/// header->binds.push_back(build::bind("text", "", "vol.value"));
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
/// 与组件构建器 `node(kind)` 的区别：那个返回 `ItemPtr` 模型，这个返回可直接放进文档的 JSON。
inline utilxx_base::Json valueNode(std::string_view kind, utilxx_base::Json params = {}) {
    utilxx_base::Json out = utilxx_base::Json::object();
    if (params.is_object()) {
        out = std::move(params);
    }
    out["kind"] = std::string{kind};
    return out;
}

inline ItemPtr icon(std::string_view name, std::string_view glyph) {
    auto item    = std::make_unique<IconItem>();
    item->name   = std::string(name);
    item->glyph  = std::string(glyph);
    return item;
}

inline ItemPtr image(std::string_view source, std::string_view src, std::string_view alt = {}) {
    auto item    = std::make_unique<ImageItem>();
    item->source = std::string(source);
    item->src    = std::string(src);
    item->alt    = TextValue::of(alt);
    return item;
}

/// 控件：值变化时客户端派发 `action`，并在参数里补 `{"id":…,"value":…}`
inline ItemPtr control(std::string_view form, std::string_view controlId, TextValue label = {},
                       Action action = {}, std::string_view valueJson = {}) {
    auto item        = std::make_unique<ControlItem>();
    item->control    = std::string(form);
    item->id         = std::string(controlId);
    item->label      = std::move(label);
    item->action     = std::move(action);
    item->value      = std::string(valueJson);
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
