#pragma once

/// 内容运行时：注册、激活、订阅、串行请求、版本与记忆化
///
/// 一份内容 = 插件为某个位置（面板 / 页面 / 浮层 / 背景…）生成的一份界面 JSON。
/// 渲染路径**只读缓存**，永不同步调用插件：
///
/// ```
/// 插件注册内容(位置, 内容全名, 输入 id, order)
///   → 主程序把注册表交给运行时（applyChange: 注册）
/// 位置被挂上 → activate()：订阅输入 → 请求一次内容（带输入当前值）
///   → 插件框架生成完成后把结果交回来（applyChange: 结果）→ 写缓存
/// 挂载点：读缓存 → 绑定变量 → 解析 → 适配（render，不碰插件）
///     输入变化：先让绑定立刻拿到新值，同时按"串行 + 只保留最新"再请求一次
/// ```
///
/// 分工：
/// - 主程序实现 [ContentVariableReader]（取值与订阅）与 [ContentRuntime::Options::send]
///   （让插件生成一份内容），并把插件框架的事件翻译成 [ContentChange]；
/// - 本类只管状态：注册表、缓存、版本、进行中的请求、订阅计数、嵌套检查、渲染记忆化。
///
/// 内容运行时只有这一份（主程序经 `pluginxx/ui/host/content_host.h` 的 ContentHost 用它）；
/// 行为夹具在 `fixtures/content-runtime-basic.json`，C++ 测试 `tests/test_runtime.cpp` 跑它。
#include "pluginxx/ui/export.h"
#include "pluginxx/ui/item.h"
#include "pluginxx/ui/scope.h"
#include "pluginxx/ui/value.h"

#include <utilxx_base/json.h>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace pluginxx {
namespace ui {

/// 一个位置的形态（由主程序从自己的插槽表回答）
///
/// 只影响取舍规则：`replace` / `selectable` / `pageBackground` 同一时刻只用一份，
/// `nestable` 决定能不能被 `UISlot` 嵌进界面。
struct SlotInfo {
    std::string kind   = "insert"; ///< insert / replace / selectable / pageBackground / page / overlay / item
    bool        nestable = false;  ///< 能不能嵌在别的界面里
    bool        single   = false;  ///< 同一时刻是不是只画一份
};

/// 一条内容的注册（插件声明的那一半）
struct ContentRegistration {
    std::string slot;   ///< 位置 id
    std::string itemId; ///< 内容全名 `plugin.<插件 id>.<短 id>`
    std::string plugin; ///< 属主插件 id
    std::string id;     ///< 插件自己起的短 id

    /// 展示名（可选样式位置的候选列表用；空 = 用短 id）
    std::string title;

    /// 一句话说明（可选样式位置的副标题）
    std::string subtitle;

    /// 适用的页面路由（只有 `pageBackground` 用；空 = 所有普通页面）
    std::vector<std::string> routes;

    /// 生成时要读的值 id（只有这些被订阅、也只有这些进请求的 `context`）
    std::vector<std::string> inputs;

    /// 主程序显式声明的“只重画”订阅 id（不进请求的 `context`）
    ///
    /// 结果 JSON 里引用到的值（`{"var": ...}`、`$bind`、文本插值）运行时自己会收集，
    /// 一般不用填这里。只有“生成结果里没出现、但主程序希望值变了只通知重画”的 id 才写在这里：
    /// 值变了只通知挂载点重画，不请求插件重新生成。
    std::vector<std::string> watched;

    int          order         = 0; ///< 排序权重（小者靠前）
    /// 插件要求的最短刷新间隔（0 = 不按时间节流）
    ///
    /// 同一内容两次请求的开始时刻至少间隔这么久；间隔未到时只记最新一份待发，
    /// 到点由调用方调 [ContentRuntime::pump] 发出。`force` 不绕过这个间隔。
    int          minIntervalMs = 0;
    std::int64_t seq           = 0; ///< 注册顺序（同 `order` 时按它排）
};

/// 缓存里的一条内容
struct ContentEntry {
    std::string slot;
    std::string itemId;
    std::string plugin;
    std::string id;
    int         order = 0;

