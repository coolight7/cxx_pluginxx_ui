// kit 展开（模板 + 参数 + 变体选择）
#include "pluginxx/ui/gen/blocks.g.h"
#include "pluginxx/ui/gen/kit.g.h"

#include "pluginxx/ui/gen/model.g.h"
#include "pluginxx/ui/parse.h"
#include "test_framework.h"

#include <utilxx_base/json.h>

#include <cstddef>
#include <string>
#include <vector>

using pluginxx::ui::Capabilities;
using pluginxx::ui::Item;
using pluginxx::ui::ItemPtr;
using utilxx_base::Json;

namespace {

/// 去掉若干组件后的能力
Capabilities capsWithout(const std::vector<std::string>& remove) {
    Capabilities             caps = Capabilities::full();
    std::vector<std::string> kept;
    for (const std::string& name : caps.blocks) {
        bool drop = false;
        for (const std::string& r : remove) {
            if (pluginxx::ui::detail::iequals(name, r)) {
                drop = true;
                break;
            }
        }
        if (!drop) {
            kept.push_back(name);
        }
    }
    caps.blocks = kept;
    return caps;
}

std::string kindOf(const Item& item) {
    return std::string(item.kindName());
}

/// 第 index 个子块的文本（没有文本字段返回空）
std::string textAt(const Item& item, const std::size_t index) {
    const pluginxx::ui::TextValue* text = pluginxx::ui::fieldText(*item.children.at(index), "text");
    return text != nullptr ? text->resolve() : std::string();
}

} // namespace

PLUGINXX_UI_TEST(kit_列表行按参数加载) {
    const ItemPtr row   = pluginxx::ui::kit::listRow({
        {"title",    "切歌次数"},
        {"trailing", "3"           }
    });
    const auto*   block = pluginxx::ui::as<pluginxx::ui::BlockItem>(*row);
    PLUGINXX_UI_CHECK(block != nullptr, "外层是内容块");
    PLUGINXX_UI_CHECK_EQ(block->variant, std::string("inset"), "内嵌样式");
    PLUGINXX_UI_CHECK_EQ(row->children.size(), static_cast<std::size_t>(1), "一个子块");
    const Item& line = *row->children[0];
    PLUGINXX_UI_CHECK_EQ(kindOf(line), std::string("Row"), "行");
    PLUGINXX_UI_CHECK_EQ(
        pluginxx::ui::fieldString(line, "cross") != nullptr
            ? *pluginxx::ui::fieldString(line, "cross")
            : std::string(),
        std::string("center"),
        "垂直居中"
    );
    PLUGINXX_UI_CHECK_EQ(line.children.size(), static_cast<std::size_t>(2), "左侧 + 右侧");
    PLUGINXX_UI_CHECK_EQ(kindOf(*line.children[0]), std::string("Expanded"), "左侧占满剩余");
    // Expanded -> Column -> Text
    const Item& column    = *line.children[0]->children[0];
    const auto* titleText = pluginxx::ui::as<pluginxx::ui::TextItem>(*column.children[0]);
    PLUGINXX_UI_CHECK(titleText != nullptr, "标题是 Text");
    PLUGINXX_UI_CHECK_EQ(titleText->text.fallback, std::string("切歌次数"), "标题文本");
    const auto* trailingText = pluginxx::ui::as<pluginxx::ui::TextItem>(*line.children[1]);
    PLUGINXX_UI_CHECK(trailingText != nullptr, "右侧是 Text");
    PLUGINXX_UI_CHECK_EQ(trailingText->text.fallback, std::string("3"), "右侧文本");
}

PLUGINXX_UI_TEST(kit_缺省参数让节点退掉) {
    const ItemPtr row = pluginxx::ui::kit::listRow({
        {"title", "只有标题"}
    });
    PLUGINXX_UI_CHECK_EQ(row->children.size(), static_cast<std::size_t>(1), "一个子块");
    const Item& line = *row->children[0];
    PLUGINXX_UI_CHECK_EQ(line.children.size(), static_cast<std::size_t>(1), "没有右侧文本");
    const Item& column = *line.children[0]->children[0];
    PLUGINXX_UI_CHECK_EQ(kindOf(column), std::string("Column"), "左列");
    PLUGINXX_UI_CHECK_EQ(column.children.size(), static_cast<std::size_t>(1), "没有副标题");
}

