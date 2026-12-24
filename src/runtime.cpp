#include "pluginxx/ui/runtime.h"

#include "pluginxx/ui/parse.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <set>
#include <utility>

namespace pluginxx {
namespace ui {

// ===== 变化 =====

ContentChange ContentChange::registered(ContentRegistration registration) {
    ContentChange change;
    change.kind         = Kind::Registered;
    change.registration = std::move(registration);
    return change;
}

ContentChange ContentChange::unregistered(std::string slot, std::string itemId) {
    ContentChange change;
    change.kind   = Kind::Unregistered;
    change.slot   = std::move(slot);
    change.itemId = std::move(itemId);
    return change;
}

ContentChange ContentChange::result(
    std::string       slot,
    std::string       itemId,
    std::uint64_t     rev,
    utilxx_base::Json json,
    utilxx_base::Json data
) {
    ContentChange change;
    change.kind   = Kind::Result;
    change.slot   = std::move(slot);
    change.itemId = std::move(itemId);
    change.rev    = rev;
    change.json   = std::move(json);
    change.data   = std::move(data);
    return change;
}

ContentChange ContentChange::failure(std::string slot, std::string itemId, std::string error) {
    ContentChange change;
    change.kind   = Kind::Result;
    change.slot   = std::move(slot);
    change.itemId = std::move(itemId);
    change.error  = std::move(error);
    return change;
}

ContentChange ContentChange::pluginDetached(std::string plugin) {
    ContentChange change;
    change.kind   = Kind::PluginDetached;
    change.plugin = std::move(plugin);
    return change;
}

ContentChange ContentChange::allDetached() {
    ContentChange change;
    change.kind = Kind::AllDetached;
    return change;
}

// ===== 默认渲染管线 =====

DefaultContentPipeline::DefaultContentPipeline(
    const ValueReader*                    reader,
    std::function<void(std::string_view)> log
) : reader_(reader), log_(std::move(log)) {}

std::optional<Document> DefaultContentPipeline::render(
    const utilxx_base::Json&  json,
    const utilxx_base::Json&  values,
    const UiScope*            scope,
    std::vector<std::string>* missing
) {
    resolvedText_.clear();
    ++calls_;
    if (json.is_null()) {
        return std::nullopt;
    }
    // 输入值优先：请求时已经取好的那份值按完整 id 查，查不到再问主程序的取值器。
    // 这样生成结果里的 `{"var": "<输入 id>"}` 拿到的是插件声明的那份输入，
    // 不必自己把值抄进结果。
    const ValueReader*         base = reader_;
    CallbackValueReader        overlay([&values, base](std::string_view id, const UiScope* inScope,
                                                ExprValue& out) {
        if (values.is_object()) {
            const auto it = values.find(std::string(id));
            if (it != values.end() && !it->is_null()) {
                out = ExprValue::fromJson(*it);
                return true;
            }
        }
        return base != nullptr && base->read(id, inScope, out);
    });

    ValueContext context;
    context.reader = &overlay;
    context.scope  = scope;

    ValueReport       report;
    utilxx_base::Json bound = json;
    if (hasValuePositions(json)) {
        // 短名按文档自己的 `broadcasts` 表换成广播 id（与 `collectValueRefs` 同一张表）
        const BroadcastTable table = broadcastTableOfJson(json);
        bound = applyDocumentValues(json, context, table, &report);
        if (log_) {
            for (const std::string& warning : report.warnings) {
                log_(warning);
            }
        }
        // 原文与求值结果不同时才留文本（相同时快照沿用原文本，字节不变）
        if (bound.dump() != json.dump()) {
            resolvedText_ = bound.dump();
        }
    }
    if (missing != nullptr) {
        for (const auto& id : report.missing) {
            missing->push_back(id);
        }
    }
    return parseDocument(bound);
}

// ===== 运行时 =====

namespace {

/// 一串输入值的指纹（键排序后序列化；比较"这套输入有没有变"用）
std::string signatureOf(const utilxx_base::Json& values) {
    if (values.is_null() || !values.is_object()) {
        return values.dump();
    }
    std::map<std::string, const utilxx_base::Json*> sorted;
    for (auto it = values.begin(); it != values.end(); ++it) {
        sorted.emplace(it.key(), &it.value());
    }
    utilxx_base::Json out = utilxx_base::Json::object();
    for (const auto& [key, value] : sorted) {
        out[key] = *value;
    }
    return out.dump();
}

bool isScopeInput(std::string_view id) {
    return id.rfind("scope:", 0) == 0;
}

/// 一个挂载点的作用域节点（`UiScope::parent` 是裸指针，链要自己保活）
struct ScopeNode {
    UiScope                    scope;
    std::shared_ptr<ScopeNode> parent;
};

} // namespace

struct ContentRuntime::Impl {
    struct Active {
        Handle                     handle = 0;
        std::shared_ptr<ScopeNode> node;
        bool                       valid = true;
    };

    /// 一条内容的进行中的请求状态
    struct InFlight {
        std::string slot;            ///< 所属位置（pump 时找注册用）
        bool        running     = false;
        bool        hasLast     = false;
        std::string last;            ///< 上次请求用的输入指纹
        bool        hasPending  = false;
        std::string pending;         ///< 待发的那一份（只保留最新）
        bool        pendingForce = false;
        std::int64_t lastSentAt = 0;  ///< 上次请求发出的时刻（毫秒）
        std::int64_t dueAt      = -1; ///< 待发的到期时刻（-1 = 没有待发）
    };

    /// 渲染记忆化（文档同指针 = 同版本、同值、同作用域，调用方可以拿指针比“变没变”）
    struct Memo {
        std::uint64_t                   rev = 0;
        std::string                     fingerprint; ///< 版本 + 值表的指纹
        std::uint64_t                   mark        = 0; ///< 算完时这份内容的值标号
        bool                            hasScope    = false;
        utilxx_base::Json               scopeArgs   = utilxx_base::Json::object();
        utilxx_base::Json               scopeData   = utilxx_base::Json::object();
        utilxx_base::Json               scopeValues = utilxx_base::Json::object();
        std::shared_ptr<const Document> document;
    };

    Options options;

    std::int64_t  nextSeq    = 0;
    Handle        nextHandle = 1;

    std::map<std::string, std::map<std::string, ContentRegistration>> registry;
    std::map<std::string, std::map<std::string, ContentEntry>>        cache;
    std::map<std::string, InFlight>                                   inflight;
    std::map<std::string, std::uint32_t>                              requestCounts;

    std::map<Handle, Active>                      scopes;
    std::map<std::string, std::vector<Handle>>    activeBySlot;

    std::map<std::string, std::size_t>                          watchCounts;
    std::map<std::string, std::vector<std::string>>             slotWatched;
    /// 内容全名 → 最近一次结果里引用到的值（结果写进缓存后自动算，注销 / 卸载时清掉）
    std::map<std::string, ValueRefs>                            refs;
    std::map<std::string, std::string>                          selected;
    std::map<std::string, std::string>                          routeOf;
    std::map<std::string, std::vector<std::string>>             routeMap;