    /// 结果版本（只接受更大的值；相同版本不重复通知）
    std::uint64_t rev = 0;

    /// 生成结果（`null` = 还没生成）
    utilxx_base::Json json;

    /// 生成函数给的附加数据（第一版只保存）
    utilxx_base::Json data;

    /// 最近一次失败原因（成功后清空）
    std::string lastError;

    /// 注册顺序
    std::int64_t seq = 0;

    bool hasContent() const {
        return !json.is_null();
    }

    bool hasError() const {
        return !lastError.empty();
    }
};

/// 一次内容请求
struct ContentRequest {
    std::string      slot;
    std::string      itemId;
    std::string      plugin;
    std::string      id;
    utilxx_base::Json context = utilxx_base::Json::object(); ///< 输入 id → 当前值
};

/// 一条变化（主程序把插件框架的事件翻译成这些，交给 [ContentRuntime::applyChange]）
struct ContentChange {
    enum class Kind : std::uint8_t {
        Registered = 0,  ///< 插件注册（或重新注册）了一条内容
        Unregistered,    ///< 插件注销了一条内容
        Result,          ///< 一次生成的结果（成功或失败）
        PluginDetached,  ///< 某个插件的内容全部失效
        AllDetached,     ///< 全部失效
    };

    Kind kind = Kind::Result;

    ContentRegistration registration; ///< `Registered`

    std::string slot;   ///< `Unregistered` / `Result`
    std::string itemId; ///< `Unregistered` / `Result`
    std::string plugin; ///< `PluginDetached`

    std::uint64_t     rev = 0;                  ///< `Result`
    utilxx_base::Json json;                     ///< `Result`（`null` = 没有内容）
    utilxx_base::Json data;                     ///< `Result`
    std::string       error;                    ///< `Result`（非空 = 失败）

    static ContentChange registered(ContentRegistration registration);

    static ContentChange unregistered(std::string slot, std::string itemId);

    static ContentChange result(
        std::string              slot,
        std::string              itemId,
        std::uint64_t            rev,
        utilxx_base::Json        json,
        utilxx_base::Json        data = utilxx_base::Json()
    );

    static ContentChange failure(std::string slot, std::string itemId, std::string error);

    static ContentChange pluginDetached(std::string plugin);

    static ContentChange allDetached();
};

/// 取值与订阅（主程序实现）：全局值按 id 取，作用域值由 `scope` 给
///
/// `watch` / `unwatch` 由运行时按内容声明调用，同一 id 只会 `watch` 一次
/// （运行时自己记计数），实现方不需要处理重复订阅。
class ContentVariableReader {
public:

    virtual ~ContentVariableReader() = default;

    /// 取一个 id 的当前值；取不到返回空（请求的 `context` 里这个键为 `null`）
    virtual std::optional<utilxx_base::Json> read(
        std::string_view id,
        const UiScope*   scope
    ) const = 0;

    /// 订阅一个 id 的变化（值变化后由主程序调 [ContentRuntime::notifyVariableChanged]）
    virtual void watch(std::string_view id) = 0;

    /// 退订一个 id
    virtual void unwatch(std::string_view id) = 0;

    /// 一次订阅多个 id：默认逐个调 [watch]，实现方可以一次处理（例如只重建一次需求）
    virtual void watchMany(const std::vector<std::string>& ids) {
        for (const auto& id : ids) {
            watch(id);
        }
    }

    /// 一次退订多个 id：默认逐个调 [unwatch]
    virtual void unwatchMany(const std::vector<std::string>& ids) {
        for (const auto& id : ids) {
            unwatch(id);
        }
    }
};

/// 生成结果 → 可渲染文档（主程序实现；默认实现见 [DefaultContentPipeline]）
class ContentPipeline {
public:

    virtual ~ContentPipeline() = default;

