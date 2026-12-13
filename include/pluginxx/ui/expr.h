#pragma once

/// 绑定表达式：解析与求值
///
/// 界面描述里的属性可以写成 `{"$bind": "<表达式>"}`。表达式只读广播值，不访问
/// 文件、环境变量或网络，也不调脚本引擎 —— 语法固定、求值有上限（见 [kMaxNodes]）。
///
/// 语法（优先级从低到高）：
/// ```
/// expr    := or
/// or      := and ("||" and)*
/// and     := equal ("&&" equal)*
/// equal   := compare (("==" | "!=") compare)*
/// compare := unary (("<" | "<=" | ">" | ">=") unary)*
/// unary   := ("!" | "-") unary | postfix
/// postfix := primary ("." name | "[" expr "]")*
/// primary := "true" | "false" | "null" | number | string | name | call | "(" expr ")"
/// call    := name "(" (expr ("," expr)*)? ")"
/// ```
/// 取值：对象按名字、数组按下标；取不到给 null。真值：null / false / 0 / 空串 /
/// 空数组 / 空对象为假，其余为真。比较对 null 一律为假（`== null` / `!= null` 除外）。
///
/// 函数：`len(x)`、`lookup(list, "键", 值)`、`coalesce(a, b, …)`、`str(x)`、
/// `num(x)`、`contains(text, 子串)`、`has(obj, "键")`。
///
/// 线程：`Expr` 与 `ExprValue` 都只读或只写自己，可跨线程传递（不共享可变状态）。
#include "utilxx_base/json.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace pluginxx {
namespace ui {

/// 表达式里能引用的值（JSON 的子集，避免把整个 JSON 搬来搬去）
class ExprValue {
public:
    enum class Kind : unsigned char {
        Null = 0,
        Bool,
        Number,
        String,
        Array,
        Object,
    };

    ExprValue() = default;
    static ExprValue null();
    static ExprValue ofBool(bool value);
    static ExprValue ofNumber(double value);
    static ExprValue ofString(std::string value);
    static ExprValue ofArray(std::vector<ExprValue> items);
    static ExprValue ofObject(std::vector<std::pair<std::string, ExprValue>> members);

    /// 从 JSON 构造（深拷贝；对象与数组递归转换）
    static ExprValue fromJson(const utilxx_base::Json& json);

    /// 转回 JSON（[fromJson] 的反向：数组与对象递归转换）
    utilxx_base::Json toJson() const;

    Kind kind() const noexcept {
        return kind_;
    }

    bool isNull() const noexcept {
        return kind_ == Kind::Null;
    }

    bool asBool() const noexcept {
        return kind_ == Kind::Bool && bool_;
    }

    double asNumber() const noexcept {
        return kind_ == Kind::Number ? number_ : 0.0;
    }

    const std::string& asString() const noexcept {
        return string_;
    }

    const std::vector<ExprValue>& items() const noexcept {
        return items_;
    }

    const std::vector<std::pair<std::string, ExprValue>>& members() const noexcept {
        return members_;
    }

    /// 真值判定（见文件头说明）
    bool truthy() const noexcept;

    /// 取成员 / 下标；取不到给 null
    const ExprValue& at(std::string_view key) const;
    const ExprValue& atIndex(std::size_t index) const;

    /// 有任意一项就返回第一项，否则 null
    static const ExprValue& firstOrNull(const std::vector<ExprValue>& items);

private:
    Kind                                     kind_ = Kind::Null;
    bool                                     bool_ = false;
    double                                   number_ = 0.0;
    std::string                              string_;
    std::vector<ExprValue>                   items_;
    std::vector<std::pair<std::string, ExprValue>> members_;
};

/// 解析后的表达式（不可变；可跨线程共享）
class Expr {
public:
    Expr();
    ~Expr();
    Expr(const Expr&);
    Expr& operator=(const Expr&);
    Expr(Expr&&) noexcept;
    Expr& operator=(Expr&&) noexcept;

    /// 解析一段表达式；失败时 `error` 给出原因，返回的表达式求值恒为 null
    static Expr parse(std::string_view text, std::string& error);

    /// 是否解析成功（语法正确）
    bool valid() const noexcept;

    /// 求值；`vars` 是表达式里可直接使用的名字（如广播变量表）
    ExprValue eval(const std::vector<std::pair<std::string, ExprValue>>& vars) const;

    /// 引用了哪些顶层名字（用于判断内容依赖哪些广播；已按名字排序去重）
    std::vector<std::string> rootNames() const;

    /// 解析与求值的内部结构（公开只为让 .cpp 里的解析器/求值器能引用它）
    struct Impl;

private:
    std::shared_ptr<const Impl> impl_;
};

/// 语法树节点数上限（防止超长表达式）与求值深度上限
inline constexpr std::size_t kExprMaxNodes = 512;
inline constexpr int         kExprMaxDepth = 32;

} // namespace ui
} // namespace pluginxx
