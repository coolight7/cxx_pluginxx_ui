// 属性绑定求值
#include "pluginxx/ui/resolve.h"

#include "pluginxx/ui/gen/model.g.h"
#include "pluginxx/ui/parse.h"
#include "test_framework.h"

#include <utilxx_base/json.h>

#include <algorithm>
#include <string>

using pluginxx::ui::BindEnv;
using pluginxx::ui::BindTopics;
using pluginxx::ui::BroadcastTable;
using pluginxx::ui::Document;
using pluginxx::ui::ExprValue;
using pluginxx::ui::Item;
using pluginxx::ui::ItemPtr;
using pluginxx::ui::ResolveReport;
using utilxx_base::Json;

namespace {

/// 解析一个块（不关心提示）
ItemPtr parseOne(const char* json) {
    return pluginxx::ui::parseBlock(Json::parse(json));
}

/// 解析一份文档（不关心提示）
Document parseDoc(const char* json) {
    return pluginxx::ui::parseDocument(Json::parse(json));
}

/// 块上某个文本字段的 fallback（没有这个字段返回空）
std::string textOf(const Item& item, const char* name = "text") {
    const pluginxx::ui::TextValue* text = pluginxx::ui::fieldText(item, name);
    return text != nullptr ? text->fallback : std::string();
}

/// 块上某个数值字段（没有这个字段返回 0）
double numberOf(const Item& item, const char* name) {
    const double* value = pluginxx::ui::fieldFloat(item, name);
    return value != nullptr ? *value : 0.0;
}

} // namespace

PLUGINXX_UI_TEST(公共字段visible的字面量与绑定) {
    // 字面量：解析时就写进字段
    const ItemPtr hidden = parseOne(R"({"kind":"Text","text":"看不见","visible":false})");
    PLUGINXX_UI_CHECK(!hidden->visible, "字面量 false 直接生效");
    const ItemPtr shown = parseOne(R"({"kind":"Text","text":"看得见"})");
    PLUGINXX_UI_CHECK(shown->visible, "没写默认可见");

    // 绑定：字段保持默认值，属性名记进 binds，求值后写回
    const ItemPtr bound =
        parseOne(R"({"kind":"Text","text":"跟着播放状态","visible":{"$bind":"playing"}})");
    PLUGINXX_UI_CHECK(bound->visible, "绑定写法解析后还是默认值");
    PLUGINXX_UI_CHECK_EQ(bound->binds.size(), static_cast<std::size_t>(1), "记下一条绑定");
    PLUGINXX_UI_CHECK_EQ(bound->binds.front().attr, std::string("visible"), "属性名");

    BindEnv env;
    env.vars.emplace_back("playing", ExprValue::ofBool(false));
    const ItemPtr resolved = pluginxx::ui::resolveItem(*bound, env, nullptr);
    PLUGINXX_UI_CHECK(!resolved->visible, "求值 false 后不可见");
    PLUGINXX_UI_CHECK(resolved->binds.empty(), "求值后绑定清空");
}

PLUGINXX_UI_TEST(进度值的绑定与fallback) {
    const ItemPtr item = parseOne(
        R"({"kind":"Progress","label":"额度","value":{"$bind":{"expr":"used","fallback":35}},"unit":"%"})"
    );
    PLUGINXX_UI_CHECK_EQ(numberOf(*item, "value"), 0.0, "解析后保持默认值");

    BindEnv env;
    env.vars.emplace_back("used", ExprValue::ofNumber(72));
    const ItemPtr resolved = pluginxx::ui::resolveItem(*item, env, nullptr);
    PLUGINXX_UI_CHECK_EQ(numberOf(*resolved, "value"), 72.0, "求值写回数值");
    PLUGINXX_UI_CHECK_EQ(*pluginxx::ui::fieldString(*resolved, "unit"), std::string("%"),
                         "其它字段不受影响");

    // 客户端不支持绑定：只用声明里的 fallback
    BindEnv disabled;
    disabled.enabled = false;
    const ItemPtr fallbackOnly = pluginxx::ui::resolveItem(*item, disabled, nullptr);
    PLUGINXX_UI_CHECK_EQ(numberOf(*fallbackOnly, "value"), 35.0, "关掉求值时用 fallback");
}

PLUGINXX_UI_TEST(认不出的绑定属性只记提示) {
    const ItemPtr item = parseOne(R"({"kind":"Text","text":"x","noSuchField":{"$bind":"flag"}})");
    ResolveReport report;
    BindEnv       env;
    env.vars.emplace_back("flag", ExprValue::ofBool(true));
    const ItemPtr resolved = pluginxx::ui::resolveItem(*item, env, &report);
    PLUGINXX_UI_CHECK_EQ(textOf(*resolved), std::string("x"), "其它字段不受影响");
    PLUGINXX_UI_CHECK_EQ(report.warnings.size(), static_cast<std::size_t>(1), "记了一条提示");
}