    std::map<std::string, std::vector<std::pair<std::uint64_t, std::function<void()>>>> listeners;
    std::uint64_t nextListener = 1;

    /// 内容全名 → 作用域键 → 记忆化。作用域键是激活句柄号（每个挂载点一份文档）；
    /// 0 = 主程序自带作用域 / 这个位置当前作用域（不带句柄的读取，例如快照）。
    std::map<std::string, std::map<Handle, Memo>> rendered;
    /// 内容全名 → “影响这份内容的值变了”的标号（值变化、watched 变化时 +1）
    ///
    /// 每条记忆化记下自己算完时的标号：标号没变就不重读值。各作用域的文档各记各的
    /// 标号，不会互相清掉脏标记。
    std::map<std::string, std::uint64_t> dirtyMarks;
    std::shared_ptr<DefaultContentPipeline> defaultPipeline;

    // ---------- 小工具 ----------

    /// 单调毫秒时钟（调用方可换成假时钟）
    std::int64_t nowMs() const {
        if (options.now) {
            return options.now();
        }
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::steady_clock::now().time_since_epoch()
        )
            .count();
    }

    void log(std::string_view message) const {
        if (options.log) {
            options.log(message);
        }
    }

    /// 这份内容要重读值：标号 +1（各作用域上次算的文档都会看到新标号）
    void markDirty(const std::string& itemId) {
        ++dirtyMarks[itemId];
    }

    /// 这份内容当前的值标号（没被标脏过是 0）
    std::uint64_t dirtyMarkOf(const std::string& itemId) const {
        const auto it = dirtyMarks.find(itemId);
        return it == dirtyMarks.end() ? 0 : it->second;
    }

    /// 记忆化里存的作用域与这次给的是不是同一份（逐项比较，不序列化）
    static bool sameScope(const Memo& memo, const UiScope* scope) {
        if (scope == nullptr) {
            return !memo.hasScope;
        }
        return memo.hasScope && memo.scopeArgs == scope->args && memo.scopeData == scope->data
               && memo.scopeValues == scope->values;
    }

    /// 把这次的作用域抄进记忆化条目（下次比较用）
    static void saveScope(Memo& memo, const UiScope* scope) {
        memo.hasScope = scope != nullptr;
        if (scope == nullptr) {
            memo.scopeArgs   = utilxx_base::Json::object();
            memo.scopeData   = utilxx_base::Json::object();
            memo.scopeValues = utilxx_base::Json::object();
            return;
        }
        memo.scopeArgs   = scope->args;
        memo.scopeData   = scope->data;
        memo.scopeValues = scope->values;
    }

    /// 这条内容引用到这个 id 吗（生成要读的 + 声明的只重画 + 结果里引用到的）
    bool referencesId(
        const std::string&         itemId,
        const ContentRegistration& reg,
        const std::string&         id
    ) const {
        const auto has = [&id](const std::vector<std::string>& ids) {
            return std::find(ids.begin(), ids.end(), id) != ids.end();
        };
        if (has(reg.inputs) || has(reg.watched)) {
            return true;
        }
        const auto refIt = refs.find(itemId);
        return refIt != refs.end() && has(refIt->second.all);
    }

    SlotInfo slotInfoOf(std::string_view slot) const {
        if (options.slotOf) {
            if (const auto info = options.slotOf(slot)) {
                return *info;
            }
        }
        return SlotInfo{};
    }

    ContentPipeline* pipeline() {
        if (options.pipeline != nullptr) {
            return options.pipeline;
        }
        if (defaultPipeline == nullptr) {
            defaultPipeline = std::make_shared<DefaultContentPipeline>(nullptr);
        }
        return defaultPipeline.get();
    }

    const std::map<std::string, ContentRegistration>* registrationsOn(std::string_view slot) const {
        const auto it = registry.find(std::string(slot));
        return it == registry.end() ? nullptr : &it->second;
    }

    const ContentRegistration* registrationOf(std::string_view slot, std::string_view itemId) const {
        const auto* map = registrationsOn(slot);
        if (map == nullptr) {
            return nullptr;
        }
        const auto it = map->find(std::string(itemId));
        return it == map->end() ? nullptr : &it->second;
    }

    /// 一个位置上的全部注册，按 `order` 与注册顺序排好
    std::vector<ContentRegistration> registrationsOf(std::string_view slot) const {
        std::vector<ContentRegistration> list;
        const auto* map = registrationsOn(slot);
        if (map == nullptr) {
            return list;
        }
        list.reserve(map->size());
        for (const auto& [_, reg] : *map) {
            list.push_back(reg);
        }
        std::sort(list.begin(), list.end(), [](const ContentRegistration& a, const ContentRegistration& b) {
            if (a.order != b.order) {
                return a.order < b.order;
            }
            return a.seq < b.seq;
        });
        return list;
    }

    const ContentEntry* cachedEntry(std::string_view slot, std::string_view itemId) const {
        const auto slotIt = cache.find(std::string(slot));
        if (slotIt == cache.end()) {
            return nullptr;
        }
        const auto it = slotIt->second.find(std::string(itemId));
        return it == slotIt->second.end() ? nullptr : &it->second;
    }

    /// 注册表里有、还没生成时用占位条目
    ContentEntry placeholderOf(const ContentRegistration& reg) const {
        ContentEntry entry;
        entry.slot   = reg.slot;
        entry.itemId = reg.itemId;
        entry.plugin = reg.plugin;
        entry.id     = reg.id;
        entry.order  = reg.order;
        entry.seq    = reg.seq;
        return entry;
    }

    /// 挂载点想要哪些内容（`nullopt` = 全部）
    std::optional<std::set<std::string>> onlyIdsOf(std::string_view slot) const {
        const auto it = activeBySlot.find(std::string(slot));
        if (it == activeBySlot.end() || it->second.empty()) {
            return std::set<std::string>{};
        }
        std::set<std::string> out;
        for (const Handle handle : it->second) {
            const auto scopeIt = scopes.find(handle);
            if (scopeIt == scopes.end()) {
                continue;
            }
            const auto& only = scopeIt->second.node->scope.onlyIds;
            if (only.empty()) {
                return std::nullopt;
            }
            for (const auto& id : only) {
                out.insert(id);
            }
        }
        return out;
    }

