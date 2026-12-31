// 插件界面描述层的规范模型（Dart 绑定，schema v1）
//
// 与 C++ 绑定（include/pluginxx/ui/item.h）一一对应：字段名、默认值、解析规则都
// 保持一致，两端由 fixtures/ 下的同一批夹具约束。
//
// 三条约定（与 C++ 侧相同）：
// - 只描述"界面上有什么"，不含渲染概念（没有终端转义、没有像素精度要求）；
// - JSON 片段（动作参数、控件值）保留原值（Dart 里就是 `Object?`）；
// - 尺寸只有一个单位 u：GUI 1u = 1 逻辑像素，终端按客户端的 `cell` 换算成列/行。
//
// 组件全集与字段见生成的 docs/ui-schema.md（源：schema/ui.def.json）。

part 'gen/model.g.dart';

/// 尺寸取值的四种形态
enum SizeMode {
  /// 数值（u）
  value,

  /// 由内容决定
  auto,

  /// 占直接父容器可分配空间的比例
  percent,

  /// 值表达式（`{"kind": ...}` 节点）：GUI 侧由客户端每帧求值，终端侧可忽略（按 auto）
  expr,
}

/// 尺寸取值：数值（u）/ `auto` / `{ "percent": n }` / `{ "kind": ... }` 值表达式
class SizeValue {
  const SizeValue.value(this.value)
      : mode = SizeMode.value,
        expr = null;

  const SizeValue.auto()
      : mode = SizeMode.auto,
        value = 0,
        expr = null;

  const SizeValue.percent(this.value)
      : mode = SizeMode.percent,
        expr = null;

  const SizeValue.expr(this.expr)
      : mode = SizeMode.expr,
        value = 0;

  final SizeMode mode;
  final double value;

  /// 值表达式的原始 JSON（只在 [SizeMode.expr] 时有意义；客户端用值表达式引擎求值）
  final Object? expr;

  bool get isAuto => mode == SizeMode.auto;
  bool get isPercent => mode == SizeMode.percent;
  bool get isValue => mode == SizeMode.value;
  bool get isExpr => mode == SizeMode.expr;

  static const SizeValue autoValue = SizeValue.auto();
}

/// 值字段：字面量（数字 / 布尔 / 字符串 / 数组 / 颜色串 / `{"percent":n}`）或**值表达式节点**（`{"kind": …}`）
///
/// 这是"值位置"的统一表示：尺寸用 [SizeValue]（多一个 `auto`/`percent` 语义），
/// 其余数值 / 布尔 / 文本值字段都用它。表达式由客户端求值（终端侧可忽略，按字面量缺省处理）。
class ValueField {
  const ValueField(this.raw);

  /// 原始 JSON（字面量或节点）
  final Object? raw;

  static const ValueField none = ValueField(null);

  bool get isEmpty => null == raw;

  /// 是不是值表达式节点（带 `kind` 的对象）
  bool get isExpr => raw is Map && (raw as Map)['kind'] is String;

  /// 数值（字面量不是数字时给 0；表达式要客户端求值后再取）
  double get number => raw is num ? (raw as num).toDouble() : 0;

  /// 开关（布尔字面量；数字按非 0；其它按"有值"）
  bool get flag {
    final Object? value = raw;
    if (value is bool) {
      return value;
    }
    if (value is num) {
      return value != 0;
    }
    if (value is String) {
      return value.isNotEmpty;
    }
    return null != value;
  }

  /// `[x, y]`（缺的补 0）；数字按两轴同值
  double axisValue(int index) {
    final Object? value = raw;
    if (value is num) {
      return value.toDouble();
    }
    if (value is List && index < value.length && value[index] is num) {
      return (value[index] as num).toDouble();
    }
    return 0;
  }
}

/// 四边数值（内边距 / 外边距）
class Edges {
  const Edges({this.left = 0, this.top = 0, this.right = 0, this.bottom = 0});

  const Edges.all(double v) : left = v, top = v, right = v, bottom = v;

  const Edges.axis(double horizontal, double vertical)
      : left = horizontal,
        top = vertical,
        right = horizontal,
        bottom = vertical;

  final double left;
  final double top;
  final double right;
  final double bottom;

  bool get isZero => 0 == left && 0 == top && 0 == right && 0 == bottom;

  static const Edges zero = Edges();
}

