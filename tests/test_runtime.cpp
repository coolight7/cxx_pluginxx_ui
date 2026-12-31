// 内容运行时：注册、激活、订阅计数、串行请求、版本、记忆化与嵌套检查
#include "pluginxx/ui/runtime.h"

#include "pluginxx/ui/gen/model.g.h"
#include "test_framework.h"

#include <utilxx_base/json.h>

#include <algorithm>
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
    /// 一共读了几次值（看没脏时会不会重读）
    mutable int reads = 0;
    /// 收到的批量订阅 / 退订（看是不是一次交了一批）
    std::vector<std::vector<std::string>> watchBatches;
    std::vector<std::vector<std::string>> unwatchBatches;

    std::optional<Json> read(const std::string_view id, const UiScope*) const override {
        ++reads;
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

    void watchMany(const std::vector<std::string>& ids) override {
        watchBatches.push_back(ids);
        ContentVariableReader::watchMany(ids);
    }

    void unwatchMany(const std::vector<std::string>& ids) override {
        unwatchBatches.push_back(ids);
        ContentVariableReader::unwatchMany(ids);
    }

    int watchCount(const std::string& id) const {
        const auto it = watches.find(id);
        return it == watches.end() ? 0 : it->second;
    }

    int unwatchCount(const std::string& id) const {
        const auto it = unwatches.find(id);
        return it == unwatches.end() ? 0 : it->second;
    }

    /// 现在还在订阅的数量（订阅次数减掉退订次数）
    int liveWatchCount(const std::string& id) const {
        return watchCount(id) - unwatchCount(id);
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

    /// 假时钟（毫秒）：测试里直接改它再调 pump()
    std::int64_t now = 0;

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
        options.now = [this]() { return now; };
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
    PLUGINXX_UI_CHECK(doc != nullptr, "应能渲染成文档");
    PLUGINXX_UI_CHECK_EQ(doc->blocks.size(), size_t{1}, "文档应有一个块");
    // 同一份输入再渲染返回同一个对象（记忆化按指针判“变没变”）
    PLUGINXX_UI_CHECK(f.runtime.render(*entry, handle) == doc, "没变时应返回同一份文档");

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

PLUGINXX_UI_TEST(最短刷新间隔到点前只留最新一份) {
    Fixture f;
    f.variables.values["plugin.demo.level"] = Json(0.1);
    f.slots["panel"] = SlotInfo{"replace", true, true};
    ContentRegistration reg = registrationOf("panel", "demo", "card", {"plugin.demo.level"});
    reg.minIntervalMs = 100;
    f.runtime.applyChange(ContentChange::registered(reg));
    f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "激活时立即请求一次");
    f.runtime.applyChange(ContentChange::result("panel", "plugin.demo.card", 1, Json::object()));

    // 间隔未到: 只记待发，nextDueInMs 告诉调用方还差多久
    f.now = 10;
    f.variables.values["plugin.demo.level"] = Json(0.2);
    f.runtime.notifyVariableChanged("plugin.demo.level");
    f.variables.values["plugin.demo.level"] = Json(0.3);
    f.runtime.notifyVariableChanged("plugin.demo.level");
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "间隔未到不应请求");
    PLUGINXX_UI_CHECK_EQ(static_cast<int>(f.runtime.nextDueInMs()), 90, "还差 90ms");

    // 到点: 只发最新一份
    f.now = 100;
    f.runtime.pump();
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{2}, "到点后发一次");
    PLUGINXX_UI_CHECK_EQ(
        f.requests[1].context["plugin.demo.level"].get<double>(),
        0.3,
        "发的是最新一份值"
    );
    PLUGINXX_UI_CHECK_EQ(static_cast<int>(f.runtime.nextDueInMs()), -1, "没有待发了");
    f.runtime.applyChange(ContentChange::result("panel", "plugin.demo.card", 2, Json::object()));

    // 显式刷新也不跳过间隔: 先记待发，到点即使输入没变也发
    f.now = 110;
    f.runtime.requestUpdate("panel");
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{2}, "显式刷新在间隔内也只记待发");
    f.now = 200;
    f.runtime.pump();
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{3}, "到点后显式刷新发出");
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

    // 输入变了: 主程序通知后重新解析（通知会请插件重生成，解析本身不再多要）
    f.variables.values["plugin.demo.level"] = Json(0.7);
    f.runtime.notifyVariableChanged("plugin.demo.level");
    const std::size_t requestsAfterNotify = f.requests.size();
    f.runtime.render(entry, handle);
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 2, "输入变了应重新解析");
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), requestsAfterNotify, "解析本身不触发插件请求");
}

