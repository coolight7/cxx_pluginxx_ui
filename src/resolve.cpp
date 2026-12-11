#include "pluginxx/ui/resolve.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <set>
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

// ===== 非块结构的属性写入（列表项 / 表格 / 键值对 / 菜单 / 树节点） =====
//
// 这些结构的字段少、类型固定，各自写一份小函数；属性名就是结构体字段名。
// 求值给 null 时保持字段原样（与块的规则一致）。

bool applyListItemAttr(ListItem& item, const std::string_view attr, const ExprValue& value) {
    if (value.kind() == ExprValue::Kind::Null) {
        return true;
    }
    if (attr == "title") {
        item.title = TextValue::of(textOfValue(value));
        return true;
    }
    if (attr == "subtitle") {
        item.subtitle = TextValue::of(textOfValue(value));
        return true;
    }
    if (attr == "trailing") {
        item.trailing = TextValue::of(textOfValue(value));
        return true;
    }
    if (attr == "color") {
        item.color = textOfValue(value);
        return true;
    }
    if (attr == "selected") {
        item.selected = boolOf(value);
        return true;
    }
    return false;
}

bool applyTableColumnAttr(TableColumn& column, const std::string_view attr, const ExprValue& value) {
    if (value.kind() == ExprValue::Kind::Null) {
        return true;
    }
    if (attr == "title") {
        column.title = TextValue::of(textOfValue(value));
        return true;
    }
    if (attr == "color") {
        column.color = textOfValue(value);
        return true;
    }
    if (attr == "width") {
        if (value.kind() == ExprValue::Kind::Number) {
            column.width = SizeValue::of(value.asNumber());
            return true;
        }
        const std::string text = textOfValue(value);
        if (text == "auto") {
            column.width = SizeValue::autoValue();
            return true;
        }
        return false;
    }
    return false;
}

bool applyTableCellAttr(TableCell& cell, const std::string_view attr, const ExprValue& value) {
    if (value.kind() == ExprValue::Kind::Null) {
        return true;
    }
    if (attr == "text") {
        cell.text = TextValue::of(textOfValue(value));
        return true;
    }
    if (attr == "color") {
        cell.color = textOfValue(value);
        return true;
    }
    return false;
}

bool applyKeyValueAttr(KeyValuePair& pair, const std::string_view attr, const ExprValue& value) {
    if (value.kind() == ExprValue::Kind::Null) {
        return true;
    }
    // 写法跟 JSON 字段名（`k` / `v` / `kColor` / `vColor`）；
    // `key` / `value` 一并接受，读代码时更清楚说的是哪一头。
    if (attr == "k" || attr == "key") {
        pair.key = TextValue::of(textOfValue(value));
        return true;
    }
    if (attr == "v" || attr == "value") {
        pair.value = TextValue::of(textOfValue(value));
        return true;
    }
    if (attr == "kColor") {
        pair.kColor = textOfValue(value);
        return true;
    }
    if (attr == "vColor") {
        pair.vColor = textOfValue(value);
        return true;
    }
    return false;
}

bool applyMenuItemAttr(MenuItem& menuItem, const std::string_view attr, const ExprValue& value) {
    if (value.kind() == ExprValue::Kind::Null) {
        return true;
    }
    if (attr == "title") {
        menuItem.title = TextValue::of(textOfValue(value));
        return true;
    }
    if (attr == "icon") {
        menuItem.icon = textOfValue(value);
        return true;
    }
    return false;
}

bool applyTreeNodeAttr(TreeNode& node, const std::string_view attr, const ExprValue& value) {
    if (value.kind() == ExprValue::Kind::Null) {
        return true;
    }
    if (attr == "label") {
        node.label = TextValue::of(textOfValue(value));
        return true;
    }
    if (attr == "color") {
        node.color = textOfValue(value);
        return true;
    }
    return false;
}

/// 一条绑定的求值：先铺 fallback，再按当前值写回；`apply` 决定写到哪个结构
///
/// `apply` 返回 false 表示属性名认不出（记提示，不影响其它属性）。
template <typename Apply>
void resolveBind(const AttrBind& bind, const BindEnv& env, ResolveReport* report, Apply&& apply) {
    if (!bind.fallbackJson.empty()) {
        // 先铺 fallback：表达式求值失败或客户端不支持绑定时就是它
        try {
            const auto      fallback = utilxx_base::Json::parse(bind.fallbackJson);
            const ExprValue value    = ExprValue::fromJson(fallback);
            if (!apply(value)) {
                if (report != nullptr) {
                    report->warn("绑定属性 `" + bind.attr + "` 的 fallback 写不进去，已忽略");
                }
            }
        } catch (...) {
            if (report != nullptr) {
                report->warn("绑定 " + bind.attr + " 的 fallback 不是合法 JSON");
            }
        }
    }
    if (!env.enabled) {
        return;
    }
    std::string error;
    const Expr  expr = Expr::parse(bind.expr, error);
    if (!expr.valid()) {
        if (report != nullptr) {
            report->warn("绑定 " + bind.attr + " 的表达式有误：" + error);
        }
        return;
    }
    BindEnv scoped;
    scoped.vars = env.vars;
    if (!bind.src.empty()) {
        // 内联来源（旧写法）：表达式里叫 payload
        scoped.vars.emplace_back("payload", env.topic(bind.src));
    }
    const ExprValue value = expr.eval(scoped.vars);
    if (!apply(value) && report != nullptr) {
        report->warn("绑定属性 `" + bind.attr + "` 不能在客户端求值，已忽略");
    }
}

