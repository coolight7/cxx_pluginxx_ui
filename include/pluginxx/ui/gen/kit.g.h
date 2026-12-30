// 本文件由 tools/gen_ui.dart 生成，请勿手工修改。
// 定义来源：schema/ui.def.json / schema/kit.def.json
#pragma once

// kit：共享便捷组件。只加载、不含逻辑，也不引用客户端专属块。
// 参数用 utilxx_base::Json 传（对象），键即组件参数名：
//   pluginxx::ui::kit::listRow({{"title", "切歌次数"}, {"trailing", "3"}})
// 传 env（客户端能力摘要）时按目标选择更合适的变体；不传 env 时产出中立描述，
// 由客户端的 adapt() 决定最终形态。

#include <pluginxx/ui/item.h>
#include <pluginxx/ui/kit_runtime.h>

#include <utilxx_base/json.h>

#include <cstddef>
#include <map>
#include <string>
#include <string_view>

namespace pluginxx {
namespace ui {
namespace kit {

/// kit 版本
inline constexpr int kKitVersion = 3;

/// 组件模板（键 = 组件名，值是 {variants, params} 的 JSON 文本）
inline pluginxx::ui::Json kitTemplate(const std::string_view name) {
    static const std::map<std::string_view, std::string_view> kTable = {
        {"title",
         R"KIT({"variants":[{"template":{"kind":"Text","text":"$text","type":"title"}}],"params":{"text":null}})KIT"},
        {"hint",
         R"KIT({"variants":[{"template":{"kind":"Text","text":"$text","type":"caption","color":"hint"}}],"params":{"text":null}})KIT"},
        {"text",
         R"KIT({"variants":[{"template":{"kind":"Text","text":"$text","color":"$color","mono":"$mono"}}],"params":{"text":null,"color":"normal","mono":false}})KIT"},
        {"badge",
         R"KIT({"variants":[{"template":{"kind":"Badge","text":"$text","color":"$color"}}],"params":{"text":null,"color":"accent"}})KIT"},
        {"icon",
         R"KIT({"variants":[{"requires":["Icon"],"template":{"kind":"Icon","name":"$name","glyph":"$glyph","size":"$size","color":"$color"}},{"template":{"kind":"Text","text":"$glyph","mono":true,"color":"$color"}}],"params":{"name":null,"glyph":null,"size":null,"color":"normal"}})KIT"},
        {"gap",
         R"KIT({"variants":[{"template":{"kind":"Gap","size":"$size"}}],"params":{"size":null}})KIT"},
        {"divider",
         R"KIT({"variants":[{"template":{"kind":"Divider"}}],"params":{}})KIT"},
        {"button",
         R"KIT({"variants":[{"template":{"kind":"Button","label":"$label","variant":"$variant","highlight":"$highlight","icon":"$icon","glyph":"$glyph","color":"$color","size":"$size","disabled":"$disabled","action":"$action"}}],"params":{"label":null,"variant":"normal","highlight":false,"icon":null,"glyph":null,"color":null,"size":null,"disabled":false,"action":null}})KIT"},
        {"themeScope",
         R"KIT({"variants":[{"requires":["ThemeScope"],"template":{"kind":"ThemeScope","data":"$data","child":"$child"}},{"template":"$child"}],"params":{"child":null,"data":null}})KIT"},
        {"actionsRow",
         R"KIT({"variants":[{"template":{"kind":"Row","gap":12,"children":{"$map":"buttons","wrap":{"kind":"Expanded","child":"$item"}}}}],"params":{"buttons":null}})KIT"},
        {"card",
         R"KIT({"variants":[{"template":{"kind":"Block","title":"$title","variant":"$variant","padding":"$padding","margin":"$margin","child":"$child"}}],"params":{"title":null,"variant":"card","padding":null,"margin":null,"child":null}})KIT"},
        {"listRow",
         R"KIT({"variants":[{"template":{"kind":"Block","variant":"inset","padding":{"horizontal":12,"vertical":8},"action":"$action","child":{"kind":"Row","gap":12,"cross":"center","children":[{"kind":"Expanded","child":{"kind":"Column","gap":4,"children":[{"kind":"Text","text":"$title"},{"$require":"subtitle","kind":"Text","text":"$subtitle","type":"caption","color":"hint"}]}},{"$require":"trailing","kind":"Text","text":"$trailing","color":"hint"}]}}}],"params":{"title":null,"subtitle":null,"trailing":null,"action":null}})KIT"},
        {"section",
         R"KIT({"variants":[{"template":{"kind":"Column","gap":8,"children":[{"kind":"Text","text":"$title","type":"title"},{"kind":"Column","children":"$rows"}]}}],"params":{"title":null,"rows":null}})KIT"},
        {"kv",
         R"KIT({"variants":[{"template":{"kind":"KV","pairs":"$pairs","sep":"$sep","keyWidth":"auto"}}],"params":{"pairs":null,"sep":null}})KIT"},
        {"table",
         R"KIT({"variants":[{"template":{"kind":"Table","header":"$header","columns":"$columns","rows":"$rows"}}],"params":{"columns":null,"rows":null,"header":true}})KIT"},
        {"tree",
         R"KIT({"variants":[{"template":{"kind":"Tree","connector":"$connector","nodes":"$nodes"}}],"params":{"nodes":null,"connector":true}})KIT"},
        {"listItem",
         R"KIT({"variants":[{"template":{"id":"$id","title":"$title","subtitle":"$subtitle","trailing":"$trailing","image":"$image","icon":"$icon","color":"$color","selected":"$selected","action":"$action"}}],"params":{"id":null,"title":null,"subtitle":null,"trailing":null,"image":null,"icon":null,"color":"normal","selected":false,"action":null}})KIT"},
        {"menuItem",
         R"KIT({"variants":[{"template":{"title":"$title","icon":"$icon","action":"$action"}}],"params":{"title":null,"icon":null,"action":null}})KIT"},
        {"sparkline",
         R"KIT({"variants":[{"template":{"kind":"Sparkline","data":"$data","height":"$height","glyphStyle":"$glyphStyle","showLast":"$showLast","color":"$color"}}],"params":{"data":null,"height":1,"glyphStyle":"block","showLast":true,"color":"accent"}})KIT"},
        {"progressRow",
         R"KIT({"variants":[{"template":{"kind":"Row","gap":12,"cross":"center","children":[{"$require":"label","kind":"Text","text":"$label"},{"kind":"Expanded","child":{"kind":"Progress","value":"$value","total":"$total","unit":"$unit"}}]}}],"params":{"label":null,"value":null,"total":100,"unit":null}})KIT"},
        {"slot",
         R"KIT({"variants":[{"template":{"kind":"UISlot","slot":"$slot","args":"$args","fallback":"$fallback"}}],"params":{"slot":null,"args":null,"fallback":null}})KIT"},
        {"textVar",
         R"KIT({"variants":[{"template":{"kind":"Text","text":"$text","color":"$color"}}],"params":{"text":null,"color":"normal"}})KIT"},
        {"varValue",
         R"KIT({"variants":[{"template":{"var":"$name","default":"$fallback","unit":"$unit"}}],"params":{"name":null,"fallback":null,"unit":null}})KIT"},
    };
    const auto it = kTable.find(name);
    if (it == kTable.end()) {
        return pluginxx::ui::Json::object();
    }
    return pluginxx::ui::Json::parse(it->second);
}

/// 按格换算成 u（count 列），env 为空时用库默认格大小
inline double cols(const int count, const pluginxx::ui::Capabilities* env = nullptr) {
    return static_cast<double>(count) *
           (env != nullptr ? env->cell.width : pluginxx::ui::gen::kDefaultCellWidth);
}
/// 按格换算成 u（count 行），env 为空时用库默认格大小
inline double rows(const int count, const pluginxx::ui::Capabilities* env = nullptr) {
    return static_cast<double>(count) *
           (env != nullptr ? env->cell.height : pluginxx::ui::gen::kDefaultCellHeight);
}

/// kit 组件（参数说明见生成的 docs/kit.md）

/// 标题行
/// 参数：text(text, 必填)
inline pluginxx::ui::ItemPtr title(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("title", params, env, &kitTemplate);
}

/// 次要说明行
/// 参数：text(text, 必填)
inline pluginxx::ui::ItemPtr hint(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("hint", params, env, &kitTemplate);
}

/// 正文行
/// 参数：text(text, 必填)、color(color, 默认 normal)、mono(bool, 默认 false)
inline pluginxx::ui::ItemPtr text(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("text", params, env, &kitTemplate);
}

/// 状态小标签
/// 参数：text(text, 必填)、color(color, 默认 accent)
inline pluginxx::ui::ItemPtr badge(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("badge", params, env, &kitTemplate);
}

/// 图标（目标不支持 Icon 时退化成 glyph 文本）
/// 参数：name(string)、glyph(string)、size(size)、color(color, 默认 normal)
inline pluginxx::ui::ItemPtr icon(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("icon", params, env, &kitTemplate);
}

/// 竖直留白（缺省用客户端默认行距）
/// 参数：size(size, 默认 gap)
inline pluginxx::ui::ItemPtr gap(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("gap", params, env, &kitTemplate);
}

/// 分隔线
/// 参数：
inline pluginxx::ui::ItemPtr divider(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("divider", params, env, &kitTemplate);
}

/// 按钮（不写 label 就是纯图标按钮，图标与文字都没有时用 glyph 当文字；color 定内容色，会盖住选中 / 禁用态）
/// 参数：label(text)、variant(enum:buttonVariant, 默认 normal)、highlight(bool, 默认 false)、icon(string)、glyph(string)、color(color)、size(size)、disabled(bool, 默认 false)、action(action)
inline pluginxx::ui::ItemPtr button(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("button", params, env, &kitTemplate);
}

/// 子树样式作用域：包住一块内容，data 由客户端定义（例如本客户端自己的配色规格：文本 / 背景 / 按钮 / 蒙版 / 占位五组颜色）；客户端不支持时只给内容，样式不生效
/// 参数：child(item, 必填)、data(json, 必填)
inline pluginxx::ui::ItemPtr themeScope(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("themeScope", params, env, &kitTemplate);
}

/// 一排等宽按钮（按钮列表里的每一项占一等份）
/// 参数：buttons(items, 必填)
inline pluginxx::ui::ItemPtr actionsRow(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("actionsRow", params, env, &kitTemplate);
}

/// 内容块（卡片）
/// 参数：title(text)、variant(enum:blockVariant, 默认 card)、padding(edges)、margin(edges)、child(item)
inline pluginxx::ui::ItemPtr card(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("card", params, env, &kitTemplate);
}

/// 卡片里的一行（标题 + 可选副标题 + 可选右侧文字）
/// 参数：title(text, 必填)、subtitle(text)、trailing(text)、action(action)
inline pluginxx::ui::ItemPtr listRow(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("listRow", params, env, &kitTemplate);
}

/// 小节标题 + 若干行
/// 参数：title(text, 必填)、rows(items, 必填)
inline pluginxx::ui::ItemPtr section(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("section", params, env, &kitTemplate);
}

/// 键值块（键列按最长键自适应）
/// 参数：pairs(pairs, 必填)、sep(string)
inline pluginxx::ui::ItemPtr kv(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("kv", params, env, &kitTemplate);
}

/// 表格（未指定的列宽由客户端自动分配）
/// 参数：columns(columns, 必填)、rows(rows)、header(bool, 默认 true)
inline pluginxx::ui::ItemPtr table(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("table", params, env, &kitTemplate);
}

/// 层级列表
/// 参数：nodes(nodes, 必填)、connector(bool, 默认 true)
inline pluginxx::ui::ItemPtr tree(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("tree", params, env, &kitTemplate);
}

/// 列表项（数据对象，给 ListViewBase / ListView 的 items 用）
/// 参数：id(string)、title(text, 必填)、subtitle(text)、trailing(text)、image(string)、icon(string)、color(color, 默认 normal)、selected(bool, 默认 false)、action(action)
inline utilxx_base::Json listItem(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKitJson("listItem", params, env, &kitTemplate);
}

/// 菜单项（数据对象，给 ListView 的 menu / itemMenu 用）
/// 参数：title(text, 必填)、icon(string)、action(action)
inline utilxx_base::Json menuItem(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKitJson("menuItem", params, env, &kitTemplate);
}

/// 迷你趋势图
/// 参数：data(numbers, 必填)、height(int, 默认 1)、glyphStyle(enum:sparkStyle, 默认 block)、showLast(bool, 默认 true)、color(color, 默认 accent)
inline pluginxx::ui::ItemPtr sparkline(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("sparkline", params, env, &kitTemplate);
}

/// 一行进度（左侧标签 + 进度条）
/// 参数：label(text)、value(float, 必填)、total(float, 默认 100)、unit(string)
inline pluginxx::ui::ItemPtr progressRow(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("progressRow", params, env, &kitTemplate);
}

/// 在这里渲染一个插槽的内容（应用预留的或插件声明的）；没写 fallback 时不占位
/// 参数：slot(string, 必填)、args(json)、fallback(item)
inline pluginxx::ui::ItemPtr slot(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("slot", params, env, &kitTemplate);
}

/// 一段带变量的文本（字符串里的 {变量 id} 由客户端绑定）
/// 参数：text(text, 必填)、color(color, 默认 normal)
inline pluginxx::ui::ItemPtr textVar(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("textVar", params, env, &kitTemplate);
}

/// 把某个变量绑定成值（`{"var": …}`），可用在尺寸 / 进度 / 开关等值位置
/// 参数：name(string, 必填)、fallback(json)、unit(string)
inline pluginxx::ui::ItemPtr varValue(
    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),
    const pluginxx::ui::Capabilities* env = nullptr
) {
    return pluginxx::ui::detail::expandKit("varValue", params, env, &kitTemplate);
}

} // namespace kit
} // namespace ui
} // namespace pluginxx
