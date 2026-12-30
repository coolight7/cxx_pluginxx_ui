// 降级适配
#include "pluginxx/ui/adapt.h"

#include "pluginxx/ui/gen/adapt_rules.g.h"
#include "pluginxx/ui/client.h"
#include "pluginxx/ui/gen/model.g.h"
#include "pluginxx/ui/parse.h"
#include "test_framework.h"

#include <utilxx_base/json.h>

#include <cstddef>
#include <string>
#include <vector>

using pluginxx::ui::AdaptReport;
using pluginxx::ui::Capabilities;
using pluginxx::ui::Item;
using pluginxx::ui::ItemPtr;
using pluginxx::ui::Limits;
using pluginxx::ui::ParseReport;
using utilxx_base::Json;

namespace {

std::vector<ItemPtr> parseFixture(const char* name) {
    const std::string text = pluginxx_ui_test::readFixture(name);
    return pluginxx::ui::parseBlocks(Json::parse(text));
}

/// 块树里出现过的组件名（含子块）
void collectKinds(const std::vector<ItemPtr>& items, std::vector<std::string>& out) {
    for (const ItemPtr& item : items) {
        out.push_back(std::string(item->kindName()));
        collectKinds(item->children, out);
    }
}

/// 去掉若干组件后的能力
Capabilities capsWithout(const std::vector<std::string>& remove) {
    Capabilities caps = pluginxx::ui::fullCapabilities();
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

/// 块上的文本（`text` 字段）
std::string textOf(const Item& item) {
    const pluginxx::ui::TextValue* text = pluginxx::ui::fieldText(item, "text");
    return text != nullptr ? text->fallback : std::string();
}

} // namespace

PLUGINXX_UI_TEST(完整能力下适配不改结构) {
    const std::vector<ItemPtr> items = parseFixture("core.json");
    const auto              out   = pluginxx::ui::adaptBlocks(items, Capabilities::full());
    PLUGINXX_UI_CHECK_EQ(out.size(), items.size(), "块数不变");
    std::vector<std::string> kinds;
    collectKinds(out, kinds);
    for (const std::string& kind : kinds) {
        PLUGINXX_UI_CHECK(
            pluginxx::ui::canonicalKind(kind) == kind, "组件名都是规范名：" + kind
        );
    }
}

PLUGINXX_UI_TEST(自定义内容与客户端块里的子块也会降级) {
    // 客户端块的容器字段里装的也是块：不支持的组件在那里同样要按规则降级
    pluginxx::ui::ClientDefinition definition;
    definition.host = "demo";
    static constexpr pluginxx::ui::ClientFieldMeta kFields[] = {
        {"body", "items", "", ""},
    };
    static constexpr pluginxx::ui::ClientBlockMeta kBlocks[] = {
        {"demo.Panel", "demo", pluginxx::ui::AdaptRule::PlainTextMono, "",
         pluginxx::ui::ClientPlainTextKind::Blocks, "body", "", kFields, 1},
    };
    definition.blocks.assign(kBlocks, kBlocks + 1);
    pluginxx::ui::installClientDefinition(std::move(definition));

    const std::vector<ItemPtr> items = pluginxx::ui::parseBlocks(Json::parse(R"([
        {"kind":"ListViewBase","items":[
            {"custom":[{"kind":"Sparkline","data":[1,2,3],"fallback":"小图"}]}]},
        {"kind":"demo.Panel",
         "body":[{"kind":"Sparkline","data":[1],"fallback":"条形"}]}
    ])"));
    Capabilities caps = capsWithout({"Sparkline"});
    caps.blocks.emplace_back("demo.Panel");
    const auto out = pluginxx::ui::adaptBlocks(items, caps);
    PLUGINXX_UI_CHECK_EQ(out.size(), static_cast<std::size_t>(2), "两个顶层块都在");

    // 列表项 custom 里的 Sparkline 变成文本（不支持的组件不能在那里静默消失）
    const std::vector<pluginxx::ui::ListItem>* listItems = pluginxx::ui::itemListItems(*out[0]);
    PLUGINXX_UI_CHECK(listItems != nullptr && listItems->size() == 1, "列表项还在");
    const std::vector<ItemPtr>& custom = (*listItems)[0].custom;
    PLUGINXX_UI_CHECK_EQ(custom.size(), static_cast<std::size_t>(1), "自定义内容还在");
    PLUGINXX_UI_CHECK_EQ(std::string(custom[0]->kindName()), std::string("Text"), "降成文本");
    PLUGINXX_UI_CHECK_EQ(textOf(*custom[0]), std::string("小图"), "用了 fallback");

    // 客户端块容器里的子块同样过适配
    const auto* panel = pluginxx::ui::as<pluginxx::ui::ClientItem>(*out[1]);
    PLUGINXX_UI_CHECK(panel != nullptr, "面板还是客户端块");
    const std::vector<ItemPtr>& body = panel->clientBlocks("body");
    PLUGINXX_UI_CHECK_EQ(body.size(), static_cast<std::size_t>(1), "body 还在");
    PLUGINXX_UI_CHECK_EQ(std::string(body[0]->kindName()), std::string("Text"), "body 降成文本");
    pluginxx::ui::clearClientDefinition();
}

PLUGINXX_UI_TEST(最小能力全部降级到文本) {
    const std::vector<ItemPtr> items = parseFixture("core.json");
    AdaptReport             report;
    const auto out = pluginxx::ui::adaptBlocks(items, Capabilities::minimal(), &report);
    PLUGINXX_UI_CHECK(!out.empty(), "仍有内容");
    for (const ItemPtr& item : out) {
        PLUGINXX_UI_CHECK_EQ(std::string(item->kindName()), std::string("Text"), "只剩 Text");
        PLUGINXX_UI_CHECK(item->children.empty(), "Text 不带子块");
    }
}

PLUGINXX_UI_TEST(终端能力下降级为文本) {
    // 终端常见能力：没有 Image / Stack / Icon / Sparkline / 着色器
    const Capabilities caps = capsWithout({"Image", "Stack", "Icon", "Sparkline"});
    const std::vector<ItemPtr> items = parseFixture("gui_heavy.json");
    AdaptReport             report;
    const auto              out = pluginxx::ui::adaptBlocks(items, caps, &report);
    std::vector<std::string> kinds;
    collectKinds(out, kinds);
    for (const std::string& kind : kinds) {
        PLUGINXX_UI_CHECK(caps.supportsBlock(kind), "只产出客户端支持的组件：" + kind);
    }
    // 图片退成 alt 文本（可能在子块里，递归找）
    std::vector<const Item*> queue;
    for (const ItemPtr& item : out) {
        queue.push_back(item.get());
    }
    bool hasAltText = false;
    while (!queue.empty()) {
        const Item* item = queue.back();
        queue.pop_back();
        if (item->kind == pluginxx::ui::BlockKind::Text && textOf(*item) == "封面") {
            hasAltText = true;
        }
        for (const ItemPtr& child : item->children) {
            queue.push_back(child.get());
        }
    }
    PLUGINXX_UI_CHECK(hasAltText, "Image 退成 alt 文本");
}

PLUGINXX_UI_TEST(容器不支持时展开子块) {
    const Capabilities caps = capsWithout({"Block", "Padding", "Align", "Collapse"});
    const std::vector<ItemPtr> items = pluginxx::ui::parseBlocks(Json::parse(R"([
        {"kind":"Block","title":"卡片","child":{"kind":"Text","text":"内容"}}
    ])"));
    const auto out = pluginxx::ui::adaptBlocks(items, caps);
    PLUGINXX_UI_CHECK_EQ(out.size(), static_cast<std::size_t>(2), "标题行 + 子块");
    PLUGINXX_UI_CHECK_EQ(std::string(out[0]->kindName()), std::string("Text"), "标题变成文本");
    PLUGINXX_UI_CHECK_EQ(textOf(*out[0]), std::string("卡片"), "标题内容");
    PLUGINXX_UI_CHECK_EQ(textOf(*out[1]), std::string("内容"), "子块");
}

PLUGINXX_UI_TEST(单块容器给两块时只画第一块) {
    ParseReport report;
    const ItemPtr item = pluginxx::ui::parseBlock(
        Json::parse(R"({"kind":"Block","child":[
            {"kind":"Text","text":"第一块"},
            {"kind":"Text","text":"第二块"}
        ]})"),
        Limits{}, &report
    );
    PLUGINXX_UI_CHECK_EQ(item->children.size(), static_cast<std::size_t>(1), "只收一块");
    PLUGINXX_UI_CHECK_EQ(textOf(*item->children.front()), std::string("第一块"), "取第一块");
    PLUGINXX_UI_CHECK_EQ(report.warnings.size(), static_cast<std::size_t>(1), "记了一条提示");
}