    std::vector<ContentEntry> contentsOf(std::string_view slot) const {
        std::vector<ContentEntry> list;
        const auto* map = registrationsOn(slot);
        if (map != nullptr) {
            for (const auto& [itemId, reg] : *map) {
                if (const auto* cached = cachedEntry(slot, itemId)) {
                    list.push_back(*cached);
                } else {
                    list.push_back(placeholderOf(reg));
                }
            }
        }
        std::sort(list.begin(), list.end(), [](const ContentEntry& a, const ContentEntry& b) {
            if (a.order != b.order) {
                return a.order < b.order;
            }
            return a.seq < b.seq;
        });
        const SlotInfo info = slotInfoOf(slot);
        if (info.kind == "replace") {
            if (list.size() > 1) {
                list.resize(1);
            }
            return list;
        }
        if (info.kind == "selectable") {
            const auto sel = selected.find(std::string(slot));
            if (sel == selected.end() || sel->second.empty()) {
                return {};
            }
            std::vector<ContentEntry> out;
            for (auto& entry : list) {
                if (entry.itemId == sel->second) {
                    out.push_back(entry);
                }
            }
            return out;
        }
        if (info.kind == "pageBackground") {
            const auto routeIt = routeOf.find(std::string(slot));
            const std::string route = routeIt == routeOf.end() ? std::string{} : routeIt->second;
            const ContentEntry* matched  = nullptr;
            const ContentEntry* fallback = nullptr;
            for (const auto& entry : list) {
                const auto routes = routeMap.find(entry.itemId);
                if (routes == routeMap.end() || routes->second.empty()) {
                    fallback = &entry;
                    continue;
                }
                if (std::find(routes->second.begin(), routes->second.end(), route) !=
                    routes->second.end()) {
                    matched = &entry; // 后面注册的覆盖前面的
                }
            }
            const ContentEntry* picked = matched != nullptr ? matched : fallback;
            if (picked == nullptr) {
                return {};
            }
            return {*picked};
        }
        return list;
    }

    std::vector<std::string> depsOf(std::string_view slot) const {
        std::vector<std::string> out;
        const auto* map = registrationsOn(slot);
        if (map == nullptr) {
            return out;
        }
        const auto only = onlyIdsOf(slot);
        for (const auto& [itemId, reg] : *map) {
            if (only.has_value() && !only->empty() && only->count(itemId) == 0) {
                continue;
            }
            for (const auto& dep : reg.inputs) {
                if (std::find(out.begin(), out.end(), dep) == out.end()) {
                    out.push_back(dep);
                }
            }
        }
        return out;
    }

    /// 某个位置“值变了要重画”的 id（主程序声明的 `watched` + 结果里 `follow` 的引用）
    std::vector<std::string> liveOf(std::string_view slot) const {
        std::vector<std::string> out;
        const auto               add = [&out](const std::string& id) {
            if (!id.empty() && std::find(out.begin(), out.end(), id) == out.end()) {
                out.push_back(id);
            }
        };
        const auto* map = registrationsOn(slot);
        if (map == nullptr) {
            return out;
        }
        const auto only = onlyIdsOf(slot);
        for (const auto& [itemId, reg] : *map) {
            if (only.has_value() && !only->empty() && only->count(itemId) == 0) {
                continue;
            }
            for (const auto& id : reg.watched) {
                add(id);
            }
            const auto refIt = refs.find(itemId);
            if (refIt != refs.end()) {
                for (const auto& id : refIt->second.live) {
                    add(id);
                }
            }
        }
        return out;
    }

    void notifySlot(std::string_view slot) const {
        const auto it = listeners.find(std::string(slot));
        if (it == listeners.end()) {
            return;
        }
        // 回调里可能增删监听: 先拷一份
        const auto copy = it->second;
        for (const auto& [_, fn] : copy) {
            if (fn) {
                fn();
            }
        }
    }

    const UiScope* scopeOfSlot(std::string_view slot) const {
        const auto it = activeBySlot.find(std::string(slot));
        if (it == activeBySlot.end() || it->second.empty()) {
            return nullptr;
        }
        const auto scopeIt = scopes.find(it->second.back());
        return scopeIt == scopes.end() ? nullptr : &scopeIt->second.node->scope;
    }

    /// 一条内容的作用域：这个位置上“拥有它”的句柄（最后激活、且只关心内容为空或包含它）
    ///
    /// 生成结果每条内容只有一份：多个挂载点的作用域不同时，用最晚激活且要看这份内容的
    /// 那个句柄的作用域。只看自己那几份的挂载点（`ids` 非空）不会抢走别的条目的作用域。
    const UiScope* scopeOfItem(std::string_view slot, std::string_view itemId) const {
        const auto it = activeBySlot.find(std::string(slot));
        if (it == activeBySlot.end()) {
            return nullptr;
        }
        for (auto handle = it->second.rbegin(); handle != it->second.rend(); ++handle) {
            const auto scopeIt = scopes.find(*handle);
            if (scopeIt == scopes.end() || !scopeIt->second.valid) {
                continue;
            }
            const std::vector<std::string>& onlyIds = scopeIt->second.node->scope.onlyIds;
            if (onlyIds.empty()
                || std::find(onlyIds.begin(), onlyIds.end(), itemId) != onlyIds.end()) {
                return &scopeIt->second.node->scope;
            }
        }
        return nullptr;
    }

    // ---------- 订阅 ----------

    /// 订阅计数 +1；返回 true 表示从 0 变 1（要通知取值方）
    bool addWatchRef(const std::string& id) {
        auto it = watchCounts.find(id);
        if (it != watchCounts.end() && it->second > 0) {
            ++it->second;
            return false;
        }
        watchCounts[id] = 1;
        return true;
    }

    /// 订阅计数 -1；返回 true 表示归零（要通知取值方退订）
    bool dropWatchRef(const std::string& id) {
        const auto it = watchCounts.find(id);
        if (it == watchCounts.end()) {
            return false;
        }
        if (it->second > 1) {
            --it->second;
            return false;
        }
        watchCounts.erase(it);
        return true;
    }

    void watchVariable(const std::string& id) {
        if (addWatchRef(id) && options.variables != nullptr) {
            options.variables->watch(id);
        }
    }

    void unwatchVariable(const std::string& id) {
        if (dropWatchRef(id) && options.variables != nullptr) {
            options.variables->unwatch(id);
        }
    }

    /// 先退订一批、再订阅一批（顺序与逐个调用时一致，取值方只被叫一次）
    void applyWatchDiff(
        const std::vector<std::string>& toRemove,
        const std::vector<std::string>& toAdd
    ) {
        std::vector<std::string> unwatch;
        std::vector<std::string> watch;
        for (const auto& id : toRemove) {
            if (dropWatchRef(id)) {
                unwatch.push_back(id);
            }
        }
        for (const auto& id : toAdd) {
            if (addWatchRef(id)) {
                watch.push_back(id);
            }
        }
        if (options.variables == nullptr) {
            return;
        }
        if (!unwatch.empty()) {
            options.variables->unwatchMany(unwatch);
        }
        if (!watch.empty()) {
            options.variables->watchMany(watch);
        }
    }

    /// 订阅 / 退订一条内容变化了的“只重画” id（不触发重新生成）
    bool setWatched(
        std::string_view         slot,
        std::string_view         itemId,
        std::vector<std::string> ids
    ) {
        auto slotIt = registry.find(std::string(slot));
        if (slotIt == registry.end()) {
            return false;
        }
        auto regIt = slotIt->second.find(std::string(itemId));
        if (regIt == slotIt->second.end()) {
            return false;
        }
        auto& reg = regIt->second;
        if (reg.watched == ids) {
            return true;
        }
        reg.watched = std::move(ids);
        // 值表多了一部分: 这份内容的记忆化作废，下次渲染重算
        markDirty(std::string{itemId});
        syncSlotWatches(slot);
        return true;
    }

