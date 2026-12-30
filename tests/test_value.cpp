// 值位置：写法判定、取值、引用收集
#include "pluginxx/ui/value.h"

#include "pluginxx/ui/build.h"
#include "pluginxx/ui/gen/kit.g.h"
#include "pluginxx/ui/parse.h"
#include "pluginxx/ui/capabilities.h"
#include "pluginxx/ui/client.h"
#include "test_framework.h"

#include <utilxx_base/json.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

using pluginxx::ui::BroadcastTable;
using pluginxx::ui::CallbackValueReader;
using pluginxx::ui::ClientDefinition;
using pluginxx::ui::collectValueRefs;
using pluginxx::ui::ExprValue;
using pluginxx::ui::installClientDefinition;
using pluginxx::ui::UiScope;
using pluginxx::ui::ValueContext;
using pluginxx::ui::ValueRefs;
using pluginxx::ui::ValueReport;
using utilxx_base::Json;

namespace {

using Values = std::map<std::string, Json, std::less<>>;

/// 一个只读固定表的取值器（模拟主程序：按 id 给当前值）
CallbackValueReader readerOf(const std::shared_ptr<Values>& values) {
    return CallbackValueReader([values](std::string_view id, const UiScope*, ExprValue& out) {
        const auto it = values->find(id);
        if (it == values->end()) {
            return false;
        }
        out = ExprValue::fromJson(it->second);
        return true;
    });
}

/// 装一个客户端定义（值 id 认 `<命名空间>.*`）
struct ClientScope {
    ClientScope() {
        ClientDefinition definition;
        definition.host = "demo";
        installClientDefinition(std::move(definition));
    }
    ~ClientScope() {
        pluginxx::ui::clearClientDefinition();
    }
};

} // namespace

PLUGINXX_UI_TEST(值id认三种前缀) {
    ClientScope client;
    PLUGINXX_UI_CHECK(pluginxx::ui::isValueId("plugin.x.vol"), "插件广播");
    PLUGINXX_UI_CHECK(pluginxx::ui::isValueId("demo.state"), "主程序状态");
    PLUGINXX_UI_CHECK(pluginxx::ui::isValueId("scope:demo.songlist.name"), "作用域变量");
    PLUGINXX_UI_CHECK(!pluginxx::ui::isValueId("n"), "普通占位不是值 id");
    PLUGINXX_UI_CHECK(!pluginxx::ui::isValueId("other.state"), "别的命名空间不算");
    PLUGINXX_UI_CHECK(!pluginxx::ui::isValueId("scope:demo"), "太短的作用域 id 不算");
}

PLUGINXX_UI_TEST(变量写法按当前值替换) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    (*values)["plugin.demo.vol"] = Json(72);
    const auto reader = readerOf(values);

    ValueContext context;
    context.reader = &reader;
    ValueReport report;
    const Json  out = pluginxx::ui::applyValues(
        Json::parse(R"({"value":{"var":"plugin.demo.vol"},"other":"字面"})"),
        context,
        {},
        &report
    );
    PLUGINXX_UI_CHECK_EQ(out["value"].get<double>(), 72.0, "数字保持数字");
    PLUGINXX_UI_CHECK_EQ(out["other"].get<std::string>(), std::string("字面"), "字面量不变");
    PLUGINXX_UI_CHECK(report.missing.empty(), "没有缺值");
}

PLUGINXX_UI_TEST(变量缺值用default或删键) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    const auto  reader = readerOf(values);

    ValueContext context;
    context.reader = &reader;
    ValueReport report;
    const Json  out = pluginxx::ui::applyValues(
        Json::parse(
            R"({"a":{"var":"plugin.demo.gone","default":5},"b":{"var":"plugin.demo.gone"}})"
        ),
        context,
        {},
        &report
    );
    PLUGINXX_UI_CHECK_EQ(out["a"].get<double>(), 5.0, "取不到用 default");
    PLUGINXX_UI_CHECK(out.find("b") == out.end(), "没有 default 时删键");
    PLUGINXX_UI_CHECK_EQ(report.missing.size(), static_cast<std::size_t>(1), "记一条缺值");
    PLUGINXX_UI_CHECK_EQ(report.missing[0], std::string("plugin.demo.gone"), "缺值的 id");
}