PLUGINXX_UI_TEST(kit_列表映射生成等宽按钮) {
    Json buttons = Json::array();
    buttons.push_back(Json::object({
        {"kind",   "Button"},
        {"label",  "保存"},
        {"action", "apply" }
    }));
    buttons.push_back(Json::object({
        {"kind",   "Button"},
        {"label",  "取消"},
        {"action", "cancel"}
    }));
    const ItemPtr row = pluginxx::ui::kit::actionsRow({
        {"buttons", buttons}
    });
    PLUGINXX_UI_CHECK_EQ(kindOf(*row), std::string("Row"), "一排");
    PLUGINXX_UI_CHECK_EQ(row->children.size(), static_cast<std::size_t>(2), "两个等份");
    for (const ItemPtr& child : row->children) {
        PLUGINXX_UI_CHECK_EQ(kindOf(*child), std::string("Expanded"), "每项占一等份");
        PLUGINXX_UI_CHECK_EQ(kindOf(*child->children[0]), std::string("Button"), "里面是按钮");
    }
    const auto* first  = pluginxx::ui::as<pluginxx::ui::ButtonItem>(*row->children[0]->children[0]);
    const auto* second = pluginxx::ui::as<pluginxx::ui::ButtonItem>(*row->children[1]->children[0]);
    PLUGINXX_UI_CHECK(first != nullptr && second != nullptr, "按钮是 Button 块");
    PLUGINXX_UI_CHECK_EQ(first->label.fallback, std::string("保存"), "按钮一");
    PLUGINXX_UI_CHECK_EQ(second->label.fallback, std::string("取消"), "按钮二");
}

PLUGINXX_UI_TEST(kit_按目标选择变体) {
    const Capabilities withIcon = Capabilities::full();
    const ItemPtr      icon     = pluginxx::ui::kit::icon(
        {
            {"name",  "play"},
            {"glyph", "▶" }
    },
        &withIcon
    );
    PLUGINXX_UI_CHECK_EQ(kindOf(*icon), std::string("Icon"), "支持 Icon 时用它");

    const Capabilities noIcon = capsWithout({"Icon"});
    const ItemPtr      text   = pluginxx::ui::kit::icon(
        {
            {"name",  "play"},
            {"glyph", "▶" }
    },
        &noIcon
    );
    PLUGINXX_UI_CHECK_EQ(kindOf(*text), std::string("Text"), "不支持 Icon 时退成文本");
    const pluginxx::ui::TextValue* textValue = pluginxx::ui::fieldText(*text, "text");
    PLUGINXX_UI_CHECK(textValue != nullptr && textValue->fallback == std::string("▶"), "用 glyph");

    // 目标未知（没有 env）：给中立描述，由客户端的 adapt() 决定最终形态
    const ItemPtr neutral = pluginxx::ui::kit::icon({
        {"name",  "play"},
        {"glyph", "▶" }
    });
    PLUGINXX_UI_CHECK_EQ(kindOf(*neutral), std::string("Icon"), "中立描述用第一个变体");
}

PLUGINXX_UI_TEST(kit_默认留白交给客户端) {
    const ItemPtr gap = pluginxx::ui::kit::gap();
    PLUGINXX_UI_CHECK_EQ(kindOf(*gap), std::string("Gap"), "留白块");
    const pluginxx::ui::SizeValue* gapSize = pluginxx::ui::fieldSize(*gap, "size");
    PLUGINXX_UI_CHECK(
        gapSize != nullptr && gapSize->isAuto(),
        "缺省不写死尺寸（客户端用 caps.gap）"
    );

    const ItemPtr                  sized      = pluginxx::ui::kit::gap({
        {"size", 24}
    });
    const pluginxx::ui::SizeValue* sizedValue = pluginxx::ui::fieldSize(*sized, "size");
    PLUGINXX_UI_CHECK(sizedValue != nullptr && sizedValue->isValue(), "给了尺寸就用它");
    PLUGINXX_UI_CHECK_EQ(sizedValue->value, 24.0, "尺寸值");
}

PLUGINXX_UI_TEST(kit_展开结果可以直接解析) {
    const ItemPtr row   = pluginxx::ui::kit::listRow({
        {"title",    "标题"   },
        {"subtitle", "副标题"}
    });
    const Json    json  = pluginxx::ui::dumpItem(*row);
    const ItemPtr again = pluginxx::ui::parseBlock(json);
    PLUGINXX_UI_CHECK(again->isKnown(), "展开结果能重新解析");
    PLUGINXX_UI_CHECK_EQ(kindOf(*again), kindOf(*row), "组件名一致");
    PLUGINXX_UI_CHECK_EQ(again->children.size(), row->children.size(), "结构一致");
}

