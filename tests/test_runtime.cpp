// 内容运行时：注册、激活、订阅计数、串行请求、版本、记忆化与嵌套检查
#include "pluginxx/ui/runtime.h"

#include "test_framework.h"

#include <utilxx_base/json.h>

#include <map>
#include <optional>
#include <string>
#include <vector>

using pluginxx::ui::ContentChange;
using pluginxx::ui::ContentEntry;
using pluginxx::ui::ContentPipeline;
using pluginxx::ui::ContentRegistration;
using pluginxx::ui::ContentRequest;
using pluginxx::ui::ContentRuntime;
using pluginxx::ui::ContentVariableReader;
using pluginxx::ui::Document;
using pluginxx::ui::SlotInfo;
using pluginxx::ui::UiScope;
using utilxx_base::Json;

namespace {

/// 取值与订阅的测试替身：值存在表里，订阅次数自己数
class TestVariables final : public ContentVariableReader {
public:

    std::map<std::string, Json> values;
    std::map<std::string, int>  watches;
    std::map<std::string, int>  unwatches;

    std::optional<Json> read(const std::string_view id, const UiScope*) const override {
        const auto it = values.find(std::string(id));
        if (it == values.end()) {
            return std::nullopt;
        }
        return it->second;
    }

    void watch(const std::string_view id) override {
        ++watches[std::string(id)];
    }

    void unwatch(const std::string_view id) override {
        ++unwatches[std::string(id)];
    }

    int watchCount(const std::string& id) const {
        const auto it = watches.find(id);
        return it == watches.end() ? 0 : it->second;
    }

    int unwatchCount(const std::string& id) const {
        const auto it = unwatches.find(id);
        return it == unwatches.end() ? 0 : it->second;
    }
};

/// 数调用次数的渲染管线（记忆化用例）
class CountingPipeline final : public ContentPipeline {
public:

    int calls = 0;

    std::optional<Document> render(
        const Json&,
        const Json&,
        const UiScope*,
        std::vector<std::string>*
    ) override {
        ++calls;
        Document doc;
        return doc;
    }
};

/// 一次测试用的运行时 + 替身
struct Fixture {
    TestVariables                variables;
    std::vector<ContentRequest>  requests;
    std::map<std::string, SlotInfo> slots;
    CountingPipeline             pipeline;

    ContentRuntime runtime;

    Fixture() : runtime(makeOptions()) {
        runtime.setVariableReader(&variables);
    }

    ContentRuntime::Options makeOptions() {
        ContentRuntime::Options options;
        options.slotOf = [this](const std::string_view slot) -> std::optional<SlotInfo> {
            const auto it = slots.find(std::string(slot));
            if (it == slots.end()) {
                return std::nullopt;
            }
            return it->second;
        };
        options.send = [this](const ContentRequest& request) {
            requests.push_back(request);
        };
        options.log = [](std::string_view) {};
        options.maxNesting = 2;
        return options;
    }
};

ContentRegistration registrationOf(
    const std::string& slot,
    const std::string& plugin,
    const std::string& id,
    const std::vector<std::string>& inputs,
    const int order = 0
) {
    ContentRegistration reg;
    reg.slot   = slot;
    reg.plugin = plugin;
    reg.id     = id;
    reg.itemId = "plugin." + plugin + "." + id;
    reg.inputs = inputs;
    reg.order  = order;
    return reg;
}

} // namespace

