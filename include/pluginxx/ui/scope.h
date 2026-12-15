#pragma once

/// 作用域链：一份界面自己的局部值
///
/// 全局值只有广播（由主程序实现 [ValueReader] 取）；界面之间的局部值是作用域：
/// - `args`：**主程序**传给这份界面的参数对象（外层插槽传来的上下文、工具调用数据）；
/// - `values`：**主程序**按完整 id 填的作用域变量（例如歌单页的歌单信息）；
/// - `data`：**插件自己**带的常量数据；
/// - `parent`：嵌套时的外层作用域，`values` 沿链向上找；
/// - `depth` / `ancestors`：嵌套深度与祖先插槽链（防止循环）；
/// - `onlyIds`：只关心这几个内容 id（空 = 这个位置上的全部）。
///
/// 取值顺序（与 Dart 侧 `SlotScope.read` 一致，不能调换）：
/// 1. `scope:<命名空间>.slot.args` → 本层 `args`；
/// 2. `scope:<命名空间>.data` → 本层 `data`；
/// 3. 其余 `scope:` id → 从当前层向上找 `values[<完整 id>]`。
#include "pluginxx/ui/export.h"
#include "pluginxx/ui/expr.h"

#include <utilxx_base/json.h>

#include <string>
#include <string_view>
#include <vector>

namespace pluginxx {
namespace ui {

/// 参数对象的保留 id 后缀（前面接 `scope:<命名空间>`）
inline constexpr std::string_view kScopeSlotArgsIdSuffix = ".slot.args";

/// 常量数据的保留 id 后缀（前面接 `scope:<命名空间>`）
inline constexpr std::string_view kScopeDataIdSuffix = ".data";

/// 作用域链的一层（不含取值逻辑，取值见 [readScopeValue]）
struct UiScope {
    std::string       slot;   ///< 这个位置的全名（插件可见；诊断与循环检测用）
    utilxx_base::Json args   = utilxx_base::Json::object(); ///< 主程序给的参数对象
    utilxx_base::Json values = utilxx_base::Json::object(); ///< 完整 id → 作用域变量
    utilxx_base::Json data   = utilxx_base::Json::object(); ///< 插件给的常量数据
    const UiScope*    parent = nullptr; ///< 外层作用域（可空）
    int               depth  = 1;       ///< 嵌套深度（应用预留的位置是 1）
    std::vector<std::string> ancestors; ///< 祖先位置链（防止循环嵌套）
    std::vector<std::string> onlyIds;   ///< 只关心这些内容 id（空 = 全部）
};

/// 是不是一个作用域 id（`scope:` 前缀）
PLUGINXX_UI_API bool isScopeId(std::string_view id);

/// 作用域变量的完整 id：`scope:<命名空间>.<名字>`
///
/// 客户端把界面自己的信息放进作用域 `values` 时用这个函数拼键；插件侧写同一个
/// `scope:<命名空间>.<名字>` 就能读到。拼法只在这里定一次，避免两端各写一份。
PLUGINXX_UI_API std::string scopeValueId(std::string_view ns, std::string_view name);

/// 一份界面作用域的构造器
///
/// 表达式里直接叫 `args` / `data` / `values` 三段，`scope:<命名空间>.slot.args` 与
/// `scope:<命名空间>.data` 也指向它们；其余变量按 [scopeValueId] 放进 `values`。
/// 三段的名字与拼法是通用约定，每个位置填哪些变量名由客户端决定。
class PLUGINXX_UI_API ScopeBuilder {
public:

    /// `ns`：客户端命名空间（插件看到的是拼好的完整 id，不是这个参数）
    explicit ScopeBuilder(std::string_view ns);

    /// 位置全名（诊断与循环检测用）
    ScopeBuilder& slot(std::string_view text);

    /// 主程序给的参数对象（表达式里的 `args`）
    ScopeBuilder& args(utilxx_base::Json value);

    /// 插件给的常量数据（表达式里的 `data`）
    ScopeBuilder& data(utilxx_base::Json value);

    /// 一个作用域变量，键是 `scope:<命名空间>.<名字>`
    ///
    /// 名字不要以 `.data` / `.slot.args` 结尾：这两个后缀在取值时先指向 `data` / `args`。
    ScopeBuilder& value(std::string_view name, utilxx_base::Json value);

    /// 搭好的作用域（之后的调用改的是构造器自己的副本）
    const UiScope& scope() const noexcept {
        return scope_;
    }

private:

    std::string ns_;
    UiScope     scope_;
};

/// 读一个作用域 id；不是作用域 id 或取不到时返回 false
///
/// `scope` 为空时一律返回 false（主程序还没提供作用域）。
PLUGINXX_UI_API bool readScopeValue(const UiScope* scope, std::string_view id, ExprValue& out);

} // namespace ui
} // namespace pluginxx