PLUGINXX_UI_TEST(变量带percent单位) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    (*values)["plugin.demo.ratio"] = Json(0.5);
    const auto reader = readerOf(values);

    ValueContext context;
    context.reader = &reader;
    const Json  out = pluginxx::ui::applyValues(
        Json::parse(R"({"width":{"var":"plugin.demo.ratio","unit":"percent"}})"),
        context,
        {}
    );
    PLUGINXX_UI_CHECK(out["width"]["percent"].is_number(), "写成 percent 尺寸");
    PLUGINXX_UI_CHECK_EQ(out["width"]["percent"].get<double>(), 0.5, "数值不变");
}

PLUGINXX_UI_TEST(短名先查广播表再按全id) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    (*values)["plugin.demo.vol"] = Json(3);
    const auto reader = readerOf(values);

    BroadcastTable table;
    table.emplace("vol", "plugin.demo.vol");

    ValueContext context;
    context.reader = &reader;
    const Json out  = pluginxx::ui::applyValues(
        Json::parse(R"({"a":{"var":"vol"},"b":{"var":"plugin.demo.vol"}})"),
        context,
        table
    );
    PLUGINXX_UI_CHECK_EQ(out["a"].get<double>(), 3.0, "短名走表");
    PLUGINXX_UI_CHECK_EQ(out["b"].get<double>(), 3.0, "全 id 直接取");
}

PLUGINXX_UI_TEST(插值替换值id并保留其他占位) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    (*values)["plugin.demo.index"] = Json(7);
    const auto reader = readerOf(values);

    ValueContext context;
    context.reader = &reader;
    ValueReport report;
    const Json  out = pluginxx::ui::applyValues(
        Json::parse(R"({"text":"第 {plugin.demo.index} 首 / {n} / {plugin.demo.gone}"})"),
        context,
        {},
        &report
    );
    PLUGINXX_UI_CHECK_EQ(
        out["text"].get<std::string>(),
        std::string("第 7 首 / {n} / "),
        "值 id 替换、{n} 保留、缺值换空串"
    );
    PLUGINXX_UI_CHECK_EQ(report.missing.size(), static_cast<std::size_t>(1), "缺值记一条");
}

PLUGINXX_UI_TEST(插值转义) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    (*values)["plugin.demo.a"] = Json("V");
    const auto reader = readerOf(values);

    ValueContext context;
    context.reader = &reader;
    const Json out = pluginxx::ui::applyValues(
        Json::parse(R"({"text":"\\{字面} 与 {plugin.demo.a}"})"),
        context,
        {}
    );
    PLUGINXX_UI_CHECK_EQ(out["text"].get<std::string>(), std::string("{字面} 与 V"), "转义");
}

PLUGINXX_UI_TEST(表达式与default) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    (*values)["plugin.demo.vol"] = Json(0);
    const auto reader = readerOf(values);

    BroadcastTable table;
    table.emplace("vol", "plugin.demo.vol");

    ValueContext context;
    context.reader = &reader;
    const Json out  = pluginxx::ui::applyValues(
        Json::parse(
            R"({"a":{"$bind":"vol > 0"},)"
            R"("b":{"$bind":{"expr":"vol","default":9}},)"
            R"("c":{"$bind":{"expr":"vol","fallback":8}}})"
        ),
        context,
        table
    );
    PLUGINXX_UI_CHECK(!out["a"].get<bool>(), "表达式求值");
    PLUGINXX_UI_CHECK_EQ(out["b"].get<double>(), 0.0, "有值时不走 default");
    PLUGINXX_UI_CHECK_EQ(out["c"].get<double>(), 0.0, "旧键 fallback 同样能读");
}

