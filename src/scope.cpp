#include "pluginxx/ui/scope.h"

#include <string>
#include <utility>

namespace pluginxx {
namespace ui {

namespace {

/// 沿链向上找的上限（作用域最多这么多层；超过按取不到处理，避免环导致死循环）
constexpr int kMaxScopeDepth = 64;

/// 去掉 `scope:` 前缀
constexpr std::string_view kScopePrefix = "scope:";

} // namespace

bool isScopeId(const std::string_view id) {
    return id.size() > kScopePrefix.size() && id.substr(0, kScopePrefix.size()) == kScopePrefix;
}

std::string scopeValueId(const std::string_view ns, const std::string_view name) {
    std::string id{"scope:"};
    id.append(ns);
    id.push_back('.');
    id.append(name);
    return id;
}

ScopeBuilder::ScopeBuilder(const std::string_view ns) : ns_(ns) {}

ScopeBuilder& ScopeBuilder::slot(const std::string_view text) {
    scope_.slot.assign(text);
    return *this;
}

ScopeBuilder& ScopeBuilder::args(utilxx_base::Json value) {
    scope_.args = std::move(value);
    return *this;
}

ScopeBuilder& ScopeBuilder::data(utilxx_base::Json value) {
    scope_.data = std::move(value);
    return *this;
}

ScopeBuilder& ScopeBuilder::value(const std::string_view name, utilxx_base::Json value) {
    if (!scope_.values.is_object()) {
        scope_.values = utilxx_base::Json::object();
    }
    scope_.values[scopeValueId(ns_, name)] = std::move(value);
    return *this;
}

bool readScopeValue(const UiScope* scope, const std::string_view id, ExprValue& out) {
    if (scope == nullptr || !isScopeId(id)) {
        return false;
    }
    const std::string_view body = id.substr(kScopePrefix.size());
    // 1. 本层的参数对象（外层传给这份界面的上下文）
    if (body.size() > kScopeSlotArgsIdSuffix.size()
        && body.substr(body.size() - kScopeSlotArgsIdSuffix.size()) == kScopeSlotArgsIdSuffix) {
        out = ExprValue::fromJson(scope->args);
        return true;
    }
    // 2. 本层的常量数据（插件给的）
    if (body.size() > kScopeDataIdSuffix.size()
        && body.substr(body.size() - kScopeDataIdSuffix.size()) == kScopeDataIdSuffix) {
        out = ExprValue::fromJson(scope->data);
        return true;
    }
    // 3. 其余 id 从当前层向上找 `values`（这一层的顺序不能变）
    int guard = 0;
    for (const UiScope* cursor = scope; cursor != nullptr && guard < kMaxScopeDepth;
         cursor = cursor->parent, ++guard) {
        if (!cursor->values.is_object()) {
            continue;
        }
        const auto it = cursor->values.find(id);
        if (it != cursor->values.end()) {
            out = ExprValue::fromJson(*it);
            return true;
        }
    }
    return false;
}

} // namespace ui
} // namespace pluginxx
