#include "pluginxx/ui/resolve.h"

#include <cmath>
#include <string_view>

namespace pluginxx {
namespace ui {

namespace {

std::string textOfValue(const ExprValue& value) {
    switch (value.kind()) {
        case ExprValue::Kind::String:
            return value.asString();
        case ExprValue::Kind::Number: {
            const double number = value.asNumber();
            if (number == std::floor(number) && std::fabs(number) < 1e15) {
                char buffer[32];
                std::snprintf(buffer, sizeof(buffer), "%.0f", number);
                return buffer;
            }
            char buffer[32];
            std::snprintf(buffer, sizeof(buffer), "%.6g", number);
            return buffer;
        }
        case ExprValue::Kind::Bool:
            return value.asBool() ? "true" : "false";
        default:
            return {};
    }
}

bool boolOf(const ExprValue& value) {
    if (value.kind() == ExprValue::Kind::Bool) {
        return value.asBool();
    }
    return value.truthy();
}

/// 数字属性：写在表里，认不出的返回 false
bool applyNumber(Item& item, const std::string_view attr, const double number) {
    if (attr == "maxLines") {
        item.maxLines = static_cast<int>(number);
        return true;
    }
    if (attr == "flex") {
        item.flex = static_cast<int>(number);
        return true;
    }
    if (attr == "intervalMs") {
        item.intervalMs = static_cast<int>(number);
        return true;
    }
    if (attr == "value") {
        item.value = number;
        return true;
    }
    if (attr == "total") {
        item.total = number;
        return true;
    }
    if (attr == "opacity") {
        item.opacity = number;
        return true;
    }
    if (attr == "aspect") {
        item.aspect = number;
        return true;
    }
    if (attr == "radius") {
        item.radius = number;
        return true;
    }
    return false;
}

/// 布尔属性
bool applyBool(Item& item, const std::string_view attr, const bool value) {
    if (attr == "visible") {
        item.visible = value;
        return true;
    }
    if (attr == "loading") {
        item.loading = value;
        return true;
    }
    if (attr == "expanded") {
        item.expanded = value;
        return true;
    }
    if (attr == "active") {
        item.active = value;
        return true;
    }
    if (attr == "bold") {
        item.bold = value;
        return true;
    }
    if (attr == "dim") {
        item.dim = value;
        return true;
    }
    if (attr == "mono") {
        item.mono = value;
        return true;
    }
    if (attr == "wrap") {
        item.wrap = value;
        return true;
    }
    if (attr == "disabled") {
        item.disabled = value;
        return true;
    }
    if (attr == "highlight") {
        item.highlight = value;
        return true;
    }
    if (attr == "header") {
        item.header = value;
        return true;
    }
    if (attr == "showValue") {
        item.showValue = value;
        return true;
    }
    if (attr == "showLast") {
        item.showLast = value;
        return true;
    }
    if (attr == "connector") {
        item.connector = value;
        return true;
    }
    return false;
}

/// 文本 / 枚举 / 颜色属性（都存成字符串）
bool applyText(Item& item, const std::string_view attr, std::string text) {
    if (attr == "text") {
        item.text = TextValue::of(text);
        return true;
    }
    if (attr == "title") {
        item.title = TextValue::of(text);
        return true;
    }
    if (attr == "label") {
        item.label = TextValue::of(text);
        return true;
    }
    if (attr == "alt") {
        item.alt = TextValue::of(text);
        return true;
    }
    if (attr == "help") {
        item.help = TextValue::of(text);
        return true;
    }
    if (attr == "color") {
        item.color = std::move(text);
        return true;
    }
    if (attr == "variant") {
        item.variant = std::move(text);
        return true;
    }
    if (attr == "align") {
        item.align = std::move(text);
        return true;
    }
    if (attr == "vertical") {
        item.vertical = std::move(text);
        return true;
    }
    if (attr == "glyph") {
        item.glyph = std::move(text);
        return true;
    }
    if (attr == "icon") {
        item.icon = std::move(text);
        return true;
    }
    if (attr == "unit") {
        item.unit = std::move(text);
        return true;
    }
    if (attr == "textType" || attr == "type") {
        item.textType = std::move(text);
        return true;
    }
    return false;
}

/// 从 fallback 的 JSON 值取一个属性（不执行表达式时用）
bool applyJsonAttr(Item& item, const std::string_view attr, const utilxx_base::Json& value) {
    if (value.is_boolean()) {
        return applyBool(item, attr, value.get<bool>());
    }
    if (value.is_number()) {
        if (applyNumber(item, attr, value.get<double>())) {
            return true;
        }
        return applyText(item, attr, textOfValue(ExprValue::ofNumber(value.get<double>())));
    }
    if (value.is_string()) {
        return applyText(item, attr, value.get<std::string>());
    }
    return false;
}

} // namespace

const ExprValue& BindEnv::find(const std::string_view name) const {
    static const ExprValue kNull{};
    for (const auto& entry : vars) {
        if (entry.first == name) {
            return entry.second;
        }
    }
    return kNull;
}

const ExprValue& BindEnv::topic(const std::string_view name) const {
    static const ExprValue kNull{};
    for (const auto& entry : topics) {
        if (entry.first == name) {
            return entry.second;
        }
    }
    return kNull;
}

bool truthyOf(const ExprValue& value) {
    return boolOf(value);
}

bool applyItemAttr(Item& item, const std::string_view attr, const ExprValue& value) {
    if (value.kind() == ExprValue::Kind::Null) {
        // 求值给 null：当成"没有值"，保持字段原样（不把文本清空）
        return true;
    }
    if (value.kind() == ExprValue::Kind::Bool) {
        return applyBool(item, attr, value.asBool());
    }
    if (value.kind() == ExprValue::Kind::Number) {
        if (applyNumber(item, attr, value.asNumber())) {
            return true;
        }
        return applyText(item, attr, textOfValue(value));
    }
    if (value.kind() == ExprValue::Kind::String) {
        return applyText(item, attr, value.asString());
    }
    // 数组 / 对象不写进标量属性
    return false;
}

Item resolveItem(const Item& item, const BindEnv& env, ResolveReport* report) {
    Item out = item;
    for (const auto& bind : out.binds) {
        if (!bind.fallbackJson.empty()) {
            // 先铺 fallback：表达式求值失败或客户端不支持绑定时就是它
            try {
                const auto fallback = utilxx_base::Json::parse(bind.fallbackJson);
                applyJsonAttr(out, bind.attr, fallback);
            } catch (...) {
                if (report != nullptr) {
                    report->warn("绑定 " + bind.attr + " 的 fallback 不是合法 JSON");
                }
            }
        }
        if (!env.enabled) {
            continue;
        }
        std::string error;
        const Expr  expr = Expr::parse(bind.expr, error);
        if (!expr.valid()) {
            if (report != nullptr) {
                report->warn("绑定 " + bind.attr + " 的表达式有误：" + error);
            }
            continue;
        }
        BindEnv scoped;
        scoped.vars = env.vars;
        if (!bind.src.empty()) {
            // 内联来源：表达式里叫 payload
            scoped.vars.emplace_back("payload", env.topic(bind.src));
        }
        const ExprValue value = expr.eval(scoped.vars);
        if (!applyItemAttr(out, bind.attr, value) && report != nullptr) {
            report->warn("绑定属性 `" + bind.attr + "` 不能在客户端求值，已忽略");
        }
    }
    out.binds.clear();
    for (const auto& child : item.children) {
        out.children.push_back(resolveItem(child, env, report));
    }
    return out;
}

std::vector<Item> resolveItems(
    const std::vector<Item>& items,
    const BindEnv&           env,
    ResolveReport*           report
) {
    std::vector<Item> out;
    out.reserve(items.size());
    for (const auto& item : items) {
        out.push_back(resolveItem(item, env, report));
    }
    return out;
}

Document resolveDocument(const Document& doc, const BindEnv& env, ResolveReport* report) {
    Document out = doc;
    out.blocks   = resolveItems(doc.blocks, env, report);
    out.vars.clear();
    return out;
}

} // namespace ui
} // namespace pluginxx