PLUGINXX_UI_TEST(不支持的可选块退成纯文本) {
    const Capabilities caps = capsWithout({"Sparkline", "Markdown"});
    const std::vector<ItemPtr> items = pluginxx::ui::parseBlocks(Json::parse(R"([
        {"kind":"Sparkline","data":[1,2,3],"showLast":true},
        {"kind":"Markdown","text":"# 标题"}
    ])"));
    const auto out = pluginxx::ui::adaptBlocks(items, caps);
    PLUGINXX_UI_CHECK_EQ(out.size(), static_cast<std::size_t>(2), "都保留成文本");
    for (const ItemPtr& item : out) {
        PLUGINXX_UI_CHECK_EQ(std::string(item->kindName()), std::string("Text"), "退成 Text");
        PLUGINXX_UI_CHECK(!textOf(*item).empty(), "文本非空");
    }
}

PLUGINXX_UI_TEST(未知组件用兜底文本) {
    const std::vector<ItemPtr> items = pluginxx::ui::parseBlocks(Json::parse(R"([
        {"kind":"Whatever","fallback":"兜底文本"}
    ])"));
    const auto out = pluginxx::ui::adaptBlocks(items, Capabilities::full());
    PLUGINXX_UI_CHECK_EQ(out.size(), static_cast<std::size_t>(1), "保留一个块");
    PLUGINXX_UI_CHECK_EQ(std::string(out[0]->kindName()), std::string("Text"), "变成文本");
    PLUGINXX_UI_CHECK_EQ(textOf(*out[0]), std::string("兜底文本"), "用 fallback");
    const std::string* color = pluginxx::ui::fieldString(*out[0], "color");
    PLUGINXX_UI_CHECK(color != nullptr && *color == std::string("hint"), "次要样式");
}