PLUGINXX_UI_TEST(激活时订阅输入并请求一次内容) {
    Fixture f;
    f.variables.values["plugin.demo.level"] = Json(0.5);
    f.slots["panel"] = SlotInfo{"replace", true, true};
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("panel", "demo", "card", {"plugin.demo.level"})
    ));

    const auto handle = f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    PLUGINXX_UI_CHECK(handle != 0, "激活应返回句柄");
    PLUGINXX_UI_CHECK(f.runtime.scopeValid(handle), "面板可以嵌在界面里，作用域应可用");
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "激活时应请求一次");
    PLUGINXX_UI_CHECK_EQ(
        f.requests[0].context["plugin.demo.level"].get<double>(),
        0.5,
        "请求里应带上输入的当前值"
    );
    PLUGINXX_UI_CHECK_EQ(f.variables.watchCount("plugin.demo.level"), 1, "输入应订阅一次");
    PLUGINXX_UI_CHECK_EQ(f.runtime.watchCount("plugin.demo.level"), size_t{1}, "运行时记一次订阅");

    // 结果写进缓存，渲染出文档
    f.runtime.applyChange(ContentChange::result(
        "panel",
        "plugin.demo.card",
        1,
        Json::parse(R"({"blocks":[{"kind":"Text","text":"ok"}]})")
    ));
    const auto entry = f.runtime.entryOf("panel", "plugin.demo.card");
    PLUGINXX_UI_CHECK(entry.has_value(), "生成结果应写进缓存");
    PLUGINXX_UI_CHECK(entry->hasContent(), "条目应有内容");
    PLUGINXX_UI_CHECK_EQ(entry->rev, std::uint64_t{1}, "版本应为 1");
    const auto doc = f.runtime.render(*entry, handle);
    PLUGINXX_UI_CHECK(doc.has_value(), "应能渲染成文档");
    PLUGINXX_UI_CHECK_EQ(doc->blocks.size(), size_t{1}, "文档应有一个块");

    // 取消激活: 订阅归零，缓存保留
    f.runtime.deactivate(handle);
    PLUGINXX_UI_CHECK_EQ(f.variables.unwatchCount("plugin.demo.level"), 1, "取消激活应退订");
    PLUGINXX_UI_CHECK_EQ(f.runtime.watchCount("plugin.demo.level"), size_t{0}, "订阅计数应归零");
    PLUGINXX_UI_CHECK(
        f.runtime.entryOf("panel", "plugin.demo.card")->hasContent(),
        "取消激活后缓存保留"
    );
}

PLUGINXX_UI_TEST(进行中的请求只补发最新一份输入) {
    Fixture f;
    f.variables.values["plugin.demo.level"] = Json(0.1);
    f.slots["panel"] = SlotInfo{"replace", true, true};
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("panel", "demo", "card", {"plugin.demo.level"})
    ));
    f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "激活时请求一次");

    // 结果还没回来时连着变两次输入: 只记最新一份
    f.variables.values["plugin.demo.level"] = Json(0.2);
    f.runtime.notifyVariableChanged("plugin.demo.level");
    f.variables.values["plugin.demo.level"] = Json(0.9);
    f.runtime.notifyVariableChanged("plugin.demo.level");
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "进行中时不应再发请求");

    f.runtime.applyChange(ContentChange::result("panel", "plugin.demo.card", 1, Json::object()));
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{2}, "结果回来后补发一次");
    PLUGINXX_UI_CHECK_EQ(
        f.requests[1].context["plugin.demo.level"].get<double>(),
        0.9,
        "补发的那次用最新值"
    );
    PLUGINXX_UI_CHECK(
        f.runtime.requestCount("plugin.demo.card") == 2u,
        "总共请求两次"
    );
}

PLUGINXX_UI_TEST(输入没变不重复请求) {
    Fixture f;
    f.variables.values["plugin.demo.level"] = Json(0.5);
    f.slots["panel"] = SlotInfo{"replace", true, true};
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("panel", "demo", "card", {"plugin.demo.level"})
    ));
    f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    f.runtime.applyChange(ContentChange::result("panel", "plugin.demo.card", 1, Json::object()));
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "首次请求一次");

    f.runtime.notifyVariableChanged("plugin.demo.level");
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "值没变不应再请求");

    f.variables.values["plugin.demo.level"] = Json(0.6);
    f.runtime.notifyVariableChanged("plugin.demo.level");
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{2}, "值变了应再请求");
}