/// 一组块以外的结构上的绑定（不递归；递归在 resolveItem 里做）
template <typename Apply>
void resolveStructBinds(
    std::vector<AttrBind>& binds,
    const BindEnv&         env,
    ResolveReport*         report,
    Apply&&                apply
) {
    for (const AttrBind& bind : binds) {
        resolveBind(bind, env, report, [&](const ExprValue& value) {
            return apply(bind.attr, value);
        });
    }
    binds.clear();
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
    resolveStructBinds(
        out.binds,
        env,
        report,
        [&out](const std::string_view attr, const ExprValue& value) {
            return applyItemAttr(out, attr, value);
        }
    );

    // 子块：覆盖式赋值。out 已经带着原文的 children，必须先清空，否则求值后子块会多一份。
    out.children.clear();
    out.children.reserve(item.children.size());
    for (const auto& child : item.children) {
        out.children.push_back(resolveItem(child, env, report));
    }

    // 列表项：值位置的绑定 + 自定义内容里的块
    for (ListItem& listItem : out.items) {
        resolveStructBinds(
            listItem.binds,
            env,
            report,
            [&listItem](const std::string_view attr, const ExprValue& value) {
                return applyListItemAttr(listItem, attr, value);
            }
        );
        listItem.custom = resolveItems(listItem.custom, env, report);
    }
    for (MenuItem& menuItem : out.menu) {
        resolveStructBinds(
            menuItem.binds,
            env,
            report,
            [&menuItem](const std::string_view attr, const ExprValue& value) {
                return applyMenuItemAttr(menuItem, attr, value);
            }
        );
    }
    for (MenuItem& menuItem : out.itemMenu) {
        resolveStructBinds(
            menuItem.binds,
            env,
            report,
            [&menuItem](const std::string_view attr, const ExprValue& value) {
                return applyMenuItemAttr(menuItem, attr, value);
            }
        );
    }

    // 表格：列与单元格
    for (TableColumn& column : out.columns) {
        resolveStructBinds(
            column.binds,
            env,
            report,
            [&column](const std::string_view attr, const ExprValue& value) {
                return applyTableColumnAttr(column, attr, value);
            }
        );
    }
    for (auto& row : out.rows) {
        for (TableCell& cell : row) {
            resolveStructBinds(
                cell.binds,
                env,
                report,
                [&cell](const std::string_view attr, const ExprValue& value) {
                    return applyTableCellAttr(cell, attr, value);
                }
            );
        }
    }
    for (KeyValuePair& pair : out.pairs) {
        resolveStructBinds(
            pair.binds,
            env,
            report,
            [&pair](const std::string_view attr, const ExprValue& value) {
                return applyKeyValueAttr(pair, attr, value);
            }
        );
    }
    // 树节点递归（子节点同样可以写绑定）
    std::function<void(std::vector<TreeNode>&)> resolveNodes = [&](std::vector<TreeNode>& nodes) {
        for (TreeNode& node : nodes) {
            resolveStructBinds(
                node.binds,
                env,
                report,
                [&node](const std::string_view attr, const ExprValue& value) {
                    return applyTreeNodeAttr(node, attr, value);
                }
            );
            resolveNodes(node.children);
        }
    };
    resolveNodes(out.nodes);

    // 其它容器：列表头尾 / 工具条 / 插槽回退块 / 客户端专属块的块字段
    out.headerBlocks = resolveItems(item.headerBlocks, env, report);
    out.footerBlocks = resolveItems(item.footerBlocks, env, report);
    out.toolbar      = resolveItems(item.toolbar, env, report);
    out.slotFallback = resolveItems(item.slotFallback, env, report);
    for (auto& [key, field] : out.client) {
        (void)key;
        if (field.type == ClientFieldType::Blocks) {
            field.blocks = resolveItems(field.blocks, env, report);
        }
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
    // 绑定已经求值完，广播表对使用方没有意义了（与旧版清空 vars 同一约定）
    out.broadcasts.clear();
    return out;
}

// ===== 依赖收集 =====

BroadcastTable mergeBroadcasts(const BroadcastTable& inherited, const BroadcastTable& own) {
    BroadcastTable out = inherited;
    for (const auto& [name, id] : own) {
        if (name.empty() || id.empty() || name == "local") {
            continue;
        }
        out[name] = id;
    }
    // `local` 是保留名：即使由调用方的继承表带进来也不能当广播用
    out.erase("local");
    return out;
}

namespace {

/// 遍历一份界面里的全部绑定，按合并后的广播表算 all / live
class TopicWalker {
public:
    TopicWalker(const BroadcastTable& table, BindTopics& out) : table_(table), out_(out) {}

    void walk(const std::vector<Item>& items) {
        for (const Item& item : items) {
            walkItem(item);
        }
    }

private:
    void addBind(const AttrBind& bind) {
        // 旧写法：内联来源直接就是广播 id
        if (!bind.src.empty()) {
            addAll(bind.src);
            if (bind.follow) {
                addLive(bind.src);
            }
        }
        std::string      error;
        const Expr       expr = Expr::parse(bind.expr, error);
        if (!expr.valid()) {
            return; // 语法错的绑定不影响求值，也不产生依赖
        }
        for (const std::string& name : expr.rootNames()) {
            if (name == "local") {
                continue;
            }
            const auto it = table_.find(name);
            if (it == table_.end()) {
                continue;
            }
            addAll(it->second);
            if (bind.follow) {
                addLive(it->second);
            }
        }
    }

    void walkBinds(const std::vector<AttrBind>& binds) {
        for (const AttrBind& bind : binds) {
            addBind(bind);
        }
    }

    void walkNodes(const std::vector<TreeNode>& nodes) {
        for (const TreeNode& node : nodes) {
            walkBinds(node.binds);
            walkNodes(node.children);
        }
    }

    void walkItem(const Item& item) {
        walkBinds(item.binds);
        for (const ListItem& listItem : item.items) {
            walkBinds(listItem.binds);
            walk(listItem.custom);
        }
        for (const MenuItem& menuItem : item.menu) {
            walkBinds(menuItem.binds);
        }
        for (const MenuItem& menuItem : item.itemMenu) {
            walkBinds(menuItem.binds);
        }
        for (const TableColumn& column : item.columns) {
            walkBinds(column.binds);
        }
        for (const auto& row : item.rows) {
            for (const TableCell& cell : row) {
                walkBinds(cell.binds);
            }
        }
        for (const KeyValuePair& pair : item.pairs) {
            walkBinds(pair.binds);
        }
        walkNodes(item.nodes);
        walk(item.children);
        walk(item.headerBlocks);
        walk(item.footerBlocks);
        walk(item.toolbar);
        walk(item.slotFallback);
        for (const auto& [key, field] : item.client) {
            (void)key;
            if (field.type == ClientFieldType::Blocks) {
                walk(field.blocks);
            }
        }
    }

    void addAll(std::string id) {
        if (!id.empty()) {
            all_.push_back(std::move(id));
        }
    }

    void addLive(std::string id) {
        if (!id.empty()) {
            live_.push_back(std::move(id));
        }
    }

public:
    /// 表里的每一项都算进 all：就算没有绑定引用它，生成 / 求值也可能读它
    void seedTable() {
        for (const auto& [name, id] : table_) {
            (void)name;
            addAll(id);
        }
    }

    /// 收尾：字典序去重后写进结果
    void finish() {
        auto sortUnique = [](std::vector<std::string>& values) {
            std::sort(values.begin(), values.end());
            values.erase(std::unique(values.begin(), values.end()), values.end());
        };
        sortUnique(all_);
        sortUnique(live_);
        out_.all  = std::move(all_);
        out_.live = std::move(live_);
    }

private:
    const BroadcastTable&    table_;
    BindTopics&              out_;
    std::vector<std::string> all_;
    std::vector<std::string> live_;
};

} // namespace

BindTopics collectBindTopics(const Document& doc, const BroadcastTable& inherited) {
    const BroadcastTable table = mergeBroadcasts(inherited, doc.broadcasts);
    BindTopics           out;
    TopicWalker          walker(table, out);
    walker.seedTable();
    walker.walk(doc.blocks);
    walker.finish();
    return out;
}

BindTopics collectBindTopics(const std::vector<Item>& blocks, const BroadcastTable& broadcasts) {
    const BroadcastTable table = mergeBroadcasts({}, broadcasts);
    BindTopics           out;
    TopicWalker          walker(table, out);
    walker.seedTable();
    walker.walk(blocks);
    walker.finish();
    return out;
}

} // namespace ui
} // namespace pluginxx