PLUGINXX_UI_TEST(表达式给null时用default) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    const auto  reader = readerOf(values);

    BroadcastTable table;
    table.emplace("vol", "plugin.demo.vol");

    ValueContext context;
    context.reader = &reader;
    const Json out  = pluginxx::ui::applyValues(
        Json::parse(
            R"({"a":{"$bind":{"expr":"vol","default":"空闲"}},"b":{"$bind":"vol"}})"
        ),
        context,
        table
    );
    PLUGINXX_UI_CHECK_EQ(out["a"].get<std::string>(), std::string("空闲"), "null 用 default");
    PLUGINXX_UI_CHECK(out.find("b") == out.end(), "没有 default 时删键");
}

PLUGINXX_UI_TEST(节点对象原样保留) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    (*values)["plugin.demo.level"] = Json(1);
    const auto reader = readerOf(values);

    ValueContext context;
    context.reader = &reader;
    const Json raw = Json::parse(
        R"({"value":{"kind":"smooth","of":{"kind":"source","name":"plugin.demo.level"}}})"
    );
    const Json out = pluginxx::ui::applyValues(raw, context, {});
    PLUGINXX_UI_CHECK_EQ(out["value"]["kind"].get<std::string>(), std::string("smooth"), "节点");
    PLUGINXX_UI_CHECK(out["value"]["of"].contains("name"), "内部字段不动");
    PLUGINXX_UI_CHECK(pluginxx::ui::isValueNodeKind("tween"), "节点名表里有 tween");
    PLUGINXX_UI_CHECK(!pluginxx::ui::isValueNodeKind("Text"), "块名不是节点名");
}

PLUGINXX_UI_TEST(作用域取值沿链继承) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    const auto  reader = readerOf(values);

    UiScope outer;
    outer.slot = "demo.ui.page";
    outer.depth = 1;
    outer.args = Json::parse(R"({"route":"a"})");
    outer.data = Json::parse(R"({"note":"外层"})");
    outer.values["scope:demo.playlist.name"] = Json("歌单");
    outer.values["scope:demo.onlyOuter"]     = Json(1);

    UiScope inner;
    inner.slot = "demo.ui.card";
    inner.depth = 2;
    inner.parent = &outer;
    inner.args = Json::parse(R"({"route":"card"})");

    ValueContext context;
    context.reader = &reader;
    context.scope  = &inner;
    const Json out  = pluginxx::ui::applyValues(
        Json::parse(
            R"({"a":{"var":"scope:demo.slot.args"},)"
            R"("b":{"var":"scope:demo.playlist.name"},)"
            R"("c":{"var":"scope:demo.data"},)"
            R"("d":{"var":"scope:demo.onlyOuter"}})"
        ),
        context,
        {}
    );
    PLUGINXX_UI_CHECK_EQ(out["a"]["route"].get<std::string>(), std::string("card"), "args");
    PLUGINXX_UI_CHECK_EQ(out["b"].get<std::string>(), std::string("歌单"), "沿链找 values");
    PLUGINXX_UI_CHECK(out["c"].is_object() && out["c"].empty(), "本层 data 是空对象");
    PLUGINXX_UI_CHECK_EQ(out["d"].get<double>(), 1.0, "外层的值");
}

PLUGINXX_UI_TEST(引用收集区分全部与跟随) {
    ClientScope client;
    BroadcastTable table;
    table.emplace("a", "plugin.demo.a");
    table.emplace("b", "plugin.demo.b");
    table.emplace("unused", "plugin.demo.u");

    const ValueRefs refs = collectValueRefs(
        Json::parse(R"({"blocks":[
            {"kind":"Text","text":{"var":"a"}},
            {"kind":"Text","text":{"$bind":{"expr":"b","follow":false}}},
            {"kind":"Text","text":"第 {a} 首"}
        ]})"),
        table
    );
    PLUGINXX_UI_CHECK_EQ(refs.all.size(), static_cast<std::size_t>(2), "两个广播");
    PLUGINXX_UI_CHECK_EQ(refs.all[0], std::string("plugin.demo.a"), "字典序 a");
    PLUGINXX_UI_CHECK_EQ(refs.all[1], std::string("plugin.demo.b"), "字典序 b");
    PLUGINXX_UI_CHECK_EQ(refs.live.size(), static_cast<std::size_t>(1), "只有一条跟随");
    PLUGINXX_UI_CHECK_EQ(refs.live[0], std::string("plugin.demo.a"), "var 与插值都跟随");
}