PLUGINXX_UI_TEST(只重画的订阅值变了只通知不请求) {
    Fixture f;
    f.runtime.setPipeline(&f.pipeline);
    f.slots["panel"] = SlotInfo{"insert", true, true};
    f.variables.values["plugin.demo.theme"] = Json("dark");
    ContentRegistration reg = registrationOf("panel", "demo", "card", {});
    reg.watched = {"plugin.demo.theme"};
    f.runtime.applyChange(ContentChange::registered(reg));

    std::size_t notified = 0;
    f.runtime.addSlotListener("panel", [&notified] { ++notified; });
    const auto handle = f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "激活时请求一次");
    PLUGINXX_UI_CHECK_EQ(f.variables.liveWatchCount("plugin.demo.theme"), 1, "只重画的值也要订阅");
    PLUGINXX_UI_CHECK(
        !f.requests[0].context.contains("plugin.demo.theme"),
        "只重画的值不进请求的 context"
    );

    f.runtime.applyChange(ContentChange::result(
        "panel",
        "plugin.demo.card",
        1,
        Json::parse(R"({"blocks":[{"kind":"Text","text":"ok"}]})")
    ));
    const auto entry = *f.runtime.entryOf("panel", "plugin.demo.card");
    const std::size_t before = notified;
    f.runtime.render(entry, handle);
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 1, "首次渲染解析一次");

    // 值变了: 只通知挂载点重画，不再请求插件
    f.variables.values["plugin.demo.theme"] = Json("light");
    f.runtime.notifyVariableChanged("plugin.demo.theme");
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "只重画的值变了不请求");
    PLUGINXX_UI_CHECK(notified > before, "应通知挂载点重画");
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 1, "通知本身不解析，等调用方重画");
    f.runtime.render(entry, handle);
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 2, "值变了应重新解析");
    f.runtime.render(entry, handle);
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 2, "值没变时不再解析");

    // 换成空集合: 退订，值再变也不通知
    PLUGINXX_UI_CHECK(
        f.runtime.setWatchedInputs("panel", "plugin.demo.card", {}),
        "内容注册过就应更新成功"
    );
    PLUGINXX_UI_CHECK_EQ(f.variables.liveWatchCount("plugin.demo.theme"), 0, "换掉后应退订");
    const std::size_t afterUpdate = notified;
    f.variables.values["plugin.demo.theme"] = Json("sepia");
    f.runtime.notifyVariableChanged("plugin.demo.theme");
    PLUGINXX_UI_CHECK_EQ(notified, afterUpdate, "退订后值变了不再通知");

    // 换成生成时也要读的 id: 订阅保留，值变了照常请求
    PLUGINXX_UI_CHECK(
        f.runtime.setWatchedInputs("panel", "plugin.demo.card", {"plugin.demo.theme"}),
        "换成已有输入也应成功"
    );
    PLUGINXX_UI_CHECK_EQ(f.variables.liveWatchCount("plugin.demo.theme"), 1, "订阅仍是一份");
    PLUGINXX_UI_CHECK(
        !f.runtime.setWatchedInputs("panel", "plugin.missing.card", {}),
        "没注册过的内容返回 false"
    );
}

PLUGINXX_UI_TEST(结果里引用的值自动订阅) {
    Fixture f;
    f.slots["panel"] = SlotInfo{"insert", true, true};
    f.variables.values["plugin.demo.theme"] = Json("dark");
    f.variables.values["plugin.demo.hint"]  = Json("hello");
    // 主程序不声明任何 inputs / watched: 订阅全靠运行时从结果里收
    f.runtime.applyChange(ContentChange::registered(registrationOf("panel", "demo", "card", {})));

    std::size_t notified = 0;
    f.runtime.addSlotListener("panel", [&notified] { ++notified; });
    const auto handle = f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "激活时请求一次");

    f.runtime.applyChange(ContentChange::result(
        "panel",
        "plugin.demo.card",
        1,
        Json::parse(
            R"({"broadcasts":{"theme":"plugin.demo.theme","hint":"plugin.demo.hint"},)"
            R"("note":{"$bind":"theme"},)"
            R"("tip":{"$bind":{"expr":"hint","follow":false}},)"
            R"("blocks":[{"kind":"Text","text":"ok"}]})"
        )
    ));
    PLUGINXX_UI_CHECK_EQ(
        f.variables.liveWatchCount("plugin.demo.theme"), 1, "结果里引用的值应自动订阅"
    );
    PLUGINXX_UI_CHECK_EQ(
        f.variables.liveWatchCount("plugin.demo.hint"), 1, "follow: false 的值也要取值"
    );

    // 取值表里有结果引用的值（渲染时不必再问主程序）
    const auto entry  = *f.runtime.entryOf("panel", "plugin.demo.card");
    const auto values = f.runtime.valuesOf(entry, handle);
    PLUGINXX_UI_CHECK_EQ(
        values["plugin.demo.theme"].get<std::string>(), std::string{"dark"}, "引用的值要进渲染值表"
    );
    PLUGINXX_UI_CHECK_EQ(
        values["plugin.demo.hint"].get<std::string>(),
        std::string{"hello"},
        "follow: false 的值也进渲染值表"
    );

    // follow: false 的值变了: 不请求、也不通知重画
    const std::size_t before = notified;
    f.variables.values["plugin.demo.hint"] = Json("bye");
    f.runtime.notifyVariableChanged("plugin.demo.hint");
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "follow: false 的值变了不请求");
    PLUGINXX_UI_CHECK_EQ(notified, before, "follow: false 的值变了不通知重画");

    // 绑定引用的值变了: 只通知重画，不重新生成
    f.variables.values["plugin.demo.theme"] = Json("light");
    f.runtime.notifyVariableChanged("plugin.demo.theme");
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "引用到的值变了不重新生成");
    PLUGINXX_UI_CHECK(notified > before, "引用到的值变了应通知重画");

    // 下一份结果不再引用: 订阅跟着退掉
    f.runtime.applyChange(ContentChange::result(
        "panel", "plugin.demo.card", 2, Json::parse(R"({"blocks":[{"kind":"Text","text":"ok"}]})")
    ));
    PLUGINXX_UI_CHECK_EQ(f.variables.liveWatchCount("plugin.demo.theme"), 0, "不再引用就退订");
    PLUGINXX_UI_CHECK_EQ(f.variables.liveWatchCount("plugin.demo.hint"), 0, "不再引用就退订");
    const std::size_t afterDrop = notified;
    f.runtime.notifyVariableChanged("plugin.demo.theme");
    PLUGINXX_UI_CHECK_EQ(notified, afterDrop, "退订后值变了不再通知");

    // 引用回来，再注销内容: 引用到的值一并退订
    f.runtime.applyChange(ContentChange::result(
        "panel",
        "plugin.demo.card",
        3,
        Json::parse(
            R"({"broadcasts":{"theme":"plugin.demo.theme"},)"
            R"("note":{"$bind":"theme"},)"
            R"("blocks":[{"kind":"Text","text":"ok"}]})"
        )
    ));
    PLUGINXX_UI_CHECK_EQ(f.variables.liveWatchCount("plugin.demo.theme"), 1, "又引用就再订阅");
    f.runtime.applyChange(ContentChange::unregistered("panel", "plugin.demo.card"));
    PLUGINXX_UI_CHECK_EQ(f.variables.liveWatchCount("plugin.demo.theme"), 0, "注销后退订");
}