    /// - `json`：生成函数给的原始 JSON
    /// - `values`：这条内容的输入 id → 当前值
    /// - `scope`：这份界面的作用域（可空）
    /// - `missing`：取不到值的 id（追加进去即可）
    virtual std::optional<Document> render(
        const utilxx_base::Json& json,
        const utilxx_base::Json& values,
        const UiScope*           scope,
        std::vector<std::string>* missing
    ) = 0;
};

/// 默认渲染管线：换值位置 → 解析（不按能力适配，适配由渲染端自己做）
///
/// 名字解析用文档顶层的 `broadcasts` 表（旧键 `vars` 也读）：`{"$bind": "短名"}` 里的短名
/// 按它换成广播 id 再从 `values` / `reader` 取值。
///
/// 求值后的 JSON 文本留给调用方（[resolvedText]）：内容运行时按版本、值与作用域记忆化，
/// 只有它真的调了 [render]（看 [calls] 变没变）文本才是刚算出来的。
class DefaultContentPipeline final : public ContentPipeline {
public:

    /// `reader` 为空时 `var` / `$bind` 取不到值，按缺值处理
    /// `log` 非空时求值告警逐条交给它（例如表达式写错）
    explicit DefaultContentPipeline(
        const ValueReader*                    reader = nullptr,
        std::function<void(std::string_view)> log    = nullptr
    );

    std::optional<Document> render(
        const utilxx_base::Json&  json,
        const utilxx_base::Json&  values,
        const UiScope*            scope,
        std::vector<std::string>* missing
    ) override;

    /// 最近一次 render 求值后的 JSON 文本（与原文相同、或还没求值时为空串）
    const std::string& resolvedText() const noexcept {
        return resolvedText_;
    }

    /// render 一共被调了几次（调用方拿它判断“这次渲染是不是真的重算过”）
    std::uint64_t calls() const noexcept {
        return calls_;
    }

private:

    const ValueReader*                    reader_ = nullptr;
    std::function<void(std::string_view)> log_;
    std::string                           resolvedText_;
    std::uint64_t                         calls_ = 0;
};

/// 内容运行时
///
/// 线程模型：不做同步，调用方保证同一时刻只有一个线程在用它（主程序在界面/io 线程
/// 串行调用）。插件生成在别的线程时，结果经 `applyChange` 回到这个线程。
///
/// 最短间隔：注册里写了 `minIntervalMs` 时，同一内容两次请求的开始时刻至少隔这么久；
/// 没到点只记最新一份待发，调用方按 [nextDueInMs] 定定时器，到点调 [pump]。
/// 时钟可经 [Options::now] 换成假时钟（测试与夹具用）。
class PLUGINXX_UI_API ContentRuntime {
public:

    /// 激活句柄（0 = 无效）
    using Handle = std::uint64_t;

    struct Options {
        /// 问一个位置的形态；不提供时一律按 `insert` 处理
        std::function<std::optional<SlotInfo>(std::string_view slot)> slotOf;
        /// 让插件生成一份内容（结果经 `applyChange` 回来）
        std::function<void(const ContentRequest&)> send;
        /// 取值与订阅（`activate` 之前要设好）
        ContentVariableReader* variables = nullptr;
        /// 生成结果 → 文档；为空时用 [DefaultContentPipeline]
        ContentPipeline* pipeline = nullptr;
        /// 提示信息出口（注册了没挂载、嵌套超限、生成失败…）
        std::function<void(std::string_view message)> log;
        /// 单调毫秒时钟（默认 steady_clock）；测试可换成假时钟
        std::function<std::int64_t()> now;
        /// 嵌套深度上限（应用预留的位置算第 1 层）
        int maxNesting = 4;
    };

    /// 激活一个位置
    struct ActivateRequest {
        std::string              slot;
        Handle                   parent = 0; ///< 非 0 = 嵌套在这个作用域里
        utilxx_base::Json        args   = utilxx_base::Json::object();
        utilxx_base::Json        values = utilxx_base::Json::object();
        std::vector<std::string> ids; ///< 只关心这几个内容全名（空 = 全部）
    };

    explicit ContentRuntime(Options options);
    /// 默认选项构造。
    /// 不写成 `Options options = {}` 默认实参：GCC 16 在类内求值嵌套结构体 Options
    /// 的默认成员初始化器会报 "required before the end of its enclosing class"。
    ContentRuntime() : ContentRuntime(Options{}) {}

