// 客户端专属块：字段表驱动的解析 / 回写 / 适配 / 纯文本 / 外来块
//
// 库不知道这些块的字段含义：字段表来自客户端的定义，解析与回写由库按表完成。
// 这里用一个 `demo` 客户端把机制本身测一遍。
#include "pluginxx/ui/client.h"

#include "pluginxx/ui/adapt.h"
#include "pluginxx/ui/gen/model.g.h"
#include "pluginxx/ui/parse.h"
#include "pluginxx/ui/plain_text.h"

#include "test_framework.h"

#include <utilxx_base/json.h>

#include <iterator>
#include <string>
#include <utility>
#include <vector>

using pluginxx::ui::AdaptReport;
using pluginxx::ui::Capabilities;
using pluginxx::ui::ClientBlockMeta;
using pluginxx::ui::ClientDefinition;
using pluginxx::ui::ClientFieldMeta;
using pluginxx::ui::ClientPlainTextKind;
using pluginxx::ui::Item;
using pluginxx::ui::ItemPtr;
using pluginxx::ui::ParseReport;
using utilxx_base::Json;

namespace {

constexpr ClientFieldMeta kDemoFields[] = {
    {"title", "text", "", ""},
    {"body", "items", "", ""},
    {"wide", "bool", "", "false"},
    {"color", "color", "", "normal"},
    {"items", "listItems", "", ""},
};

// 分栏块的字段：横屏与竖屏各是一组子块
constexpr ClientFieldMeta kDemoSplitFields[] = {
    {"wide", "items", "", ""},
    {"narrow", "items", "", ""},
};

constexpr ClientBlockMeta kDemoBlocks[] = {
    {"demo.Panel", "demo", pluginxx::ui::AdaptRule::PlainTextMono, "",
     ClientPlainTextKind::Blocks, "body", "", kDemoFields, std::size(kDemoFields)},
    {"demo.Split", "demo", pluginxx::ui::AdaptRule::Flatten, "wide",
     ClientPlainTextKind::Fallback, "", "", kDemoSplitFields, std::size(kDemoSplitFields)},
};

void installDemo() {
    ClientDefinition definition;
    definition.host = "demo";
    definition.blocks.assign(std::begin(kDemoBlocks), std::end(kDemoBlocks));
    definition.enums["color"].push_back("role");
    pluginxx::ui::installClientDefinition(std::move(definition));
}

Capabilities textOnly() {
    Capabilities caps;
    caps.blocks.emplace_back("Text");
    return caps;
}

std::vector<ItemPtr> oneBlock(const ItemPtr& item) {
    std::vector<ItemPtr> blocks;
    blocks.push_back(item->clone());
    return blocks;
}

} // namespace

PLUGINXX_UI_TEST(客户端块_按字段表解析与回写) {
    installDemo();
    ParseReport report;
    const Json json = Json::parse(R"({
        "kind": "demo.Panel",
        "title": "面板",
        "wide": true,
        "color": "role",
        "body": [{"kind": "Text", "text": "内容"}],
        "items": [{"id": "a", "title": "第一项"}]
    })");
    const ItemPtr parsed = pluginxx::ui::parseBlock(json, {}, &report);
    const auto* item = pluginxx::ui::as<pluginxx::ui::ClientItem>(*parsed);
    PLUGINXX_UI_CHECK(item != nullptr, "客户端块被识别");
    PLUGINXX_UI_CHECK_EQ(std::string(item->kindName()), std::string("demo.Panel"), "规范名");
    PLUGINXX_UI_CHECK_EQ(item->clientText("title").fallback, std::string("面板"), "文本字段");
    PLUGINXX_UI_CHECK(item->clientBool("wide"), "布尔字段");
    PLUGINXX_UI_CHECK_EQ(item->clientString("color"), std::string_view("role"), "追加的枚举取值");
    PLUGINXX_UI_CHECK_EQ(item->clientBlocks("body").size(), std::size_t(1), "子块");
    PLUGINXX_UI_CHECK_EQ(item->clientListItems("items").size(), std::size_t(1), "列表项");

    // 回写：写过的字段都输出
    const Json out = pluginxx::ui::dumpItem(*parsed);
    PLUGINXX_UI_CHECK_EQ(out["kind"].get_string_view(), std::string_view("demo.Panel"), "kind");
    PLUGINXX_UI_CHECK_EQ(out["title"].get_string_view(), std::string_view("面板"), "标题");
    PLUGINXX_UI_CHECK(out["wide"].get<bool>(), "布尔值");
    PLUGINXX_UI_CHECK_EQ(out["color"].get_string_view(), std::string_view("role"), "颜色");
    PLUGINXX_UI_CHECK_EQ(out["body"].size(), std::size_t(1), "子块数量");

    // 回写：没写的字段不出现在结果里
    const Json bare = pluginxx::ui::dumpItem(
        *pluginxx::ui::parseBlock(Json::parse(R"({"kind": "demo.Panel"})"), {}, &report));
    PLUGINXX_UI_CHECK(!bare.contains("color"), "缺省颜色不输出");
    PLUGINXX_UI_CHECK(!bare.contains("wide"), "缺省布尔不输出");

    pluginxx::ui::clearClientDefinition();
}