    /// 按当前注册与结果引用重算这个位置要订阅的 id，与已订阅的求差集
    ///
    /// 要订阅的 id = 每份内容的 `inputs` + 主程序声明的 `watched` + 结果里引用到的值（`scope:` 不算）。
    /// 多处会改这张集合（注册 / 注销 / 换 watched / 新结果 / 插件卸载），全部重算一遍再求差集，
    /// 比逐处维护增量稳。只对激活中的位置生效。
    void syncSlotWatches(std::string_view slot) {
        const std::string key{slot};
        if (activeBySlot.find(key) == activeBySlot.end()) {
            return;
        }
        std::set<std::string> desired;
        const auto            add = [&desired](const std::string& id) {
            if (!id.empty() && !isScopeInput(id)) {
                desired.insert(id);
            }
        };
        if (const auto* map = registrationsOn(key)) {
            const auto only = onlyIdsOf(key);
            for (const auto& [itemId, reg] : *map) {
                if (only.has_value() && !only->empty() && only->count(itemId) == 0) {
                    continue;
                }
                for (const auto& id : reg.inputs) {
                    add(id);
                }
                for (const auto& id : reg.watched) {
                    add(id);
                }
                if (const auto refIt = refs.find(itemId); refIt != refs.end()) {
                    for (const auto& id : refIt->second.all) {
                        add(id);
                    }
                }
            }
        }
        auto&                    watched = slotWatched[key];
        std::vector<std::string> toRemove;
        for (auto it = watched.begin(); it != watched.end();) {
            if (desired.count(*it) > 0) {
                ++it;
                continue;
            }
            toRemove.push_back(*it);
            it = watched.erase(it);
        }
        std::vector<std::string> toAdd;
        for (const auto& id : desired) {
            if (std::find(watched.begin(), watched.end(), id) != watched.end()) {
                continue;
            }
            toAdd.push_back(id);
            watched.push_back(id);
        }
        if (watched.empty()) {
            slotWatched.erase(key);
        }
        applyWatchDiff(toRemove, toAdd);
    }

    void unsubscribeSlot(std::string_view slot) {
        const auto it = slotWatched.find(std::string(slot));
        if (it == slotWatched.end()) {
            return;
        }
        const auto watched = it->second;
        slotWatched.erase(it);
        std::vector<std::string> unwatch;
        for (const auto& dep : watched) {
            if (dropWatchRef(dep)) {
                unwatch.push_back(dep);
            }
        }
        if (options.variables != nullptr && !unwatch.empty()) {
            options.variables->unwatchMany(unwatch);
        }
    }

    // ---------- 请求 ----------

    bool shouldRequest(const ContentRegistration& reg) const {
        const SlotInfo info = slotInfoOf(reg.slot);
        if (info.kind == "selectable") {
            const auto sel = selected.find(reg.slot);
            return sel != selected.end() && sel->second == reg.itemId;
        }
        if (info.kind == "replace") {
            const auto list = contentsOf(reg.slot);
            return !list.empty() && list.front().itemId == reg.itemId;
        }
        if (info.kind == "item") {
            return false;
        }
        return true;
    }

    utilxx_base::Json contextOf(const ContentRegistration& reg) const {
        utilxx_base::Json context = utilxx_base::Json::object();
        // 生成上下文按“拥有这条内容的句柄”取作用域（见 [scopeOfItem]）
        const UiScope*    scope   = scopeOfItem(reg.slot, reg.itemId);
        for (const auto& dep : reg.inputs) {
            utilxx_base::Json value;
            context[dep] = readInput(dep, scope, value) ? value : utilxx_base::Json();
        }
        return context;
    }

    /// 取一个输入 id 的当前值：`scope:` 走作用域链，其余问主程序
    bool readInput(const std::string& id, const UiScope* scope, utilxx_base::Json& out) const {
        if (isScopeInput(id)) {
            ExprValue value;
            if (scope != nullptr && readScopeValue(scope, id, value)) {
                out = value.toJson();
                return true;
            }
            return false;
        }
        if (options.variables != nullptr) {
            if (auto read = options.variables->read(id, scope)) {
                out = std::move(*read);
                return true;
            }
        }
        return false;
    }

    void requestOne(const ContentRegistration& reg, bool force) {
        const utilxx_base::Json context   = contextOf(reg);
        const std::string       signature = signatureOf(context);
        auto&                   state     = inflight[reg.itemId];
        state.slot = reg.slot;
        if (state.running) {
            // 进行中: 只记下最新一份输入，等这次回来再补一次
            state.pending      = signature;
            state.hasPending   = true;
            state.pendingForce = force || state.pendingForce;
            return;
        }
        if (!force && state.hasLast && state.last == signature) {
            return;
        }
        // 最短间隔: 还没到点就只记待发，等调用方调 pump()
        if (reg.minIntervalMs > 0 && state.hasLast &&
            nowMs() - state.lastSentAt < reg.minIntervalMs) {
            state.pending      = signature;
            state.hasPending   = true;
            state.pendingForce = force || state.pendingForce;
            state.dueAt        = state.lastSentAt + reg.minIntervalMs;
            return;
        }
        send(reg, context, signature, force);
    }

    void send(
        const ContentRegistration& reg,
        const utilxx_base::Json&   context,
        const std::string&         signature,
        bool                       force
    ) {
        auto& state      = inflight[reg.itemId];
        state.slot       = reg.slot;
        state.running    = true;
        state.hasLast    = true;
        state.last       = signature;
        state.hasPending = false;
        state.pending.clear();
        state.pendingForce = false;
        state.lastSentAt   = nowMs();
        state.dueAt        = -1;
        ++requestCounts[reg.itemId];

        ContentRequest request;
        request.slot    = reg.slot;
        request.itemId  = reg.itemId;
        request.plugin  = reg.plugin;
        request.id      = reg.id;
        request.context = context;
        if (options.send) {
            options.send(request);
        } else {
            // 没有发送实现: 立刻结束这次请求，避免状态卡在"进行中"
            state.running = false;
        }
        (void)force;
    }

    void requestSlot(
        std::string_view                slot,
        const std::vector<std::string>& ids,
        std::string_view                plugin,
        bool                            onlyEffective,
        bool                            force
    ) {
        const auto* map = registrationsOn(slot);
        if (map == nullptr) {
            return;
        }
        std::set<std::string> allowed;
        if (onlyEffective) {
            for (const auto& entry : contentsOf(slot)) {
                allowed.insert(entry.itemId);
            }
        }
        std::optional<std::set<std::string>> only;
        if (!ids.empty()) {
            std::set<std::string> set;
            for (const auto& id : ids) {
                set.insert(id);
            }
            only = std::move(set);
        } else {
            only = onlyIdsOf(slot);
        }
        for (const auto& [itemId, reg] : *map) {
            if (only.has_value() && !only->empty() && only->count(itemId) == 0) {
                continue;
            }
            if (!ids.empty() && std::find(ids.begin(), ids.end(), itemId) == ids.end()) {
                continue;
            }
            if (!plugin.empty() && reg.plugin != plugin) {
                continue;
            }
            if (onlyEffective && !allowed.empty() && allowed.count(itemId) == 0) {
                continue;
            }
            if (!shouldRequest(reg)) {
                continue;
            }
            requestOne(reg, force);
        }
    }