PLUGINXX_UI_TEST(控件形态不支持时退成只读文本) {
    Capabilities caps = Capabilities::full();
    caps.controls     = {"checkbox"};
    const std::vector<ItemPtr> items = pluginxx::ui::parseBlocks(Json::parse(R"([
        {"kind":"Control","control":"select","id":"theme","label":"主题","value":"dark",
         "options":[{"value":"dark","label":"深色"}]}
    ])"));
    AdaptReport report;
    const auto  out = pluginxx::ui::adaptBlocks(items, caps, &report);
    PLUGINXX_UI_CHECK_EQ(out.size(), static_cast<std::size_t>(1), "保留一个块");
    PLUGINXX_UI_CHECK_EQ(std::string(out[0]->kindName()), std::string("Text"), "退成只读文本");
    PLUGINXX_UI_CHECK_EQ(textOf(*out[0]), std::string("主题: 深色"), "文本含当前值");
    PLUGINXX_UI_CHECK(!report.notes.empty(), "记了一条说明");
}

PLUGINXX_UI_TEST(percent与aspect不支持时退回内容尺寸) {
    Capabilities caps = Capabilities::full();
    caps.percent      = false;
    caps.aspect       = false;
    const std::vector<ItemPtr> items = pluginxx::ui::parseBlocks(Json::parse(R"([
        {"kind":"SizedBox","width":{"percent":50},"height":40,"aspect":1.5}
    ])"));
    const auto out = pluginxx::ui::adaptBlocks(items, caps);
    PLUGINXX_UI_CHECK_EQ(out.size(), static_cast<std::size_t>(1), "保留一个块");
    const pluginxx::ui::SizeValue* width = pluginxx::ui::fieldSize(*out[0], "width");
    const pluginxx::ui::SizeValue* height = pluginxx::ui::fieldSize(*out[0], "height");
    const double* aspect = pluginxx::ui::fieldFloat(*out[0], "aspect");
    PLUGINXX_UI_CHECK(width != nullptr && width->isAuto(), "percent 宽度退成内容尺寸");
    PLUGINXX_UI_CHECK(height != nullptr && height->isValue(), "数值高度保留");
    PLUGINXX_UI_CHECK(aspect != nullptr && *aspect == 0.0, "纵横比被忽略");
}

PLUGINXX_UI_TEST(层数上限按客户端能力截断) {
    Capabilities caps = Capabilities::full();
    caps.limits.maxDepth = 1;
    const std::vector<ItemPtr> items = pluginxx::ui::parseBlocks(Json::parse(R"([
        {"kind":"Block","child":{"kind":"Block","child":{"kind":"Text","text":"深处"}}}
    ])"));
    AdaptReport report;
    const auto  out = pluginxx::ui::adaptBlocks(items, caps, &report);
    PLUGINXX_UI_CHECK_EQ(out.size(), static_cast<std::size_t>(1), "顶层保留");
    PLUGINXX_UI_CHECK_EQ(out[0]->children.size(), static_cast<std::size_t>(1), "保留一层子块");
    PLUGINXX_UI_CHECK(out[0]->children[0]->children.empty(), "超过层数的子块被丢弃");
    PLUGINXX_UI_CHECK(!report.notes.empty(), "记了一条说明");
}