PLUGINXX_UI_TEST(客户端块_拼内容时的字段写入方法) {
    installDemo();
    // 生产侧（拼界面的一方）用 setClient* 写字段：写进去的值与解析出来的走同一条回写路径
    auto item       = std::make_unique<pluginxx::ui::ClientItem>();
    item->kindText  = "demo.Panel";
    item->setClientString("color", "role");
    item->setClientBool("wide", true);
    PLUGINXX_UI_CHECK_EQ(item->clientString("color"), std::string_view("role"), "字符串字段");
    PLUGINXX_UI_CHECK(item->clientBool("wide"), "布尔字段");

    const Json out = pluginxx::ui::dumpItem(*item);
    PLUGINXX_UI_CHECK_EQ(out["color"].get_string_view(), std::string_view("role"), "回写颜色");
    PLUGINXX_UI_CHECK(out["wide"].get<bool>(), "回写布尔");

    pluginxx::ui::clearClientDefinition();
}

PLUGINXX_UI_TEST(客户端块_容器里的子块跟着降级) {
    installDemo();
    ParseReport report;
    const Json json = Json::parse(R"({
        "kind": "demo.Panel",
        "body": [{"kind": "Sparkline", "data": [1, 2, 3]}]
    })");
    const ItemPtr parsed = pluginxx::ui::parseBlock(json, {}, &report);

    Capabilities caps;
    caps.blocks.emplace_back("Text");
    caps.blocks.emplace_back("demo.Panel");
    AdaptReport adapt;
    const std::vector<ItemPtr> adapted = pluginxx::ui::adaptBlocks(oneBlock(parsed), caps, &adapt);
    PLUGINXX_UI_CHECK_EQ(adapted.size(), std::size_t(1), "面板保留");
    const auto* panel = pluginxx::ui::as<pluginxx::ui::ClientItem>(*adapted.front());
    PLUGINXX_UI_CHECK(panel != nullptr, "适配后还是客户端块");
    PLUGINXX_UI_CHECK_EQ(panel->clientBlocks("body").size(), std::size_t(1), "子块还在");
    PLUGINXX_UI_CHECK_EQ(std::string(panel->clientBlocks("body").front()->kindName()),
                         std::string("Text"), "不支持的子块降成文本");

    pluginxx::ui::clearClientDefinition();
}

PLUGINXX_UI_TEST(客户端块_flattenFrom_决定展开哪个字段) {
    installDemo();
    ParseReport report;
    const Json json = Json::parse(R"({
        "kind": "demo.Split",
        "wide": [{"kind": "Text", "text": "横屏"}],
        "narrow": [{"kind": "Text", "text": "竖屏"}]
    })");
    const ItemPtr parsed = pluginxx::ui::parseBlock(json, {}, &report);
    AdaptReport adapt;
    const std::vector<ItemPtr> adapted =
        pluginxx::ui::adaptBlocks(oneBlock(parsed), textOnly(), &adapt);
    PLUGINXX_UI_CHECK_EQ(adapted.size(), std::size_t(1), "展开成一块");
    const pluginxx::ui::TextValue* text = pluginxx::ui::fieldText(*adapted.front(), "text");
    PLUGINXX_UI_CHECK(text != nullptr && text->fallback == std::string("横屏"), "展开 wide 字段");

    pluginxx::ui::clearClientDefinition();
}

