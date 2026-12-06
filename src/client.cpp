// 客户端专属块：定义表查询与安装
//
// 解析/回写的分派在 parse.cpp，适配在 adapt.cpp，纯文本在 plain_text.cpp；
// 这里只有“定义表本身”的逻辑（不依赖 JSON 解析，便于单独测试）。
#include "pluginxx/ui/client.h"

#include <utility>

namespace pluginxx {
namespace ui {

namespace {

/// 已安装的定义（一个进程一份）
ClientDefinition& installed() {
    static ClientDefinition definition;
    return definition;
}

bool& installedFlag() {
    static bool flag = false;
    return flag;
}

} // namespace

const ClientBlockMeta* ClientDefinition::metaOf(const std::string_view kind) const {
    if (kind.empty()) {
        return nullptr;
    }
    for (const ClientBlockMeta& block : blocks) {
        if (detail::iequals(block.kind, kind)) {
            return &block;
        }
    }
    return nullptr;
}

bool ClientDefinition::owns(const std::string_view kind) const {
    return metaOf(kind) != nullptr;
}

bool ClientDefinition::isForeign(const std::string_view kind) const {
    const std::size_t dot = kind.find('.');
    if (dot == std::string_view::npos || dot == 0) {
        return false;
    }
    if (owns(kind)) {
        return false;
    }
    return !detail::iequals(kind.substr(0, dot), host);
}

std::vector<std::string> ClientDefinition::enumValues(
    const std::string_view          name,
    const std::vector<std::string>& base
) const {
    std::vector<std::string> out = base;
    const auto it = enums.find(name);
    if (it == enums.end()) {
        return out;
    }
    for (const std::string& value : it->second) {
        bool exists = false;
        for (const std::string& existing : out) {
            if (existing == value) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            out.push_back(value);
        }
    }
    return out;
}

bool ClientDefinition::noBind(
    const std::string_view kind,
    const std::string_view field
) const {
    const ClientBlockMeta* meta = metaOf(kind);
    if (meta == nullptr || meta->noBind.empty() || field.empty()) {
        return false;
    }
    std::string_view rest = meta->noBind;
    while (!rest.empty()) {
        const std::size_t comma = rest.find(',');
        const std::string_view item = comma == std::string_view::npos ? rest : rest.substr(0, comma);
        if (item == field) {
            return true;
        }
        if (comma == std::string_view::npos) {
            break;
        }
        rest = rest.substr(comma + 1);
    }
    return false;
}

void installClientDefinition(ClientDefinition definition) {
    installed() = std::move(definition);
    installedFlag() = true;
}

void clearClientDefinition() {
    installed() = ClientDefinition{};
    installedFlag() = false;
}

const ClientDefinition& clientDefinition() {
    return installed();
}

bool hasClientDefinition() {
    return installedFlag();
}

std::string_view hostNamespace() {
    return installed().host;
}

std::vector<std::string> baseEnumValues(const std::string_view name) {
    std::vector<std::string> out;
    const auto add = [&out](const auto& values) {
        for (const std::string_view value : values) {
            out.emplace_back(value);
        }
    };
    if (name == "textType") {
        add(gen::kEnumTextType);
    } else if (name == "color") {
        add(gen::kEnumColor);
    } else if (name == "alignH") {
        add(gen::kEnumAlignH);
    } else if (name == "alignHV") {
        add(gen::kEnumAlignHV);
    } else if (name == "mainAxis") {
        add(gen::kEnumMainAxis);
    } else if (name == "blockVariant") {
        add(gen::kEnumBlockVariant);
    } else if (name == "buttonVariant") {
        add(gen::kEnumButtonVariant);
    } else if (name == "controlKind") {
        add(gen::kEnumControlKind);
    } else if (name == "listLayout") {
        add(gen::kEnumListLayout);
    } else if (name == "listVariant") {
        add(gen::kEnumListVariant);
    } else if (name == "actionKind") {
        add(gen::kEnumActionKind);
    } else if (name == "sparkStyle") {
        add(gen::kEnumSparkStyle);
    } else if (name == "imageFit") {
        add(gen::kEnumImageFit);
    } else if (name == "axis") {
        add(gen::kEnumAxis);
    } else if (name == "ease") {
        add(gen::kEnumEase);
    } else if (name == "hitTestBehavior") {
        add(gen::kEnumHitTestBehavior);
    } else if (name == "mouseCursor") {
        add(gen::kEnumMouseCursor);
    }
    return out;
}

} // namespace ui
} // namespace pluginxx