    // ---------- 渲染 ----------

    utilxx_base::Json valuesFor(const ContentRegistration* reg, const UiScope* scope) const {
        utilxx_base::Json values = utilxx_base::Json::object();
        if (reg == nullptr) {
            return values;
        }
        // 生成时读的值和只用于重画的值都给出来：文档里的绑定可能引用任意一个
        const auto put = [&](const std::string& id) {
            if (values.contains(id)) {
                return;
            }
            utilxx_base::Json value;
            values[id] = readInput(id, scope, value) ? value : utilxx_base::Json();
        };
        for (const auto& dep : reg->inputs) {
            put(dep);
        }
        for (const auto& id : reg->watched) {
            put(id);
        }
        // 结果里引用到的值也给出来（其中 follow 的那部分在 liveOf 里已覆盖，这里补全 rest）
        if (const auto refIt = refs.find(reg->itemId); refIt != refs.end()) {
            for (const auto& id : refIt->second.all) {
                put(id);
            }
        }
        return values;
    }

    /// 渲染一条内容：记忆化按 (内容全名, 作用域键) 存
    ///
    /// `scopeKey` 是激活句柄号（每个挂载点自己的那份文档）；0 = 主程序自带作用域 /
    /// 这个位置当前作用域。
    std::shared_ptr<const Document> render(
        const ContentEntry& entry,
        const UiScope*      scope,
        const Handle        scopeKey
    ) {
        if (!entry.hasContent()) {
            return nullptr;
        }
        const ContentRegistration* reg = registrationOf(entry.slot, entry.itemId);
        const auto outerIt             = rendered.find(entry.itemId);
        const Memo* memo               = nullptr;
        if (outerIt != rendered.end()) {
            const auto memoIt = outerIt->second.find(scopeKey);
            if (memoIt != outerIt->second.end()) {
                memo = &memoIt->second;
            }
        }
        const std::uint64_t mark = dirtyMarkOf(entry.itemId);
        // 没脏、版本相同、作用域相同: 上一份文档还能用，不重读值也不重算指纹
        if (memo != nullptr && memo->mark == mark && memo->rev == entry.rev
            && sameScope(*memo, scope)) {
            return memo->document;
        }
        const utilxx_base::Json values = valuesFor(reg, scope);
        const std::string       fingerprint =
            std::to_string(entry.rev) + "|" + signatureOf(values);
        if (memo != nullptr && memo->rev == entry.rev
            && memo->fingerprint == fingerprint && sameScope(*memo, scope)) {
            // 值变了但算出来还是这一份（或者只是被标脏了）: 沿用旧文档
            rendered[entry.itemId][scopeKey].mark = mark;
            return memo->document;
        }
        std::vector<std::string>        missing;
        std::shared_ptr<const Document> document;
        try {
            if (auto renderedDoc = pipeline()->render(entry.json, values, scope, &missing)) {
                document = std::make_shared<Document>(std::move(*renderedDoc));
            }
        } catch (const std::exception& error) {
            log(std::string("内容解析失败: ") + entry.itemId + " (" + error.what() + ")");
            // 失败时把旧文档留着（标号不更新），下次渲染再试
            if (memo != nullptr) {
                return memo->document;
            }
            return nullptr;
        }
        if (!missing.empty()) {
            std::string text = "内容 " + entry.itemId + " 缺值:";
            for (const auto& id : missing) {
                text += " " + id;
            }
            log(text);
        }
        Memo next;
        next.rev         = entry.rev;
        next.fingerprint = fingerprint;
        next.mark        = mark;
        next.document    = document;
        saveScope(next, scope);
        rendered[entry.itemId][scopeKey] = std::move(next);
        return document;
    }

    /// 一个句柄取消了：它的作用域不会再来，各内容上为它算的那份文档一起删掉
    void eraseScopeMemos(const Handle scopeKey) {
        if (scopeKey == 0) {
            return;
        }
        for (auto it = rendered.begin(); it != rendered.end();) {
            it->second.erase(scopeKey);
            it = it->second.empty() ? rendered.erase(it) : std::next(it);
        }
    }


    // ---------- 变化 ----------

    void applyRegistered(ContentRegistration reg) {
        if (reg.seq == 0) {
            reg.seq = ++nextSeq;
        }
        if (!reg.routes.empty()) {
            routeMap[reg.itemId] = reg.routes;
        } else {
            routeMap.erase(reg.itemId);
        }
        auto& map             = registry[reg.slot];
        const auto previousIt = map.find(reg.itemId);
        const bool existed    = previousIt != map.end();
        map[reg.itemId]       = reg;
        if (existed) {
            // 覆盖这一条: 缓存保留旧内容，等下一次请求或推送
            rendered.erase(reg.itemId);
            dirtyMarks.erase(reg.itemId);
            auto& slotCache = cache[reg.slot];
            if (slotCache.find(reg.itemId) == slotCache.end()) {
                slotCache[reg.itemId] = placeholderOf(reg);
            } else {
                // 缓存条目保留旧内容，但排序与注册顺序立即改成新的
                slotCache[reg.itemId].order = reg.order;
                slotCache[reg.itemId].seq   = reg.seq;
            }
        }
        if (activeBySlot.find(reg.slot) != activeBySlot.end()) {
            // 重新注册可能改了 inputs / watched: 订阅重算一遍
            syncSlotWatches(reg.slot);
            const auto only = onlyIdsOf(reg.slot);
            if (!only.has_value() || only->count(reg.itemId) > 0) {
                if (shouldRequest(reg)) {
                    requestOne(reg, true);
                }
            }
        }
        notifySlot(reg.slot);
    }