PLUGINXX_UI_TEST(客户端块_别的客户端的块整块忽略) {
    installDemo();
    ParseReport report;
    const Json json = Json::parse(R"({
        "kind": "other.Panel",
        "fallback": "别的客户端的内容",
        "body": [{"kind": "Text", "text": "不该画出来"}]
    })");
    const ItemPtr parsed = pluginxx::ui::parseBlock(json, {}, &report);
    PLUGINXX_UI_CHECK(!parsed->isKnown(), "未识别");
    PLUGINXX_UI_CHECK(parsed->foreign, "标成外来块");

    AdaptReport adapt;
    const std::vector<ItemPtr> adapted =
        pluginxx::ui::adaptBlocks(oneBlock(parsed), textOnly(), &adapt);
    PLUGINXX_UI_CHECK(adapted.empty(), "整块丢弃");
    bool noted = false;
    for (const std::string& note : adapt.notes) {
        if (note.find("other.Panel") != std::string::npos) {
            noted = true;
        }
    }
    PLUGINXX_UI_CHECK(noted, "记了一条说明");

    pluginxx::ui::clearClientDefinition();
}

PLUGINXX_UI_TEST(客户端定义_枚举表按生成物里的写法安装) {
    // 生成物里的安装循环就是这段写法（<前缀>_ui_blocks.g.h）；字段名对不上时
    // 客户端仓库编不过，这里先把它编一遍
    constexpr pluginxx::ui::ClientEnumValue kEnums[] = {
        {"color", "role"   },
        {"color", "accent2"},
    };
    ClientDefinition definition;
    definition.host = "demo";
    for (const pluginxx::ui::ClientEnumValue& entry : kEnums) {
        definition.enums[std::string(entry.enumName)].emplace_back(entry.value);
    }
    pluginxx::ui::installClientDefinition(std::move(definition));

    const std::vector<std::string> base = pluginxx::ui::baseEnumValues("color");
    const std::vector<std::string> values
        = pluginxx::ui::clientDefinition().enumValues("color", base);
    PLUGINXX_UI_CHECK_EQ(values.size(), base.size() + 2, "基础取值 + 追加 2 个");
    PLUGINXX_UI_CHECK_EQ(values.front(), base.front(), "基础取值在前");
    PLUGINXX_UI_CHECK_EQ(values.back(), std::string("accent2"), "追加取值在后");

    pluginxx::ui::clearClientDefinition();
}

PLUGINXX_UI_TEST(客户端定义_追加的语义色对基础组件生效) {
    // 基础组件的 color 字段先查基础表，查不到再看客户端追加的取值
    // （终端就是把会话角色色 tool / thinking 这类当作追加取值）
    installDemo();
    ParseReport report;
    const ItemPtr role = pluginxx::ui::parseBlock(
        Json::parse(R"({"kind":"Text","text":"角色色","color":"role"})"), {}, &report);
    PLUGINXX_UI_CHECK_EQ(*pluginxx::ui::fieldString(*role, "color"), std::string("role"),
                         "追加的语义色保留");

    // 写法大小写按定义里的写法统一
    const ItemPtr upper = pluginxx::ui::parseBlock(
        Json::parse(R"({"kind":"Text","text":"大写","color":"ROLE"})"), {}, &report);
    PLUGINXX_UI_CHECK_EQ(*pluginxx::ui::fieldString(*upper, "color"), std::string("role"),
                         "忽略大小写");

    // 没追加的取值还是退回默认（Text 的默认色是 normal）
    const ItemPtr unknown = pluginxx::ui::parseBlock(
        Json::parse(R"({"kind":"Text","text":"未知","color":"nope"})"), {}, &report);
    PLUGINXX_UI_CHECK_EQ(*pluginxx::ui::fieldString(*unknown, "color"), std::string("normal"),
                         "未知色退回默认");

    pluginxx::ui::clearClientDefinition();

    // 定义卸掉以后追加的取值不再有效
    const ItemPtr after = pluginxx::ui::parseBlock(
        Json::parse(R"({"kind":"Text","text":"卸载后","color":"role"})"), {}, &report);
    PLUGINXX_UI_CHECK_EQ(*pluginxx::ui::fieldString(*after, "color"), std::string("normal"),
                         "卸载定义后退回默认");
}

PLUGINXX_UI_TEST(客户端块_纯文本按配方取) {
    installDemo();
    ParseReport report;
    const Json json = Json::parse(R"({
        "kind": "demo.Panel",
        "body": [{"kind": "Text", "text": "第一行"}, {"kind": "Text", "text": "第二行"}]
    })");
    const ItemPtr parsed = pluginxx::ui::parseBlock(json, {}, &report);
    const std::string text = pluginxx::ui::plainTextItem(*parsed);
    PLUGINXX_UI_CHECK_EQ(text, std::string("第一行\n第二行"), "blocks 配方读指定字段");

    pluginxx::ui::clearClientDefinition();
}
