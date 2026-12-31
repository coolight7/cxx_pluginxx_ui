// 降级适配：规范模型 + 客户端能力 → 客户端能渲染的模型
#include "pluginxx/ui/adapt.h"

#include "pluginxx/ui/gen/adapt_rules.g.h"
#include "pluginxx/ui/client.h"
#include "pluginxx/ui/gen/model.g.h"
#include "pluginxx/ui/plain_text.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace pluginxx {
namespace ui {

namespace {

/// 适配的最大递归层数（超过就停止继续降级，保留 Text）
constexpr int kMaxAdaptDepth = 16;

std::string clampBytes(const std::string& text, const std::size_t maxBytes) {
    if (maxBytes == 0 || text.size() <= maxBytes) {
        return text;
    }
    std::size_t cut = maxBytes;
    while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) {
        --cut;
    }
    return text.substr(0, cut);
}

/// 造一个文本块（降级结果的最小形态）
ItemPtr makeText(const Item& source, std::string text, const bool mono,
                 const std::string_view textType = "body",
                 const std::string_view color = "normal") {
    auto out    = std::make_unique<TextItem>();
    out->text   = TextValue::of(text);
    out->mono   = mono;
    out->type   = std::string(textType);
    out->color  = std::string(color);
    out->action = source.action;
    return out;
}

void adjustSize(SizeValue& size, const Capabilities& caps) {
    if (!caps.percent && size.isPercent()) {
        size = SizeValue::autoValue();
    }
}

/// 能力相关的取值调整：`percent` 不支持 → 内容尺寸；`aspect` 不支持 → 忽略比例
void applyCapabilityAdjust(Item& node, const Capabilities& caps) {
    if (!caps.percent) {
        // 这个 kind 的尺寸类字段（size / width / height / keyWidth / gap …）
        const detail::KindFields& table =
            detail::kKindFields[static_cast<std::size_t>(node.kind)];
        for (std::size_t i = 0; i < table.count; ++i) {
            const detail::FieldDef& def = table.fields[i];
            if (def.type == detail::FieldType::Size) {
                adjustSize(*static_cast<SizeValue*>(def.ptr(node)), caps);
            }
        }
    }
    if (!caps.aspect) {
        if (double* aspect = fieldFloat(node, "aspect")) {
            *aspect = 0.0;
        }
    }
    // 加载动画不支持的客户端：折叠分组照旧画 `+` / `-`
    if (bool* loading = fieldBool(node, "loading");
        loading != nullptr && *loading && !caps.supportsBlock("Spinner")) {
        *loading = false;
    }
}

std::vector<ItemPtr> adaptList(const std::vector<ItemPtr>& items, const Capabilities& caps,
                               AdaptReport* report, int depth);

/// 把不支持组的件降级成"文本形态"（纯文本 / fallback / 指定字段）
ItemPtr degradeToText(const Item& item, const std::string& text, const bool mono,
                      const std::string_view textType = "body",
                      const std::string_view color = "normal") {
    return makeText(item, text, mono, textType, color);
}

/// `flatten` 要展开的子块
///
/// 容器的子块一般在 `children`；客户端块可以声明 `flattenFrom`（例如把两套内容放在
/// 不同字段里的块，降级时展开其中一套）。
const std::vector<ItemPtr>& flattenChildrenOf(const Item& item) {
    if (const auto* clientItem = as<ClientItem>(item)) {
        if (const ClientBlockMeta* meta = clientDefinition().metaOf(clientItem->kindText);
            meta != nullptr && !meta->flattenFrom.empty()) {
            return clientItem->clientBlocks(meta->flattenFrom);
        }
    }
    return item.children;
}

/// 枚举节点上 `children` 之外的块容器
/// - 客户端块的字段容器、列表项的 `custom`、列表块的头/尾/工具条
/// - 新增这类字段只改这里; 渲染层不再自己补一次适配
/// - 它们都是块 (不是列表数据), 所以同样要过适配: 不支持的组件在那里也要按规则
///   降级, 否则只会在客户端里静默消失, 也不会出现在 `AdaptReport` 里
template<typename Fn>
void forEachNestedBlockVector(Item& node, Fn&& fn) {
    if (std::map<std::string, ClientField, std::less<>>* fields = itemClientFields(node)) {
        for (auto& entry : *fields) {
            if (entry.second.type == ClientFieldType::Blocks) {
                fn(entry.second.blocks);
            }
        }
    }
    if (std::vector<ListItem>* listItems = itemListItems(node)) {
        for (ListItem& listItem : *listItems) {
            fn(listItem.custom);
        }
    }
    if (std::vector<ItemPtr>* header = itemHeader(node)) {
        fn(*header);
    }
    if (std::vector<ItemPtr>* footer = itemFooter(node)) {
        fn(*footer);
    }
    if (std::vector<ItemPtr>* toolbar = itemToolbar(node)) {
        fn(*toolbar);
    }
}

void adaptNestedBlocks(Item& node, const Capabilities& caps, AdaptReport* report, const int depth) {
    auto adaptAll = [&](std::vector<ItemPtr>& blocks) {
        if (!blocks.empty()) {
            blocks = adaptList(blocks, caps, report, depth);
        }
    };
    forEachNestedBlockVector(node, adaptAll);
}

/// 一个块上名字对应的文本字段（没有该字段返回空）
const TextValue* textFieldOf(const Item& item, const std::string_view name) {
    return fieldText(item, name);
}

std::vector<ItemPtr> adaptItemImpl(const Item& item, const Capabilities& caps, AdaptReport* report,
                                   const int depth) {
    std::vector<ItemPtr> out;
    const std::string kindName(item.kindName());
    if (depth > kMaxAdaptDepth) {
        if (report) {
            report->note("降级层数超过上限，`" + kindName + "` 被丢弃");
        }
        return out;
    }

    // 别的客户端的块：不是“本客户端不支持”，整块忽略（不画、不留提示）
    if (item.foreign) {
        if (report) {
            report->note("忽略其它客户端的块 `" + kindName + "`");
        }
        return out;
    }

    // 未识别的组件：有 fallback 就显示它，否则跳过
    if (!item.isKnown()) {
        if (!item.fallback.empty()) {
            out.push_back(degradeToText(item, item.fallback, false, "caption", "hint"));
        } else if (report) {
            report->note("跳过未识别的组件（没有 fallback）");
        }
        return out;
    }

    if (caps.supportsBlock(kindName)) {
        ItemPtr nodePtr = item.clone();
        Item&   node    = *nodePtr;
        applyCapabilityAdjust(node, caps);

        // 控件的这个形态客户端不认识 → 退成只读展示（与纯文本形态一致）
        if (const auto* control = as<ControlItem>(node);
            control != nullptr && !caps.supportsControl(control->control)) {
            if (report) {
                report->note("控件形态 `" + control->control + "` 不受支持，退成只读文本");
            }
            const std::string text = plainTextItem(node, 0);
            if (!text.empty()) {
                out.push_back(degradeToText(node, text, false));
            }
            return out;
        }

        // 子块：不再按层级/数量上限截断（限制已移除；limits 的 0 表示不限制）
        if (!node.children.empty()) {
            if (caps.limits.maxDepth > 0 && depth >= caps.limits.maxDepth) {
                if (report) {
                    report->note(kindName + " 的层级超过上限 " +
                                 std::to_string(caps.limits.maxDepth) + "，子块被丢弃");
                }
                node.children.clear();
            } else {
                if (caps.limits.maxItems > 0 &&
                    node.children.size() > caps.limits.maxItems) {
                    if (report) {
                        report->note(kindName + " 的子块超过上限 " +
                                     std::to_string(caps.limits.maxItems) + "，已截断");
                    }
                    node.children.resize(caps.limits.maxItems);
                }
                node.children = adaptList(node.children, caps, report, depth + 1);
            }
        }

        // 除了 `children` 之外还装着块的地方（客户端块的字段容器、列表项的 `custom`）：
        // 不支持的组件在那里同样要按规则降级，否则会在客户端里静默消失
        adaptNestedBlocks(node, caps, report, depth + 1);

        // 文本长度上限（0 = 不限制）
        if (TextValue* text = fieldText(node, "text");
            text != nullptr && !text->fallback.empty()) {
            text->fallback = clampBytes(text->fallback, caps.limits.maxTextBytes);
        }
        if (std::vector<double>* data = fieldNumbers(node, "data");
            data != nullptr && caps.limits.maxDataPoints > 0 &&
            data->size() > caps.limits.maxDataPoints) {
            data->resize(caps.limits.maxDataPoints);
        }
        out.push_back(std::move(nodePtr));
        return out;
    }

    // 不支持 → 按规则降级
    switch (adaptRuleOf(kindName)) {
        case AdaptRule::Terminal:
            // 最终降级目标：即使能力表里没写也保留（客户端至少能画文字）
            out.push_back(item.clone());
            return out;

        case AdaptRule::Flatten: {
            if (report) {
                report->note("展开 " + kindName + "（客户端不支持该容器）");
            }
            // 容器自身的标题/文本先作为一行保留，再展开子块
            const TextValue* title = textFieldOf(item, "title");
            if (title != nullptr && !title->empty()) {
                out.push_back(degradeToText(item, title->resolve(), false, "title"));
            } else if (kindName != "Block") {
                const TextValue* textValue = textFieldOf(item, "text");
                if (textValue != nullptr && !textValue->empty()) {
                    const std::string text = textValue->resolve();
                    if (!text.empty()) {
                        const bool mono = fieldBool(item, "mono") != nullptr &&
                                          *fieldBool(item, "mono");
                        out.push_back(degradeToText(item, text, mono));
                    }
                }
            }
            for (const ItemPtr& child : flattenChildrenOf(item)) {
                std::vector<ItemPtr> adapted = adaptItemImpl(*child, caps, report, depth + 1);
                out.insert(out.end(), std::make_move_iterator(adapted.begin()),
                           std::make_move_iterator(adapted.end()));
            }
            return out;
        }

        case AdaptRule::LastChild: {
            if (report) {
                report->note(kindName + " 不支持，保留最后一个子块");
            }
            if (!item.children.empty()) {
                return adaptItemImpl(*item.children.back(), caps, report, depth + 1);
            }
            return out;
        }

        case AdaptRule::GlyphText: {
            // 图标名在模型里按各 kind 的字段名存在（Icon 是 name，Button 是 icon）
            std::string text;
            if (const std::string* glyph = fieldString(item, "glyph")) {
                text = *glyph;
            }
            if (text.empty()) {
                if (const std::string* name = fieldString(item, "name")) {
                    text = *name;
                } else if (const std::string* icon = fieldString(item, "icon")) {
                    text = *icon;
                }
            }
            const std::string* colorField = fieldString(item, "color");
            const std::string  color      = colorField != nullptr ? *colorField : "normal";
            if (!text.empty()) {
                out.push_back(degradeToText(item, text, true, "body", color));
            } else if (!item.fallback.empty()) {
                out.push_back(degradeToText(item, item.fallback, false, "caption", "hint"));
            } else if (report) {
                report->note(kindName + " 不支持且没有 glyph/name，跳过");
            }
            return out;
        }

        case AdaptRule::AltText: {
            const TextValue* alt = textFieldOf(item, "alt");
            const std::string text = alt != nullptr ? alt->resolve() : std::string();
            const std::string* colorField = fieldString(item, "color");
            const std::string  color      = colorField != nullptr ? *colorField : "normal";
            if (!text.empty()) {
                out.push_back(degradeToText(item, text, false, "body", color));
            } else if (!item.fallback.empty()) {
                out.push_back(degradeToText(item, item.fallback, false, "caption", "hint"));
            } else if (report) {
                report->note(kindName + " 不支持且没有 alt，跳过");
            }
            return out;
        }

        case AdaptRule::Skip:
        case AdaptRule::PlainTextMono:
        default: {
            std::string text = item.fallback;
            if (text.empty()) {
                text = plainTextItem(item, 0);
            }
            const std::string* colorField = fieldString(item, "color");
            const std::string  color      = colorField != nullptr ? *colorField : "normal";
            if (!text.empty()) {
                if (report) {
                    report->note(kindName + " 不支持，退成文本");
                }
                out.push_back(degradeToText(item, text, true, "body", color));
            } else if (report) {
                report->note(kindName + " 不支持且没有可显示的文本，跳过");
            }
            return out;
        }
    }
}

std::vector<ItemPtr> adaptList(const std::vector<ItemPtr>& items, const Capabilities& caps,
                               AdaptReport* report, const int depth) {
    std::vector<ItemPtr> out;
    for (const ItemPtr& item : items) {
        std::vector<ItemPtr> adapted = adaptItemImpl(*item, caps, report, depth);
        out.insert(out.end(), std::make_move_iterator(adapted.begin()),
                   std::make_move_iterator(adapted.end()));
    }
    return out;
}

} // namespace

void AdaptReport::note(std::string message) {
    notes.push_back(std::move(message));
}

AdaptRule adaptRuleOf(const std::string_view kind) {
    // 客户端块优先（规则由客户端定义提供）
    if (const ClientBlockMeta* meta = clientDefinition().metaOf(kind); meta != nullptr) {
        return meta->rule;
    }
    for (const gen::AdaptRuleEntry& entry : gen::kAdaptRules) {
        if (detail::iequals(entry.kind, kind)) {
            return entry.rule;
        }
    }
    return AdaptRule::Terminal;
}

std::vector<ItemPtr> adaptItem(const Item& item, const Capabilities& caps, AdaptReport* report) {
    return adaptItemImpl(item, caps, report, 0);
}

std::vector<ItemPtr> adaptBlocks(const std::vector<ItemPtr>& items, const Capabilities& caps,
                                 AdaptReport* report) {
    return adaptList(items, caps, report, 0);
}

Document adaptDocument(const Document& doc, const Capabilities& caps, AdaptReport* report) {
    Document out;
    out.title    = doc.title;
    out.subtitle = doc.subtitle;
    out.blocks   = adaptList(doc.blocks, caps, report, 0);
    return out;
}

} // namespace ui
} // namespace pluginxx
