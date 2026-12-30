#pragma once

/// 值位置：五种写法与取值
///
/// 一个值位置（属性、列表项字段、表格单元格……）只能写一种写法：
/// ```
/// 字面量     12 / true / "文本"
/// 变量       {"var": "<id>", "default"?: …, "unit"?: "percent"}
/// 表达式     {"$bind": "<表达式>"} 或 {"$bind": {"expr", "default", "src", "follow"}}
/// 插值       "第 {<id>} 首"
/// 每帧节点   {"kind": "<节点名>", …}
/// ```
/// 判定顺序固定：先看 `kind`（节点），再看 `$bind`，再看 `var`，最后按字符串插值处理。
///
/// 取值来源只有两个：
/// - 全局值：主程序实现的 [ValueReader]（主程序从自己的广播登记表或应用状态取值）；
/// - 作用域值：作用域链（`scope:` 前缀，见 scope.h）。
///
/// 名字解析顺序固定：文档 `broadcasts` 短名 → 作用域 id（`scope:`）→ 全 id
/// （只在带已知前缀时按 id 处理，见 [isValueId]）。
///
/// 本文件提供的是**构建期**的那一步：把一份界面 JSON 的值位置换成当前值。
/// 每帧节点原样保留（`kind` 是节点名的对象），交给渲染端的值运行时。
#include "pluginxx/ui/expr.h"
#include "pluginxx/ui/item.h"
#include "pluginxx/ui/scope.h"