PLUGINXX_UI_TEST(手势块在不支持时展开子块) {
    const Capabilities caps = capsWithout({"GestureDetector", "GestureListener", "MouseRegion"});
    const std::vector<ItemPtr> items = pluginxx::ui::parseBlocks(Json::parse(R"([
        {"kind":"GestureDetector","onTap":"open","child":{"kind":"Text","text":"点我"}},
        {"kind":"GestureListener","onPointerDown":"down","child":{"kind":"Text","text":"拖"}},
        {"kind":"MouseRegion","cursor":"click","onHover":"hover","child":{"kind":"Text","text":"悬停"}}
    ])"));
    AdaptReport report;
    const auto  out = pluginxx::ui::adaptBlocks(items, caps, &report);
    PLUGINXX_UI_CHECK_EQ(out.size(), static_cast<std::size_t>(3), "三块都在");
    PLUGINXX_UI_CHECK_EQ(std::string(out[0]->kindName()), std::string("Text"), "手势容器展开成子块");
    PLUGINXX_UI_CHECK_EQ(textOf(*out[0]), std::string("点我"), "手势块保留子块内容");
    PLUGINXX_UI_CHECK_EQ(textOf(*out[1]), std::string("拖"), "指针容器保留子块内容");
    PLUGINXX_UI_CHECK_EQ(textOf(*out[2]), std::string("悬停"), "鼠标容器保留子块内容");

    // 声明支持时原样保留（含各自的回调与属性）
    const auto full = pluginxx::ui::adaptBlocks(items, Capabilities::full());
    PLUGINXX_UI_CHECK_EQ(full.size(), static_cast<std::size_t>(3), "完整能力下块数不变");
    PLUGINXX_UI_CHECK_EQ(std::string(full[0]->kindName()), std::string("GestureDetector"),
                         "完整能力保留手势块");
    const auto* gesture = pluginxx::ui::as<pluginxx::ui::GestureDetectorItem>(*full[0]);
    PLUGINXX_UI_CHECK(gesture != nullptr && gesture->onTap.name == std::string("open"),
                      "回调不丢");
    const std::string* cursor = pluginxx::ui::fieldString(*full[2], "cursor");
    PLUGINXX_UI_CHECK(cursor != nullptr && *cursor == std::string("click"), "光标不丢");
}

PLUGINXX_UI_TEST(值作用域在不支持时展开子块) {
    const Capabilities     caps  = capsWithout({"ValueScope"});
    const std::vector<ItemPtr> items = pluginxx::ui::parseBlocks(Json::parse(R"([
        {"kind":"ValueScope","id":"panel",
         "values":[{"id":"count","value":0}],
         "child":{"kind":"Text","text":"值作用域"}}
    ])"));
    const auto out = pluginxx::ui::adaptBlocks(items, caps);
    PLUGINXX_UI_CHECK_EQ(out.size(), static_cast<std::size_t>(1), "展开成子块");
    PLUGINXX_UI_CHECK_EQ(std::string(out[0]->kindName()), std::string("Text"), "值作用域展开成子块");
    PLUGINXX_UI_CHECK_EQ(textOf(*out[0]), std::string("值作用域"), "保留子块内容");

    // 声明支持时原样保留（含块 id 与 values）
    const auto full = pluginxx::ui::adaptBlocks(items, Capabilities::full());
    PLUGINXX_UI_CHECK_EQ(full.size(), static_cast<std::size_t>(1), "完整能力下块数不变");
    PLUGINXX_UI_CHECK_EQ(std::string(full[0]->kindName()), std::string("ValueScope"),
                         "完整能力保留值作用域");
    PLUGINXX_UI_CHECK_EQ(full[0]->id, std::string("panel"), "块 id 不丢");
    const auto* scope = pluginxx::ui::as<pluginxx::ui::ValueScopeItem>(*full[0]);
    PLUGINXX_UI_CHECK(scope != nullptr && !scope->values.empty(), "values 不丢");
}

PLUGINXX_UI_TEST(适配规则表与定义一致) {
    PLUGINXX_UI_CHECK(
        pluginxx::ui::adaptRuleOf("ThemeScope") == pluginxx::ui::AdaptRule::Flatten,
        "ThemeScope → flatten"
    );
    PLUGINXX_UI_CHECK(
        pluginxx::ui::adaptRuleOf("ValueScope") == pluginxx::ui::AdaptRule::Flatten,
        "ValueScope → flatten"
    );
    PLUGINXX_UI_CHECK(
        pluginxx::ui::adaptRuleOf("Stack") == pluginxx::ui::AdaptRule::LastChild, "Stack → lastChild"
    );
    PLUGINXX_UI_CHECK(
        pluginxx::ui::adaptRuleOf("Image") == pluginxx::ui::AdaptRule::AltText, "Image → altText"
    );
    PLUGINXX_UI_CHECK(
        pluginxx::ui::adaptRuleOf("Block") == pluginxx::ui::AdaptRule::Flatten, "Block → flatten"
    );
    PLUGINXX_UI_CHECK(
        pluginxx::ui::adaptRuleOf("Text") == pluginxx::ui::AdaptRule::Terminal, "Text → terminal"
    );
    PLUGINXX_UI_CHECK_EQ(
        pluginxx::ui::gen::kAdaptRuleCount, pluginxx::ui::gen::kBlockCount, "每个组件都有规则"
    );
}
