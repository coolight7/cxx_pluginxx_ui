#include "pluginxx/ui/host/content_host.h"

#include "pluginxx/ui/scope.h"
#include "pluginxx/ui/value.h"

#include <algorithm>
#include <utility>

namespace pluginxx {
namespace ui {

namespace {

using utilxx_base::Json;

/// 安全解析（失败给空 JSON）
Json parseSafe(std::string_view text) {
    if (text.empty()) {
        return Json{};
    }
    try {
        return Json::parse(text);
    } catch (...) {
        return Json{};
    }
}

} // namespace

/* ==================== BroadcastContentVariables ==================== */

BroadcastContentVariables::BroadcastContentVariables(
    std::shared_ptr<pluginxx::BroadcastRegistry> registry
) :
    registry_(std::move(registry)) {}

std::optional<Json> BroadcastContentVariables::read(
    std::string_view id,
    const UiScope*   scope
) const {
    if (id.empty()) {
        return std::nullopt;
    }
    if (isScopeId(id)) {
        ExprValue value;
        if (readScopeValue(scope, id, value)) {
            return value.toJson();
        }
        return std::nullopt;
    }
    if (!registry_) {
        return std::nullopt;
    }
    std::string payload;
    if (!registry_->read(id, &payload)) {
        // 没声明 / 事件类（cache: none）/ 流已结束：绑定读到 null
        return std::nullopt;
    }
    try {
        return Json::parse(payload);
    } catch (...) {
        return std::nullopt;
    }
}

void BroadcastContentVariables::watch(std::string_view id) {
    if (id.empty() || !watched_.emplace(id).second) {
        return;
    }
    if (onWatchedChanged) {
        onWatchedChanged();
    }
}

void BroadcastContentVariables::unwatch(std::string_view id) {
    if (watched_.erase(std::string{id}) == 0) {
        return;
    }
    if (onWatchedChanged) {
        onWatchedChanged();
    }
}

void BroadcastContentVariables::watchMany(const std::vector<std::string>& ids) {
    bool changed = false;
    for (const auto& id : ids) {
        if (!id.empty() && watched_.emplace(id).second) {
            changed = true;
        }
    }
    if (changed && onWatchedChanged) {
        onWatchedChanged();
    }
}

void BroadcastContentVariables::unwatchMany(const std::vector<std::string>& ids) {
    bool changed = false;
    for (const auto& id : ids) {
        if (watched_.erase(std::string{id}) > 0) {
            changed = true;
        }
    }
    if (changed && onWatchedChanged) {
        onWatchedChanged();
    }
}

/* ==================== ContentHost ==================== */

ContentHost::ContentHost(Options options) :
    options_(std::move(options)) {
    pipeline_ = std::make_unique<DefaultContentPipeline>(
        nullptr,
        [this](std::string_view message) {
            if (options_.log) {
                options_.log(message);
            }
        }
    );

    ContentRuntime::Options runtimeOptions;
    runtimeOptions.slotOf     = options_.slotOf;
    runtimeOptions.variables  = options_.variables;
    runtimeOptions.pipeline   = options_.pipeline != nullptr
                                    ? options_.pipeline
                                    : static_cast<ContentPipeline*>(pipeline_.get());
    runtimeOptions.log        = options_.log;
    runtimeOptions.now        = options_.now;
    runtimeOptions.maxNesting = options_.maxNesting;
    runtimeOptions.send       = [this](const ContentRequest& request) {
        if (!options_.generate) {
            // 没有生成实现：立刻结束这次请求，避免状态卡在“进行中”
            completeGeneration(request.itemId, {}, std::string{kUiGeneratorUnavailable});
            return;
        }
        // 完成回调里回来的是本次请求的内容全名，由这里接回 completeGeneration
        const std::string itemId = request.itemId;
        CompleteFn        complete
            = [this, itemId](std::string_view jsonText, std::string_view error) {
                  completeGeneration(itemId, jsonText, error);
              };
        options_.generate(request, std::move(complete));
    };
    runtime_ = std::make_unique<ContentRuntime>(std::move(runtimeOptions));
}

ContentHost::~ContentHost() = default;

bool ContentHost::runsInRuntime(const pluginxx::host::UiContent& content) const {
    if (options_.runsInRuntime) {
        return options_.runsInRuntime(content);
    }
    return content.spec.generate != nullptr;
}

std::optional<UiScope> ContentHost::renderScopeOf(
    const pluginxx::host::UiContent& content,
    const Handle                     handle
) const {
    if (!options_.renderScopeOf) {
        return std::nullopt;
    }
    return options_.renderScopeOf(content, handle);
}

std::map<std::string, ContentHost::RenderedCache, std::less<>>& ContentHost::renderedLayer(
    const Handle handle
) {
    return rendered_[handle];
}

void ContentHost::forgetRendered(std::string_view fullId) {
    const std::string key{fullId};
    for (auto layer = rendered_.begin(); layer != rendered_.end();) {
        layer->second.erase(key);
        layer = layer->second.empty() ? rendered_.erase(layer) : std::next(layer);
    }
}

ContentRegistration ContentHost::runtimeRegistrationOf(const pluginxx::host::UiContent& content) {
    ContentRegistration reg;
    reg.slot          = content.slot;
    reg.itemId        = content.fullId;
    reg.plugin        = content.pluginId;
    reg.id            = content.id;
    reg.title         = content.title;
    reg.subtitle      = content.depict;
    reg.inputs        = content.inputs();
    reg.order         = content.order;
    reg.minIntervalMs = content.minIntervalMs;
    reg.seq           = static_cast<std::int64_t>(content.seq);
    if (!content.routesJson.empty()) {
        const Json routes = parseSafe(content.routesJson);
        if (routes.is_array()) {
            for (const auto& route : routes) {
                if (route.is_string()) {
                    reg.routes.push_back(route.get<std::string>());
                }
            }
        }
    }
    return reg;
}

std::int64_t ContentHost::registerContent(pluginxx::host::UiContent content) {
    if (options_.registry == nullptr) {
        return 0;
    }
    auto&             registry = *options_.registry;
    const std::string fullId   = content.fullId;
    auto              existing = registry.contents().find(fullId);
    if (existing != registry.contents().end()) {
        // 覆盖注册：生成函数与依赖按这次的来，注册顺序与上一次结果沿用
        pluginxx::host::inheritContentResult(content, existing->second);
        existing->second = std::move(content);
    } else {
        content.seq = registry.nextContentSeq();
        registry.contents().emplace(fullId, std::move(content));
    }
    const auto* stored = registry.findContent(fullId);
    if (stored == nullptr) {
        return 0;
    }
    if (runsInRuntime(*stored)) {
        runtime_->applyChange(ContentChange::registered(runtimeRegistrationOf(*stored)));
        schedulePump();
    }
    return static_cast<std::int64_t>(stored->seq);
}

bool ContentHost::unregisterContent(std::string_view fullId) {
    if (options_.registry == nullptr) {
        return false;
    }
    auto&       registry = *options_.registry;
    const auto* content  = registry.findContent(fullId);
    if (content == nullptr) {
        return false;
    }
    const std::string slot      = content->slot;
    const bool        inRuntime = runsInRuntime(*content);
    const std::string key{fullId};
    registry.contents().erase(key);
    forgetRendered(key);
    if (inRuntime) {
        runtime_->applyChange(ContentChange::unregistered(slot, key));
        schedulePump();
    }
    return true;
}

bool ContentHost::pushContent(std::string_view fullId, std::string_view jsonText) {
    if (options_.registry == nullptr) {
        return false;
    }
    auto& registry = *options_.registry;
    Json  docJson;
    Json  dataJson;
    if (!registry.storeContentResult(fullId, jsonText, {}, &docJson, &dataJson)) {
        return false;
    }
    auto* stored = registry.findContent(fullId);
    if (stored != nullptr && runsInRuntime(*stored)) {
        runtime_->applyChange(ContentChange::result(
            stored->slot,
            std::string{fullId},
            static_cast<std::uint64_t>(stored->rev),
            std::move(docJson),
            std::move(dataJson)
        ));
        schedulePump();
    }
    return true;
}

bool ContentHost::completeGeneration(
    std::string_view fullId,
    std::string_view jsonText,
    std::string_view error
) {
    if (options_.registry == nullptr) {
        return false;
    }
    auto&       registry = *options_.registry;
    const auto* content  = registry.findContent(fullId);
    if (content == nullptr) {
        // 内容已撤销：运行时那边的注册也一起撤了，不需要再收尾
        return false;
    }
    const std::string slot = content->slot;
    const std::string key{fullId};
    if (error == kUiGeneratorUnavailable) {
        // 插件停用中 / 内容刚撤销：只结束这次请求，不动注册表
        runtime_->applyChange(ContentChange::failure(slot, key, std::string{error}));
        schedulePump();
        return false;
    }
    std::string message{error};
    if (message.empty() && jsonText.empty()) {
        message = "the generate function answered nothing";
    }
    if (!message.empty()) {
        // 失败保留上一份内容，只记原因
        registry.storeContentResult(fullId, {}, message);
        runtime_->applyChange(ContentChange::failure(slot, key, message));
        schedulePump();
        return false;
    }
    if (!runsInRuntime(*content)) {
        return registry.storeContentResult(fullId, jsonText, {});
    }
    Json docJson;
    Json dataJson;
    if (!registry.storeContentResult(fullId, jsonText, {}, &docJson, &dataJson)) {
        return false;
    }
    if (auto* stored = registry.findContent(fullId)) {
        runtime_->applyChange(ContentChange::result(
            slot,
            key,
            static_cast<std::uint64_t>(stored->rev),
            std::move(docJson),
            std::move(dataJson)
        ));
    }
    schedulePump();
    return true;
}

void ContentHost::detachPlugin(std::string_view plugin) {
    runtime_->applyChange(ContentChange::pluginDetached(std::string{plugin}));
    // 插件的内容已经没了：它们的求值缓存一并清掉
    if (options_.registry != nullptr) {
        for (auto layer = rendered_.begin(); layer != rendered_.end();) {
            for (auto it = layer->second.begin(); it != layer->second.end();) {
                it = options_.registry->findContent(it->first) == nullptr
                         ? layer->second.erase(it)
                         : std::next(it);
            }
            layer = layer->second.empty() ? rendered_.erase(layer) : std::next(layer);
        }
    }
    schedulePump();
}

/* ==================== 激活面 ==================== */

ContentHost::Handle ContentHost::activate(
    std::string_view                slot,
    const std::vector<std::string>& ids,
    Json                            args,
    Json                            values,
    Handle                          parent
) {
    ContentRuntime::ActivateRequest request;
    request.slot   = std::string{slot};
    request.parent = parent;
    request.args   = std::move(args);
    request.values = std::move(values);
    request.ids    = ids;
    const Handle handle = runtime_->activate(request);
    if (runtime_->scopeValid(handle)) {
        activeBySlot_[std::string{slot}].push_back(handle);
    }
    schedulePump();
    return handle;
}

void ContentHost::deactivate(Handle handle) {
    runtime_->deactivate(handle);
    // 这个句柄不会再求值：它的文档缓存一并删掉（句柄号不复用）
    rendered_.erase(handle);
    for (auto it = activeBySlot_.begin(); it != activeBySlot_.end();) {
        auto& list = it->second;
        list.erase(std::remove(list.begin(), list.end(), handle), list.end());
        it = list.empty() ? activeBySlot_.erase(it) : std::next(it);
    }
}

bool ContentHost::updateScope(Handle handle, const Json& args, const Json& values) {
    if (!runtime_->updateScope(handle, args, values)) {
        return false;
    }
    schedulePump();
    return true;
}

bool ContentHost::scopeValid(Handle handle) const {
    return runtime_->scopeValid(handle);
}

const UiScope* ContentHost::scopeOf(Handle handle) const {
    return runtime_->scopeOf(handle);
}

const UiScope* ContentHost::activeScope(std::string_view slot) const {
    const auto it = activeBySlot_.find(std::string{slot});
    if (it == activeBySlot_.end() || it->second.empty()) {
        return nullptr;
    }
    return runtime_->scopeOf(it->second.back());
}

void ContentHost::setSelected(std::string_view slot, std::string_view itemId) {
    runtime_->setSelected(slot, itemId);
    schedulePump();
}

void ContentHost::setRoute(std::string_view slot, std::string_view route) {
    runtime_->setRoute(slot, route);
}

void ContentHost::requestUpdate(
    std::string_view                slot,
    const std::vector<std::string>& ids,
    std::string_view                plugin
) {
    runtime_->requestUpdate(slot, ids, plugin);
    schedulePump();
}

bool ContentHost::isActive(std::string_view slot) const {
    return runtime_->isActive(slot);
}

std::size_t ContentHost::activeCount(std::string_view slot) const {
    return runtime_->activeCount(slot);
}

std::uint64_t ContentHost::addSlotListener(std::string_view slot, std::function<void()> listener) {
    return runtime_->addSlotListener(slot, std::move(listener));
}

void ContentHost::removeSlotListener(std::string_view slot, std::uint64_t listener) {
    runtime_->removeSlotListener(slot, listener);
}

/* ==================== 读面 ==================== */

std::vector<ContentRegistration> ContentHost::registrations(std::string_view slot) const {
    return runtime_->registrationsOf(slot);
}

std::vector<ContentEntry> ContentHost::contents(std::string_view slot) const {
    return runtime_->contentsOf(slot);
}

RenderedContent ContentHost::rendered(std::string_view fullId) {
    return rendered(fullId, 0);
}

RenderedContent ContentHost::rendered(std::string_view fullId, const Handle handle) {
    RenderedContent out;
    if (options_.registry == nullptr) {
        return out;
    }
    auto&             registry = *options_.registry;
    const std::string key{fullId};
    const auto*       content = registry.findContent(fullId);
    if (content == nullptr) {
        forgetRendered(key);
        return out;
    }
    out.rev        = static_cast<std::uint64_t>(content->rev);
    out.hasResult  = content->hasResult;
    out.hasContent = !content->lastJson.empty();
    out.json       = content->lastJson;
    out.data       = content->lastData;
    if (const auto* entry = runtime_->cachedEntryOf(content->slot, fullId)) {
        out.hasError = entry->hasError();
        out.error    = entry->lastError;
    }

    // 求值（只有走运行时的内容才有文档）：作用域按这次要看的挂载点句柄取
    std::shared_ptr<const Document> document;
    const std::uint64_t             callsBefore = pipeline_->calls();
    if (out.hasContent && runsInRuntime(*content)) {
        const auto* entry = runtime_->cachedEntryOf(content->slot, fullId);
        if (entry != nullptr) {
            if (options_.renderScopeOf) {
                const std::optional<UiScope> scope = renderScopeOf(*content, handle);
                document = runtime_->render(*entry, scope ? &*scope : nullptr, handle);
            } else if (handle != 0) {
                document = runtime_->render(*entry, handle);
            } else {
                document = runtime_->render(*entry, activeScope(content->slot));
            }
        }
    }

    auto&      layer  = renderedLayer(handle);
    const auto cached = layer.find(key);
    if (document != nullptr) {
        out.document = document;
        if (cached != layer.end() && cached->second.document == document) {
            // 同一份文档：沿用上次的求值文本、动画标记与文档版本
            out.documentVersion = cached->second.documentVersion;
            out.hasAnimation    = cached->second.hasAnimation;
            out.json            = cached->second.json;
        } else {
            out.documentVersion = ++documentSerial_;
            out.hasAnimation    = runsAnimation(*document);
            if (pipeline_->calls() != callsBefore && !pipeline_->resolvedText().empty()) {
                out.json = pipeline_->resolvedText();
            }
        }
        RenderedCache next;
        next.document        = document;
        next.documentVersion = out.documentVersion;
        next.json            = out.json;
        next.hasAnimation    = out.hasAnimation;
        layer[key]           = std::move(next);
    } else if (cached != layer.end()) {
        layer.erase(cached);
    }
    if (layer.empty()) {
        rendered_.erase(handle);
    }
    return out;
}

const ValueRefs* ContentHost::refsOf(std::string_view itemId) const {
    return runtime_->refsOf(itemId);
}

std::uint32_t ContentHost::requestCount(std::string_view itemId) const {
    return runtime_->requestCount(itemId);
}

std::size_t ContentHost::watchCount(std::string_view id) const {
    return runtime_->watchCount(id);
}

/* ==================== 值与定时 ==================== */

void ContentHost::notifyVariableChanged(std::string_view id) {
    runtime_->notifyVariableChanged(id);
    schedulePump();
}

void ContentHost::pump() {
    runtime_->pump();
    schedulePump();
}

std::int64_t ContentHost::nextDueInMs() const {
    return runtime_->nextDueInMs();
}

void ContentHost::schedulePump() {
    if (!options_.schedulePump) {
        return;
    }
    const std::int64_t due = runtime_->nextDueInMs();
    if (due < 0) {
        return;
    }
    options_.schedulePump(due);
}

} // namespace ui
} // namespace pluginxx