PLUGINXX_UI_TEST(引用收集不把作用域算进订阅) {
    ClientScope client;
    BroadcastTable table;
    const ValueRefs refs = collectValueRefs(
        Json::parse(
            R"({"blocks":[{"kind":"Text","text":{"$bind":"scope:demo.page.route"}},)"
            R"({"kind":"Text","text":"{n}"}]})"
        ),
        table
    );
    PLUGINXX_UI_CHECK(refs.all.empty(), "作用域与普通占位都不进订阅");
    PLUGINXX_UI_CHECK(refs.live.empty(), "同上");
}

PLUGINXX_UI_TEST(节点引用的值只记要读) {
    ClientScope client;
    BroadcastTable table;
    const ValueRefs refs = collectValueRefs(
        Json::parse(
            R"({"blocks":[{"kind":"Progress","value":)"
            R"({"kind":"source","name":"plugin.demo.position"}}]})"
        ),
        table
    );
    PLUGINXX_UI_CHECK_EQ(refs.all.size(), static_cast<std::size_t>(1), "记进 all");
    PLUGINXX_UI_CHECK(refs.live.empty(), "不触发重算");
}

PLUGINXX_UI_TEST(表达式可以读作用域的args与data) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    const auto  reader = readerOf(values);

    UiScope scope;
    scope.args   = Json::parse(R"({"tool":{"name":"demo_tool"}})");
    scope.data   = Json::parse(R"({"cid":"living-room"})");
    scope.values = Json::parse(R"({"scope:demo.title":"面板"})");

    ValueContext context;
    context.reader = &reader;
    context.scope  = &scope;
    ValueReport report;
    const Json  out = pluginxx::ui::applyValues(
        Json::parse(
            R"({"a":{"$bind":"args.tool.name"},)"
            R"("b":{"$bind":"data.cid"},)"
            R"("c":{"$bind":"values[\"scope:demo.title\"]"}})"
        ),
        context,
        {},
        &report
    );
    PLUGINXX_UI_CHECK_EQ(out["a"].get<std::string>(), std::string("demo_tool"), "args");
    PLUGINXX_UI_CHECK_EQ(out["b"].get<std::string>(), std::string("living-room"), "data");
    PLUGINXX_UI_CHECK_EQ(out["c"].get<std::string>(), std::string("面板"), "values");
    PLUGINXX_UI_CHECK(report.missing.empty(), "没有缺值");
}

PLUGINXX_UI_TEST(作用域id可以带成员路径) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    const auto  reader = readerOf(values);

    UiScope scope;
    scope.data = Json::parse(R"({"song":{"title":"夜曲"}})");
    scope.args = Json::parse(R"({"page":"list"})");

    ValueContext context;
    context.reader = &reader;
    context.scope  = &scope;
    const Json out = pluginxx::ui::applyValues(
        Json::parse(
            R"({"a":{"var":"scope:demo.data.song.title"},)"
            R"("b":"{scope:demo.data.song.title}",)"
            R"("c":{"var":"scope:demo.slot.args"}})"
        ),
        context,
        {}
    );
    PLUGINXX_UI_CHECK_EQ(out["a"].get<std::string>(), std::string("夜曲"), "var 带路径");
    PLUGINXX_UI_CHECK_EQ(out["b"].get<std::string>(), std::string("夜曲"), "插值带路径");
    PLUGINXX_UI_CHECK(out["c"].is_object(), "整个 args 对象");
    PLUGINXX_UI_CHECK_EQ(out["c"]["page"].get<std::string>(), std::string("list"), "args 内容");
}

PLUGINXX_UI_TEST(表达式里的local给出提示) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    const auto  reader = readerOf(values);

    ValueContext context;
    context.reader = &reader;
    ValueReport report;
    const Json  out = pluginxx::ui::applyValues(
        Json::parse(R"({"a":{"$bind":"local.data.cid"}})"),
        context,
        {},
        &report
    );
    PLUGINXX_UI_CHECK(out.find("a") == out.end(), "主程序没填 local 时取不到值");
    PLUGINXX_UI_CHECK(!report.warnings.empty(), "记一条提示");
}