    ~ContentRuntime();

    ContentRuntime(const ContentRuntime&) = delete;
    ContentRuntime& operator=(const ContentRuntime&) = delete;

    /// 设置取值与订阅（也可以在 `Options::variables` 里给）
    void setVariableReader(ContentVariableReader* reader);

    /// 设置渲染管线（为空时用默认管线，首次调用时创建）
    void setPipeline(ContentPipeline* pipeline);

    // ---------- 查询 ----------

    /// 某条内容的注册（`itemId` 必须是全名）
    const ContentRegistration* registrationOf(
        std::string_view slot,
        std::string_view itemId
    ) const;

    /// 一个位置上的全部注册（按 `order` 与注册顺序排好）
    ///
    /// 渲染器列候选（可选样式的候选列表、自省）用它：只给注册信息（名称、路由、输入、
    /// 刷新间隔），不带生成结果；要生成结果用 [contentsOf] 或 [entryOf]。
    std::vector<ContentRegistration> registrationsOf(std::string_view slot) const;

    /// 某个位置上的内容（按 `order` 与注册顺序排好，没有生成的也占位）
    ///
    /// 取舍按位置形态：`replace` 只留生效的那一份、`selectable` 只留选中的那一份、
    /// `pageBackground` 只留当前路由命中的那一份，其余返回全部。
    std::vector<ContentEntry> contentsOf(std::string_view slot) const;

    /// 某条内容（先查缓存；没生成时也返回占位条目，没注册时返回空）
    std::optional<ContentEntry> entryOf(std::string_view slot, std::string_view itemId) const;

    /// 缓存里的条目（不拷贝、不生成占位；没缓存返回空指针）
    ///
    /// 指针在下一次 `applyChange` 之前有效：给“每次刷新都要读一遍”的调用方用，
    /// 不用把结果 JSON 拷进拷出。
    const ContentEntry* cachedEntryOf(std::string_view slot, std::string_view itemId) const;

    /// 已缓存的结果条数（自省 / 测试用）
    std::size_t cachedEntryCount() const;

    /// 某条内容最近一次结果引用到的值（`itemId` 必须是全名）
    ///
    /// 结果写进缓存后自动算；还没结果 / 已注销 / 插件已卸载时返回空指针。
    /// 指针在下一次 `applyChange` 之前有效。
    const ValueRefs* refsOf(std::string_view itemId) const;

    /// 某条内容一共请求过几次
    std::uint32_t requestCount(std::string_view itemId) const;

    /// 某个值 id 当前被订阅几次（取消激活后应为 0）
    std::size_t watchCount(std::string_view id) const;

    /// 某个位置是否正在激活
    bool isActive(std::string_view slot) const;

    /// 某个位置当前挂载了几个
    std::size_t activeCount(std::string_view slot) const;

    // ---------- 激活 ----------

    /// 激活一个位置（挂载点创建时调用；返回 0 表示这个位置不该画）
    ///
    /// 嵌套时检查深度、循环与"能不能嵌"；不合法时返回的句柄仍然有效，但
    /// [scopeValid] 为假，调用方画 `fallback`，同时不会有订阅与请求。
    Handle activate(const ActivateRequest& request);

    /// 取消激活（挂载点销毁时调用；同一句柄重复调用安全）
    void deactivate(Handle handle);

    /// 这个句柄能不能用（嵌套超限 / 循环 / 不能嵌时为假）
    bool scopeValid(Handle handle) const;

    /// 这个句柄的作用域（取值用；句柄无效时返回空）
    const UiScope* scopeOf(Handle handle) const;

    /// 改一个激活句柄的作用域值（挂载点换了一批作用域值时调用）
    ///
    /// 只对有效句柄生效，返回 false 表示句柄无效。`args` 与 `values` 整份替换：
    /// 改完通知这个位置重画（下次渲染按新值重算），生成要读作用域值（`scope:*`）的内容
    /// 按需再请求一次（只请这个句柄 `ids` 里的内容；输入值没变就不会重复请求）。
    /// 两段都没变时什么都不做，返回 true。
    bool updateScope(
        Handle                   handle,
        const utilxx_base::Json& args,
        const utilxx_base::Json& values
    );