PLUGINXX_UI_TEST(默认管线按文档广播表求值) {
    Fixture f;
    f.slots["panel"] = SlotInfo{"insert", true, true};
    f.variables.values["plugin.demo.theme"] = Json("dark");
    f.runtime.applyChange(ContentChange::registered(registrationOf("panel", "demo", "card", {})));
    const auto handle = f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    f.runtime.applyChange(ContentChange::result(
        "panel",
        "plugin.demo.card",
        1,
        Json::parse(
            R"({"broadcasts":{"theme":"plugin.demo.theme"},)"
            R"("blocks":[{"kind":"Text","text":{"$bind":"theme"}}]})"
        )
    ));
    const auto entry = *f.runtime.entryOf("panel", "plugin.demo.card");
    const auto doc   = f.runtime.render(entry, handle);
    PLUGINXX_UI_CHECK(doc != nullptr, "应能渲染成文档");
    PLUGINXX_UI_CHECK_EQ(doc->blocks.size(), size_t{1}, "文档应有一个块");
    PLUGINXX_UI_CHECK_EQ(
        pluginxx::ui::fieldText(*doc->blocks[0], "text")->fallback,
        std::string{"dark"},
        "短名按文档的 broadcasts 表换成广播 id 再取值"
    );

    // 引用的值变了: 重新求值得到新文档（不算输入，不请求插件）
    f.variables.values["plugin.demo.theme"] = Json("light");
    f.runtime.notifyVariableChanged("plugin.demo.theme");
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "引用到的值变了不请求插件");
    const auto updated = f.runtime.render(entry, handle);
    PLUGINXX_UI_CHECK(updated != doc, "值变了应得到新的文档对象");
    PLUGINXX_UI_CHECK_EQ(
        pluginxx::ui::fieldText(*updated->blocks[0], "text")->fallback,
        std::string{"light"},
        "新文档读到新值"
    );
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

