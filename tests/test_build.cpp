// 构建器（build.h）：每个便捷构造出来的节点都能被解析、字段落在正确的位置
//
// 这一组用例同时充当"build.h 能编译"的守门：它是 header-only 的，只有真正被包含
// 才会暴露编译错误（曾经 `card()` 往 TextValue 上写字符串，直到有插件包含它才发现）。
#include "pluginxx/ui/build.h"

#include "pluginxx/ui/gen/model.g.h"
#include "pluginxx/ui/parse.h"
#include "test_framework.h"

#include <string>
#include <vector>

using pluginxx::ui::Action;
using pluginxx::ui::Item;
using pluginxx::ui::ItemPtr;
using utilxx_base::Json;

PLUGINXX_UI_TEST(构建器的节点都能被解析) {
    using namespace pluginxx::ui::build;
    std::vector<ItemPtr> items;
    items.push_back(title("标题"));
    items.push_back(caption("说明"));
    items.push_back(divider());
    items.push_back(gap(12));
    items.push_back(card(text("内容"), "卡片标题"));
    items.push_back(withGap(row(text("左"), expanded(text("右"))), 8));
    items.push_back(withGap(column(text("上"), spacer()), 6));
    items.push_back(sizedBox(40, 40, text("方")));
    items.push_back(align(text("居中"), "center", "center"));
    items.push_back(stack(text("底"), text("顶")));
    items.push_back(button("按钮", call("doIt"), "simple", true));
    items.push_back(badge("3"));
    items.push_back(progress(30, 100, "%"));
    items.push_back(icon("play", "▶"));
    items.push_back(image("cover", "a.png", "封面"));
    items.push_back(control("switch", "skipAds", pluginxx::ui::TextValue::of("跳过")));
    for (const ItemPtr& item : items) {
        PLUGINXX_UI_CHECK(!item->kindName().empty(), "节点有 kind");
        // 序列化一次再解析回来：字段名写错时这里就会露出来
        const ItemPtr again = pluginxx::ui::parseBlock(pluginxx::ui::dumpItem(*item));
        PLUGINXX_UI_CHECK_EQ(std::string(again->kindName()), std::string(item->kindName()),
                             "往返保留 kind");
    }
}

PLUGINXX_UI_TEST(构建器的文本与动作字段) {
    using namespace pluginxx::ui::build;
    const ItemPtr card = pluginxx::ui::build::card(text("内容"), "卡片标题");
    const auto*   blockPtr = pluginxx::ui::as<pluginxx::ui::BlockItem>(*card);
    PLUGINXX_UI_CHECK(blockPtr != nullptr, "card 建的是 Block 块");
    PLUGINXX_UI_CHECK_EQ(blockPtr->title.fallback, std::string("卡片标题"), "内容块标题");
    PLUGINXX_UI_CHECK_EQ(blockPtr->variant, std::string("card"), "内容块形态");

    const ItemPtr buttonItem = button("刷新", call("demo.render.select",
                                                   R"({"slot":"player.background"})"));
    const auto* buttonPtr = pluginxx::ui::as<pluginxx::ui::ButtonItem>(*buttonItem);
    PLUGINXX_UI_CHECK_EQ(buttonPtr->label.fallback, std::string("刷新"), "按钮文案");
    PLUGINXX_UI_CHECK_EQ(buttonPtr->variant, std::string("normal"), "按钮默认样式");
    PLUGINXX_UI_CHECK(!buttonPtr->highlight, "按钮默认非选中态");
    PLUGINXX_UI_CHECK(buttonPtr->action.kind == Action::Kind::Call, "按钮动作是 call");
    PLUGINXX_UI_CHECK_EQ(buttonPtr->action.name, std::string("demo.render.select"), "动作名");

    // 样式与选中态是两个独立的字段：highlight 写进 JSON 后要能往返
    const ItemPtr simple = button("收藏", {}, "simple", true);
    const ItemPtr simpleAgain = pluginxx::ui::parseBlock(pluginxx::ui::dumpItem(*simple));
    const auto* simpleItem = pluginxx::ui::as<pluginxx::ui::ButtonItem>(*simpleAgain);
    PLUGINXX_UI_CHECK_EQ(simpleItem->variant, std::string("simple"), "按钮样式往返");
    PLUGINXX_UI_CHECK(simpleItem->highlight, "选中态往返保留");

    // 按钮高度（u）：不写就是 auto（客户端用默认大小），写了要与数值一起往返
    PLUGINXX_UI_CHECK(buttonPtr->size.isAuto(), "按钮默认不指定高度");
    const ItemPtr sized = button("播放暂停", {}, "simple", false,
                                 pluginxx::ui::SizeValue::of(256));
    const ItemPtr sizedAgain = pluginxx::ui::parseBlock(pluginxx::ui::dumpItem(*sized));
    const auto* sizedItem = pluginxx::ui::as<pluginxx::ui::ButtonItem>(*sizedAgain);
    PLUGINXX_UI_CHECK(sizedItem->size.isValue(), "按钮高度往返后仍是数值");
    PLUGINXX_UI_CHECK_EQ(sizedItem->size.value, 256.0, "按钮高度值往返");

    const ItemPtr controlItem = pluginxx::ui::build::control("checkbox", "skipAds",
                                        pluginxx::ui::TextValue::of("跳过广告"),
                                        call("setSkipAds"));
    const auto* controlPtr = pluginxx::ui::as<pluginxx::ui::ControlItem>(*controlItem);
    PLUGINXX_UI_CHECK_EQ(controlPtr->control, std::string("checkbox"), "控件形态");
    PLUGINXX_UI_CHECK_EQ(controlPtr->id, std::string("skipAds"), "控件 id");
    PLUGINXX_UI_CHECK_EQ(controlPtr->label.fallback, std::string("跳过广告"), "控件标签");
    PLUGINXX_UI_CHECK(controlPtr->action.kind == Action::Kind::Call, "控件动作是 call");

    // 文本取值（i18n 键 + 命名占位）也能用构建器表达
    const ItemPtr textItem = text("兜底");
    const auto*   textPtr = pluginxx::ui::as<pluginxx::ui::TextItem>(*textItem);
    PLUGINXX_UI_CHECK_EQ(textPtr->text.resolve(), std::string("兜底"), "文本解析");
}
