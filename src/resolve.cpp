#include "pluginxx/ui/resolve.h"

#include "pluginxx/ui/gen/model.g.h"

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

/// 数字属性：按字段表的类型写回（这个 kind 没有这个字段返回 false）
bool applyNumber(Item& item, const std::string_view attr, const double number) {
    // 整数字段：行数 / 拉伸比例 / 刷新间隔
    if (attr == "maxLines" || attr == "flex" || attr == "intervalMs") {
        if (int* value = fieldInt(item, attr)) {
            *value = static_cast<int>(number);
            return true;
        }
        return false;
    }
    // 数值字段：进度值 / 分母 / 不透明度 / 比例 / 圆角
    if (attr == "value" || attr == "total" || attr == "opacity" || attr == "aspect" ||
        attr == "radius") {
        if (double* value = fieldFloat(item, attr)) {
            *value = number;
            return true;
        }
    }
    return false;
}

/// 布尔属性
bool applyBool(Item& item, const std::string_view attr, const bool value) {
    if (attr == "visible") {
        item.visible = value;
        return true;
    }
    if (attr == "loading" || attr == "expanded" || attr == "active" || attr == "bold" ||
        attr == "dim" || attr == "mono" || attr == "wrap" || attr == "disabled" ||
        attr == "highlight" || attr == "header" || attr == "showValue" ||
        attr == "showLast" || attr == "connector") {
        if (bool* field = fieldBool(item, attr)) {
            *field = value;
            return true;
        }
    }
    return false;
}