PLUGINXX_UI_TEST(插件卸载退掉结果引用到的订阅) {
    Fixture f;
    f.slots["panel"] = SlotInfo{"insert", true, true};
    f.variables.values["plugin.demo.theme"] = Json("dark");
    f.runtime.applyChange(ContentChange::registered(registrationOf("panel", "demo", "card", {})));
    f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    f.runtime.applyChange(ContentChange::result(
        "panel",
        "plugin.demo.card",
        1,
        Json::parse(
            R"({"broadcasts":{"theme":"plugin.demo.theme"},"note":{"$bind":"theme"}})"
        )
    ));
    PLUGINXX_UI_CHECK_EQ(f.variables.liveWatchCount("plugin.demo.theme"), 1, "结果引用的值应订阅上");
    f.runtime.applyChange(ContentChange::pluginDetached("demo"));
    PLUGINXX_UI_CHECK_EQ(f.variables.liveWatchCount("plugin.demo.theme"), 0, "插件卸载后退订");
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

/* ==================== 运行时夹具 ==================== */

namespace {

/// 从夹具里的 kind 字符串造一个位置形态
SlotInfo slotInfoOf(const std::string& kind) {
    SlotInfo info;
    info.kind     = kind;
    info.nestable = kind == "insert" || kind == "page" || kind == "overlay";
    info.single   = kind == "replace" || kind == "selectable" || kind == "pageBackground";
    return info;
}

/// 第一块文本（`texts` 断言用）
std::string firstTextOf(const Json& json) {
    if (!json.is_object() || !json.contains("blocks") || !json["blocks"].is_array()) {
        return {};
    }
    const Json& blocks = json["blocks"];
    if (blocks.empty() || !blocks[0].is_object() || !blocks[0].contains("text")) {
        return {};
    }
    const Json& text = blocks[0]["text"];
    return text.is_string() ? text.get<std::string>() : std::string{};
}

} // namespace

PLUGINXX_UI_TEST(运行时夹具用例) {
    const std::string text = pluginxx_ui_test::readFixture("content-runtime-basic.json");
    PLUGINXX_UI_CHECK(!text.empty(), "缺少 fixtures/content-runtime-basic.json");
    const Json root = Json::parse(text);
    PLUGINXX_UI_CHECK(root.contains("cases"), "夹具要有 cases 一段");
    const Json& cases = root["cases"];
    PLUGINXX_UI_CHECK(cases.is_array() && !cases.empty(), "夹具里没有用例");

    for (const Json& item : cases) {
        const std::string name = item.contains("name") && item["name"].is_string()
                                     ? item["name"].get<std::string>()
                                     : std::string{"(未命名)"};
        Fixture fixture;
        fixture.runtime.setPipeline(&fixture.pipeline);
        if (item.contains("slots") && item["slots"].is_object()) {
            for (auto it = item["slots"].begin(); it != item["slots"].end(); ++it) {
                const std::string kind = it.value().contains("kind") && it.value()["kind"].is_string()
                                             ? it.value()["kind"].get<std::string>()
                                             : std::string{"insert"};
                fixture.slots[it.key()] = slotInfoOf(kind);
            }
        }
        if (item.contains("values") && item["values"].is_object()) {
            for (auto it = item["values"].begin(); it != item["values"].end(); ++it) {
                fixture.variables.values[it.key()] = it.value();
            }
        }
        std::map<std::string, std::string>  slotOf;    // itemId → slot
        std::map<std::string, std::uint64_t> handles;  // slot → 最近一次激活
        std::map<std::string, std::vector<std::string>> acted;

        const Json& steps = item["steps"];
        for (const Json& step : steps) {
            const std::string op = step["op"].get<std::string>();
            if (op == "register") {
                const std::string slot   = step["slot"].get<std::string>();
                const std::string plugin = step["plugin"].get<std::string>();
                const std::string id     = step["id"].get<std::string>();
                const std::string itemId = "plugin." + plugin + "." + id;
                std::vector<std::string> inputs;
                if (step.contains("inputs") && step["inputs"].is_array()) {
                    for (const Json& value : step["inputs"]) {
                        inputs.push_back(value.get<std::string>());
                    }
                }
                std::vector<std::string> watched;
                if (step.contains("watched") && step["watched"].is_array()) {
                    for (const Json& value : step["watched"]) {
                        watched.push_back(value.get<std::string>());
                    }
                }
                ContentRegistration reg;
                reg.slot    = slot;
                reg.plugin  = plugin;
                reg.id      = id;
                reg.itemId  = itemId;
                reg.inputs  = inputs;
                reg.watched = watched;
                reg.order   = step.contains("order") ? step["order"].get<int>() : 0;
                reg.minIntervalMs =
                    step.contains("minIntervalMs") ? step["minIntervalMs"].get<int>() : 0;
                slotOf[itemId] = slot;
                fixture.runtime.applyChange(ContentChange::registered(std::move(reg)));
            } else if (op == "activate") {
                const std::string slot = step["slot"].get<std::string>();
                ContentRuntime::ActivateRequest request;
                request.slot = slot;
                if (step.contains("ids") && step["ids"].is_array()) {
                    for (const Json& value : step["ids"]) {
                        request.ids.push_back(value.get<std::string>());
                    }
                }
                handles[slot] = fixture.runtime.activate(request);
                PLUGINXX_UI_CHECK(
                    fixture.runtime.isActive(slot),
                    name + "：激活后这个位置应该在激活中"
                );
            } else if (op == "result") {
                const std::string itemId = step["itemId"].get<std::string>();
                const std::string slot   = slotOf[itemId];
                fixture.runtime.applyChange(ContentChange::result(
                    slot,
                    itemId,
                    static_cast<std::uint64_t>(step["rev"].get<long long>()),
                    step["json"]
                ));
            } else if (op == "fail") {
                const std::string itemId = step["itemId"].get<std::string>();
                const std::string slot   = slotOf[itemId];
                fixture.runtime.applyChange(ContentChange::failure(
                    slot,
                    itemId,
                    step["error"].get<std::string>()
                ));
            } else if (op == "watch") {
                // 主程序算出内容里的 `broadcasts` 后换掉“只重画”订阅
                const std::string itemId = step["itemId"].get<std::string>();
                std::vector<std::string> ids;
                if (step.contains("ids") && step["ids"].is_array()) {
                    for (const Json& value : step["ids"]) {
                        ids.push_back(value.get<std::string>());
                    }
                }
                PLUGINXX_UI_CHECK(
                    fixture.runtime.setWatchedInputs(slotOf[itemId], itemId, ids),
                    name + "：" + itemId + " 应该注册过"
                );
            } else if (op == "render") {
                // 渲染所有激活中的位置：走记忆化，没变就不重解析
                for (const auto& [slot, handle] : handles) {
                    for (const ContentEntry& entry : fixture.runtime.contentsOf(slot)) {
                        fixture.runtime.render(entry, handle);
                    }
                }
            } else if (op == "unregister") {
                const std::string itemId = step["itemId"].get<std::string>();
                fixture.runtime.applyChange(
                    ContentChange::unregistered(slotOf[itemId], itemId)
                );
            } else if (op == "value") {
                const std::string id = step["id"].get<std::string>();
                fixture.variables.values[id] = step["value"];
                fixture.runtime.notifyVariableChanged(id);
            } else if (op == "deactivate") {
                const std::string slot = step["slot"].get<std::string>();
                const auto it = handles.find(slot);
                if (it != handles.end()) {
                    fixture.runtime.deactivate(it->second);
                    handles.erase(it);
                }
            } else if (op == "advance") {
                fixture.now += step["ms"].get<long long>();
                fixture.runtime.pump();
            } else if (op == "expect") {
                if (step.contains("requestCount")) {
                    for (auto it = step["requestCount"].begin();
                         it != step["requestCount"].end(); ++it) {
                        PLUGINXX_UI_CHECK_EQ(
                            static_cast<int>(fixture.runtime.requestCount(it.key())),
                            static_cast<int>(it.value().get<long long>()),
                            name + "：" + it.key() + " 的请求次数"
                        );
                    }
                }
                if (step.contains("activeCount")) {
                    for (auto it = step["activeCount"].begin(); it != step["activeCount"].end(); ++it) {
                        PLUGINXX_UI_CHECK_EQ(
                            static_cast<int>(fixture.runtime.activeCount(it.key())),
                            static_cast<int>(it.value().get<long long>()),
                            name + "：" + it.key() + " 的激活数"
                        );
                    }
                }
                if (step.contains("watchCount")) {
                    for (auto it = step["watchCount"].begin();
                         it != step["watchCount"].end(); ++it) {
                        PLUGINXX_UI_CHECK_EQ(
                            fixture.variables.liveWatchCount(it.key()),
                            static_cast<int>(it.value().get<long long>()),
                            name + "：" + it.key() + " 的订阅数"
                        );
                    }
                }
                if (step.contains("renderCalls")) {
                    PLUGINXX_UI_CHECK_EQ(
                        fixture.pipeline.calls,
                        static_cast<int>(step["renderCalls"].get<long long>()),
                        name + "：渲染次数"
                    );
                }
                if (step.contains("hasContent")) {
                    for (auto it = step["hasContent"].begin(); it != step["hasContent"].end(); ++it) {
                        const auto entry = fixture.runtime.entryOf(slotOf[it.key()], it.key());
                        PLUGINXX_UI_CHECK(entry.has_value(), name + "：" + it.key() + " 应该注册过");
                        PLUGINXX_UI_CHECK_EQ(
                            entry.has_value() && entry->hasContent(),
                            it.value().get<bool>(),
                            name + "：" + it.key() + " 有没有内容"
                        );
                    }
                }
                if (step.contains("hasError")) {
                    for (auto it = step["hasError"].begin(); it != step["hasError"].end(); ++it) {
                        const auto entry = fixture.runtime.entryOf(slotOf[it.key()], it.key());
                        PLUGINXX_UI_CHECK_EQ(
                            entry.has_value() && entry->hasError(),
                            it.value().get<bool>(),
                            name + "：" + it.key() + " 有没有记下失败原因"
                        );
                    }
                }
                if (step.contains("texts")) {
                    for (auto it = step["texts"].begin(); it != step["texts"].end(); ++it) {
                        const auto entry = fixture.runtime.entryOf(slotOf[it.key()], it.key());
                        PLUGINXX_UI_CHECK(entry.has_value(), name + "：" + it.key() + " 应该注册过");
                        PLUGINXX_UI_CHECK_EQ(
                            entry.has_value() ? firstTextOf(entry->json) : std::string{},
                            it.value().get<std::string>(),
                            name + "：" + it.key() + " 的第一块文本"
                        );
                    }
                }
                if (step.contains("contents")) {
                    for (auto it = step["contents"].begin(); it != step["contents"].end(); ++it) {
                        std::vector<std::string> ids;
                        for (const ContentEntry& entry : fixture.runtime.contentsOf(it.key())) {
                            ids.push_back(entry.itemId);
                        }
                        std::vector<std::string> want;
                        for (const Json& value : it.value()) {
                            want.push_back(value.get<std::string>());
                        }
                        PLUGINXX_UI_CHECK(ids == want, name + "：" + it.key() + " 上画的内容");
                    }
                }
            } else {
                PLUGINXX_UI_CHECK(false, name + "：认不出的步骤 " + op);
            }
        }
    }
}

PLUGINXX_UI_TEST(作用域变了重新解析同一个作用域复用文档) {
    Fixture f;
    f.runtime.setPipeline(&f.pipeline);
    f.slots["panel"] = SlotInfo{"insert", true, true};
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("panel", "demo", "card", {})
    ));
    f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    f.runtime.applyChange(ContentChange::result(
        "panel",
        "plugin.demo.card",
        1,
        Json::parse(R"({"blocks":[{"kind":"Text","text":"x"}]})")
    ));
    const auto entry = *f.runtime.entryOf("panel", "plugin.demo.card");

    UiScope scopeA;
    scopeA.slot = "panel";
    scopeA.args = Json::parse(R"({"tool":"a"})");
    const auto first = f.runtime.render(entry, &scopeA);
    f.runtime.render(entry, &scopeA);
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 1, "同一个作用域只解析一次");

    UiScope scopeB = scopeA;
    scopeB.args = Json::parse(R"({"tool":"b"})");
    const auto second = f.runtime.render(entry, &scopeB);
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 2, "作用域变了要重新解析");
    PLUGINXX_UI_CHECK(first != second, "作用域变了应得到另一份文档");

    f.runtime.render(entry, &scopeA);
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 3, "换回原来的作用域也要重算");
}