/// 文本取值：字面字符串 / `{ key, fallback, args }` / **值表达式**（`{"kind": …}`）
///
/// 客户端优先按 [key] 取自己的语言表，取不到用 [fallback]（再取不到用 key 原文）；
/// [args] 是 `{n: 3}` 这类命名占位参数，用于替换文本里的 `{n}`；
/// 写成值表达式时（[expr] 非空）客户端每帧求值后再当文本用，[fallback] 只在求值失败时兜底。
class TextValue {
  const TextValue({
    this.key = '',
    this.fallback = '',
    this.args,
    this.expr,
  });

  const TextValue.of(String text)
      : key = '',
        fallback = text,
        args = null,
        expr = null;

  const TextValue.ofExpr(Object? node)
      : key = '',
        fallback = '',
        args = null,
        expr = node;

  final String key;
  final String fallback;
  final Object? args;

  /// 值表达式节点的原始 JSON（非空时以它为准）
  final Object? expr;

  bool get isExpr => null != expr;

  bool get isEmpty => !isExpr && key.isEmpty && fallback.isEmpty;
  bool get isNotEmpty => !isEmpty;
  bool get hasKey => key.isNotEmpty;

  /// 解析成最终文本（缺键 → fallback → key 原文，最后做 `{n}` 占位替换）
  String resolve({String Function(String key)? lookup}) {
    String out = '';
    if (null != lookup && key.isNotEmpty) {
      out = lookup(key);
    }
    if (out.isEmpty) {
      out = fallback.isEmpty ? key : fallback;
    }
    return _applyArgs(out, args);
  }

  static String _applyArgs(String text, Object? args) {
    if (text.isEmpty || args is! Map || args.isEmpty) {
      return text;
    }
    final StringBuffer out = StringBuffer();
    int index = 0;
    while (index < text.length) {
      final int open = text.indexOf('{', index);
      if (open < 0) {
        out.write(text.substring(index));
        break;
      }
      final int close = text.indexOf('}', open + 1);
      if (close < 0) {
        out.write(text.substring(index));
        break;
      }
      final String name = text.substring(open + 1, close);
      final bool valid = name.isNotEmpty &&
          RegExp(r'^[A-Za-z0-9_]+$').hasMatch(name);
      if (!valid || !args.containsKey(name)) {
        // 不是占位或没有这个参数：原样保留
        out.write(text.substring(index, open + 1));
        index = open + 1;
        continue;
      }
      out.write(text.substring(index, open));
      out.write(stringifyValue(args[name]));
      index = close + 1;
    }
    return out.toString();
  }

  static const TextValue empty = TextValue();
}

/// 值 → 文本（占位替换与字符串插值共用；与 C++ 侧规则一致）
String stringifyValue(Object? value) {
  if (null == value) {
    return '';
  }
  if (value is String) {
    return value;
  }
  if (value is bool) {
    return value ? 'true' : 'false';
  }
  if (value is num) {
    return formatNumber(value.toDouble());
  }
  return value.toString();
}

/// 数值格式化（两端一致）：整数不带小数点，小数最多两位并去掉尾随 0
String formatNumber(double value) {
  if (value.isNaN || value.isInfinite) {
    return '0';
  }
  if (value == value.roundToDouble() && value.abs() < 1e15) {
    return value.toInt().toString();
  }
  String text = value.toStringAsFixed(2);
  while (text.endsWith('0')) {
    text = text.substring(0, text.length - 1);
  }
  if (text.endsWith('.')) {
    text = text.substring(0, text.length - 1);
  }
  return text == '-0' ? '0' : text;
}

/// 动作类型
enum ActionKind {
  none,

  /// 调用一个能力：短名回自己、`plugin.<插件id>.<名字>` 找那个插件、`<客户端>.*` 找应用
  call,

  /// 跳转到一个插件页面（`ext://<插件id>/<内容 id>`）
  route,
}

/// 动作：`call`（调能力）/ `route`（跳转）/ `none`
class UiAction {
  const UiAction({
    this.kind = ActionKind.none,
    this.name = '',
    this.route = '',
    this.args,
    this.timeoutMs = 0,
  });

  final ActionKind kind;

  /// `call` 的能力名（短名 / `plugin.<插件id>.<名字>` / `<客户端>.*`）
  final String name;
  final String route;
  final Object? args;

  /// `call` 的等待上限（毫秒）；0 = 不额外收紧（由应用声明与实现者决定）
  final int timeoutMs;

  bool get isEmpty => kind == ActionKind.none;
  bool get isNotEmpty => !isEmpty;

  /// 这次调用的目标是不是应用的能力（`<客户端命名空间>.*`）
  ///
  /// 命名空间由客户端在安装客户端定义时给出（见 `installClientDefinition`）；
  /// 没安装时一律不算应用能力。
  bool get isHostCall =>
      kind == ActionKind.call &&
      uiHostNamespace.isNotEmpty &&
      name.startsWith('$uiHostNamespace.');