PLUGINXX_UI_TEST(kit_列表项是数据对象) {
    // 列表项 / 菜单项产出的是普通数据对象（没有 kind），不进组件表也不能当块用
    const Json listItem = pluginxx::ui::kit::listItem({
        {"id",       "weekly"         },
        {"title",    "每周新歌"   },
        {"subtitle", "每周一更新"},
        {"trailing", "12 首"         },
        {"selected", true             },
        {"action",   "openPlaylist"   }
    });
    const auto text     = [](const Json& node, const char* key) {
        return node.contains(key) && node[key].is_string()
                       ? std::string(node[key].get_string_view())
                       : std::string();
    };
    PLUGINXX_UI_CHECK(listItem.is_object(), "产出对象");
    PLUGINXX_UI_CHECK(!listItem.contains("kind"), "数据对象没有 kind");
    PLUGINXX_UI_CHECK_EQ(text(listItem, "title"), std::string("每周新歌"), "主标题");
    PLUGINXX_UI_CHECK_EQ(text(listItem, "subtitle"), std::string("每周一更新"), "副标题");
    PLUGINXX_UI_CHECK_EQ(text(listItem, "trailing"), std::string("12 首"), "右侧文字");
    PLUGINXX_UI_CHECK_EQ(text(listItem, "action"), std::string("openPlaylist"), "动作短写");

    const Json menuItem = pluginxx::ui::kit::menuItem({
        {"title", "重命名"}
    });
    PLUGINXX_UI_CHECK_EQ(text(menuItem, "title"), std::string("重命名"), "菜单项标题");
    PLUGINXX_UI_CHECK(!menuItem.contains("icon"), "没给的字段省略");

    // 数据对象能直接放进列表块的 items 里并被解析回来
    Json items = Json::array();
    items.push_back(listItem);
    const Json    document = Json::object({
        {"kind",      "ListView"},
        {"items",     items     },
        {"emptyText", "空"     },
        {"showCount", true      }
    });
    const ItemPtr list     = pluginxx::ui::parseBlock(document);
    PLUGINXX_UI_CHECK(list->isKnown(), "列表块可解析");
    const std::vector<pluginxx::ui::ListItem>* listItems = pluginxx::ui::itemListItems(*list);
    PLUGINXX_UI_CHECK(listItems != nullptr && listItems->size() == 1, "一项列表项");
    if (listItems != nullptr && !listItems->empty()) {
        PLUGINXX_UI_CHECK_EQ((*listItems)[0].title.resolve(), std::string("每周新歌"), "项标题");
    }
    const pluginxx::ui::TextValue* emptyText = pluginxx::ui::fieldText(*list, "emptyText");
    PLUGINXX_UI_CHECK(
        emptyText != nullptr && emptyText->resolve() == std::string("空"),
        "空列表提示"
    );
    const bool* showCount = pluginxx::ui::fieldBool(*list, "showCount");
    PLUGINXX_UI_CHECK(showCount != nullptr && *showCount, "工具条标记项数");
}

PLUGINXX_UI_TEST(kit_按格换算) {
    PLUGINXX_UI_CHECK_EQ(pluginxx::ui::kit::cols(2), 16.0, "默认格宽 8u");
    PLUGINXX_UI_CHECK_EQ(pluginxx::ui::kit::rows(3), 60.0, "默认格高 20u");
    Capabilities caps = Capabilities::full();
    caps.cell.width   = 10.0;
    caps.cell.height  = 24.0;
    PLUGINXX_UI_CHECK_EQ(pluginxx::ui::kit::cols(2, &caps), 20.0, "客户端上报的格宽");
    PLUGINXX_UI_CHECK_EQ(pluginxx::ui::kit::rows(2, &caps), 48.0, "客户端上报的格高");
}

PLUGINXX_UI_TEST(kit_组件表与定义一致) {
    PLUGINXX_UI_CHECK_EQ(pluginxx::ui::kit::kKitVersion, 3, "kit 版本");
    // 数字是当前 schema 里的组件总数（新增组件时同步；与 gen/blocks.g.h 的
    // kBlockCount 是同一个值，这里写成字面量是为了让“定义变了”这件事在测试里可见）
    PLUGINXX_UI_CHECK_EQ(pluginxx::ui::gen::kBlockCount, static_cast<std::size_t>(33), "组件数量");
    // 客户端专属块不在基础表里：它们由客户端自己的定义提供
    PLUGINXX_UI_CHECK(!pluginxx::ui::isKnownBlock("demo.Panel"), "客户端专属块不在基础表里");
}

