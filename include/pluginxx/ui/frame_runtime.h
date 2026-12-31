#pragma once

/// 每帧值运行时：把 `{"kind": …}` 节点按这一帧的值写回字段
///
/// 文档里的值位置写成节点时，解析结果只保留节点原文（`Item::valueNodes`），字段仍是
/// 声明的字面量。客户端在绘制前调 [applyFrame] 把这一帧的值算出来写回字段，再走既有
/// 渲染，因此渲染代码不需要知道节点。
///
/// 规则：
/// - 节点原文只解析一次（按 `属性名@节点原文` 缓存），之后每帧只求值；
/// - 时间基准按节点第一次出现算：`tween` / `lfo` 从 0 开始，界面重画不影响进度，
///   节点消失一段时间后再出现会从头开始；`smooth` 的上一次输出保存在缓存里；
/// - 节点原文相同的两处写法取到相同的值（`smooth` 也共用一份上一次输出）；
/// - `source` 节点没有全局值来源，按节点自己的 `fallback` 求值，值不随时间变化；
/// - 求得的值只影响这一次绘制，不改解析结果本身。
///
/// 不做同步：只在渲染线程调用（渲染与绘制都在同一个线程）。
///
/// 与 Dart 侧的差异：Dart 的模型（`ItemData`）不保留节点原文，目前没有对应的运行时。
#include "pluginxx/ui/export.h"
#include "pluginxx/ui/item.h"
#include "pluginxx/ui/value_node.h"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace pluginxx {
namespace ui {

/// 一份每帧值的求值状态
///
/// 客户端里所有界面可以共用一份：节点原文相同的两处写法取到相同的值，`smooth` 也就
/// 共用同一份上一次输出。文档结构变化后不再出现的节点在一段时间后丢掉。
class PLUGINXX_UI_API FrameValueRuntime {
public:

    /// `log` 非空时把节点解析失败、缓存满的提示交给它
    explicit FrameValueRuntime(std::function<void(std::string_view)> log = nullptr);

    /// 求这一帧的值并写回 `items`（含子块、列表头尾、工具条、列表项的自定义内容）
    ///
    /// - `nowMs`：单调递增的毫秒数（客户端自己的时钟）；
    /// - 返回是否至少有一个每帧节点被求值（调用方据此决定要不要继续按帧重画）。
    bool applyFrame(std::vector<ItemPtr>& items, std::int64_t nowMs);

    /// 丢掉全部缓存（退出或需要让全部动画从头开始时调用）
    void reset();

private:

    /// 一个节点原文的求值状态
    struct Entry {
        ValueProgram program;    ///< 解析一次，之后每帧求值
        std::int64_t firstMs = 0; ///< 第一次出现的时刻（tween / lfo 的零点）
        std::int64_t lastMs  = 0; ///< 上一帧的时刻（smooth 的间隔）
        std::int64_t seenMs  = 0; ///< 最后一次用到的时刻（清理用）
    };

    /// 取（必要时创建）一个节点的状态
    Entry* entryOf(const std::string& key, const std::string& nodeJson, std::int64_t nowMs);

    /// 丢掉长时间没出现的节点
    void prune(std::int64_t nowMs);

    std::function<void(std::string_view)>  log_;
    std::unordered_map<std::string, Entry> entries_;
    std::int64_t                           lastPruneMs_ = 0;
};

} // namespace ui
} // namespace pluginxx
