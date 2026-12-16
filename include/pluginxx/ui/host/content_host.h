#pragma once

/// 内容主程序衔接层：注册表 + 内容运行时 + 求值结果
///
/// 两个主程序（agentxx、musicxx）做的是同一件事：把插件注册的内容交给
/// [pluginxx::ui::ContentRuntime]，把生成结果交回来，再把求值后的文档与版本交给渲染器。
/// 这段接线收在这里：
///
/// - 注册 / 注销 / 推送 / 生成结束：写 [pluginxx::host::UiRegistry]，再交给运行时的
///   [ContentRuntime::applyChange]；
/// - 求值结果缓存：[ContentHost::rendered] 给出一份内容最近一次的文档对象、求值后的文本、
///   文档版本与动画标记 —— 渲染器读它，不用自己比版本、算文本；
/// - 激活与作用域：在 [ContentRuntime] 之上记住每个位置的句柄，按需给回作用域；
/// - 定时：按 [ContentRuntime::nextDueInMs] 交给主程序的定时器（[Options::schedulePump]）。
///
/// 主程序自己的部分留在主程序：插槽表里有哪些位置、快照类型与事件、远端广播需求、
/// 挂载策略（什么时候激活 / 取消激活）、生成调用的方式（原生 / JS）。
///
/// 本头文件需要 `cxx_pluginxx`（界面存储与生成调用），因此属于单独的目标
/// `cxx_pluginxx_ui_host`：找不到 cxx_pluginxx 时这个目标不构建。

#include "pluginxx/host/broadcast_registry.h"
#include "pluginxx/host/ui_content.h"
#include "pluginxx/ui/export.h"
#include "pluginxx/ui/runtime.h"

#include <utilxx_base/json.h>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace pluginxx {
namespace ui {

/// 生成函数不可用（插件停用中 / 内容刚撤销）时的失败原因
///
/// 只用它结束运行时的那次请求，不算生成失败：不写失败记录、不改结果版本。
inline constexpr std::string_view kUiGeneratorUnavailable = "content generator unavailable";

/// 一份内容求值后的样子（渲染器读它）
///
/// - `hasResult`：注册表里存过结果；`hasContent`：这份结果是有效内容（有 JSON 文本）；
/// - `json`：**求值后**的界面描述文本（`{"var": …}`、`$bind`、文本插值都已换好值）；
/// - `document`：求值并解析后的文档（只有走运行时的内容才有，没有内容 / 解析不出来时为空）；
/// - `documentVersion`：文档版本，每换一份文档 +1，版本不复用；
/// - `hasAnimation`：文档里有没有随时间变化的内容；
/// - `error`：最近一次生成失败的原因（空 = 没有失败；失败时 `json` 还是上一次成功那份）。
struct RenderedContent {
    bool             hasResult       = false;
    bool             hasContent      = false;
    bool             hasError        = false;
    std::string      error;
    std::uint64_t    rev             = 0;
    std::uint64_t    documentVersion = 0;
    std::shared_ptr<const Document> document;
    std::string      json;
    std::string      data;
    bool             hasAnimation = false;
};

/// 内容主程序衔接层（见文件头）
class PLUGINXX_UI_API ContentHost {
public:

    using Handle     = ContentRuntime::Handle;
    /// 一次生成的结束：成功给 `jsonText`，失败给 `error`
    ///
    /// 必须在主程序的 io / 框架线程上调用（插件线程交回结果时先投递回来）。
    using CompleteFn = std::function<void(std::string_view jsonText, std::string_view error)>;

    struct Options {
        /// 注册表（主程序持有；声明项、内容、插件声明的插槽都在这里）
        pluginxx::host::UiRegistry* registry = nullptr;
        /// 位置形态；不给时由运行时按 `insert` 处理
        ///
        /// 主程序按自己的插槽表回答：`kind` 用文本（insert / replace / selectable /
        /// pageBackground / page / overlay / item），`nestable` 决定能不能被 `UISlot` 嵌进界面。
        std::function<std::optional<SlotInfo>(std::string_view slot)> slotOf;
        /// 一份内容渲染时用的作用域；不给时用这个位置当前激活的作用域（没有激活时为空）
        ///
        /// `handle` 是这次求值给哪个挂载点（`0` = 不带句柄的读取：快照 / 内容查询，
        /// 用这个位置当前作用域）。主程序把内容自己的信息与那份句柄的作用域合起来。
        std::function<std::optional<UiScope>(const pluginxx::host::UiContent& content, Handle handle)>
            renderScopeOf;
        /// 这份内容走不走运行时（默认：有生成函数就走）
        ///
        /// 不走运行时的内容（例如按调用各生成一份的工具行）只读注册表里的结果。
        std::function<bool(const pluginxx::host::UiContent& content)> runsInRuntime;
        /// 取值与订阅（必设）
        ContentVariableReader* variables = nullptr;
        /// 求值管线（空 = 库的 [DefaultContentPipeline]，首次用到时创建）
        ContentPipeline* pipeline = nullptr;
        /// 让插件生成一份内容：结束时在主程序线程上调用传入的回调
        std::function<void(const ContentRequest& request, CompleteFn complete)> generate;
        /// 让主程序按毫秒定一个定时器，到点调 [ContentHost::pump]
        std::function<void(std::int64_t dueMs)> schedulePump;
        /// 提示信息（运行时提示与求值告警）
        std::function<void(std::string_view message)> log;
        /// 单调毫秒时钟（默认 steady_clock；测试可换成假时钟）
        std::function<std::int64_t()> now;
        /// 嵌套深度上限（应用预留的位置算第 1 层）
        int maxNesting = 4;
    };

