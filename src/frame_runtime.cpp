/// 每帧值运行时的实现：节点缓存、时间推进、写回字段
#include "pluginxx/ui/frame_runtime.h"

#include "pluginxx/ui/gen/model.g.h"

#include <utilxx_base/json.h>

#include <utility>

namespace pluginxx {
namespace ui {

namespace {

using utilxx_base::Json;

/// 节点多久没出现就丢掉状态（毫秒）：弹窗反复开关时缓存不会越积越多
constexpr std::int64_t kEntryIdleMs = 10'000;

/// 清理间隔（毫秒）
constexpr std::int64_t kPruneIntervalMs = 1'000;

/// 同时保留的节点上限：超过时整批丢掉重来（一份界面远小于这个数）
constexpr std::size_t kMaxEntries = 512;

/// 节点的值换算成尺寸（`percent` / `auto` 由节点的 `unit` 决定，其余按像素）
SizeValue sizeOf(const Value& value) {
    if (value.unit == "percent") {
        return SizeValue::percent(value.numberValue());
    }
    if (value.unit == "auto") {
        return SizeValue::autoValue();
    }
    return SizeValue::of(value.numberValue());
}

/// 把一个值写回块上对应的字段
///
/// 属性名见每帧值属性表（`text/color/visible/width/height/size/gap/opacity/blur`）；
/// 这里不认识的属性直接忽略，渲染层本来也不用。
void writeAttr(Item& item, const std::string_view attr, const Value& value) {
    if (attr == "text") {
        if (TextValue* text = fieldText(item, "text")) {
            *text = TextValue::of(value.asText());
        }
        return;
    }
    if (attr == "color") {
        if (std::string* color = fieldString(item, "color")) {
            *color = value.asText();
        }
        return;
    }
    if (attr == "visible") {
        item.visible = value.flag();
        return;
    }
    if (attr == "value") {
        if (double* number = fieldFloat(item, "value")) {
            *number = value.numberValue();
        }
        return;
    }
    if (attr == "opacity") {
        if (double* number = fieldFloat(item, "opacity")) {
            *number = value.numberValue();
        }
        return;
    }
    if (attr == "blur") {
        if (double* number = fieldFloat(item, "blur")) {
            *number = value.numberValue();
        }
        return;
    }
    if (attr == "width" || attr == "height" || attr == "size") {
        if (SizeValue* size = fieldSize(item, attr)) {
            *size = sizeOf(value);
        }
        return;
    }
    if (attr == "gap") {
        if (SizeValue* gap = fieldSize(item, "gap")) {
            *gap = sizeOf(value);
        }
        if (item.kind == BlockKind::Row) {
            as<RowItem>(item)->hasGap = true;
        } else if (item.kind == BlockKind::Column) {
            as<ColumnItem>(item)->hasGap = true;
        }
    }
}

/// 收集一棵块树里的全部块（含子块、列表头尾、工具条、列表项的自定义内容）
void collectItems(std::vector<ItemPtr>& items, std::vector<Item*>& out) {
    for (const ItemPtr& item : items) {
        out.push_back(item.get());
        collectItems(item->children, out);
        if (std::vector<ItemPtr>* header = itemHeader(*item)) {
            collectItems(*header, out);
        }
        if (std::vector<ItemPtr>* footer = itemFooter(*item)) {
            collectItems(*footer, out);
        }
        if (std::vector<ItemPtr>* toolbar = itemToolbar(*item)) {
            collectItems(*toolbar, out);
        }
        if (std::vector<ListItem>* listItems = itemListItems(*item)) {
            for (ListItem& listItem : *listItems) {
                collectItems(listItem.custom, out);
            }
        }
    }
}

} // namespace

FrameValueRuntime::FrameValueRuntime(std::function<void(std::string_view)> log)
    : log_(std::move(log)) {}

FrameValueRuntime::Entry* FrameValueRuntime::entryOf(
    const std::string& key,
    const std::string& nodeJson,
    const std::int64_t nowMs
) {
    const auto found = entries_.find(key);
    if (found != entries_.end()) {
        found->second.seenMs = nowMs;
        return &found->second;
    }
    if (entries_.size() >= kMaxEntries) {
        // 界面极少用到这么多节点: 整批丢掉比按时间淘汰更好懂，动画从头开始也不影响
        if (log_) {
            log_("每帧值节点数超过 " + std::to_string(kMaxEntries) + "，清空重来");
        }
        entries_.clear();
    }
    Entry entry;
    entry.firstMs = nowMs;
    entry.lastMs  = nowMs;
    entry.seenMs  = nowMs;
    std::string error;
    Json        node;
    try {
        node = Json::parse(nodeJson);
    } catch (const std::exception&) {
        error = "节点不是合法 JSON";
    }
    if (error.empty()) {
        entry.program.parse(node, &error);
    }
    if (!error.empty() && log_) {
        // 解析失败时按"这个位置没有值"处理: 文本位置清空、其它位置保持字段原值
        log_("每帧值节点无效 (" + error + ")，" + key + " 按没有值处理");
    }
    auto [it, _] = entries_.emplace(key, std::move(entry));
    return &it->second;
}

void FrameValueRuntime::prune(const std::int64_t nowMs) {
    if (nowMs - lastPruneMs_ < kPruneIntervalMs) {
        return;
    }
    lastPruneMs_ = nowMs;
    for (auto it = entries_.begin(); it != entries_.end();) {
        if (nowMs - it->second.seenMs > kEntryIdleMs) {
            it = entries_.erase(it);
        } else {
            ++it;
        }
    }
}

bool FrameValueRuntime::applyFrame(std::vector<ItemPtr>& items, const std::int64_t nowMs) {
    std::vector<Item*> blocks;
    collectItems(items, blocks);
    bool animated = false;
    for (Item* item : blocks) {
        if (item->valueNodes.empty()) {
            continue;
        }
        for (const AttrNode& node : item->valueNodes) {
            // 同一份节点原文可能用在很多块上: 缓存按原文共用，`smooth` 也就共用一份状态
            const std::string key   = node.attr + "@" + node.nodeJson;
            Entry*            entry = entryOf(key, node.nodeJson, nowMs);
            if (entry == nullptr || !entry->program.valid()) {
                // 节点无效: 文本位置清成空串，其它位置保持字段原值。不清掉原文的话
                // `TextValue::rawJson` 会把节点原文当文本画出来（见 entryOf 里的提示）
                if (node.attr == "text") {
                    if (TextValue* text = fieldText(*item, "text")) {
                        *text = TextValue{};
                    }
                }
                continue;
            }
            ValueEvalContext ctx;
            ctx.timeSec = static_cast<double>(nowMs - entry->firstMs) / 1000.0;
            ctx.dtSec   = static_cast<double>(nowMs - entry->lastMs) / 1000.0;
            // 时间回退（理论上不会发生）时按首帧处理，避免 dt 为负把 smooth 算反
            if (ctx.dtSec < 0.0) {
                ctx.dtSec = 0.0;
            }
            entry->lastMs     = nowMs;
            const Value value = entry->program.evaluate(ctx);
            writeAttr(*item, node.attr, value);
            animated = true;
        }
    }
    prune(nowMs);
    return animated;
}

void FrameValueRuntime::reset() {
    entries_.clear();
    lastPruneMs_ = 0;
}

} // namespace ui
} // namespace pluginxx