PLUGINXX_UI_TEST(带子块的绑定不重复子块) {
    const ItemPtr column = parseOne(R"({
        "kind":"Column",
        "children":[
            {"kind":"Text","text":{"$bind":"name"}},
            {"kind":"Text","text":"字面"}
        ]
    })");
    PLUGINXX_UI_CHECK_EQ(column->children.size(), static_cast<std::size_t>(2), "解析后两个子块");

    BindEnv env;
    env.vars.emplace_back("name", ExprValue::ofString("新值"));
    const ItemPtr resolved = pluginxx::ui::resolveItem(*column, env, nullptr);
    PLUGINXX_UI_CHECK_EQ(resolved->children.size(), static_cast<std::size_t>(2),
                         "求值后仍是两个子块");
    PLUGINXX_UI_CHECK_EQ(textOf(*resolved->children[0]), std::string("新值"), "绑定的子块被求值");
    PLUGINXX_UI_CHECK_EQ(textOf(*resolved->children[1]), std::string("字面"), "字面的子块不变");
}

PLUGINXX_UI_TEST(嵌套容器里的绑定被求值) {
    const ItemPtr list = parseOne(R"({
        "kind":"ListView",
        "items":[
            {"id":"a","custom":[{"kind":"Text","text":{"$bind":"name"}}]}
        ],
        "header":[{"kind":"Text","text":{"$bind":"name"}}],
        "footer":[{"kind":"Text","text":{"$bind":"name"}}],
        "toolbar":[{"kind":"Text","text":{"$bind":"name"}}]
    })");
    const ItemPtr slot = parseOne(
        R"({"kind":"UISlot","slot":"a.b","fallback":{"kind":"Text","text":{"$bind":"name"}}})"
    );

    BindEnv env;
    env.vars.emplace_back("name", ExprValue::ofString("V"));
    const ItemPtr a = pluginxx::ui::resolveItem(*list, env, nullptr);
    const std::vector<pluginxx::ui::ListItem>* items = pluginxx::ui::itemListItems(*a);
    PLUGINXX_UI_CHECK(items != nullptr && !(*items)[0].custom.empty(), "列表项自定义内容在");
    PLUGINXX_UI_CHECK_EQ(textOf(*(*items)[0].custom[0]), std::string("V"), "列表项自定义内容");
    const std::vector<ItemPtr>* header = pluginxx::ui::itemHeader(*a);
    const std::vector<ItemPtr>* footer = pluginxx::ui::itemFooter(*a);
    const std::vector<ItemPtr>* toolbar = pluginxx::ui::itemToolbar(*a);
    PLUGINXX_UI_CHECK_EQ(textOf(*(*header)[0]), std::string("V"), "列表头");
    PLUGINXX_UI_CHECK_EQ(textOf(*(*footer)[0]), std::string("V"), "列表尾");
    PLUGINXX_UI_CHECK_EQ(textOf(*(*toolbar)[0]), std::string("V"), "工具条");
    const ItemPtr b = pluginxx::ui::resolveItem(*slot, env, nullptr);
    const std::vector<ItemPtr>* slotFallback = pluginxx::ui::itemSlotFallback(*b);
    PLUGINXX_UI_CHECK_EQ(textOf(*(*slotFallback)[0]), std::string("V"), "插槽回退块");

    // 客户端专属块的块字段：字段名由客户端定义，类型为 Blocks
    const ItemPtr clientBlock = parseOne(
        R"({"kind":"demo.Widget","blocks":[{"kind":"Text","text":{"$bind":"name"}}]})"
    );
    if (const auto* fields = pluginxx::ui::itemClientFields(*clientBlock)) {
        const ItemPtr resolved = pluginxx::ui::resolveItem(*clientBlock, env, nullptr);
        for (const auto& [key, field] : *pluginxx::ui::itemClientFields(*resolved)) {
            (void)key;
            if (field.type == pluginxx::ui::ClientFieldType::Blocks && !field.blocks.empty()) {
                PLUGINXX_UI_CHECK_EQ(textOf(*field.blocks[0]), std::string("V"), "客户端块字段");
            }
        }
        (void)fields;
    }
}