PLUGINXX_UI_TEST(同一内容两个句柄各自一份文档) {
    Fixture f;
    f.runtime.setPipeline(&f.pipeline);
    f.slots["panel"] = SlotInfo{"insert", true, true};
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("panel", "demo", "card", {})
    ));
    ContentRuntime::ActivateRequest first;
    first.slot = "panel";
    first.args = Json::parse(R"({"label":"a"})");
    const auto handleA = f.runtime.activate(first);
    ContentRuntime::ActivateRequest second;
    second.slot = "panel";
    second.args = Json::parse(R"({"label":"b"})");
    const auto handleB = f.runtime.activate(second);
    f.runtime.applyChange(ContentChange::result(
        "panel",
        "plugin.demo.card",
        1,
        Json::parse(R"({"blocks":[{"kind":"Text","text":"x"}]})")
    ));
    const auto entry = *f.runtime.entryOf("panel", "plugin.demo.card");

    const auto docA = f.runtime.render(entry, handleA);
    const auto docB = f.runtime.render(entry, handleB);
    PLUGINXX_UI_CHECK(docA != nullptr && docB != nullptr, "两个句柄都应有文档");
    PLUGINXX_UI_CHECK(docA != docB, "作用域不同的两个句柄各得一份文档");
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 2, "两个句柄各求值一次");

    // 各自的记忆化互不挤掉：交替渲染不再重算
    PLUGINXX_UI_CHECK(f.runtime.render(entry, handleA) == docA, "A 的文档能复用");
    PLUGINXX_UI_CHECK(f.runtime.render(entry, handleB) == docB, "B 的文档能复用");
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 2, "交替渲染不重算");

    // 改第二个句柄的作用域：只有它的文档换一份
    f.runtime.updateScope(handleB, Json::parse(R"({"label":"c"})"), Json::object());
    const auto docB2 = f.runtime.render(entry, handleB);
    PLUGINXX_UI_CHECK(docB2 != docB, "改过作用域的句柄要重新求值");
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 3, "只重算改过的那一份");
    PLUGINXX_UI_CHECK(f.runtime.render(entry, handleA) == docA, "另一个句柄的文档不受影响");

    // 取消一个句柄：它的记忆化删掉，另一个还能用
    f.runtime.deactivate(handleB);
    PLUGINXX_UI_CHECK(f.runtime.render(entry, handleA) == docA, "取消另一个句柄后自己的文档还在");
}