PLUGINXX_UI_TEST(kit_嵌套映射换名后能读到外层项) {
    const Json tmpl   = Json::parse(R"({
    "kind": "Column",
    "children": {
      "$map": "rows",
      "item": "row",
      "wrap": {
        "kind": "Column",
        "children": {
          "$map": "cells",
          "item": "cell",
          "wrap": {"kind": "Text", "text": "${row}-${cell}"}
        }
      }
    }
  })");
    const Json values = Json::parse(R"({"rows": ["A", "B"], "cells": [1, 2]})");
    const Json out    = pluginxx::ui::detail::expandKitTemplate(tmpl, values, nullptr);
    const auto text   = [](const Json& item) {
        return item["children"][0]["text"].is_string()
                     ? std::string(item["children"][0]["text"].get_string_view())
                     : std::string();
    };
    const Json& rows = out["children"];
    PLUGINXX_UI_CHECK_EQ(rows.size(), static_cast<std::size_t>(2), "两行");
    PLUGINXX_UI_CHECK_EQ(text(rows[0]), std::string("A-1"), "第一行第一项");
    PLUGINXX_UI_CHECK_EQ(
        std::string(rows[0]["children"][1]["text"].get_string_view()),
        std::string("A-2"),
        "第一行第二项"
    );
    PLUGINXX_UI_CHECK_EQ(
        std::string(rows[1]["children"][0]["text"].get_string_view()),
        std::string("B-1"),
        "第二行第一项"
    );
    PLUGINXX_UI_CHECK_EQ(
        std::string(rows[1]["children"][1]["text"].get_string_view()),
        std::string("B-2"),
        "第二行第二项"
    );
}

PLUGINXX_UI_TEST(kit_嵌套映射可以逐项遍历外层项) {
    const Json  tmpl   = Json::parse(R"({
    "kind": "Column",
    "children": {
      "$map": "rows",
      "item": "row",
      "wrap": {
        "kind": "Column",
        "children": {
          "$map": "row",
          "item": "cell",
          "wrap": {"kind": "Text", "text": "$cell"}
        }
      }
    }
  })");
    const Json  values = Json::parse(R"({"rows": [["a", "b"], ["c"]]})");
    const Json  out    = pluginxx::ui::detail::expandKitTemplate(tmpl, values, nullptr);
    const Json& rows   = out["children"];
    PLUGINXX_UI_CHECK_EQ(rows.size(), static_cast<std::size_t>(2), "两行");
    PLUGINXX_UI_CHECK_EQ(rows[0]["children"].size(), static_cast<std::size_t>(2), "第一行两项");
    PLUGINXX_UI_CHECK_EQ(rows[1]["children"].size(), static_cast<std::size_t>(1), "第二行一项");
    PLUGINXX_UI_CHECK_EQ(
        std::string(rows[0]["children"][0]["text"].get_string_view()),
        std::string("a"),
        "第一项"
    );
    PLUGINXX_UI_CHECK_EQ(
        std::string(rows[0]["children"][1]["text"].get_string_view()),
        std::string("b"),
        "第二项"
    );
    PLUGINXX_UI_CHECK_EQ(
        std::string(rows[1]["children"][0]["text"].get_string_view()),
        std::string("c"),
        "第三项"
    );
}

PLUGINXX_UI_TEST(kit_美元开头的非变量名按普通文本保留) {
    const Json  tmpl   = Json::parse(R"({"kind": "Column", "children": [
    {"kind": "Text", "text": "$100"},
    {"kind": "Text", "text": "$ 5"},
    {"kind": "Text", "text": "$left"}
  ]})");
    const Json  values = Json::parse(R"({"left": "左"})");
    const Json  out    = pluginxx::ui::detail::expandKitTemplate(tmpl, values, nullptr);
    const Json& items  = out["children"];
    PLUGINXX_UI_CHECK_EQ(items.size(), static_cast<std::size_t>(3), "三项");
    PLUGINXX_UI_CHECK_EQ(
        std::string(items[0]["text"].get_string_view()),
        std::string("$100"),
        "数字开头保留"
    );
    PLUGINXX_UI_CHECK_EQ(
        std::string(items[1]["text"].get_string_view()),
        std::string("$ 5"),
        "带空格保留"
    );
    PLUGINXX_UI_CHECK_EQ(
        std::string(items[2]["text"].get_string_view()),
        std::string("左"),
        "合法变量名照常替换"
    );
}