    explicit ContentHost(Options options);

    ~ContentHost();

    ContentHost(const ContentHost&) = delete;
    ContentHost& operator=(const ContentHost&) = delete;

    // ---------- 注册面 ----------

    /// 注册（或覆盖注册）一份内容：写注册表并交给运行时
    ///
    /// `content` 由主程序填好（插件、位置、`spec` 等，字段规则用
    /// `pluginxx::host::applyContentSpec`）；覆盖注册沿用上一次的注册顺序与结果。
    /// 位置已激活时运行时会立刻按当前值请求一次。返回这份内容现在用的注册顺序。
    std::int64_t registerContent(pluginxx::host::UiContent content);

    /// 注销一份内容（注册表与运行时都撤掉）；返回有没有这一份
    bool unregisterContent(std::string_view fullId);

    /// 推送的结果（插件调 `push_content`）：写结果并交给运行时
    bool pushContent(std::string_view fullId, std::string_view jsonText);

    /// 一次生成的结束（在主程序的线程上调）：写结果（升 `rev`）并交给运行时
    ///
    /// - `error` 为空、`jsonText` 非空：存结果、升 `rev`、把解好的 JSON 交给运行时，返回 true；
    /// - `error` 非空：保留上一次内容并记下失败原因，返回 false；
    ///   `kUiGeneratorUnavailable` 例外：只结束请求，不写失败记录；
    /// - `jsonText` 与 `error` 都空：按失败处理（生成函数没有回答）。
    /// 内容已撤销时什么都不做，返回 false。
    bool completeGeneration(
        std::string_view fullId,
        std::string_view jsonText,
        std::string_view error
    );

    /// 插件停用 / 卸载：运行时按插件撤掉它的全部内容（声明项与插槽由主程序自己清）
    void detachPlugin(std::string_view plugin);

    // ---------- 激活面 ----------

    /// 激活一个位置（挂载点创建时调用）；返回的句柄无效时 `scopeValid` 为假
    Handle activate(
        std::string_view                slot,
        const std::vector<std::string>& ids    = {},
        utilxx_base::Json               args   = utilxx_base::Json::object(),
        utilxx_base::Json               values = utilxx_base::Json::object(),
        Handle                          parent = 0
    );

    /// 取消激活（同一句柄重复调用安全）
    void deactivate(Handle handle);

    /// 改一个激活句柄的作用域两段（见 [ContentRuntime::updateScope]）
    bool updateScope(
        Handle                   handle,
        const utilxx_base::Json& args,
        const utilxx_base::Json& values
    );

    /// 句柄能不能用；作用域（句柄无效时为空）
    bool scopeValid(Handle handle) const;

    const UiScope* scopeOf(Handle handle) const;

    /// 这个位置当前激活的作用域（最后激活的那个；没有激活时为空）
    ///
    /// 生成上下文与不带句柄的渲染（快照 / 内容查询）用它；各个挂载点的文档用自己句柄的
    /// 作用域（`rendered(fullId, handle)` 与 `scopeOf(handle)`）。
    const UiScope* activeScope(std::string_view slot) const;

    /// 设置可选样式位置当前选中的内容（全名；空 = 都不选）
    void setSelected(std::string_view slot, std::string_view itemId);

    /// 设置页面背景位置当前所在的路由
    void setRoute(std::string_view slot, std::string_view route);

    /// 显式刷新（见 [ContentRuntime::requestUpdate]）
    void requestUpdate(
        std::string_view                slot,
        const std::vector<std::string>& ids    = {},
        std::string_view                plugin = {}
    );

    bool isActive(std::string_view slot) const;

    std::size_t activeCount(std::string_view slot) const;

    /// 监听某个位置的变化（内容 / 注册 / 选中项变化时回调）
    std::uint64_t addSlotListener(std::string_view slot, std::function<void()> listener);

    void removeSlotListener(std::string_view slot, std::uint64_t listener);

    // ---------- 读面 ----------

    /// 一个位置上的全部注册（按 `order` 与注册顺序排好）
    std::vector<ContentRegistration> registrations(std::string_view slot) const;

    /// 一个位置上生效的内容（按位置形态取舍后的，见 [ContentRuntime::contentsOf]）
    std::vector<ContentEntry> contents(std::string_view slot) const;

