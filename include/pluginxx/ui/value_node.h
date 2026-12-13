/// 每帧值：19 个节点（与 musicxx 的 `value_runtime.dart` 同名同参数）
///
/// 一份声明里的值位置可以写成节点，主程序每帧从根节点求值一次：
/// ```
/// "uLevel": { "kind": "smooth", "ms": 120,
///             "of": { "kind": "source", "name": "demo.spectrum.level" } }
/// ```
///
/// 约定：
/// - **值只有两类**：`vec4`（数字 / 颜色 / 向量，标量位置取 `.x`）与文本；开关用 `vec4` 的 0/1；
/// - **唯一语法**：值位置只有字面量与带 `kind` 的节点两种形态；
/// - **状态跟着程序走**：[ValueProgram] 里保存 `smooth` 的上一次输出，`reset()` 清掉；
///   `tween` / `lfo` 只看时间，不存状态；
/// - **非法节点**在 [ValueProgram::parse] 时就拒绝（未知 `kind`、参数缺失、超过上限），
///   调用方按"这个位置没有值"处理（字段自己的值）；
/// - 节点上限与嵌套上限见 [kMaxNodes] / [kMaxDepth]。
#ifndef PLUGINXX_UI_VALUE_NODE_H
#define PLUGINXX_UI_VALUE_NODE_H

#include "pluginxx/ui/export.h"

#include <utilxx_base/json.h>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace pluginxx {
namespace ui {

/// 一个值：`vec4` 或文本（只可能有一个非空）
struct Value {
    std::array<float, 4> vec{0.0F, 0.0F, 0.0F, 0.0F};
    std::string          text;
    bool                 isText = false;

    /// 尺寸单位：`percent` 或空（其它消费者忽略）
    std::string unit;

    /// 数字 → 4 个分量都写这个数字
    static Value number(double value, std::string unit = {});

    static Value vec4(double a, double b, double c, double d);

    static Value ofText(std::string text, std::string unit = {});

    /// 数值：`vec4` 取 `.x`；文本按数字解析（解析不出按 0）
    double numberValue() const;

    /// 开关：非 0 / 非空且不是 `false` / `0` 的文本即真
    bool flag() const;

    /// 文本化：数字去掉多余的小数（12.0 → "12"，1.5 → "1.5"）
    std::string asText() const;

    /// 只取 4 个分量（文本按解析出的数字写满）
    std::array<float, 4> asVec4() const;

    bool sameAs(const Value& other) const;
};

/// 求值来源：`source` 节点按名字问主程序
class ValueSourceReader {
public:

    virtual ~ValueSourceReader() = default;

    /// 取一个名字的当前值；取不到返回空
    ///
    /// `convert` 只对封面提取色有意义（是否套昼夜转换），主程序可以忽略。
    virtual std::optional<Value> resolveValue(std::string_view name, bool convert) const = 0;
};

/// 求值上下文
struct ValueEvalContext {
    /// 从页面开始到现在的秒数（`tween` / `lfo` 用它）
    double timeSec = 0;

    /// 距上一帧的秒数（首帧给 0；`smooth` 用它，0 表示这一帧不推进）
    double dtSec = 0;

    /// 夜间模式：`const` 的 `night` / `source` 的 `fallbackNight` 起作用
    bool night = false;

    /// 全局值来源（为空时 `source` 取不到值，走 `fallback`）
    const ValueSourceReader* sources = nullptr;
};

/// 节点数目上限（单个值位置）
inline constexpr int kMaxNodes = 32;

/// 嵌套层数上限（也是局部通道互相引用的深度上限）
inline constexpr int kMaxDepth = 8;

/// 一个每帧值：解析一次，之后每帧求值
class PLUGINXX_UI_API ValueProgram {
public:

    /// 解析并校验一个节点（`json` 也可以是字面量）
    ///
    /// 失败返回 `false`，`error` 给原因（"smooth: 缺少子节点 of" 这种）；失败时对象不可用。
    bool parse(const utilxx_base::Json& json, std::string* error = nullptr);

    /// 求这一帧的值
    ///
    /// 没解析（或解析失败）时返回 0。
    Value evaluate(const ValueEvalContext& ctx);

    /// 清掉记住的状态（`smooth` 的上一次输出）
    void reset();

    /// 是否解析成功
    bool valid() const noexcept {
        return valid_;
    }

private:

    struct SmoothState {
        bool                 has = false;
        std::array<float, 4> vec{0.0F, 0.0F, 0.0F, 0.0F};
    };

    bool validate(const utilxx_base::Json& node, int depth, int& count, std::string& error) const;

    Value eval(const utilxx_base::Json& node, const std::string& path, const ValueEvalContext& ctx);

    bool valid_ = false;
    utilxx_base::Json root_;

    /// `smooth` 的状态（键是节点路径，例如 `of.0`）
    std::map<std::string, SmoothState> states_;
};

/// 缓动曲线（`tween` 的 `ease`）；不认识的名字按 `linear`
double easeApply(std::string_view name, double t);

/// 波形（`lfo` 的 `shape`）；不认识的名字按 `sine`
double lfoApply(std::string_view name, double phase);

/// 是不是 19 个节点里的名字
bool isValueNodeKindName(std::string_view kind);

/// 这个名字的节点要不要每帧推进（`tween` / `lfo` / `smooth`）
bool isPerFrameKindName(std::string_view kind);

} // namespace ui
} // namespace pluginxx

#endif /* PLUGINXX_UI_VALUE_NODE_H */