PLUGINXX_UI_TEST(列表项与表格单元格的值绑定被求值) {
    const ItemPtr list = parseOne(R"({
        "kind":"ListView",
        "items":[{"id":"a","title":{"$bind":"name"},"selected":{"$bind":"on"}}],
        "menu":[{"title":{"$bind":"name"}}]
    })");
    const ItemPtr table = parseOne(R"({
        "kind":"Table",
        "columns":[{"title":{"$bind":"name"},"width":{"$bind":"w"}}],
        "rows":[[{"text":{"$bind":"name"}}]]
    })");
    const ItemPtr kv = parseOne(
        R"({"kind":"KV","pairs":[{"k":{"$bind":"name"},"v":{"$bind":"w"},"vColor":{"$bind":"color"}}]})"
    );
    const ItemPtr tree = parseOne(R"({
        "kind":"Tree",
        "nodes":[{"label":{"$bind":"name"},"children":[{"label":{"$bind":"name"}}]}]
    })");

    BindEnv env;
    env.vars.emplace_back("name", ExprValue::ofString("V"));
    env.vars.emplace_back("on", ExprValue::ofBool(true));
    env.vars.emplace_back("w", ExprValue::ofNumber(7));
    env.vars.emplace_back("color", ExprValue::ofString("accent"));

    const std::vector<pluginxx::ui::KeyValuePair>* kvPairs = pluginxx::ui::itemPairs(*kv);
    PLUGINXX_UI_CHECK(kvPairs != nullptr && kvPairs->size() == 1, "KV 解析出一个键值对");
    PLUGINXX_UI_CHECK_EQ((*kvPairs)[0].binds.size(), static_cast<std::size_t>(3), "KV 有3条绑定");
    PLUGINXX_UI_CHECK_EQ((*kvPairs)[0].binds[0].attr, std::string("k"), "KV 属性名");

    const ItemPtr a = pluginxx::ui::resolveItem(*list, env, nullptr);
    const std::vector<pluginxx::ui::ListItem>* aItems = pluginxx::ui::itemListItems(*a);
    PLUGINXX_UI_CHECK_EQ((*aItems)[0].title.fallback, std::string("V"), "列表项标题");
    PLUGINXX_UI_CHECK((*aItems)[0].selected, "列表项勾选态");
    PLUGINXX_UI_CHECK((*aItems)[0].binds.empty(), "求值后绑定清空");
    const std::vector<pluginxx::ui::MenuItem>* menu = pluginxx::ui::itemMenu(*a);
    PLUGINXX_UI_CHECK_EQ((*menu)[0].title.fallback, std::string("V"), "菜单项标题");

    const ItemPtr b = pluginxx::ui::resolveItem(*table, env, nullptr);
    const std::vector<pluginxx::ui::TableColumn>* columns = pluginxx::ui::itemColumns(*b);
    PLUGINXX_UI_CHECK_EQ((*columns)[0].title.fallback, std::string("V"), "表格列标题");
    PLUGINXX_UI_CHECK((*columns)[0].width.isValue(), "表格列宽度");
    PLUGINXX_UI_CHECK_EQ((*columns)[0].width.value, 7.0, "宽度值");
    const std::vector<std::vector<pluginxx::ui::TableCell>>* rows = pluginxx::ui::itemRows(*b);
    PLUGINXX_UI_CHECK_EQ((*rows)[0][0].text.fallback, std::string("V"), "单元格文本");

    const ItemPtr c = pluginxx::ui::resolveItem(*kv, env, nullptr);
    const std::vector<pluginxx::ui::KeyValuePair>* cPairs = pluginxx::ui::itemPairs(*c);
    PLUGINXX_UI_CHECK_EQ((*cPairs)[0].key.fallback, std::string("V"), "键值对的键");
    PLUGINXX_UI_CHECK_EQ((*cPairs)[0].value.fallback, std::string("7"), "键值对的值");
    PLUGINXX_UI_CHECK_EQ((*cPairs)[0].vColor, std::string("accent"), "键值对的颜色");

    const ItemPtr d = pluginxx::ui::resolveItem(*tree, env, nullptr);
    const std::vector<pluginxx::ui::TreeNode>* nodes = pluginxx::ui::itemNodes(*d);
    PLUGINXX_UI_CHECK_EQ((*nodes)[0].label.fallback, std::string("V"), "树节点");
    PLUGINXX_UI_CHECK_EQ((*nodes)[0].children[0].label.fallback, std::string("V"), "子节点");
}