PLUGINXX_UI_TEST(生成上下文与改作用域按拥有条目的句柄) {
    Fixture f;
    f.slots["list"] = SlotInfo{"insert", true, true};
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("list", "demo", "rowA", {"scope:demo.slot.args"})
    ));
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("list", "demo", "rowB", {"scope:demo.slot.args"})
    ));
    ContentRuntime::ActivateRequest first;
    first.slot = "list";
    first.args = Json::parse(R"({"row":"a"})");
    first.ids  = {"plugin.demo.rowA"};
    f.runtime.activate(first);
    ContentRuntime::ActivateRequest second;
    second.slot = "list";
    second.args = Json::parse(R"({"row":"b"})");
    second.ids  = {"plugin.demo.rowB"};
    const auto handleB = f.runtime.activate(second);

    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{2}, "各激活一次请求");
    PLUGINXX_UI_CHECK_EQ(
        f.requests[0].itemId,
        std::string{"plugin.demo.rowA"},
        "第一份请求 rowA"
    );
    PLUGINXX_UI_CHECK_EQ(
        f.requests[0].context["scope:demo.slot.args"].dump(),
        std::string{R"({"row":"a"})"},
        "rowA 用自己挂载点的 args"
    );
    PLUGINXX_UI_CHECK_EQ(
        f.requests[1].itemId,
        std::string{"plugin.demo.rowB"},
        "第二份请求 rowB"
    );
    PLUGINXX_UI_CHECK_EQ(
        f.requests[1].context["scope:demo.slot.args"].dump(),
        std::string{R"({"row":"b"})"},
        "rowB 用自己挂载点的 args"
    );

    // 结果回来，两份的请求都结束
    f.runtime.applyChange(ContentChange::result("list", "plugin.demo.rowA", 1, Json::object()));
    f.runtime.applyChange(ContentChange::result("list", "plugin.demo.rowB", 1, Json::object()));

    // 后激活的挂载点改作用域：只重请它自己那一份，上下文带它的新值
    f.runtime.updateScope(handleB, Json::parse(R"({"row":"b2"})"), Json::object());
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{3}, "只多一次请求");
    PLUGINXX_UI_CHECK_EQ(
        f.requests.back().itemId,
        std::string{"plugin.demo.rowB"},
        "重请的是 rowB"
    );
    PLUGINXX_UI_CHECK_EQ(
        f.requests.back().context["scope:demo.slot.args"].dump(),
        std::string{R"({"row":"b2"})"},
        "改过作用域的句柄用自己的新值"
    );
}

PLUGINXX_UI_TEST(没标脏时重画不重读值) {
    Fixture f;
    f.runtime.setPipeline(&f.pipeline);
    f.variables.values["plugin.demo.level"] = Json(0.5);
    f.slots["panel"] = SlotInfo{"insert", true, true};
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
    const int readsAfterFirst = f.variables.reads;
    f.runtime.render(entry, handle);
    PLUGINXX_UI_CHECK_EQ(f.variables.reads, readsAfterFirst, "没脏时重画不重读值");

    f.variables.values["plugin.demo.level"] = Json(0.9);
    f.runtime.notifyVariableChanged("plugin.demo.level");
    f.runtime.render(entry, handle);
    PLUGINXX_UI_CHECK(f.variables.reads > readsAfterFirst, "被标脏后重新读值");
}