PLUGINXX_UI_TEST(值位置的快捷构造) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    (*values)["plugin.demo.vol"] = Json(5);
    const auto reader = readerOf(values);

    BroadcastTable table;
    table.emplace("vol", "plugin.demo.vol");

    Json doc = Json::object();
    doc["a"] = pluginxx::ui::build::valueVar("plugin.demo.vol");
    doc["b"] = pluginxx::ui::build::valueVar("plugin.demo.gone", Json(9));
    doc["c"] = pluginxx::ui::build::valueText("第 {vol} 个");
    doc["d"] = pluginxx::ui::build::valueBind("vol * 2");
    doc["e"] = pluginxx::ui::build::valueBind("vol * 2", Json(0), false);

    ValueContext context;
    context.reader = &reader;
    const Json out = pluginxx::ui::applyValues(doc, context, table);
    PLUGINXX_UI_CHECK_EQ(out["a"].get<double>(), 5.0, "valueVar");
    PLUGINXX_UI_CHECK_EQ(out["b"].get<double>(), 9.0, "valueVar 的 default");
    PLUGINXX_UI_CHECK_EQ(out["c"].get<std::string>(), std::string("第 5 个"), "valueText");
    PLUGINXX_UI_CHECK_EQ(out["d"].get<double>(), 10.0, "valueBind");
    PLUGINXX_UI_CHECK_EQ(out["e"].get<double>(), 10.0, "valueBind 带对象形态");

    // 每帧节点原样保留（由渲染端求值）
    Json node = pluginxx::ui::build::valueNode("smooth", Json::parse(R"({"of":0.5})"));
    PLUGINXX_UI_CHECK_EQ(node["kind"].get<std::string>(), std::string("smooth"), "kind");
    PLUGINXX_UI_CHECK_EQ(node["of"].get<double>(), 0.5, "参数平铺");
}

PLUGINXX_UI_TEST(变量写法取作用域里的值) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    const auto  reader = readerOf(values);

    UiScope scope;
    scope.values = Json::parse(
        R"({"scope:demo.plugin":"example_plugin","scope:demo.title":"面板"})"
    );

    ValueContext context;
    context.reader = &reader;
    context.scope  = &scope;
    ValueReport report;
    const Json  out = pluginxx::ui::applyValues(
        Json::parse(
            R"({"a":{"var":"scope:demo.plugin"},)"
            R"("b":{"var":"scope:demo.data.gone","default":"d"},)"
            R"("c":"{scope:demo.title}"})"
        ),
        context,
        {},
        &report
    );
    pluginxx::ui::ExprValue probe;
    const bool direct = pluginxx::ui::readScopeValue(&scope, "scope:demo.plugin", probe);
    PLUGINXX_UI_CHECK(direct, "直接读 values");
    PLUGINXX_UI_CHECK_EQ(out["a"].get<std::string>(), std::string("example_plugin"), "values");
    PLUGINXX_UI_CHECK_EQ(out["c"].get<std::string>(), std::string("面板"), "插值取 values");
}

PLUGINXX_UI_TEST(kit文本参数可以是值对象) {
    ClientScope client;
    auto        values = std::make_shared<Values>();
    const auto  reader = readerOf(values);

    Json params    = Json::object();
    params["text"] = pluginxx::ui::build::valueVar("scope:demo.plugin");
    const pluginxx::ui::ItemPtr item = pluginxx::ui::kit::text(params, nullptr);
    std::vector<pluginxx::ui::ItemPtr> items;
    items.push_back(item->clone());
    const Json doc = pluginxx::ui::dumpBlocks(items);

    UiScope scope;
    scope.values = Json::parse(R"({"scope:demo.plugin":"example_plugin"})");
    ValueContext context;
    context.reader = &reader;
    context.scope  = &scope;
    const Json resolved = pluginxx::ui::applyValues(doc, context);
    PLUGINXX_UI_CHECK(
        resolved[0]["text"].is_string(),
        ("text 结构: " + resolved.dump()).c_str()
    );
    PLUGINXX_UI_CHECK_EQ(
        resolved[0]["text"].get<std::string>(),
        std::string("example_plugin"),
        "kit text 的值对象被求值"
    );
}

