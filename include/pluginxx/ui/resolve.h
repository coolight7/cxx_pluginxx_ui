#pragma once

/// 绑定求值：把 `Item` 上的属性绑定按当前的广播值写回字段
///
/// 流程（客户端）：
/// ```
/// JSON → parse → [resolve] → adapt(caps) → 渲染
/// ```
/// - `resolve` 只处理 `Item::binds`，其余字段原样保留；
/// - 同一份内容在依赖的广播变化后重跑一次即可，不需要插件重发 JSON；
/// - 客户端不支持绑定时把 `enabled` 置 false，此时只用声明里的 `fallback`（没有就
///   保持字段默认值），界面退化成静态展示。
///
/// 属性名与 schema 字段名一致（`text` / `color` / `loading` / `expanded` / `active` …）。
/// 认不出的属性名记一条警告并忽略，不影响其它属性。
#include "pluginxx/ui/expr.h"
#include "pluginxx/ui/item.h"

#include <string>
#include <utility>
#include <vector>

namespace pluginxx {
namespace ui {

/// 求值上下文
struct BindEnv {
    /// 是否执行表达式（false = 只用 fallback）
    bool enabled = true;

    /// 表达式里可用的名字 → 值（文档 `broadcasts` 里声明的广播当前值，加 `local`）
    std::vector<std::pair<std::string, ExprValue>> vars;

    /// 广播 id → 当前值（内联 `src` 的旧写法用它；`src` 已废弃）
    std::vector<std::pair<std::string, ExprValue>> topics;

    /// 取一个变量；没有给 null
    const ExprValue& find(std::string_view name) const;

    /// 取一个频道的当前值；没有给 null
    const ExprValue& topic(std::string_view name) const;
};

/// 求值过程的告警（语法错、类型不符、认不出的属性名）
struct ResolveReport {
    std::vector<std::string> warnings;

    void warn(std::string message) {
        warnings.push_back(std::move(message));
    }
};

/// 递归求值一个块（返回写回后的副本；原对象不变）
ItemPtr resolveItem(const Item& item, const BindEnv& env, ResolveReport* report);

/// 求值一组块
std::vector<ItemPtr> resolveItems(
    const std::vector<ItemPtr>& items,
    const BindEnv&              env,
    ResolveReport*              report
);

/// 文档（标题 + 块）
Document resolveDocument(const Document& doc, const BindEnv& env, ResolveReport* report);

/// 把一个值写进属性；属性名认不出时返回 false
bool applyItemAttr(Item& item, std::string_view attr, const ExprValue& value);

/// 一个值的真值（供渲染层判断 `loading` / `active`）
bool truthyOf(const ExprValue& value);

// ===== 依赖收集 =====

/// 一份界面绑定引用的广播
struct BindTopics {
    /// 求值要用的全部广播 id（含表里没被任何绑定引用的，字典序去重）
    std::vector<std::string> all;
    /// 广播变化时触发重算的 id（`follow: true` 的绑定引用的，字典序去重）
    std::vector<std::string> live;
};

/// 合并两张广播表：同名以 `own` 为准；`local` 是保留名，跳过
BroadcastTable mergeBroadcasts(const BroadcastTable& inherited, const BroadcastTable& own);

/// 一份文档的绑定依赖
///
/// - `inherited` 先放，`doc.broadcasts` 覆盖同名项（内容注册表是生成输入，文档表补充绑定名字）；
/// - 每条绑定用 `Expr::rootNames()` 与合并后的表求交得到广播 id；
/// - 旧写法 `src` 直接就是广播 id，也算进依赖。
BindTopics collectBindTopics(const Document& doc, const BroadcastTable& inherited = {});

/// 一组块的绑定依赖（块的广播表另行给出）
BindTopics collectBindTopics(const std::vector<ItemPtr>& blocks, const BroadcastTable& broadcasts);

} // namespace ui
} // namespace pluginxx