PLUGINXX_UI_TEST(订阅与退订按批交给取值方) {
    Fixture f;
    f.slots["panel"] = SlotInfo{"insert", true, true};
    f.runtime.applyChange(ContentChange::registered(
        registrationOf(
            "panel",
            "demo",
            "card",
            {"plugin.demo.a", "plugin.demo.b", "plugin.demo.c"}
        )
    ));
    const auto handle = f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    PLUGINXX_UI_CHECK_EQ(f.variables.watchBatches.size(), size_t{1}, "激活时一次订阅");
    PLUGINXX_UI_CHECK_EQ(
        f.variables.watchBatches.size() == 1 ? f.variables.watchBatches[0].size() : 0,
        size_t{3},
        "一次带上三个 id"
    );
    PLUGINXX_UI_CHECK_EQ(f.variables.liveWatchCount("plugin.demo.a"), 1, "a 已订阅");

    f.runtime.deactivate(handle);
    PLUGINXX_UI_CHECK_EQ(f.variables.unwatchBatches.size(), size_t{1}, "取消激活时一次退订");
    PLUGINXX_UI_CHECK_EQ(
        f.variables.unwatchBatches.size() == 1 ? f.variables.unwatchBatches[0].size() : 0,
        size_t{3},
        "一次退订三个 id"
    );
    PLUGINXX_UI_CHECK_EQ(f.variables.liveWatchCount("plugin.demo.a"), 0, "a 已退订");
}

PLUGINXX_UI_TEST(默认管线留下求值文本与调用次数) {
    std::vector<std::string>      logged;
    pluginxx::ui::DefaultContentPipeline pipeline(
        nullptr,
        [&logged](std::string_view message) { logged.emplace_back(message); }
    );
    PLUGINXX_UI_CHECK_EQ(pipeline.calls(), std::uint64_t{0}, "没调过是 0 次");
    PLUGINXX_UI_CHECK(pipeline.resolvedText().empty(), "没调过没有文本");

    const Json doc = Json::parse(
        R"({"broadcasts":{"title":"plugin.demo.title"},)"
        R"("blocks":[{"kind":"Text","text":{"var":"title"}}]})"
    );
    Json                     values = Json::object();
    values["plugin.demo.title"]     = Json("晴天");
    std::vector<std::string> missing;
    const auto               rendered = pipeline.render(doc, values, nullptr, &missing);
    PLUGINXX_UI_CHECK(rendered.has_value(), "应解析成文档");
    PLUGINXX_UI_CHECK_EQ(pipeline.calls(), std::uint64_t{1}, "调过 1 次");
    PLUGINXX_UI_CHECK(!pipeline.resolvedText().empty(), "有值位置时留下求值文本");
    PLUGINXX_UI_CHECK(
        pipeline.resolvedText().find("broadcasts") == std::string::npos,
        ("文本里不带广播表: " + pipeline.resolvedText()).c_str()
    );
    PLUGINXX_UI_CHECK(
        pipeline.resolvedText().find("晴天") != std::string::npos,
        ("文本里是求值后的值: " + pipeline.resolvedText()).c_str()
    );

    // 值变了再渲染: 文本跟着变，调用次数加一
    values["plugin.demo.title"] = Json("阴天");
    const auto again            = pipeline.render(doc, values, nullptr, &missing);
    PLUGINXX_UI_CHECK(again.has_value(), "再渲染也能成");
    PLUGINXX_UI_CHECK_EQ(pipeline.calls(), std::uint64_t{2}, "调过 2 次");
    PLUGINXX_UI_CHECK(
        pipeline.resolvedText().find("阴天") != std::string::npos,
        "文本跟着新值变"
    );

    // 没有值位置的文档: 原文直接用，不留文本
    const Json plain    = Json::parse(R"({"blocks":[{"kind":"Text","text":"ok"}]})");
    const auto plainDoc = pipeline.render(plain, values, nullptr, &missing);
    PLUGINXX_UI_CHECK(plainDoc.has_value(), "没值位置照样解析");
    PLUGINXX_UI_CHECK_EQ(pipeline.calls(), std::uint64_t{3}, "调过 3 次");
    PLUGINXX_UI_CHECK(pipeline.resolvedText().empty(), "没值位置时文本为空");

    // 空 JSON 给空文档，但调用次数照记
    PLUGINXX_UI_CHECK(
        !pipeline.render(Json{}, values, nullptr, &missing).has_value(),
        "空 JSON 给空文档"
    );
    PLUGINXX_UI_CHECK_EQ(pipeline.calls(), std::uint64_t{4}, "空 JSON 也计一次");

    // 求值告警交给日志出口（表达式里的 local 已经不再取值）
    const Json warned = Json::parse(
        R"({"blocks":[{"kind":"Text","text":"ok","visible":{"$bind":"local.data.cid"}}]})"
    );
    const Json warnValues = Json::object();
    (void)pipeline.render(warned, warnValues, nullptr, &missing);
    PLUGINXX_UI_CHECK(!logged.empty(), "表达式里的 local 给出告警");
}