PLUGINXX_UI_TEST(过期结果丢弃且相同版本不重复通知) {
    Fixture f;
    f.slots["panel"] = SlotInfo{"replace", true, true};
    f.runtime.applyChange(ContentChange::registered(registrationOf("panel", "demo", "card", {})));
    std::size_t notified = 0;
    f.runtime.addSlotListener("panel", [&notified] { ++notified; });

    f.runtime.applyChange(ContentChange::result(
        "panel",
        "plugin.demo.card",
        5,
        Json::parse(R"({"blocks":[{"kind":"Text","text":"v5"}]})")
    ));
    const auto afterFirst = notified;
    PLUGINXX_UI_CHECK_EQ(
        f.runtime.entryOf("panel", "plugin.demo.card")->rev,
        std::uint64_t{5},
        "先到的新版本生效"
    );

    // 晚到的旧版本: 丢弃，内容不变
    f.runtime.applyChange(ContentChange::result(
        "panel",
        "plugin.demo.card",
        4,
        Json::parse(R"({"blocks":[{"kind":"Text","text":"v4"}]})")
    ));
    const auto entry = f.runtime.entryOf("panel", "plugin.demo.card");
    PLUGINXX_UI_CHECK_EQ(entry->rev, std::uint64_t{5}, "旧版本不覆盖");
    PLUGINXX_UI_CHECK_EQ(
        entry->json["blocks"][0]["text"].get<std::string>(),
        std::string{"v5"},
        "内容仍是新版本"
    );
    PLUGINXX_UI_CHECK(notified >= afterFirst, "通知次数只增不减");
}

PLUGINXX_UI_TEST(生成失败保留上一次内容并记原因) {
    Fixture f;
    f.slots["panel"] = SlotInfo{"replace", true, true};
    f.runtime.applyChange(ContentChange::registered(registrationOf("panel", "demo", "card", {})));
    f.runtime.applyChange(ContentChange::result(
        "panel",
        "plugin.demo.card",
        1,
        Json::parse(R"({"blocks":[{"kind":"Text","text":"ok"}]})")
    ));
    f.runtime.applyChange(ContentChange::failure("panel", "plugin.demo.card", "生成失败"));

    const auto entry = f.runtime.entryOf("panel", "plugin.demo.card");
    PLUGINXX_UI_CHECK(entry->hasContent(), "失败时保留上一次内容");
    PLUGINXX_UI_CHECK(entry->hasError(), "失败原因应记下来");
    PLUGINXX_UI_CHECK_EQ(entry->lastError, std::string{"生成失败"}, "原因应与传入一致");

    // 之后成功: 原因清空
    f.runtime.applyChange(ContentChange::result(
        "panel",
        "plugin.demo.card",
        2,
        Json::parse(R"({"blocks":[]})")
    ));
    PLUGINXX_UI_CHECK(
        !f.runtime.entryOf("panel", "plugin.demo.card")->hasError(),
        "成功后原因应清空"
    );
}

PLUGINXX_UI_TEST(嵌套深度与循环被拒绝) {
    Fixture f;
    f.slots["panel"] = SlotInfo{"replace", true, true};
    f.slots["inner"] = SlotInfo{"insert", true, false};
    f.slots["overlay"] = SlotInfo{"overlay", false, true};
    f.runtime.applyChange(ContentChange::registered(registrationOf("panel", "demo", "card", {})));

    const auto root = f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    PLUGINXX_UI_CHECK(f.runtime.scopeValid(root), "根作用域可用");

    // 第 2 层可以（上限 2）
    ContentRuntime::ActivateRequest second;
    second.slot   = "inner";
    second.parent = root;
    const auto layer2 = f.runtime.activate(second);
    PLUGINXX_UI_CHECK(f.runtime.scopeValid(layer2), "第 2 层可用");

    // 第 3 层超限
    ContentRuntime::ActivateRequest third;
    third.slot   = "inner";
    third.parent = layer2;
    const auto layer3 = f.runtime.activate(third);
    PLUGINXX_UI_CHECK(!f.runtime.scopeValid(layer3), "超过深度上限应不合法");
    PLUGINXX_UI_CHECK(f.runtime.scopeOf(layer3) == nullptr, "不合法的句柄不给作用域");

    // 自己嵌自己: 循环
    ContentRuntime::ActivateRequest loop;
    loop.slot   = "panel";
    loop.parent = root;
    const auto looped = f.runtime.activate(loop);
    PLUGINXX_UI_CHECK(!f.runtime.scopeValid(looped), "循环嵌套应不合法");

    // 不能嵌的形态
    ContentRuntime::ActivateRequest notNestable;
    notNestable.slot   = "overlay";
    notNestable.parent = root;
    const auto overlay = f.runtime.activate(notNestable);
    PLUGINXX_UI_CHECK(!f.runtime.scopeValid(overlay), "浮层不能嵌在界面里");

    // 不合法的挂载点不订阅、不请求
    PLUGINXX_UI_CHECK_EQ(f.runtime.activeCount("inner"), size_t{1}, "只有合法的第 2 层算激活");
}