PLUGINXX_UI_TEST(绑定的字面量键读写为default) {
    // 读：旧键 `fallback` 仍能读（已发布插件写的还是它）
    const ItemPtr legacy = parseOne(
        R"({"kind":"Progress","value":{"$bind":{"expr":"used","fallback":35}}})"
    );
    PLUGINXX_UI_CHECK_EQ(legacy->binds.size(), static_cast<std::size_t>(1), "一条绑定");
    PLUGINXX_UI_CHECK_EQ(legacy->binds[0].fallbackJson, std::string("35"), "旧键读到字面量");

    // 新键 `default`：两种写法读出来一样
    const ItemPtr fresh = parseOne(
        R"({"kind":"Progress","value":{"$bind":{"expr":"used","default":35}}})"
    );
    PLUGINXX_UI_CHECK_EQ(fresh->binds[0].fallbackJson, std::string("35"), "新键读到字面量");

    // 写：只写 `default`
    const auto dumped = pluginxx::ui::dumpItem(*fresh);
    PLUGINXX_UI_CHECK(dumped["value"]["$bind"].contains("default"), "写出用 default");
    PLUGINXX_UI_CHECK(!dumped["value"]["$bind"].contains("fallback"), "不再写 fallback");

    // 往返：写出去的 JSON 能原样读回来
    const ItemPtr back = pluginxx::ui::parseBlock(dumped);
    PLUGINXX_UI_CHECK_EQ(back->binds.size(), static_cast<std::size_t>(1), "往返后仍是一条绑定");
    PLUGINXX_UI_CHECK_EQ(back->binds[0].attr, std::string("value"), "属性名不变");
    PLUGINXX_UI_CHECK_EQ(back->binds[0].expr, std::string("used"), "表达式不变");
    PLUGINXX_UI_CHECK_EQ(back->binds[0].fallbackJson, std::string("35"), "字面量不变");
}

PLUGINXX_UI_TEST(依赖收集区分全部与跟随) {
    const Document doc = parseDoc(R"({
        "broadcasts": { "a": "plugin.demo.a", "b": "plugin.demo.b", "unused": "plugin.demo.u" },
        "blocks": [
            { "kind": "Text", "text": { "$bind": "a.value" } },
            { "kind": "Text", "text": { "$bind": { "expr": "b.value", "follow": false } } },
            { "kind": "ListView", "items": [ { "title": { "$bind": "a.name" } } ] }
        ]
    })");
    const BindTopics topics = pluginxx::ui::collectBindTopics(doc);
    PLUGINXX_UI_CHECK_EQ(topics.all.size(), static_cast<std::size_t>(3), "全部三个广播");
    PLUGINXX_UI_CHECK_EQ(topics.all[0], std::string("plugin.demo.a"), "字典序：a");
    PLUGINXX_UI_CHECK_EQ(topics.all[1], std::string("plugin.demo.b"), "字典序：b");
    PLUGINXX_UI_CHECK_EQ(topics.all[2], std::string("plugin.demo.u"), "字典序：u");
    PLUGINXX_UI_CHECK_EQ(topics.live.size(), static_cast<std::size_t>(1), "只有一条跟随");
    PLUGINXX_UI_CHECK_EQ(topics.live[0], std::string("plugin.demo.a"), "跟随的广播");

    // 继承表合并：文档表覆盖同名项
    BroadcastTable inherited;
    inherited.emplace("a", "plugin.demo.fromInput");
    inherited.emplace("c", "plugin.demo.c");
    const BindTopics merged = pluginxx::ui::collectBindTopics(doc, inherited);
    PLUGINXX_UI_CHECK_EQ(merged.all.size(), static_cast<std::size_t>(4), "合并后四个广播");
    PLUGINXX_UI_CHECK_EQ(merged.live[0], std::string("plugin.demo.a"), "同名以文档为准");
    PLUGINXX_UI_CHECK(std::find(merged.all.begin(), merged.all.end(), "plugin.demo.c") != merged.all.end(),
                      "继承表里没被引用的也算进全部");
}

PLUGINXX_UI_TEST(依赖收集忽略local与旧内联来源) {
    const Document doc = parseDoc(R"({
        "broadcasts": { "a": "plugin.demo.a" },
        "blocks": [
            { "kind": "Text", "text": { "$bind": "local.title" } },
            { "kind": "Text", "text": { "$bind": { "expr": "payload.x", "src": "plugin.demo.old" } } }
        ]
    })");
    const BindTopics topics = pluginxx::ui::collectBindTopics(doc);
    PLUGINXX_UI_CHECK_EQ(topics.all.size(), static_cast<std::size_t>(2), "表里一项 + 内联来源一项");
    PLUGINXX_UI_CHECK_EQ(topics.live.size(), static_cast<std::size_t>(1), "只算跟随的那条内联来源");
    PLUGINXX_UI_CHECK_EQ(topics.live[0], std::string("plugin.demo.old"), "内联来源就是广播 id");
}

PLUGINXX_UI_TEST(resolveDocument清空广播表) {
    const Document doc = parseDoc(R"({
        "broadcasts": { "a": "plugin.demo.a" },
        "blocks": [ { "kind": "Text", "text": { "$bind": "a.value" } } ]
    })");
    BindEnv env;
    env.vars.emplace_back("a", ExprValue::fromJson(Json::parse(R"({"value":"v"})")));
    const Document resolved = pluginxx::ui::resolveDocument(doc, env, nullptr);
    PLUGINXX_UI_CHECK(resolved.broadcasts.empty(), "求值后不需要广播表");
    PLUGINXX_UI_CHECK_EQ(textOf(*resolved.blocks[0]), std::string("v"), "表达式读到对象字段");
}