    // ---------- 值变化 ----------

    /// 一个值变了：文档里引用到它的内容通知挂载点重画，生成要读它的内容再请求插件重生成
    ///
    /// 引用到的值（结果里 `$bind` 的 `follow: true`、`{"var": …}`、插值）只重画；
    /// 注册的 `inputs` 既重画也重新请求。
    void notifyVariableChanged(std::string_view id);

    /// 显式刷新（插件调 `<客户端>.ui.slot.update`）：总会发请求，不受"同一份输入不重复请求"限制
    ///
    /// 仍受注册的 `minIntervalMs` 限制：间隔未到时只记待发，等 [pump] 或下一次请求。
    void requestUpdate(
        std::string_view              slot,
        const std::vector<std::string>& ids    = {},
        std::string_view              plugin = {}
    );

    /// 更新一条内容由主程序显式声明的“只重画”订阅 id（不触发重新生成）
    ///
    /// 结果里引用到的值运行时自己会收集，一般不用调这里：只有“结果里没出现、
    /// 但值变了要触发重画”的 id 才写。已激活的位置会重算订阅集合并按差集订阅 / 退订。
    /// 返回 false 表示这条内容没注册。
    bool setWatchedInputs(
        std::string_view         slot,
        std::string_view         itemId,
        std::vector<std::string> ids
    );

    /// 设置可选样式位置当前选中的内容（全名；空 = 都不选）
    void setSelected(std::string_view slot, std::string_view itemId);

    /// 设置页面背景位置当前所在的路由
    void setRoute(std::string_view slot, std::string_view route);

    // ---------- 变化 ----------

    /// 处理一条变化
    void applyChange(const ContentChange& change);

    /// 把到期的待发请求发出去（调用方在定时器到点时调；测试推进假时钟后也调它）
    ///
    /// 只发“间隔已到”的那几条；没到期的保持待发，调用方可以按 [nextDueInMs] 再定一个定时器。
    void pump();

    /// 距离下一次待发请求还有多少毫秒（-1 = 没有待发）
    std::int64_t nextDueInMs() const;

    // ---------- 渲染 ----------

    /// 把一条内容变成可渲染文档（按 `rev`、它引用到的值与作用域记忆化）
    ///
    /// 同一份输入（同版本、同值、同作用域）返回同一个对象，调用方可以拿指针比“变没变”；
    /// 值没变、也没被标脏时不重读值；值变了只重算绑定与解析，不再请求插件；
    /// 没有内容时返回空指针（调用方画 fallback）。作用域用 [handle] 所在激活的那份。
    ///
    /// 记忆化按 (内容全名, 句柄) 存：同一份内容被多个挂载点以不同作用域渲染时各得
    /// 自己的一份文档；[ContentRuntime::deactivate] 会把那个句柄的记忆化删掉。
    std::shared_ptr<const Document> render(const ContentEntry& entry, Handle handle);

    /// 同 [render(entry, handle)]，但作用域由主程序给（客户端的 `scope:<客户端>.*`）；
    /// `scope` 可空（不读作用域）；`scopeKey` 是记忆化的作用域键（0 = 共用一份，
    /// 主程序自带完整作用域的场合用）。
    std::shared_ptr<const Document> render(
        const ContentEntry& entry,
        const UiScope*      scope,
        Handle              scopeKey = 0
    );

    /// 这条内容当前这套输入值（排障用）
    utilxx_base::Json valuesOf(const ContentEntry& entry, Handle scope);

    // ---------- 监听 ----------

    /// 监听某个位置的变化（内容 / 注册 / 选中项变化时回调）
    std::uint64_t addSlotListener(std::string_view slot, std::function<void()> listener);

    /// 取消监听
    void removeSlotListener(std::string_view slot, std::uint64_t listener);

    /// 释放（退出或关掉插件功能时调用；清掉订阅与全部状态）
    ///
    /// 只清状态，不锁死这个对象：清完还能继续注册、激活（重新开始一份运行状态）。
    void dispose();

private:

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace ui
} // namespace pluginxx