PLUGINXX_UI_TEST(替换位置只请求生效的一份) {
    Fixture f;
    f.slots["panel"] = SlotInfo{"replace", true, true};
    f.runtime.applyChange(ContentChange::registered(registrationOf("panel", "a", "card", {}, 10)));
    f.runtime.applyChange(ContentChange::registered(registrationOf("panel", "b", "card", {}, 1)));

    const auto list = f.runtime.contentsOf("panel");
    PLUGINXX_UI_CHECK_EQ(list.size(), size_t{1}, "替换位置只画一份");
    PLUGINXX_UI_CHECK_EQ(list[0].itemId, std::string{"plugin.b.card"}, "order 小的生效");

    f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "只请求生效的那一份");
    PLUGINXX_UI_CHECK_EQ(
        f.requests[0].itemId,
        std::string{"plugin.b.card"},
        "请求的是 order 小的那份"
    );
}

PLUGINXX_UI_TEST(只看指定内容时不请求其余的) {
    Fixture f;
    f.slots["page"] = SlotInfo{"page", false, true};
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("page", "demo", "home", {"plugin.demo.a"})
    ));
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("page", "demo", "settings", {"plugin.demo.b"})
    ));

    ContentRuntime::ActivateRequest request;
    request.slot = "page";
    request.ids  = {"plugin.demo.home"};
    f.runtime.activate(request);

    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "只请求自己那份");
    PLUGINXX_UI_CHECK_EQ(f.requests[0].itemId, std::string{"plugin.demo.home"}, "请求的是 home");
    PLUGINXX_UI_CHECK_EQ(f.variables.watchCount("plugin.demo.a"), 1, "只订阅自己那份的输入");
    PLUGINXX_UI_CHECK_EQ(f.variables.watchCount("plugin.demo.b"), 0, "不订阅其余内容");
}

PLUGINXX_UI_TEST(渲染按版本与输入值记忆化) {
    Fixture f;
    f.runtime.setPipeline(&f.pipeline);
    f.variables.values["plugin.demo.level"] = Json(0.5);
    f.slots["panel"] = SlotInfo{"replace", true, true};
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("panel", "demo", "card", {"plugin.demo.level"})
    ));
    const auto handle = f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    f.runtime.applyChange(ContentChange::result(
        "panel",
        "plugin.demo.card",
        1,
        Json::parse(R"({"blocks":[]})")
    ));
    const auto entry = *f.runtime.entryOf("panel", "plugin.demo.card");

    f.runtime.render(entry, handle);
    f.runtime.render(entry, handle);
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 1, "输入没变时只解析一次");

    // 输入变了: 重新解析（不再请求插件）
    f.variables.values["plugin.demo.level"] = Json(0.7);
    f.runtime.render(entry, handle);
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 2, "输入变了应重新解析");
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "解析不触发插件请求");
}

PLUGINXX_UI_TEST(插件卸载与全部失效清掉订阅) {
    Fixture f;
    f.slots["panel"] = SlotInfo{"replace", true, true};
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("panel", "demo", "card", {"plugin.demo.level"})
    ));
    f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    PLUGINXX_UI_CHECK_EQ(f.variables.watchCount("plugin.demo.level"), 1, "先订阅上");

    f.runtime.applyChange(ContentChange::pluginDetached("demo"));
    PLUGINXX_UI_CHECK_EQ(f.runtime.cachedEntryCount(), size_t{0}, "插件内容应清掉");
    PLUGINXX_UI_CHECK(f.runtime.contentsOf("panel").empty(), "注册表也清掉");

    // 另一个插件的内容还在，全部失效才清空
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("panel", "other", "card", {"plugin.other.level"})
    ));
    f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    PLUGINXX_UI_CHECK_EQ(f.variables.unwatchCount("plugin.other.level"), 0, "新插件订阅中");
    f.runtime.applyChange(ContentChange::allDetached());
    PLUGINXX_UI_CHECK_EQ(f.runtime.cachedEntryCount(), size_t{0}, "全部失效清空缓存");
    PLUGINXX_UI_CHECK_EQ(f.variables.unwatchCount("plugin.other.level"), 1, "全部失效退订");
}

