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

DefaultContentPipeline::DefaultContentPipeline(const ValueReader* reader) : reader_(reader) {}

std::optional<Document> DefaultContentPipeline::render(
    const utilxx_base::Json&  json,
    const utilxx_base::Json&  values,
    const UiScope*            scope,
    std::vector<std::string>* missing
) {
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

    ValueReport report;
    const utilxx_base::Json bound = applyValues(json, context, {}, &report);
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

std::size_t bytesOf(const utilxx_base::Json& json) {
    if (json.is_null()) {
        return 0;
    }
    return json.dump().size();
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

    /// 渲染记忆化
    struct Memo {
        std::string              fingerprint;
        std::optional<Document>  document;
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
    std::map<std::string, std::string>                          selected;
    std::map<std::string, std::string>                          routeOf;
    std::map<std::string, std::vector<std::string>>             routeMap;

    std::map<std::string, std::vector<std::pair<std::uint64_t, std::function<void()>>>> listeners;
    std::uint64_t nextListener = 1;

    std::map<std::string, Memo> rendered;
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

    /// 某个位置只用于重画的订阅 id（不进请求的 `context`）
    std::vector<std::string> watchedOf(std::string_view slot) const {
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
            for (const auto& id : reg.watched) {
                if (std::find(out.begin(), out.end(), id) == out.end()) {
                    out.push_back(id);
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

    // ---------- 订阅 ----------

    void watchVariable(const std::string& id) {
        auto it = watchCounts.find(id);
        if (it != watchCounts.end() && it->second > 0) {
            ++it->second;
            return;
        }
        watchCounts[id] = 1;
        if (options.variables != nullptr) {
            options.variables->watch(id);
        }
    }

    void unwatchVariable(const std::string& id) {
        const auto it = watchCounts.find(id);
        if (it == watchCounts.end()) {
            return;
        }
        if (it->second > 1) {
            --it->second;
            return;
        }
        watchCounts.erase(it);
        if (options.variables != nullptr) {
            options.variables->unwatch(id);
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
        const bool active = activeBySlot.find(std::string(slot)) != activeBySlot.end();
        const auto only   = onlyIdsOf(slot);
        const bool wanted = !only.has_value() || only->empty() || only->count(reg.itemId) > 0;
        if (active && wanted) {
            auto& watched = slotWatched[std::string(slot)];
            for (const auto& id : reg.watched) {
                // 还在新集合里、或生成时仍要读（inputs）的 id 继续留着
                if (isScopeInput(id) ||
                    std::find(ids.begin(), ids.end(), id) != ids.end() ||
                    std::find(reg.inputs.begin(), reg.inputs.end(), id) != reg.inputs.end()) {
                    continue;
                }
                unwatchVariable(id);
                const auto it = std::find(watched.begin(), watched.end(), id);
                if (it != watched.end()) {
                    watched.erase(it);
                }
            }
            for (const auto& id : ids) {
                if (isScopeInput(id) ||
                    std::find(reg.watched.begin(), reg.watched.end(), id) != reg.watched.end()) {
                    continue;
                }
                if (std::find(watched.begin(), watched.end(), id) != watched.end()) {
                    continue;
                }
                watchVariable(id);
                watched.push_back(id);
            }
        }
        reg.watched = std::move(ids);
        return true;
    }

    void subscribeSlot(std::string_view slot, const std::set<std::string>& ids) {
        const auto* map = registrationsOn(slot);
        if (map == nullptr) {
            return;
        }
        const auto only = ids.empty() ? onlyIdsOf(slot) : std::optional<std::set<std::string>>(ids);
        auto& watched = slotWatched[std::string(slot)];
        const auto addWatch = [&](const std::string& id) {
            // 作用域值在激活时就有了，不需要订阅；同一 id 只记一次
            if (isScopeInput(id)) {
                return;
            }
            if (std::find(watched.begin(), watched.end(), id) != watched.end()) {
                return;
            }
            watchVariable(id);
            watched.push_back(id);
        };
        for (const auto& [itemId, reg] : *map) {
            if (only.has_value() && !only->empty() && only->count(itemId) == 0) {
                continue;
            }
            for (const auto& dep : reg.inputs) {
                addWatch(dep);
            }
            for (const auto& id : reg.watched) {
                addWatch(id);
            }
        }
    }

    void unsubscribeSlot(std::string_view slot) {
        const auto it = slotWatched.find(std::string(slot));
        if (it == slotWatched.end()) {
            return;
        }
        const auto watched = it->second;
        slotWatched.erase(it);
        for (const auto& dep : watched) {
            unwatchVariable(dep);
        }
    }

    /// 注销一条内容后，把只有它需要的订阅退掉（同一位置的其他内容还要用的保留）
    void releaseUnusedWatches(std::string_view slot) {
        const auto it = slotWatched.find(std::string(slot));
        if (it == slotWatched.end()) {
            return;
        }
        const auto* map  = registrationsOn(slot);
        auto&       list = it->second;
        for (auto idIt = list.begin(); idIt != list.end();) {
            const std::string id      = *idIt;
            bool              stillUsed = false;
            if (map != nullptr) {
                for (const auto& [_, reg] : *map) {
                    if (std::find(reg.inputs.begin(), reg.inputs.end(), id) != reg.inputs.end() ||
                        std::find(reg.watched.begin(), reg.watched.end(), id) != reg.watched.end()) {
                        stillUsed = true;
                        break;
                    }
                }
            }
            if (stillUsed) {
                ++idIt;
                continue;
            }
            unwatchVariable(id);
            idIt = list.erase(idIt);
        }
        if (list.empty()) {
            slotWatched.erase(it);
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
        const UiScope*    scope   = scopeOfSlot(reg.slot);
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
        return values;
    }

    std::optional<Document> render(const ContentEntry& entry, const UiScope* scope) {
        if (!entry.hasContent()) {
            return std::nullopt;
        }
        const ContentRegistration* reg = registrationOf(entry.slot, entry.itemId);
        const utilxx_base::Json    values = valuesFor(reg, scope);
        const std::string          fingerprint =
            std::to_string(entry.rev) + "|" + signatureOf(values);
        const auto memoIt = rendered.find(entry.itemId);
        if (memoIt != rendered.end() && memoIt->second.fingerprint == fingerprint) {
            return memoIt->second.document;
        }
        std::vector<std::string> missing;
        std::optional<Document>  document;
        try {
            document = pipeline()->render(entry.json, values, scope, &missing);
        } catch (const std::exception& error) {
            log(std::string("内容解析失败: ") + entry.itemId + " (" + error.what() + ")");
            if (memoIt != rendered.end()) {
                return memoIt->second.document;
            }
            return std::nullopt;
        }
        if (!missing.empty()) {
            std::string text = "内容 " + entry.itemId + " 缺值:";
            for (const auto& id : missing) {
                text += " " + id;
            }
            log(text);
        }
        rendered[entry.itemId] = Memo{fingerprint, document};
        return document;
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
        // 重新注册时 watched 可能变了: 先退掉不再需要的订阅（输入仍保留的跳过）
        if (existed && activeBySlot.find(reg.slot) != activeBySlot.end()) {
            const auto& previous = previousIt->second;
            auto&       watched  = slotWatched[reg.slot];
            for (const auto& id : previous.watched) {
                if (isScopeInput(id) ||
                    std::find(reg.watched.begin(), reg.watched.end(), id) != reg.watched.end() ||
                    std::find(previous.inputs.begin(), previous.inputs.end(), id) !=
                        previous.inputs.end() ||
                    std::find(reg.inputs.begin(), reg.inputs.end(), id) != reg.inputs.end()) {
                    continue;
                }
                unwatchVariable(id);
                const auto it = std::find(watched.begin(), watched.end(), id);
                if (it != watched.end()) {
                    watched.erase(it);
                }
            }
        }
        map[reg.itemId]      = reg;
        if (existed) {
            // 覆盖这一条: 缓存保留旧内容，等下一次请求或推送
            rendered.erase(reg.itemId);
            auto& slotCache = cache[reg.slot];
            if (slotCache.find(reg.itemId) == slotCache.end()) {
                slotCache[reg.itemId] = placeholderOf(reg);
            } else {
                slotCache[reg.itemId].order = reg.order;
            }
        }
        if (activeBySlot.find(reg.slot) != activeBySlot.end()) {
            const auto only = onlyIdsOf(reg.slot);
            if (!only.has_value() || only->count(reg.itemId) > 0) {
                subscribeSlot(reg.slot, {reg.itemId});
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
        entry.bytes    = bytesOf(change.json);
        entry.seq      = reg != nullptr ? reg->seq : 0;
        slotCache[change.itemId] = std::move(entry);
        rendered.erase(change.itemId);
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
        registry.erase(slot);
        cache.erase(slot);
        routeMap.erase(slot);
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
        for (auto it = inflight.begin(); it != inflight.end();) {
            it = it->first.rfind(prefix, 0) == 0 ? inflight.erase(it) : std::next(it);
        }
        for (auto it = watchCounts.begin(); it != watchCounts.end();) {
            it = it->first.rfind(prefix, 0) == 0 ? watchCounts.erase(it) : std::next(it);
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
        inflight.clear();
        selected.clear();
        routeMap.clear();
        if (options.variables != nullptr) {
            for (const auto& [id, _] : watchCounts) {
                options.variables->unwatch(id);
            }
        }
        watchCounts.clear();
        slotWatched.clear();
        for (const auto& slot : slots) {
            notifySlot(slot);
        }
    }
};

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
    const std::set<std::string> onlyIds(node->scope.onlyIds.begin(), node->scope.onlyIds.end());
    impl_->subscribeSlot(request.slot, onlyIds);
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

void ContentRuntime::notifyVariableChanged(std::string_view id) {
    const std::string key(id);
    std::vector<std::string> toNotify;
    std::vector<std::string> toRequest;
    for (const auto& [slot, _] : impl_->activeBySlot) {
        const auto inputs  = impl_->depsOf(slot);
        const auto watched = impl_->watchedOf(slot);
        const bool isInput =
            std::find(inputs.begin(), inputs.end(), key) != inputs.end();
        const bool isWatched =
            std::find(watched.begin(), watched.end(), key) != watched.end();
        if (isInput || isWatched) {
            toNotify.push_back(slot);
        }
        if (isInput) {
            toRequest.push_back(slot);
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
            impl_->inflight.erase(change.itemId);
            // 这一份不再生成了: 只它需要的值不再订阅
            impl_->releaseUnusedWatches(change.slot);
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

std::optional<Document> ContentRuntime::render(const ContentEntry& entry, Handle scope) {
    return impl_->render(entry, scopeOf(scope));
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