    void applyResult(const ContentChange& change) {
        auto& slotCache = cache[change.slot];
        const ContentEntry* previous = nullptr;
        {
            const auto it = slotCache.find(change.itemId);
            if (it != slotCache.end()) {
                previous = &it->second;
            }
        }
        const ContentRegistration* reg = registrationOf(change.slot, change.itemId);
        if (!change.error.empty()) {
            // 失败: 保留上一次有效内容，只记原因
            ContentEntry entry = previous != nullptr ? *previous : ContentEntry{};
            if (previous == nullptr) {
                entry.slot   = change.slot;
                entry.itemId = change.itemId;
                entry.plugin = reg != nullptr ? reg->plugin : std::string{};
                entry.id     = reg != nullptr ? reg->id : std::string{};
                entry.order  = reg != nullptr ? reg->order : 0;
                entry.rev    = change.rev;
            }
            entry.lastError = change.error;
            slotCache[change.itemId] = std::move(entry);
            log("生成内容失败: " + change.itemId + " (" + change.error + ")");
            finishRequest(change.itemId, change.slot);
            notifySlot(change.slot);
            return;
        }
        if (previous != nullptr && change.rev < previous->rev) {
            // 过期结果: 丢掉
            finishRequest(change.itemId, change.slot);
            return;
        }
        ContentEntry entry;
        entry.slot     = change.slot;
        entry.itemId   = change.itemId;
        entry.plugin   = reg != nullptr ? reg->plugin : std::string{};
        entry.id       = reg != nullptr ? reg->id : std::string{};
        entry.order    = reg != nullptr ? reg->order : 0;
        entry.rev      = change.rev;
        entry.json     = change.json;
        entry.data     = change.data;
        entry.seq      = reg != nullptr ? reg->seq : 0;
        slotCache[change.itemId] = std::move(entry);
        rendered.erase(change.itemId);
        dirtyMarks.erase(change.itemId);
        // 结果里引用到的值自动进订阅: 主程序不必再把只用于重画的值写进 watched
        const BroadcastTable table = broadcastTableOfJson(change.json);
        ValueRefs            next  = collectValueRefs(change.json, table);
        const auto           refIt = refs.find(change.itemId);
        const bool allChanged = refIt == refs.end() || refIt->second.all != next.all;
        refs[change.itemId]   = std::move(next);
        if (allChanged) {
            syncSlotWatches(change.slot);
        }
        finishRequest(change.itemId, change.slot);
        notifySlot(change.slot);
    }

    /// 一次请求结束: 有待发的那份就补一次（输入没变就不补）
    void finishRequest(const std::string& itemId, const std::string& slot) {
        const auto it = inflight.find(itemId);
        if (it == inflight.end() || !it->second.running) {
            return;
        }
        it->second.running = false;
        if (!it->second.hasPending) {
            return;
        }
        const std::string pending      = it->second.pending;
        const bool        pendingForce = it->second.pendingForce;
        it->second.hasPending = false;
        it->second.pending.clear();
        it->second.pendingForce = false;
        it->second.dueAt = -1;
        if (!pendingForce && it->second.hasLast && it->second.last == pending) {
            return;
        }
        const ContentRegistration* reg = registrationOf(slot, itemId);
        if (reg == nullptr) {
            return;
        }
        // requestOne 会再按最短间隔判断：没到点就重新记待发并定到期时刻
        requestOne(*reg, pendingForce);
    }

    void dropSlotContents(const std::string& slot) {
        // 路由记录按内容全名记（不是插槽名）：先把属于这个插槽的内容的路由删掉
        if (const auto regIt = registry.find(slot); regIt != registry.end()) {
            for (const auto& [itemId, _] : regIt->second) {
                routeMap.erase(itemId);
            }
        }
        if (const auto cacheIt = cache.find(slot); cacheIt != cache.end()) {
            for (const auto& [itemId, _] : cacheIt->second) {
                routeMap.erase(itemId);
            }
        }
        registry.erase(slot);
        cache.erase(slot);
        selected.erase(slot);
        for (auto it = rendered.begin(); it != rendered.end();) {
            bool stillRegistered = false;
            for (const auto& [_, map] : registry) {
                if (map.find(it->first) != map.end()) {
                    stillRegistered = true;
                    break;
                }
            }
            it = stillRegistered ? std::next(it) : rendered.erase(it);
        }
        for (auto it = dirtyMarks.begin(); it != dirtyMarks.end();) {
            it = rendered.count(it->first) == 0 ? dirtyMarks.erase(it) : std::next(it);
        }
        notifySlot(slot);
    }

    void detachPlugin(const std::string& plugin) {
        const std::string prefix = "plugin." + plugin + ".";
        std::vector<std::string> slots;
        for (const auto& [slot, map] : registry) {
            for (const auto& [_, reg] : map) {
                if (reg.plugin == plugin) {
                    slots.push_back(slot);
                    break;
                }
            }
        }
        for (const auto& slot : slots) {
            auto& map = registry[slot];
            for (auto it = map.begin(); it != map.end();) {
                it = it->second.plugin == plugin ? map.erase(it) : std::next(it);
            }
            auto cacheIt = cache.find(slot);
            if (cacheIt != cache.end()) {
                for (auto it = cacheIt->second.begin(); it != cacheIt->second.end();) {
                    it = it->second.plugin == plugin ? cacheIt->second.erase(it) : std::next(it);
                }
                if (cacheIt->second.empty()) {
                    cache.erase(cacheIt);
                }
            }
            if (map.empty()) {
                registry.erase(slot);
            }
            notifySlot(slot);
        }
        for (auto it = rendered.begin(); it != rendered.end();) {
            it = it->first.rfind(prefix, 0) == 0 ? rendered.erase(it) : std::next(it);
        }
        for (auto it = dirtyMarks.begin(); it != dirtyMarks.end();) {
            it = it->first.rfind(prefix, 0) == 0 ? dirtyMarks.erase(it) : std::next(it);
        }
        for (auto it = inflight.begin(); it != inflight.end();) {
            it = it->first.rfind(prefix, 0) == 0 ? inflight.erase(it) : std::next(it);
        }
        for (auto it = refs.begin(); it != refs.end();) {
            it = it->first.rfind(prefix, 0) == 0 ? refs.erase(it) : std::next(it);
        }
        for (auto it = routeMap.begin(); it != routeMap.end();) {
            it = it->first.rfind(prefix, 0) == 0 ? routeMap.erase(it) : std::next(it);
        }
        // 这个插件的内容没了: 只它们需要的值不再订阅
        for (const auto& [slot, _] : activeBySlot) {
            syncSlotWatches(slot);
        }
    }