PLUGINXX_UI_TEST(JSON取值器把值直接交给值层) {
    // 主程序的取值来源本来就能给 JSON: 继承 JsonValueReader 只需实现 readJson
    const auto reader = pluginxx::ui::JsonCallbackValueReader(
        [](std::string_view id, const pluginxx::ui::UiScope*) -> std::optional<utilxx_base::Json> {
            if (id == "plugin.demo.count") {
                return utilxx_base::Json(3);
            }
            if (id == "plugin.demo.title") {
                return utilxx_base::Json("晴天");
            }
            if (id == "plugin.demo.flag") {
                return utilxx_base::Json(true);
            }
            return std::nullopt;
        }
    );

    pluginxx::ui::ExprValue value;
    PLUGINXX_UI_CHECK(reader.read("plugin.demo.count", nullptr, value), "取得到");
    PLUGINXX_UI_CHECK(value.asNumber() == 3.0, "数字原样转过来");
    PLUGINXX_UI_CHECK(reader.read("plugin.demo.title", nullptr, value), "取得到");
    PLUGINXX_UI_CHECK_EQ(value.asString(), std::string{"晴天"}, "文本原样转过来");
    PLUGINXX_UI_CHECK(reader.read("plugin.demo.flag", nullptr, value), "取得到");
    PLUGINXX_UI_CHECK(value.asBool(), "开关原样转过来");
    PLUGINXX_UI_CHECK(!reader.read("plugin.demo.none", nullptr, value), "取不到返回假");

    // 值层直接用它: `{"var": …}` 解析成那个值
    utilxx_base::Json doc = utilxx_base::Json::parse(R"({"blocks":[{"kind":"Text","text":{"var":"plugin.demo.title"}}]})");
    pluginxx::ui::ValueContext context;
    context.reader = &reader;
    const utilxx_base::Json resolved = pluginxx::ui::applyValues(doc, context);
    PLUGINXX_UI_CHECK_EQ(
        resolved["blocks"][0]["text"].get<std::string>(),
        std::string{"晴天"},
        "值层直接用 JSON 取值器"
    );
}

PLUGINXX_UI_TEST(文档求值保留原文形态) {
    auto values                  = std::make_shared<Values>();
    (*values)["plugin.demo.vol"] = Json(5);
    const auto reader            = readerOf(values);

    // 没有值位置: 原样返回（字段顺序与两张表都不动）
    const utilxx_base::Json plain = utilxx_base::Json::parse(
        R"({"broadcasts":{"vol":"plugin.demo.vol"},"blocks":[{"kind":"Text","text":"5"}]})"
    );
    PLUGINXX_UI_CHECK(!pluginxx::ui::hasValuePositions(plain), "没有值位置");
    ValueContext context;
    context.reader                = &reader;
    const utilxx_base::Json same  = pluginxx::ui::applyDocumentValues(plain, context);
    PLUGINXX_UI_CHECK_EQ(same.dump(), plain.dump(), "没有值位置时原样返回");

    // 有值位置: 求值并去掉顶层的两张表
    const utilxx_base::Json doc = utilxx_base::Json::parse(
        R"({"broadcasts":{"vol":"plugin.demo.vol"},)"
        R"("vars":{"old":"plugin.demo.vol"},)"
        R"("blocks":[{"kind":"Text","text":{"var":"vol"}}]})"
    );
    PLUGINXX_UI_CHECK(pluginxx::ui::hasValuePositions(doc), "有值位置");
    const BroadcastTable    table = pluginxx::ui::broadcastTableOfJson(doc);
    const utilxx_base::Json out   = pluginxx::ui::applyDocumentValues(doc, context, table);
    PLUGINXX_UI_CHECK(out.find("broadcasts") == out.end(), "去掉 broadcasts");
    PLUGINXX_UI_CHECK(out.find("vars") == out.end(), "去掉旧键 vars");
    PLUGINXX_UI_CHECK_EQ(out["blocks"][0]["text"].get<double>(), 5.0, "值位置已求值");

    // 块数组: 不按文档对象去表
    const utilxx_base::Json blocks = utilxx_base::Json::parse(
        R"([{"kind":"Text","text":{"var":"plugin.demo.vol"}}])"
    );
    const utilxx_base::Json resolved = pluginxx::ui::applyDocumentValues(blocks, context);
    PLUGINXX_UI_CHECK(resolved.is_array(), "数组仍是数组");
    PLUGINXX_UI_CHECK_EQ(resolved[0]["text"].get<double>(), 5.0, "数组里的值位置已求值");
}

