//
// 客户端专属块：定义与安装。
//
// 库本身只认描述层概念；`<客户端>.<块名>` 这类块由客户端在自己的仓库里声明
// （一份定义文件生成 C++ / Dart 两张表）。字段按定义里的类型放进通用容器
// （`ItemData.client` / `Item::client`），库负责解析、回写、适配与纯文本。
// 别的客户端的块整块忽略。
import 'model.dart';

/// 一个字段的声明（由客户端的定义文件生成）
class ClientFieldMeta {
  const ClientFieldMeta({
    required this.name,
    required this.type,
    this.enumName = '',
    this.def = '',
  });

  /// JSON 字段名
  final String name;

  /// 字段类型（与定义文件一致：`text` / `string` / `bool` / `int` / `float` /
  /// `size` / `edges` / `color` / `enum:<名字>` / `action` / `value` /
  /// `items` / `item` / `listItems` / `menuItems` / `json`）
  final String type;

  /// `enum:<名字>` 里的名字（其它类型为空）
  final String enumName;

  /// 缺省值的文本形式（`true` / `false` / 数值 / 枚举取值；空 = 没有缺省值）
  final String def;

  /// 是不是 `enum:<名字>`
  bool get isEnum => type.startsWith('enum:');
}

/// 客户端块的纯文本配方：库不知道块里的字段含义，只能按声明的方式取文本
enum ClientPlainTextKind {
  /// 不出文本（整块不占位）
  none,

  /// 用块上的 `fallback`
  fallback,

  /// 按列表项出文本（`listItems` 字段）
  items,

  /// 按指定字段里的子块出文本
  blocks,
}

/// 一个客户端专属块的元信息（由客户端的定义文件生成）
class ClientBlockMeta {
  const ClientBlockMeta({
    required this.kind,
    required this.client,
    required this.rule,
    this.fields = const <ClientFieldMeta>[],
    this.flattenFrom = '',
    this.plainText = ClientPlainTextKind.fallback,
    this.plainTextField = '',
    this.noBindFields = const <String>[],
  });

  /// 规范名（`<客户端>.<名字>`）
  final String kind;

  /// 归属的客户端（与 [ClientDefinition.host] 一致）
  final String client;

  /// 客户端不支持它时的降级规则
  final AdaptRule rule;

  /// 字段声明（解析与回写按它来）
  final List<ClientFieldMeta> fields;

  /// `flatten` 时展开哪个字段里的子块（空 = `children`）
  final String flattenFrom;

  /// 纯文本配方
  final ClientPlainTextKind plainText;

  /// [ClientPlainTextKind.items] / [ClientPlainTextKind.blocks] 取哪个字段
  final String plainTextField;

  /// 不参与变量绑定的字段（例如“每帧求值”的参数：绑定会把它当文本换掉）
  final List<String> noBindFields;

  /// 按名字取字段声明
  ClientFieldMeta? fieldOf(String name) {
    for (final ClientFieldMeta field in fields) {
      if (field.name == name) {
        return field;
      }
    }
    return null;
  }
}

/// 客户端专属块的定义（一个进程只装一份）
class ClientDefinition {
  ClientDefinition({
    required this.host,
    List<ClientBlockMeta> blocks = const <ClientBlockMeta>[],
    Map<String, List<String>> enums = const <String, List<String>>{},
  }) : blocks = <String, ClientBlockMeta>{
         for (final ClientBlockMeta block in blocks) block.kind.toLowerCase(): block,
       },
       enums = <String, List<String>>{
         for (final MapEntry<String, List<String>> entry in enums.entries)
           entry.key: List<String>.unmodifiable(entry.value),
       };

  /// 本客户端的命名空间（能力名 / 变量名 / 块名前缀，例如 `demo`）
  final String host;

  /// 块名（小写）→ 元信息
  final Map<String, ClientBlockMeta> blocks;

  /// 追加的枚举取值（枚举名 → 取值；例如 `color` 追加会话角色色）
  ///
  /// `color` 追加的取值对基础组件的 `color` 字段同样有效；其它枚举名只作用于客户端块的字段。
  final Map<String, List<String>> enums;

  /// 按名字取块元信息（忽略大小写）
  ClientBlockMeta? metaOf(String kind) => blocks[kind.toLowerCase()];

  /// 这个块是不是本客户端的
  bool owns(String kind) => blocks.containsKey(kind.toLowerCase());

  /// 是不是别的客户端的块（带命名空间、且不是本客户端的）
  ///
  /// 这类内容是“不是给我的”，适配时整块忽略；本客户端命名空间里的未知块仍按
  /// “未识别组件”处理（可能是版本不一致）。
  bool isForeign(String kind) {
    final int dot = kind.indexOf('.');
    if (dot <= 0) {
      return false;
    }
    if (owns(kind)) {
      return false;
    }
    return kind.substring(0, dot).toLowerCase() != host.toLowerCase();
  }

  /// 取一个枚举的全部取值（基础取值 + 追加取值）
  List<String> enumValues(String name, List<String> base) {
    final List<String>? extra = enums[name];
    if (null == extra || extra.isEmpty) {
      return base;
    }
    return <String>[...base, ...extra];
  }
}

ClientDefinition? _installed;

/// 已安装的客户端定义（没有安装时为 null）
ClientDefinition? get installedClientDefinition => _installed;

/// 安装客户端定义（一个进程装一份；客户端在初始化时调用）
void installClientDefinition(ClientDefinition definition) {
  _installed = definition;
  uiHostNamespace = definition.host;
}

/// 卸载客户端定义（测试用）
void clearClientDefinition() {
  _installed = null;
  uiHostNamespace = '';
}