    void detachAll() {
        std::set<std::string> slots;
        for (const auto& [slot, _] : registry) {
            slots.insert(slot);
        }
        for (const auto& [slot, _] : cache) {
            slots.insert(slot);
        }
        registry.clear();
        cache.clear();
        rendered.clear();
        dirtyMarks.clear();
        inflight.clear();
        refs.clear();
        selected.clear();
        routeMap.clear();
        if (options.variables != nullptr && !watchCounts.empty()) {
            std::vector<std::string> ids;
            ids.reserve(watchCounts.size());
            for (const auto& [id, _] : watchCounts) {
                ids.push_back(id);
            }
            options.variables->unwatchMany(ids);
        }
        watchCounts.clear();
        slotWatched.clear();
        for (const auto& slot : slots) {
            notifySlot(slot);
        }
    }
};

ContentRuntime::ContentRuntime() : ContentRuntime(Options{}) {}

ContentRuntime::ContentRuntime(Options options) : impl_(std::make_unique<Impl>()) {
    impl_->options = std::move(options);
}

ContentRuntime::~ContentRuntime() = default;

void ContentRuntime::setVariableReader(ContentVariableReader* reader) {
    impl_->options.variables = reader;
}

void ContentRuntime::setPipeline(ContentPipeline* pipeline) {
    impl_->options.pipeline = pipeline;
}

const ContentRegistration* ContentRuntime::registrationOf(
    std::string_view slot,
    std::string_view itemId
) const {
    return impl_->registrationOf(slot, itemId);
}

std::vector<ContentEntry> ContentRuntime::contentsOf(std::string_view slot) const {
    return impl_->contentsOf(slot);
}

std::optional<ContentEntry> ContentRuntime::entryOf(
    std::string_view slot,
    std::string_view itemId
) const {
    if (const auto* cached = impl_->cachedEntry(slot, itemId)) {
        return *cached;
    }
    if (const auto* reg = impl_->registrationOf(slot, itemId)) {
        return impl_->placeholderOf(*reg);
    }
    return std::nullopt;
}

std::size_t ContentRuntime::cachedEntryCount() const {
    std::size_t count = 0;
    for (const auto& [_, map] : impl_->cache) {
        count += map.size();
    }
    return count;
}

const ValueRefs* ContentRuntime::refsOf(std::string_view itemId) const {
    const auto it = impl_->refs.find(std::string(itemId));
    return it == impl_->refs.end() ? nullptr : &it->second;
}

std::uint32_t ContentRuntime::requestCount(std::string_view itemId) const {
    const auto it = impl_->requestCounts.find(std::string(itemId));
    return it == impl_->requestCounts.end() ? 0 : it->second;
}

std::size_t ContentRuntime::watchCount(std::string_view id) const {
    const auto it = impl_->watchCounts.find(std::string(id));
    return it == impl_->watchCounts.end() ? 0 : it->second;
}

bool ContentRuntime::isActive(std::string_view slot) const {
    const auto it = impl_->activeBySlot.find(std::string(slot));
    return it != impl_->activeBySlot.end() && !it->second.empty();
}

std::size_t ContentRuntime::activeCount(std::string_view slot) const {
    const auto it = impl_->activeBySlot.find(std::string(slot));
    return it == impl_->activeBySlot.end() ? 0 : it->second.size();
}

ContentRuntime::Handle ContentRuntime::activate(const ActivateRequest& request) {
    auto node = std::make_shared<ScopeNode>();
    node->scope.slot = request.slot;
    node->scope.args = request.args;
    node->scope.values = request.values;
    node->scope.depth  = 1;
    node->scope.onlyIds = request.ids;

    bool valid = true;
    if (request.parent != 0) {
        const auto parentIt = impl_->scopes.find(request.parent);
        if (parentIt == impl_->scopes.end()) {
            impl_->log("激活嵌套位置时父句柄不存在: " + request.slot);
            valid = false;
        } else {
            const Impl::Active& parent = parentIt->second;
            node->parent         = parent.node;
            node->scope.parent   = &parent.node->scope;
            node->scope.depth    = parent.node->scope.depth + 1;
            node->scope.ancestors = parent.node->scope.ancestors;
            node->scope.ancestors.push_back(parent.node->scope.slot);

            const SlotInfo info = impl_->slotInfoOf(request.slot);
            if (!parent.valid || node->scope.depth > impl_->options.maxNesting) {
                valid = false;
                impl_->log(
                    "嵌套位置超过深度上限 " + std::to_string(impl_->options.maxNesting) +
                    ", 画 fallback: " + request.slot
                );
            } else if (std::find(
                           node->scope.ancestors.begin(),
                           node->scope.ancestors.end(),
                           request.slot
                       ) != node->scope.ancestors.end()) {
                valid = false;
                impl_->log("嵌套位置出现循环, 画 fallback: " + request.slot);
            } else if (!info.nestable) {
                valid = false;
                impl_->log("位置 " + request.slot + " 是 " + info.kind + ", 不能嵌在界面里");
            }
        }
    } else if (impl_->registrationsOn(request.slot) == nullptr &&
               !impl_->options.slotOf) {
        impl_->log("激活了未声明的插槽 " + request.slot + " (按 insert 处理)");
    }

    const Handle handle = impl_->nextHandle++;
    Impl::Active active;
    active.handle = handle;
    active.node   = node;
    active.valid  = valid;
    impl_->scopes.emplace(handle, std::move(active));
    if (!valid) {
        return handle;
    }
    impl_->activeBySlot[request.slot].push_back(handle);

    // 每次激活都订阅并请求一次: 同一个位置可能先后开着两个只看自己那份的挂载点
    impl_->syncSlotWatches(request.slot);
    impl_->requestSlot(request.slot, node->scope.onlyIds, {}, false, true);
    return handle;
}

void ContentRuntime::deactivate(Handle handle) {
    const auto it = impl_->scopes.find(handle);
    if (it == impl_->scopes.end()) {
        return;
    }
    const std::string slot = it->second.node->scope.slot;
    impl_->scopes.erase(it);
    // 这个句柄的作用域不会再用: 各内容上为它算的文档一起删掉（句柄号不复用）
    impl_->eraseScopeMemos(handle);
    auto listIt = impl_->activeBySlot.find(slot);
    if (listIt != impl_->activeBySlot.end()) {
        auto& list = listIt->second;
        list.erase(std::remove(list.begin(), list.end(), handle), list.end());
        if (list.empty()) {
            impl_->activeBySlot.erase(listIt);
            impl_->unsubscribeSlot(slot);
            // 取消激活保留缓存
        }
    }
}

bool ContentRuntime::scopeValid(Handle handle) const {
    const auto it = impl_->scopes.find(handle);
    return it != impl_->scopes.end() && it->second.valid;
}

const UiScope* ContentRuntime::scopeOf(Handle handle) const {
    const auto it = impl_->scopes.find(handle);
    if (it == impl_->scopes.end() || !it->second.valid) {
        return nullptr;
    }
    return &it->second.node->scope;
}

bool ContentRuntime::updateScope(Handle handle,
                                 const utilxx_base::Json& args,
                                 const utilxx_base::Json& values) {
    const auto it = impl_->scopes.find(handle);
    if (it == impl_->scopes.end() || !it->second.valid) {
        return false;
    }
    UiScope& scope = it->second.node->scope;
    if (scope.args == args && scope.values == values) {
        return true;
    }
    scope.args   = args;
    scope.values = values;
    const std::string slot = scope.slot;
    // 这个句柄只看的那几份（空 = 这个位置全部）——只有它们的生成输入可能变
    const std::vector<std::string> onlyIds = scope.onlyIds;
    // 记忆化比的是作用域（args / values），值换了下次渲染会重新求值；
    // 生成要读作用域值的内容，这里有新的输入就再请求一次（输入没变时不会重复请求）
    impl_->notifySlot(slot);
    impl_->requestSlot(slot, onlyIds, {}, false, false);
    return true;
}

std::vector<ContentRegistration> ContentRuntime::registrationsOf(std::string_view slot) const {
    return impl_->registrationsOf(slot);
}

void ContentRuntime::notifyVariableChanged(std::string_view id) {
    const std::string key(id);
    std::vector<std::string> toNotify;
    std::vector<std::string> toRequest;
    for (const auto& [slot, _] : impl_->activeBySlot) {
        const auto inputs = impl_->depsOf(slot);
        const auto live   = impl_->liveOf(slot);
        const bool isInput =
            std::find(inputs.begin(), inputs.end(), key) != inputs.end();
        const bool isLive =
            std::find(live.begin(), live.end(), key) != live.end();
        // 只要文档里引用到（live）就通知重画；只有生成要读（input）才重新请求
        if (isInput || isLive) {
            toNotify.push_back(slot);
        }
        if (isInput) {
            toRequest.push_back(slot);
        }
    }
    // 引用到它的内容都标脏: 下次渲染重新读值（含 follow: false 与每帧节点这类只取值不触发重画的引用）
    for (const auto& [slot, map] : impl_->registry) {
        (void)slot;
        for (const auto& [itemId, reg] : map) {
            if (impl_->referencesId(itemId, reg, key)) {
                impl_->markDirty(itemId);
            }
        }
    }
    for (const auto& slot : toNotify) {
        impl_->notifySlot(slot);
    }
    for (const auto& slot : toRequest) {
        impl_->requestSlot(slot, {}, {}, false, false);
    }
}

void ContentRuntime::requestUpdate(
    std::string_view                slot,
    const std::vector<std::string>& ids,
    std::string_view                plugin
) {
    impl_->requestSlot(slot, ids, plugin, true, true);
}

bool ContentRuntime::setWatchedInputs(
    std::string_view         slot,
    std::string_view         itemId,
    std::vector<std::string> ids
) {
    return impl_->setWatched(slot, itemId, std::move(ids));
}

void ContentRuntime::pump() {
    const std::int64_t now = impl_->nowMs();
    std::vector<std::string> due;
    for (const auto& [itemId, state] : impl_->inflight) {
        if (!state.running && state.dueAt >= 0 && now >= state.dueAt) {
            due.push_back(itemId);
        }
    }
    for (const auto& itemId : due) {
        const auto it = impl_->inflight.find(itemId);
        if (it == impl_->inflight.end()) {
            continue;
        }
        auto& state = it->second;
        state.dueAt = -1;
        if (!state.hasPending) {
            continue;
        }
        const ContentRegistration* reg = impl_->registrationOf(state.slot, itemId);
        if (reg == nullptr) {
            state.hasPending = false;
            continue;
        }
        impl_->requestOne(*reg, state.pendingForce);
    }
}

std::int64_t ContentRuntime::nextDueInMs() const {
    const std::int64_t now  = impl_->nowMs();
    std::int64_t       best = -1;
    for (const auto& [_, state] : impl_->inflight) {
        if (state.running || state.dueAt < 0) {
            continue;
        }
        const std::int64_t left = state.dueAt - now;
        if (best < 0 || left < best) {
            best = left;
        }
    }
    return best;
}

void ContentRuntime::setSelected(std::string_view slot, std::string_view itemId) {
    std::string key(slot);
    const auto  it = impl_->selected.find(key);
    const std::string next(itemId);
    if (it != impl_->selected.end() && it->second == next) {
        return;
    }
    impl_->selected[key] = next;
    // 选中项变了: 这条内容的绑定结果跟着换，记忆化要清掉
    for (auto memo = impl_->rendered.begin(); memo != impl_->rendered.end();) {
        const auto* reg = impl_->registrationOf(key, memo->first);
        if (reg != nullptr) {
            memo = impl_->rendered.erase(memo);
        } else {
            memo = std::next(memo);
        }
    }
    impl_->notifySlot(key);
    if (isActive(key)) {
        impl_->requestSlot(key, {}, {}, true, false);
    }
}

void ContentRuntime::setRoute(std::string_view slot, std::string_view route) {
    std::string key(slot);
    const auto  it = impl_->routeOf.find(key);
    const std::string next(route);
    if (it != impl_->routeOf.end() && it->second == next) {
        return;
    }
    impl_->routeOf[key] = next;
    impl_->notifySlot(key);
}

void ContentRuntime::applyChange(const ContentChange& change) {
    switch (change.kind) {
        case ContentChange::Kind::Registered:
            impl_->applyRegistered(change.registration);
            break;
        case ContentChange::Kind::Unregistered: {
            auto mapIt = impl_->registry.find(change.slot);
            if (mapIt != impl_->registry.end()) {
                mapIt->second.erase(change.itemId);
                if (mapIt->second.empty()) {
                    impl_->registry.erase(mapIt);
                }
            }
            auto cacheIt = impl_->cache.find(change.slot);
            if (cacheIt != impl_->cache.end()) {
                cacheIt->second.erase(change.itemId);
            }
            impl_->rendered.erase(change.itemId);
            impl_->dirtyMarks.erase(change.itemId);
            impl_->inflight.erase(change.itemId);
            // 这一份不再生成了: 它引用的值不再订阅，它的路由记录也一起删掉
            impl_->refs.erase(change.itemId);
            impl_->routeMap.erase(change.itemId);
            impl_->syncSlotWatches(change.slot);
            impl_->notifySlot(change.slot);
            break;
        }
        case ContentChange::Kind::Result:
            impl_->applyResult(change);
            break;
        case ContentChange::Kind::PluginDetached:
            impl_->detachPlugin(change.plugin);
            break;
        case ContentChange::Kind::AllDetached:
            impl_->detachAll();
            break;
    }
}

std::shared_ptr<const Document> ContentRuntime::render(const ContentEntry& entry, Handle handle) {
    // 句柄号当作用域键: 每个挂载点一份文档（取消激活时它的记忆化一起删掉）
    return impl_->render(entry, scopeOf(handle), handle);
}

std::shared_ptr<const Document> ContentRuntime::render(
    const ContentEntry& entry,
    const UiScope*      scope,
    const Handle        scopeKey
) {
    return impl_->render(entry, scope, scopeKey);
}

const ContentEntry* ContentRuntime::cachedEntryOf(
    std::string_view slot,
    std::string_view itemId
) const {
    return impl_->cachedEntry(slot, itemId);
}

utilxx_base::Json ContentRuntime::valuesOf(const ContentEntry& entry, Handle scope) {
    return impl_->valuesFor(impl_->registrationOf(entry.slot, entry.itemId), scopeOf(scope));
}

std::uint64_t ContentRuntime::addSlotListener(
    std::string_view             slot,
    std::function<void()>        listener
) {
    const std::uint64_t id = impl_->nextListener++;
    impl_->listeners[std::string(slot)].emplace_back(id, std::move(listener));
    return id;
}

void ContentRuntime::removeSlotListener(std::string_view slot, std::uint64_t listener) {
    auto it = impl_->listeners.find(std::string(slot));
    if (it == impl_->listeners.end()) {
        return;
    }
    auto& list = it->second;
    list.erase(
        std::remove_if(
            list.begin(),
            list.end(),
            [listener](const auto& item) { return item.first == listener; }
        ),
        list.end()
    );
}

void ContentRuntime::dispose() {
    impl_->detachAll();
    impl_->scopes.clear();
    impl_->activeBySlot.clear();
    impl_->listeners.clear();
    impl_->requestCounts.clear();
}

} // namespace ui
} // namespace pluginxx