PLUGINXX_UI_TEST(随时间变化的内容判定) {
    // 只有字面量: 不按帧重绘
    PLUGINXX_UI_CHECK(
        !pluginxx::ui::runsAnimation(
            utilxx_base::Json::parse(R"({"blocks":[{"kind":"Text","text":"ok"}]})")
        ),
        "字面量不算动画"
    );
    // 每帧值节点可以写在任意值位置
    PLUGINXX_UI_CHECK(
        pluginxx::ui::runsAnimation(utilxx_base::Json::parse(
            R"({"blocks":[{"kind":"Text","text":"x",)"
            R"("visible":{"kind":"tween","of":0.5}}]})"
        )),
        "tween 节点算动画"
    );
    // Spinner: 没写 active 时按 true; 显式关掉不算
    PLUGINXX_UI_CHECK(
        pluginxx::ui::runsAnimation(
            utilxx_base::Json::parse(R"({"blocks":[{"kind":"Spinner","size":20}]})")
        ),
        "Spinner 缺省在转"
    );
    PLUGINXX_UI_CHECK(
        !pluginxx::ui::runsAnimation(utilxx_base::Json::parse(
            R"({"blocks":[{"kind":"Spinner","size":20,"active":false}]})"
        )),
        "Spinner 关掉后不算"
    );
    // Collapse: 只有 loading 为真才算
    PLUGINXX_UI_CHECK(
        pluginxx::ui::runsAnimation(utilxx_base::Json::parse(
            R"({"blocks":[{"kind":"Collapse","loading":true,)"
            R"("header":[{"kind":"Text","text":"x"}]}]})"
        )),
        "Collapse 正在加载"
    );
    PLUGINXX_UI_CHECK(
        !pluginxx::ui::runsAnimation(
            utilxx_base::Json::parse(R"({"blocks":[{"kind":"Collapse","loading":false}]})")
        ),
        "Collapse 没在加载不算"
    );
    // 顶层数组同样认得（界面可能是裸块数组）
    PLUGINXX_UI_CHECK(
        pluginxx::ui::runsAnimation(
            utilxx_base::Json::parse(R"([{"kind":"Column","children":[{"kind":"Spinner"}]}])")
        ),
        "嵌套里的 Spinner 也算"
    );

    // 解析后的文档判定与 JSON 一致
    const utilxx_base::Json animated = utilxx_base::Json::parse(
        R"({"blocks":[{"kind":"Column","children":[{"kind":"Spinner"}]}]})"
    );
    const auto doc = pluginxx::ui::parseDocument(animated);
    PLUGINXX_UI_CHECK(pluginxx::ui::runsAnimation(doc), "文档判定同样命中");
}