/// 文本 / 枚举 / 颜色属性（文本字段写 TextValue，其余写字符串）
bool applyText(Item& item, const std::string_view attr, std::string text) {
    if (attr == "text" || attr == "title" || attr == "label" || attr == "alt" ||
        attr == "help") {
        if (TextValue* value = fieldText(item, attr)) {
            *value = TextValue::of(text);
            return true;
        }
        return false;
    }
    if (attr == "icon") {
        if (std::string* value = fieldString(item, "icon")) {
            *value = std::move(text);
            return true;
        }
        // Icon 的图标名在模型里叫 name（JSON 字段名）
        if (IconItem* icon = as<IconItem>(item)) {
            icon->name = std::move(text);
            return true;
        }
        return false;
    }
    if (attr == "textType" || attr == "type") {
        if (std::string* value = fieldString(item, "type")) {
            *value = std::move(text);
            return true;
        }
        return false;
    }
    if (attr == "color" || attr == "variant" || attr == "align" || attr == "vertical" ||
        attr == "glyph" || attr == "unit") {
        if (std::string* value = fieldString(item, attr)) {
            *value = std::move(text);
            return true;
        }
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

ItemPtr resolveItem(const Item& item, const BindEnv& env, ResolveReport* report) {
    // 副本：先克隆一份（子类一起克隆），再在副本上求值写回
    ItemPtr out = item.clone();
    resolveStructBinds(
        out->binds,
        env,
        report,
        [&out](const std::string_view attr, const ExprValue& value) {
            return applyItemAttr(*out, attr, value);
        }
    );

    // 子块：覆盖式赋值。out 已经带着原文的 children，必须先清空，否则求值后子块会多一份。
    out->children.clear();
    out->children.reserve(item.children.size());
    for (const ItemPtr& child : item.children) {
        out->children.push_back(resolveItem(*child, env, report));
    }

    const auto resolveMenu = [&](std::vector<MenuItem>* menuItems) {
        if (menuItems == nullptr) {
            return;
        }
        for (MenuItem& menuItem : *menuItems) {
            resolveStructBinds(
                menuItem.binds,
                env,
                report,
                [&menuItem](const std::string_view attr, const ExprValue& value) {
                    return applyMenuItemAttr(menuItem, attr, value);
                }
            );
        }
    };

    // 列表项：值位置的绑定 + 自定义内容里的块
    if (std::vector<ListItem>* listItems = itemListItems(*out)) {
        for (ListItem& listItem : *listItems) {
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
    }
    resolveMenu(itemMenu(*out));
    resolveMenu(itemItemMenu(*out));

    // 表格：列与单元格
    if (std::vector<TableColumn>* columns = itemColumns(*out)) {
        for (TableColumn& column : *columns) {
            resolveStructBinds(
                column.binds,
                env,
                report,
                [&column](const std::string_view attr, const ExprValue& value) {
                    return applyTableColumnAttr(column, attr, value);
                }
            );
        }
    }
    if (std::vector<std::vector<TableCell>>* rows = itemRows(*out)) {
        for (auto& row : *rows) {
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
    }
    if (std::vector<KeyValuePair>* pairs = itemPairs(*out)) {
        for (KeyValuePair& pair : *pairs) {
            resolveStructBinds(
                pair.binds,
                env,
                report,
                [&pair](const std::string_view attr, const ExprValue& value) {
                    return applyKeyValueAttr(pair, attr, value);
                }
            );
        }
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
    if (std::vector<TreeNode>* nodes = itemNodes(*out)) {
        resolveNodes(*nodes);
    }

    // 其它容器：列表头尾 / 工具条 / 插槽回退块 / 客户端专属块的块字段与列表项
    const auto resolveBlocks = [&](std::vector<ItemPtr>* blocks) {
        if (blocks != nullptr) {
            *blocks = resolveItems(*blocks, env, report);
        }
    };
    resolveBlocks(itemHeader(*out));
    resolveBlocks(itemFooter(*out));
    resolveBlocks(itemToolbar(*out));
    resolveBlocks(itemSlotFallback(*out));
    if (std::map<std::string, ClientField, std::less<>>* fields = itemClientFields(*out)) {
        for (auto& entry : *fields) {
            ClientField& field = entry.second;
            if (field.type == ClientFieldType::Blocks) {
                field.blocks = resolveItems(field.blocks, env, report);
            } else if (field.type == ClientFieldType::ListItems) {
                for (ListItem& listItem : field.listItems) {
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
            }
        }
    }
    return out;
}

std::vector<ItemPtr> resolveItems(
    const std::vector<ItemPtr>& items,
    const BindEnv&              env,
    ResolveReport*              report
) {
    std::vector<ItemPtr> out;
    out.reserve(items.size());
    for (const ItemPtr& item : items) {
        out.push_back(resolveItem(*item, env, report));
    }
    return out;
}

Document resolveDocument(const Document& doc, const BindEnv& env, ResolveReport* report) {
    Document out;
    out.title    = doc.title;
    out.subtitle = doc.subtitle;
    out.blocks   = resolveItems(doc.blocks, env, report);
    // 绑定已经求值完，广播表对使用方没有意义了（与旧版清空 vars 同一约定）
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

    void walk(const std::vector<ItemPtr>& items) {
        for (const ItemPtr& item : items) {
            walkItem(*item);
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

    void walkMenu(const std::vector<MenuItem>* menuItems) {
        if (menuItems == nullptr) {
            return;
        }
        for (const MenuItem& menuItem : *menuItems) {
            walkBinds(menuItem.binds);
        }
    }

    void walkListItem(const ListItem& listItem) {
        walkBinds(listItem.binds);
        walk(listItem.custom);
    }

    void walkItem(const Item& item) {
        walkBinds(item.binds);
        if (const std::vector<ListItem>* listItems = itemListItems(item)) {
            for (const ListItem& listItem : *listItems) {
                walkListItem(listItem);
            }
        }
        walkMenu(itemMenu(item));
        walkMenu(itemItemMenu(item));
        if (const std::vector<TableColumn>* columns = itemColumns(item)) {
            for (const TableColumn& column : *columns) {
                walkBinds(column.binds);
            }
        }
        if (const std::vector<std::vector<TableCell>>* rows = itemRows(item)) {
            for (const auto& row : *rows) {
                for (const TableCell& cell : row) {
                    walkBinds(cell.binds);
                }
            }
        }
        if (const std::vector<KeyValuePair>* pairs = itemPairs(item)) {
            for (const KeyValuePair& pair : *pairs) {
                walkBinds(pair.binds);
            }
        }
        if (const std::vector<TreeNode>* nodes = itemNodes(item)) {
            walkNodes(*nodes);
        }
        walk(item.children);
        const auto walkBlocks = [&](const std::vector<ItemPtr>* blocks) {
            if (blocks != nullptr) {
                walk(*blocks);
            }
        };
        walkBlocks(itemHeader(item));
        walkBlocks(itemFooter(item));
        walkBlocks(itemToolbar(item));
        walkBlocks(itemSlotFallback(item));
        if (const std::map<std::string, ClientField, std::less<>>* fields = itemClientFields(item)) {
            for (const auto& [key, field] : *fields) {
                (void)key;
                if (field.type == ClientFieldType::Blocks) {
                    walk(field.blocks);
                } else if (field.type == ClientFieldType::ListItems) {
                    for (const ListItem& listItem : field.listItems) {
                        walkListItem(listItem);
                    }
                }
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

BindTopics collectBindTopics(const std::vector<ItemPtr>& blocks, const BroadcastTable& broadcasts) {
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