    /// 一份内容求值后的样子（渲染器读它；缓存按 (句柄, 内容) 记，换文档时版本号 +1）
    ///
    /// 不带句柄 = 这个位置当前作用域（最后激活的句柄）：快照、内容查询这类不分挂载点的
    /// 读取用它。没有这份内容时返回全空的默认值。
    RenderedContent rendered(std::string_view fullId);

    /// 同 [rendered(fullId)]，但用这个挂载点句柄的作用域求值（文档与文档版本各自一份）
    ///
    /// `handle` 为 0 时与不带句柄的那份一样。句柄取消激活时它的缓存一并删掉。
    RenderedContent rendered(std::string_view fullId, Handle handle);

    /// 某条内容最近一次结果引用到的值（见 [ContentRuntime::refsOf]）
    const ValueRefs* refsOf(std::string_view itemId) const;

    /// 某条内容一共请求过几次 / 某个值 id 当前被订阅几次
    std::uint32_t requestCount(std::string_view itemId) const;

    std::size_t watchCount(std::string_view id) const;

    // ---------- 值 ----------

    /// 一个值变了（见 [ContentRuntime::notifyVariableChanged]）
    void notifyVariableChanged(std::string_view id);

    // ---------- 定时 ----------

    /// 把到期的待发请求发出去（主程序的定时器到点调它）
    void pump();

    /// 距离下一次待发请求还有多少毫秒（-1 = 没有待发）
    std::int64_t nextDueInMs() const;

    /// 按 `nextDueInMs()` 让主程序定一个定时器（没有待发时什么都不做）
    void schedulePump();

    /// 运行时（自省 / 测试用）
    ContentRuntime& runtime() noexcept {
        return *runtime_;
    }

    /// 库的默认管线（主程序没给 `Options::pipeline` 时用它）
    DefaultContentPipeline* defaultPipeline() noexcept {
        return pipeline_.get();
    }

private:

    /// 一份内容的求值缓存（一个句柄那一层里的一条）
    struct RenderedCache {
        std::shared_ptr<const Document> document;
        std::uint64_t                   documentVersion = 0;
        std::string                     json;
        bool                            hasAnimation = false;
    };

    /// 这份内容走不走运行时（见 [Options::runsInRuntime]）
    bool runsInRuntime(const pluginxx::host::UiContent& content) const;

    /// 一份内容渲染时用的作用域（见 [Options::renderScopeOf]）
    std::optional<UiScope> renderScopeOf(
        const pluginxx::host::UiContent& content,
        Handle                           handle
    ) const;

    /// 缓存里的一个句柄那一层（没有就建）
    std::map<std::string, RenderedCache, std::less<>>& renderedLayer(Handle handle);

    /// 把一个内容全名从所有句柄的缓存里删掉（注销 / 卸载）
    void forgetRendered(std::string_view fullId);

    /// 注册表里的一条内容 → 运行时的注册
    static ContentRegistration runtimeRegistrationOf(const pluginxx::host::UiContent& content);

    Options options_;

    std::unique_ptr<DefaultContentPipeline> pipeline_;
    std::unique_ptr<ContentRuntime>         runtime_;

    /// 已激活的位置 → 句柄（最后一个是当前作用域）
    std::map<std::string, std::vector<Handle>, std::less<>> activeBySlot_;

    /// 求值结果缓存（句柄 → 内容全名 → 上一次的文档与文本；句柄 0 = 位置当前作用域）
    std::map<Handle, std::map<std::string, RenderedCache, std::less<>>> rendered_;

    /// 文档版本序号（不复用）
    std::uint64_t documentSerial_ = 0;
};

/// 从广播登记表取值的 [ContentVariableReader] 实现（两个主程序都能用）
///
/// - `read`：`scope:*` 走运行时给的作用域；其余读广播表的当前值（`cache: latest`）；
/// - `watch` / `unwatch`：记下运行时当前订阅的 id；主程序可以挂 `onWatchedChanged`
///   在变化时做自己的事（例如重建对远端的广播需求、登记订阅）；
/// - 值变化由主程序在广播发布路径上通知运行时（[ContentHost::notifyVariableChanged]）。
class PLUGINXX_UI_API BroadcastContentVariables final : public ContentVariableReader {
public:

    explicit BroadcastContentVariables(std::shared_ptr<pluginxx::BroadcastRegistry> registry);

    std::optional<utilxx_base::Json> read(
        std::string_view id,
        const UiScope*   scope
    ) const override;

    void watch(std::string_view id) override;

    void unwatch(std::string_view id) override;

    void watchMany(const std::vector<std::string>& ids) override;

    void unwatchMany(const std::vector<std::string>& ids) override;

    /// 运行时当前订阅的全部 id
    const std::set<std::string, std::less<>>& watched() const noexcept {
        return watched_;
    }

    /// 订阅集合变了（增删都调一次，批量为一次）
    std::function<void()> onWatchedChanged;

private:

    std::shared_ptr<pluginxx::BroadcastRegistry> registry_;
    std::set<std::string, std::less<>>           watched_;
};

} // namespace ui
} // namespace pluginxx
