#pragma once

/// 客户端专属块：定义与安装
///
/// 库本身只认描述层概念。`<客户端>.<块名>` 这类块由客户端在自己的仓库里声明
/// （一份定义文件生成 C++ / Dart 两张表）。字段按定义里的类型放进通用容器
/// （[Item::client]），库负责解析、回写、适配与纯文本；别的客户端的块整块忽略。
///
/// 用法（客户端初始化时调一次）：
/// ```cpp
/// ClientDefinition definition;
/// definition.host = std::string(musicxx::ui::gen::kClientNamespace);
/// definition.blocks.assign(std::begin(musicxx::ui::gen::kClientBlocks),
///                          std::end(musicxx::ui::gen::kClientBlocks));
/// for (std::size_t i = 0; i < musicxx::ui::gen::kClientEnumCount; ++i) {
///     definition.enums[std::string(musicxx::ui::gen::kClientEnums[i].name)]
///         .push_back(std::string(musicxx::ui::gen::kClientEnums[i].value));
/// }
/// installClientDefinition(std::move(definition));
/// ```
#include "pluginxx/ui/capabilities.h"
#include "pluginxx/ui/item.h"

#include <utilxx_base/json.h>

#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace pluginxx {
namespace ui {

/// 客户端块的纯文本配方：库不知道块里的字段含义，只能按声明的方式取文本
enum class ClientPlainTextKind : std::uint8_t {
    None     = 0, ///< 不出文本（整块不占位）
    Fallback = 1, ///< 用块上的 `fallback`
    Items    = 2, ///< 按列表项出文本（`listItems` 字段）
    Blocks   = 3, ///< 按指定字段里的子块出文本
};

/// 一个字段的声明（由客户端的定义文件生成）
struct ClientFieldMeta {
    std::string_view name;     ///< JSON 字段名
    std::string_view type;     ///< text / string / bool / int / float / size / edges /
                               ///< color / enum:<名字> / action / value / items / item /
                               ///< listItems / menuItems / json
    std::string_view enumName; ///< `enum:<名字>` 里的名字（其它类型为空）
    std::string_view def;      ///< 缺省值的文本形式（true / false / 数值 / 枚举取值；空 = 无）
};

/// 一个客户端专属块的元信息（由客户端的定义文件生成）
struct ClientBlockMeta {
    std::string_view    kind;              ///< 规范名（`<客户端>.<名字>`）
    std::string_view    client;            ///< 归属的客户端（与 ClientDefinition::host 一致）
    AdaptRule           rule = AdaptRule::PlainTextMono; ///< 不支持它时怎么降级
    std::string_view    flattenFrom;       ///< `flatten` 时展开哪个字段里的子块（空 = children）
    ClientPlainTextKind plainText = ClientPlainTextKind::Fallback; ///< 纯文本配方
    std::string_view    plainTextField;    ///< Items / Blocks 取哪个字段
    std::string_view    noBind;            ///< 不参与变量绑定的字段（逗号分隔）
    const ClientFieldMeta* fields = nullptr; ///< 字段声明（解析与回写按它来）
    std::size_t            fieldCount = 0;   ///< 字段数量
};

/// 追加的枚举取值（枚举名 / 取值）
struct ClientEnumValue {
    std::string_view name;
    std::string_view value;
};

/// 客户端专属块的定义（一个进程只装一份）
class ClientDefinition {
public:
    /// 本客户端的命名空间（能力名 / 变量名 / 块名前缀，例如 `musicxx`）
    std::string host;

    /// 块表（保持定义文件里的顺序）
    std::vector<ClientBlockMeta> blocks;

    /// 追加的枚举取值（枚举名 → 取值）
    std::map<std::string, std::vector<std::string>, std::less<>> enums;

    /// 按名字取块元信息（忽略大小写）
    const ClientBlockMeta* metaOf(std::string_view kind) const;

    /// 这个块是不是本客户端的
    bool owns(std::string_view kind) const;

    /// 是不是别的客户端的块（带命名空间、且不是本客户端的）
    ///
    /// 这类内容是“不是给我的”，适配时整块忽略；本客户端命名空间里的未知块仍按
    /// “未识别组件”处理（可能是版本不一致）。
    bool isForeign(std::string_view kind) const;

    /// 取一个枚举的全部取值（基础取值 + 追加取值）
    std::vector<std::string> enumValues(
        std::string_view                name,
        const std::vector<std::string>& base
    ) const;

    /// 某个字段是否不参与变量绑定
    bool noBind(std::string_view kind, std::string_view field) const;
};

/// 安装客户端定义（一个进程装一份；客户端在初始化时调用）
PLUGINXX_UI_API void installClientDefinition(ClientDefinition definition);

/// 卸载客户端定义（测试用）
PLUGINXX_UI_API void clearClientDefinition();

/// 已安装的客户端定义（没装时是空定义，`host` 为空串）
PLUGINXX_UI_API const ClientDefinition& clientDefinition();

/// 是否安装了客户端定义
PLUGINXX_UI_API bool hasClientDefinition();

/// 宿主命名空间（没装时是空串）
PLUGINXX_UI_API std::string_view hostNamespace();

/// 库自己的枚举取值（`textType` / `color` / `alignH` …；名字认不出时返回空）
PLUGINXX_UI_API std::vector<std::string> baseEnumValues(std::string_view name);

} // namespace ui
} // namespace pluginxx