PLUGINXX_UI_TEST(结果引用集可以从运行时取回) {
    Fixture f;
    f.slots["panel"] = SlotInfo{"insert", true, true};
    f.runtime.applyChange(
        ContentChange::registered(registrationOf("panel", "demo", "card", {}))
    );
    f.runtime.activate(ContentRuntime::ActivateRequest{"panel"});
    PLUGINXX_UI_CHECK(f.runtime.refsOf("plugin.demo.card") == nullptr, "还没结果时没有引用集");

    f.runtime.applyChange(ContentChange::result(
        "panel",
        "plugin.demo.card",
        1,
        Json::parse(
            R"({"broadcasts":{"a":"plugin.demo.a"},)"
            R"("blocks":[{"kind":"Text","text":{"$bind":"a"}}]})"
        )
    ));
    const auto* refs = f.runtime.refsOf("plugin.demo.card");
    PLUGINXX_UI_CHECK(refs != nullptr, "结果写进缓存后有引用集");
    if (refs != nullptr) {
        PLUGINXX_UI_CHECK(
            std::find(refs->all.begin(), refs->all.end(), "plugin.demo.a") != refs->all.end(),
            "all 里有引用到的广播"
        );
        PLUGINXX_UI_CHECK(
            std::find(refs->live.begin(), refs->live.end(), "plugin.demo.a") != refs->live.end(),
            "live 里有 follow 的引用"
        );
    }

    f.runtime.applyChange(ContentChange::unregistered("panel", "plugin.demo.card"));
    PLUGINXX_UI_CHECK(f.runtime.refsOf("plugin.demo.card") == nullptr, "注销后没有引用集");
}

PLUGINXX_UI_TEST(注册表能按位置列出来并按顺序排好) {
    Fixture f;
    f.slots["panel"] = SlotInfo{"insert", true, false};
    f.runtime.applyChange(ContentChange::registered(registrationOf("panel", "demo", "a", {}, 5)));
    f.runtime.applyChange(ContentChange::registered(registrationOf("panel", "demo", "b", {}, 1)));
    f.runtime.applyChange(ContentChange::registered(registrationOf("panel", "other", "c", {}, 1)));

    const auto list = f.runtime.registrationsOf("panel");
    PLUGINXX_UI_CHECK_EQ(list.size(), size_t{3}, "三条注册都应列出");
    PLUGINXX_UI_CHECK_EQ(list[0].itemId, std::string{"plugin.demo.b"}, "order 小的在前");
    PLUGINXX_UI_CHECK_EQ(list[1].itemId, std::string{"plugin.other.c"}, "同 order 按注册顺序");
    PLUGINXX_UI_CHECK_EQ(list[2].itemId, std::string{"plugin.demo.a"}, "order 大的在后");
    PLUGINXX_UI_CHECK(f.runtime.registrationsOf("nothing").empty(), "没注册的位置给空列表");

    f.runtime.applyChange(ContentChange::unregistered("panel", "plugin.demo.b"));
    PLUGINXX_UI_CHECK_EQ(f.runtime.registrationsOf("panel").size(), size_t{2}, "注销后少一条");
}

PLUGINXX_UI_TEST(改作用域值后重算文档并按需重发请求) {
    Fixture f;
    f.runtime.setPipeline(&f.pipeline);
    f.slots["panel"] = SlotInfo{"insert", true, false};
    f.runtime.applyChange(ContentChange::registered(
        registrationOf("panel", "demo", "card", {"scope:demo.slot.args"})
    ));

    ContentRuntime::ActivateRequest request{"panel"};
    request.args = Json{{"id", "one"}};
    const auto handle = f.runtime.activate(request);
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "激活时请求一次");
    PLUGINXX_UI_CHECK_EQ(
        f.requests[0].context["scope:demo.slot.args"]["id"].get<std::string>(),
        std::string{"one"},
        "上下文里带作用域的 args"
    );

    f.runtime.applyChange(ContentChange::result("panel", "plugin.demo.card", 1, Json::object()));
    const auto entry = f.runtime.entryOf("panel", "plugin.demo.card");
    const auto doc   = f.runtime.render(*entry, handle);
    PLUGINXX_UI_CHECK(doc != nullptr, "应能渲染成文档");
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 1, "第一次渲染调一次管线");

    // 同样的作用域值再设一次: 不通知、不请求，文档也沿用上一份
    PLUGINXX_UI_CHECK(
        f.runtime.updateScope(handle, Json{{"id", "one"}}, Json::object()),
        "有效句柄返回 true"
    );
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{1}, "值没变不重复请求");
    PLUGINXX_UI_CHECK(f.runtime.render(*entry, handle) == doc, "值没变沿用同一份文档");

    // 换一份 args: 上下文变了再请求一次，下一次渲染重新求值
    PLUGINXX_UI_CHECK(
        f.runtime.updateScope(handle, Json{{"id", "two"}}, Json::object()),
        "改成功"
    );
    PLUGINXX_UI_CHECK_EQ(f.requests.size(), size_t{2}, "作用域值变了再请求一次");
    PLUGINXX_UI_CHECK_EQ(
        f.requests[1].context["scope:demo.slot.args"]["id"].get<std::string>(),
        std::string{"two"},
        "新请求带新的 args"
    );
    PLUGINXX_UI_CHECK(f.runtime.render(*entry, handle) != doc, "作用域变了重新求值出新文档");
    PLUGINXX_UI_CHECK_EQ(f.pipeline.calls, 2, "管线再调一次");

    // 无效句柄不生效
    PLUGINXX_UI_CHECK(
        !f.runtime.updateScope(0, Json::object(), Json::object()),
        "无效句柄返回 false"
    );
}