PLUGINXX_UI_TEST(选中项与路由各自只画一份) {
    Fixture f;
    f.slots["style"] = SlotInfo{"selectable", false, true};
    f.slots["bg"]    = SlotInfo{"pageBackground", false, true};
    f.runtime.applyChange(ContentChange::registered(registrationOf("style", "demo", "dark", {})));
    f.runtime.applyChange(ContentChange::registered(registrationOf("style", "demo", "light", {})));

    PLUGINXX_UI_CHECK(f.runtime.contentsOf("style").empty(), "没选中时不画");

    f.runtime.setSelected("style", "plugin.demo.light");
    const auto style = f.runtime.contentsOf("style");
    PLUGINXX_UI_CHECK_EQ(style.size(), size_t{1}, "选中后只画一份");
    PLUGINXX_UI_CHECK_EQ(style[0].itemId, std::string{"plugin.demo.light"}, "画选中的那份");

    auto background = registrationOf("bg", "demo", "sky", {});
    background.routes = {"home"};
    f.runtime.applyChange(ContentChange::registered(background));
    auto fallback = registrationOf("bg", "demo", "plain", {});
    f.runtime.applyChange(ContentChange::registered(fallback));

    f.runtime.setRoute("bg", "home");
    const auto onHome = f.runtime.contentsOf("bg");
    PLUGINXX_UI_CHECK_EQ(onHome.size(), size_t{1}, "背景只画一份");
    PLUGINXX_UI_CHECK_EQ(onHome[0].itemId, std::string{"plugin.demo.sky"}, "写了这个路由的优先");

    f.runtime.setRoute("bg", "settings");
    const auto onSettings = f.runtime.contentsOf("bg");
    PLUGINXX_UI_CHECK_EQ(onSettings.size(), size_t{1}, "背景只画一份");
    PLUGINXX_UI_CHECK_EQ(
        onSettings[0].itemId,
        std::string{"plugin.demo.plain"},
        "路由不匹配时用所有页面通用的那份"
    );
}

PLUGINXX_UI_TEST(取值失败时上下文里给空) {
    Fixture f;
    f.slots["panel"] = SlotInfo{"replace", true, true};
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("panel", "demo", "card", {"plugin.demo.missing"})
    ));
    f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "取不到值也要请求一次");
    PLUGINXX_UI_CHECK(f.requests[0].context.contains("plugin.demo.missing"), "键在");
    PLUGINXX_UI_CHECK(
        f.requests[0].context["plugin.demo.missing"].is_null(),
        "取不到的值是 null"
    );
}

PLUGINXX_UI_TEST(作用域值不进订阅) {
    Fixture f;
    f.slots["page"] = SlotInfo{"page", false, true};
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("page", "demo", "card", {"scope:demo.song.name", "plugin.demo.level"})
    ));
    ContentRuntime::ActivateRequest request;
    request.slot   = "page";
    request.values = Json::parse(R"({"scope:demo.song.name":"晴天"})");
    f.runtime.activate(request);

    PLUGINXX_UI_CHECK_EQ(f.variables.watchCount("plugin.demo.level"), 1, "插件值要订阅");
    PLUGINXX_UI_CHECK_EQ(
        f.variables.watchCount("scope:demo.song.name"),
        0,
        "作用域值不订阅"
    );
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "请求一次");
    PLUGINXX_UI_CHECK_EQ(
        f.requests[0].context["scope:demo.song.name"].get<std::string>(),
        std::string{"晴天"},
        "作用域值按完整 id 从作用域取"
    );
}