PLUGINXX_UI_TEST(界面载荷形状工具) {
    const utilxx_base::Json array = utilxx_base::Json::parse(R"([{"kind":"Text","text":"a"}])");
    PLUGINXX_UI_CHECK_EQ(pluginxx::ui::blocksOf(array).dump(), array.dump(), "裸数组原样给回");

    const utilxx_base::Json doc = utilxx_base::Json::parse(
        R"({"blocks":[{"kind":"Text","text":"a"}],"data":{"k":1}})"
    );
    PLUGINXX_UI_CHECK_EQ(pluginxx::ui::blocksOf(doc).size(), std::size_t{1}, "取 blocks 数组");
    PLUGINXX_UI_CHECK_EQ(pluginxx::ui::dataOf(doc)["k"].get<int>(), 1, "data 原样给回");

    // 单个块对象也接受（当成只有一块的数组）
    const utilxx_base::Json one = utilxx_base::Json::parse(R"({"kind":"Text","text":"a"})");
    PLUGINXX_UI_CHECK_EQ(pluginxx::ui::blocksOf(one).size(), std::size_t{1}, "单个块对象");

    // 认不出的形态给空数组 / 空对象
    PLUGINXX_UI_CHECK(
        pluginxx::ui::blocksOf(utilxx_base::Json::parse(R"({"title":"x"})")).empty(),
        "认不出给空数组"
    );
    PLUGINXX_UI_CHECK(
        pluginxx::ui::dataOf(utilxx_base::Json::parse(R"({"data":3})")).is_object(),
        "data 不是对象时给空对象"
    );

    // 广播表: 无效项记进 notes（主程序按它打日志）
    std::vector<std::string> notes;
    const BroadcastTable     table = pluginxx::ui::broadcastTableOfJson(
        utilxx_base::Json::parse(
            R"({"broadcasts":{"a":"plugin.demo.a","local":"plugin.demo.x",)"
            R"("bad":7,"empty":""}})"
        ),
        &notes
    );
    PLUGINXX_UI_CHECK_EQ(table.size(), std::size_t{1}, "只留有效项");
    PLUGINXX_UI_CHECK_EQ(table.at("a"), std::string("plugin.demo.a"), "有效项原样");
    PLUGINXX_UI_CHECK_EQ(notes.size(), std::size_t{3}, "三处无效各记一条");

    // 不给 notes 时行为不变（静默忽略）
    PLUGINXX_UI_CHECK_EQ(
        pluginxx::ui::broadcastTableOfJson(utilxx_base::Json::parse(R"({"broadcasts":[1]})"))
            .size(),
        std::size_t{0},
        "表不是对象给空表"
    );
}

PLUGINXX_UI_TEST(作用域构造器填三段并按命名空间拼变量id) {
    PLUGINXX_UI_CHECK_EQ(
        pluginxx::ui::scopeValueId("demo", "title"),
        std::string("scope:demo.title"),
        "变量 id 拼法"
    );
    pluginxx::ui::ScopeBuilder builder("demo");
    builder.slot("demo.panel")
        .args(Json::parse(R"({"a":2})"))
        .data(Json::parse(R"({"k":1})"))
        .value("title", "歌单")
        .value("order", 3);
    const UiScope& scope = builder.scope();
    PLUGINXX_UI_CHECK_EQ(scope.slot, std::string("demo.panel"), "slot");
    PLUGINXX_UI_CHECK_EQ(
        scope.values[pluginxx::ui::scopeValueId("demo", "title")].get<std::string>(),
        std::string("歌单"),
        "变量键按命名空间拼"
    );

    // 取值：两个保留后缀先指向 args / data，其余从 values 取
    ExprValue out;
    PLUGINXX_UI_CHECK(
        pluginxx::ui::readScopeValue(&scope, "scope:demo.data", out),
        "`.data` 取常量数据"
    );
    PLUGINXX_UI_CHECK(out.kind() == ExprValue::Kind::Object, "data 是一个对象");
    PLUGINXX_UI_CHECK_EQ(out.at("k").asNumber(), 1.0, "data 里是插件给的那份");
    PLUGINXX_UI_CHECK(
        pluginxx::ui::readScopeValue(&scope, "scope:demo.slot.args", out),
        "`.slot.args` 取参数对象"
    );
    PLUGINXX_UI_CHECK(
        pluginxx::ui::readScopeValue(&scope, "scope:demo.title", out),
        "其它 id 从 values 取"
    );
    PLUGINXX_UI_CHECK_EQ(out.asString(), std::string("歌单"), "取到值");
}