  /// 这次调用是不是指向别的插件（`plugin.<插件id>.` 且不是自己）
  bool callsOtherPlugin(String selfPluginId) =>
      kind == ActionKind.call &&
      name.startsWith('plugin.') &&
      !name.startsWith('plugin.$selfPluginId.');

  static const UiAction none = UiAction();
}

/// 客户端命名空间：能力名 / 变量名 / 块名前缀
///
/// 由客户端在 `installClientDefinition` 时设置（例如 `demo`）。
/// 没有安装客户端定义时为空串：带命名空间的块按外来块忽略，`<名字>.` 也不再算应用能力。
String uiHostNamespace = '';

/// 控件候选项（`buttons` / `select`）
class ControlOption {
  const ControlOption({required this.value, required this.label, this.color = ''});

  final Object? value;
  final TextValue label;
  final String color;
}

/// 阈值（达到该值起用对应语义色）
class Threshold {
  const Threshold({required this.at, required this.color});

  final double at;
  final String color;
}

/// 表格列
class TableColumn {
  const TableColumn({
    this.title = TextValue.empty,
    this.align = 'start',
    this.width = SizeValue.autoValue,
    this.color = '',
  });

  final TextValue title;
  final String align;
  final SizeValue width;
  final String color;
}

/// 表格单元格
class TableCell {
  const TableCell({this.text = TextValue.empty, this.color = '', this.action});

  final TextValue text;
  final String color;
  final UiAction? action;
}

/// 键值对
class KeyValuePair {
  const KeyValuePair({
    this.key = TextValue.empty,
    this.value = TextValue.empty,
    this.kColor = '',
    this.vColor = '',
  });

  final TextValue key;
  final TextValue value;
  final String kColor;
  final String vColor;
}

/// 树节点
class TreeNode {
  const TreeNode({
    this.label = TextValue.empty,
    this.color = '',
    this.action,
    this.children = const <TreeNode>[],
  });

  final TextValue label;
  final String color;
  final UiAction? action;
  final List<TreeNode> children;

  /// 展开后的节点总数（含自身）
  int get count =>
      1 + children.fold<int>(0, (int sum, TreeNode child) => sum + child.count);
}

/// 列表项（`ListViewBase.items` / `ListView.items` 的元素）
///
/// 它是**数据**而不是块：没有 `kind`、不能带子块。列表项的外观由客户端统一决定
/// （列表：图片/图标 + 主标题 + 副标题 + 右侧文字；网格：封面 + 标题）。
class ListItem {
  const ListItem({
    this.id = '',
    this.title = TextValue.empty,
    this.subtitle = TextValue.empty,
    this.trailing = TextValue.empty,
    this.image = '',
    this.icon = '',
    this.color = 'normal',
    this.selected = false,
    this.path = '',
    this.isDir = false,
    this.data,
    this.custom = const <ItemData>[],
    this.action,
  });

  /// 稳定标识（动作参数里作为 `itemId` 带上；编辑保存 / 批量删除用它认出哪一项）
  final String id;
  final TextValue title;
  final TextValue subtitle;
  final TextValue trailing;

  /// 前置图片：`cover`（当前歌曲封面）或相对插件目录的路径（取不到就留空）
  final String image;

  /// 前置图标（插件自己带的 svg 相对路径）；与 [image] 同时给时 [image] 优先
  final String icon;

  /// 主标题的语义色
  final String color;

  /// 是否高亮（只由插件给的数据决定，客户端不做点击自动高亮）
  final bool selected;

  /// 这一项对应的路径 / 身份（目录列表用它，动作参数里原样回带）
  final String path;

  /// 是不是目录项（目录列表用它决定图标与展开行为）
  final bool isDir;

  /// 附加数据（可为空）
  ///
  /// **通用载体**：客户端自己为这一项定义的对象放这里（例如某一项对应的业务数据）。
  /// 解析与序列化都原样往返，库不解释内容；也不要为了让某个客户端方便而往
  /// [ListItem] 上加项目专用字段（依赖库只放通用内容，见 README「只放通用内容」）。
  final Object? data;

  /// 自定义内容：非空时**整项内容**由这些块画（行内自动插入的编辑 / 多选 / 拖拽按钮不受影响）
  final List<ItemData> custom;

  final UiAction? action;
}

/// 菜单项（`ListView.menu` / `ListView.itemMenu` 的元素）
///
/// 同样是数据：点击后客户端按 [action] 派发（带 `index` / `itemId` / `item`）。
class MenuItem {
  const MenuItem({this.title = TextValue.empty, this.icon = '', this.action});

