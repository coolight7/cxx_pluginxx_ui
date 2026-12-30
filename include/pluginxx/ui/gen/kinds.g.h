// 本文件由 tools/gen_ui.dart 生成，请勿手工修改。
// 定义来源：schema/ui.def.json / schema/kit.def.json
#pragma once

// 组件类型枚举（按 kind 拆分的模型用它的数值区分类型；顺序与 gen::kBlockTable 一致）。

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace pluginxx {
namespace ui {

/// 组件类型（内置块按定义文件顺序；另外两个是客户端定义块与未识别块）
enum class BlockKind : std::uint8_t {
    Text = 0,
    Divider = 1,
    Gap = 2,
    Button = 3,
    Block = 4,
    Row = 5,
    Column = 6,
    Expanded = 7,
    Spacer = 8,
    SizedBox = 9,
    Padding = 10,
    Align = 11,
    Collapse = 12,
    Spinner = 13,
    ThemeScope = 14,
    ValueScope = 15,
    GestureDetector = 16,
    GestureListener = 17,
    MouseRegion = 18,
    KV = 19,
    Table = 20,
    Tree = 21,
    Progress = 22,
    Badge = 23,
    Control = 24,
    Markdown = 25,
    Icon = 26,
    Stack = 27,
    Image = 28,
    Sparkline = 29,
    ListViewBase = 30,
    ListView = 31,
    UISlot = 32,
    Client = 33, ///< 客户端定义里的块（`musicxx.*` 等）
    Unknown = 34, ///< 认不出的 kind（走 fallback）
};

/// 内置块的数量（不含 Client / Unknown）
inline constexpr std::size_t kBuiltinBlockKindCount = 33;

/// 内置块的规范名（下标与 BlockKind 数值一致）
inline constexpr std::string_view kBlockKindNames[kBuiltinBlockKindCount] = {
    "Text",
    "Divider",
    "Gap",
    "Button",
    "Block",
    "Row",
    "Column",
    "Expanded",
    "Spacer",
    "SizedBox",
    "Padding",
    "Align",
    "Collapse",
    "Spinner",
    "ThemeScope",
    "ValueScope",
    "GestureDetector",
    "GestureListener",
    "MouseRegion",
    "KV",
    "Table",
    "Tree",
    "Progress",
    "Badge",
    "Control",
    "Markdown",
    "Icon",
    "Stack",
    "Image",
    "Sparkline",
    "ListViewBase",
    "ListView",
    "UISlot",
};

} // namespace ui
} // namespace pluginxx