#include <utilxx_base/json.h>

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace pluginxx {
namespace ui {

/// 值位置的写法（诊断与能力上报用；解析与求值按判定顺序走）
enum class ValueKind : unsigned char {
    Literal = 0, ///< 字面量：原值就能用
    Var,         ///< `{"var": …}`：按 id 取一个值
    Bind,        ///< `{"$bind": …}`：表达式
    Text,        ///< 字符串里的 `{<id>}` 插值
    Node,        ///< `{"kind": …}`：每帧求值
};

/// 是不是一个值 id
///
/// 认三种前缀：`plugin.*`（插件广播）、`<客户端命名空间>.*`（主程序状态）、
/// `scope:<客户端命名空间>.*`（作用域）。客户端命名空间来自已安装的客户端定义；
/// 没安装时只有 `plugin.*` 与 `scope:` 开头的算。
PLUGINXX_UI_API bool isValueId(std::string_view name);

/// 是不是每帧值的节点名（与 Dart 侧 `value_runtime.dart` 同一份名字）
PLUGINXX_UI_API bool isValueNodeKind(std::string_view kind);

/// 按 id 取全局值
///
/// 实现方只管"这个 id 的当前值是什么"：不缓存、不订阅、不跨线程。主程序可以按
/// 需要给每份内容一个实例（作用域作为参数传进来），也可以共用一个。
class ValueReader {
public:
    virtual ~ValueReader() = default;

    /// 取一个 id 的当前值；取不到返回 false（调用方按缺值处理）
    virtual bool read(std::string_view id, const UiScope* scope, ExprValue& out) const = 0;
};

/// 用回调实现的取值（不想派生一个类时用它）
class CallbackValueReader final : public ValueReader {
public:
    using ReadFn =
        std::function<bool(std::string_view id, const UiScope* scope, ExprValue& out)>;

    explicit CallbackValueReader(ReadFn fn) : fn_(std::move(fn)) {}

    bool read(std::string_view id, const UiScope* scope, ExprValue& out) const override {
        return fn_ != nullptr && fn_(id, scope, out);
    }

private:
    ReadFn fn_;
};

/// 以一份 JSON 为结果的取值器
///
/// 主程序的取值来源本来就能给出 JSON（广播登记表、应用状态表）：继承本类实现
/// [readJson]，[read] 由基类转成表达式值。主程序不重复写这层转换。
class PLUGINXX_UI_API JsonValueReader : public ValueReader {
public:
    bool read(std::string_view id, const UiScope* scope, ExprValue& out) const final;

protected:
    /// 取一个 id 的 JSON 值；取不到返回空
    virtual std::optional<utilxx_base::Json> readJson(
        std::string_view id,
        const UiScope*   scope
    ) const = 0;
};

/// 用回调给 JSON 的取值器（不想派生一个类时用它）
class JsonCallbackValueReader final : public JsonValueReader {
public:
    using ReadJsonFn = std::function<std::optional<utilxx_base::Json>(
        std::string_view id,
        const UiScope*   scope
    )>;

    explicit JsonCallbackValueReader(ReadJsonFn fn) : fn_(std::move(fn)) {}

protected:
    std::optional<utilxx_base::Json> readJson(
        std::string_view id,
        const UiScope*   scope
    ) const override {
        return fn_ != nullptr ? fn_(id, scope) : std::nullopt;
    }

private:
    ReadJsonFn fn_;
};

/// 求值上下文
struct ValueContext {
    /// 全局值来源；空表示所有 id 都取不到
    const ValueReader* reader = nullptr;
    /// 作用域值来源（暂不需要时传 nullptr）
    const UiScope* scope = nullptr;
    /// 保留名 `local`：主程序填的这份界面的信息（表达式里可以直接用 `local.xxx`）
    utilxx_base::Json local = utilxx_base::Json::object();
};

/// 求值过程的提示
struct ValueReport {
    /// 写法有误、类型不符、认不出的名字
    std::vector<std::string> warnings;
    /// 取不到值的 id（按出现顺序去重；插件据此发现自己写错了名字）
    std::vector<std::string> missing;

    void warn(std::string message);
};

/// 求值提示的出口（主程序接到自己的日志）
using ValueLog = std::function<void(std::string_view message)>;

/// 把一份界面 JSON 的值位置换成当前值
///
/// - `table`：文档的 `broadcasts` 表（短名 → 广播 id），解析名字时用；
/// - 取不到值：`var` 用 `default`，没有 `default` 就删掉这个键（数组里删这一项）；
///   `$bind` 求值给 null 时同样用 `default`，没有就删键；
/// - 字符串里的 `{…}`：是值 id 就换成值（取不到换空串并记 `missing`），否则原样保留
///   （留给 `TextValue` 的 `{n}` 占位替换）；
/// - 带节点名的对象原样保留，不解析它的内部。
PLUGINXX_UI_API utilxx_base::Json applyValues(
    const utilxx_base::Json& raw,
    const ValueContext&      context,
    const BroadcastTable&    table  = {},
    ValueReport*             report = nullptr
);

/// 一份界面 JSON 里有没有任何值位置（`$bind` / `{"var": …}` / `{<值 id>}` 插值）
///
/// 没有时求值只是把原文重新序列化一遍；调用方可以据此跳过求值、保留原文。
PLUGINXX_UI_API bool hasValuePositions(const utilxx_base::Json& node);

/// 求值一份界面文档（保持原文形态）
///
/// - 没有值位置：原样返回（字段顺序与未知字段不变）；
/// - 有：按 [applyValues] 求值；原文是对象时去掉顶层的 `broadcasts` / `vars`
///   （它们是输入，不是展示内容），数组原样。
PLUGINXX_UI_API utilxx_base::Json applyDocumentValues(
    const utilxx_base::Json& raw,
    const ValueContext&      context,
    const BroadcastTable&    table  = {},
    ValueReport*             report = nullptr
);

/// 求值一份界面文档，并把提示交给日志回调
///
/// 主程序每次都要写的三件事合在一步：读文档顶层的 `broadcasts` 表（并入 [inherited]）
/// → 有值位置才求值 → 表里的无效项、求值告警与缺值交给 [log]。
/// 返回值与 [applyDocumentValues] 相同（没有值位置时原文原样返回）。
PLUGINXX_UI_API utilxx_base::Json applyDocumentValuesLogging(
    const utilxx_base::Json& raw,
    const ValueContext&      context,
    const BroadcastTable&    inherited,
    const ValueLog&          log
);

/// 求值一组块（没有文档级 `broadcasts` 表，用调用方给的 [table]），提示交给日志回调
PLUGINXX_UI_API utilxx_base::Json applyValuesLogging(
    const utilxx_base::Json& raw,
    const ValueContext&      context,
    const BroadcastTable&    table,
    const ValueLog&          log
);

/// 绑定一段文本里的 `{…}`（[applyValues] 的字符串部分）
///
/// `keepUnknown` 为真时，既不是值 id、也不在 `args` 里的占位原样保留。
PLUGINXX_UI_API std::string interpolateText(
    std::string_view         text,
    const ValueContext&      context,
    const BroadcastTable&    table       = {},
    bool                     keepUnknown = true,
    std::vector<std::string>* missing    = nullptr
);

// ===== 引用收集 =====

/// 一份界面引用到的值
///
/// - `all`：求值要读的全部 id（文档自动收集，不含注册时声明的 `inputs`；
///   订阅集合由主程序取 `inputs ∪ refs.all`）；
/// - `live`：变化时要触发重算与重画的 id（`$bind` 的 `follow: true`、`var`、插值）。
struct ValueRefs {
    std::vector<std::string> all;  ///< 字典序去重
    std::vector<std::string> live; ///< 字典序去重
};

/// 自动收集一份界面引用到的值（不解析成模型，直接走 JSON）
PLUGINXX_UI_API ValueRefs collectValueRefs(
    const utilxx_base::Json& raw,
    const BroadcastTable&    table = {}
);

/// 收集一份界面文档引用到的值，并把表里的无效项交给日志回调
///
/// 文档自己的 `broadcasts` 表并入 [inherited]（同名以文档为准），与主程序求值时同一套表。
PLUGINXX_UI_API ValueRefs collectDocumentValueRefs(
    const utilxx_base::Json& raw,
    const BroadcastTable&    inherited,
    const ValueLog&          log
);

/// 一份界面文档顶层的广播表（`broadcasts`，兼容旧键 `vars`）
///
/// 只收 `名字 → 广播 id` 的字符串对；其余写法忽略。主程序把结果交给运行时前
/// 用它取表，再交给 [collectValueRefs] 把表达式根名换成广播 id。
///
/// `notes` 非空时把忽略的原因逐条记进去（表不是对象、`local` 是保留名、
/// 名字为空或值不是非空字符串）：主程序可以接到日志。
PLUGINXX_UI_API BroadcastTable broadcastTableOfJson(
    const utilxx_base::Json& raw,
    std::vector<std::string>* notes = nullptr
);

// ===== 界面载荷 =====

/// 界面载荷 → 块数组
///
/// 认三种写法：裸块数组、`{blocks: [...]}`、单个块对象（带 `kind`，当成只有一块的
/// 数组）；其余给空数组。
PLUGINXX_UI_API utilxx_base::Json blocksOf(const utilxx_base::Json& payload);

/// 界面载荷里的 `data`（没写给空对象）
PLUGINXX_UI_API utilxx_base::Json dataOf(const utilxx_base::Json& payload);

// ===== 每帧值 =====

/// 这一块（含子块）有没有每帧值
///
/// 客户端用它决定要不要起帧计时器：只有字面量与 `$bind` 的界面只在广播变化时重算。
PLUGINXX_UI_API bool hasPerFrameValues(const Item& item);

/// 一组块里有没有每帧值
PLUGINXX_UI_API bool hasPerFrameValues(const std::vector<ItemPtr>& items);

// ===== 随时间变化的内容 =====

/// 一份界面 JSON 里有没有随时间变化的内容（每帧值节点、`Spinner.active`、`Collapse.loading`）
///
/// 客户端用它决定要不要按帧重绘：只有字面量与 `$bind` 的界面只在广播变化时重算。
PLUGINXX_UI_API bool runsAnimation(const utilxx_base::Json& node);

/// 同 [runsAnimation(Json)]，按解析后的文档判定（不再回到 JSON）
PLUGINXX_UI_API bool runsAnimation(const Document& document);

/// 找某个属性的每帧值（没有返回 nullptr）
///
/// 渲染层拿到它以后把节点交给值运行时求这一帧的值；求不到就用字段自己的值。
PLUGINXX_UI_API const AttrNode* nodeOf(const Item& item, std::string_view attr);

} // namespace ui
} // namespace pluginxx