  final TextValue title;

  /// 图标（插件目录里的 svg 相对路径）
  final String icon;
  final UiAction? action;
}

/// 组件级别
enum BlockLevel {
  /// 两个渲染目标都必须实现
  core,

  /// 允许客户端不实现（按适配规则降级）
  optional,

  /// 客户端专属（`<client>.<Name>`）
  client,
}

/// 适配规则（客户端不支持某个块时怎么降级）
enum AdaptRule {
  /// 收敛终点（Text）
  terminal,

  /// 该节点的纯文本，包成 Text(mono=true)
  plainTextMono,

  /// 展开子节点
  flatten,

  /// 跳过
  skip,

  /// 保留最后一个子节点
  lastChild,

  /// Text(glyph)（无 glyph 则跳过）
  glyphText,

  /// Text(alt)（无 alt 则跳过）
  altText,
}

/// 组件的元信息
class BlockMeta {
  const BlockMeta(this.kind, this.level, this.client, this.rule);

  final String kind;
  final BlockLevel level;

  /// 客户端专属组件的归属（其余为空）
  final String client;
  final AdaptRule rule;
}

/// 一个组件项（基类）：公共字段 + 按 kind 拆分的子类（见 `gen/model.g.dart`）
///
/// - 公共字段（所有块都有）：`id` / `fallback` / `foreign` / `known` / `visible` / `action` / `children`；
/// - `children` 是子块容器（单块容器的 child 也放这里，最多一项）；
/// - 各 kind 自己的字段在它的子类里（成员名 = JSON 字段名），用 `switch (item)` 或
///   `item is TextItem` 这样取；
/// - **字段全部 `final`**：解析时直接交给构造函数赋值（默认值都是 const 对象），构造后不再改；
///   要改某个字段就造一份新的（子类的 `copyWith`）。这样共享同一份模型的地方不会互相影响。
sealed class ItemData {
  const ItemData({
    this.id = '',
    this.known = true,
    this.foreign = false,
    this.children = const <ItemData>[],
    this.visible = ValueField.none,
    this.action,
    this.fallback = '',
  });

  /// 组件类型（规范名；解析时忽略大小写）
  String get kind;

  /// 组件标识（控件必填；其它组件可选）
  final String id;

  /// 解析结果是否被识别（false = 未知组件 → 走 fallback）
  final bool known;

  /// 是不是别的客户端的块（`<其它客户端>.<名字>`）
  ///
  /// 这类内容是“不是给我的”，适配时整块丢弃（不走 fallback，也不展开子块）。
  final bool foreign;

  /// 子块（单块容器的 `child` 也存在这里，最多一项）
  ///
  /// 默认是 `const` 空表：绝大多数块没有子块，每个对象建一张空表白占 32 字节。
  /// 解析与适配都是算好一份新表再交给构造 / `copyWith`，不要往这张默认表里加东西。
  final List<ItemData> children;

  /// `visible`：布尔字面量或值表达式；求值为假时客户端不画这一块
  final ValueField visible;

  /// 整块可点（schema 的 commonFields 里的 action）
  final UiAction? action;

  /// 客户端不认识这个块时显示的文本
  final String fallback;

  /// 结构完全相同的副本
  ItemData clone();

  /// 改几个字段的副本（公共字段部分；子类生成的 `copyWith` 多出本 kind 自己的字段）
  ///
  /// 可空字段传 `null` 表示不改（要清空就直接构造新的对象）。
  ItemData copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
  });

  /// 是否列表块（两个列表块的交互在项上，不算整块可点）
  bool get isListKind => this is ListViewBaseItem || this is ListViewItem;

  /// 手势 / 指针 / 鼠标块的回调动作（字段名 → 动作；没写的是 null）
  ///
  /// 只有三个手势块有回调；其它块是空表。生成子类里重写它。
  Map<String, UiAction?> get gestureActions => const <String, UiAction?>{};

  /// 是否含可交互内容（控件 / 带动作的可点组件 / 写了回调的手势块）
  bool get interactive =>
      this is ControlItem ||
      isListKind ||
      (action?.isNotEmpty ?? false) ||
      gestureActions.values.any((UiAction? a) => a?.isNotEmpty ?? false);
}

/// 一份界面内容：可选包装 + 块数组
class UiDocument {
  UiDocument({this.title = TextValue.empty, this.subtitle = TextValue.empty});

  TextValue title;
  TextValue subtitle;
  List<ItemData> blocks = <ItemData>[];

  bool get isEmpty => blocks.isEmpty && title.isEmpty && subtitle.isEmpty;
}
