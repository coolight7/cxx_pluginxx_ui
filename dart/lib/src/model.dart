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

  /// 调用一个能力：短名回自己、`plugin.<插件id>.<名字>` 找那个插件、`musicxx.*` 找应用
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

  /// `call` 的能力名（短名 / `plugin.<插件id>.<名字>` / `musicxx.*`）
  final String name;
  final String route;
  final Object? args;

  /// `call` 的等待上限（毫秒）；0 = 不额外收紧（由应用声明与实现者决定）
  final int timeoutMs;

  bool get isEmpty => kind == ActionKind.none;
  bool get isNotEmpty => !isEmpty;

  /// 这次调用的目标是不是应用的能力（`<宿主命名空间>.*`）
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

/// 宿主（客户端）命名空间：能力名 / 变量名 / 块名前缀
///
/// 由客户端在 `installClientDefinition` 时设置（`musicxx` / `agentxx` …）。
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

/// 一个组件项（各组件只使用与自己相关的字段）
class ItemData {
  ItemData({this.kind = 'Text'});

  /// 组件类型（规范名；解析时忽略大小写）
  String kind;

  /// 组件标识（控件必填；其它组件可选）
  String id = '';

  /// 解析结果是否被识别（false = 未知组件 → 走 fallback）
  bool known = true;

  /// 是不是别的客户端的块（`<其它客户端>.<名字>`）
  ///
  /// 这类内容是“不是给我的”，适配时整块丢弃（不走 fallback，也不展开子块）。
  bool foreign = false;

  // ---- 文本与排版 ----
  TextValue text = TextValue.empty;
  String textType = 'body';
  String color = 'normal';
  bool bold = false;
  bool dim = false;
  bool mono = false;
  bool wrap = true;
  int maxLines = 0;
  String align = 'start';
  String vertical = 'center';
  String main = 'start';
  String cross = 'start';

  // ---- 尺寸与留白 ----
  SizeValue size = SizeValue.autoValue;
  SizeValue width = SizeValue.autoValue;
  SizeValue height = SizeValue.autoValue;
  SizeValue keyWidth = SizeValue.autoValue;
  double aspect = 0;
  double radius = 0;

  /// `Image.blur`：模糊强度（sigma，逻辑像素；0 = 不模糊）
  double blur = 0;

  /// `Image.opacity`：不透明度（0~1；1 = 完全不透明）
  double opacity = 1;
  String fit = 'contain';
  int flex = 1;

  bool hasGap = false;
  SizeValue gap = SizeValue.autoValue;
  bool hasPadding = false;
  Edges padding = Edges.zero;
  bool hasMargin = false;
  Edges margin = Edges.zero;

  List<ItemData> children = <ItemData>[];

  /// `ThemeScope.data`：子树样式的原始 JSON
  ///
  /// 单块容器的 `child` 也存在 [children] 里（最多一项）；这里是容器自己的附加数据。
  /// **通用载体**：含义由客户端定义（musicxx 的配色规格在 `lib/src/ui_theme.dart`），
  /// 解析与序列化都原样往返，库不解释内容。
  Object? themeData;

  // ---- 按钮 / 图标 ----
  TextValue label = TextValue.empty;
  String variant = '';
  String icon = '';
  String glyph = '';
  bool disabled = false;

  /// `Button.highlight`：选中态（默认否）
  bool highlight = false;

  // ---- 内容块 / 折叠 ----
  TextValue title = TextValue.empty;
  bool expanded = true;

  // ---- 键值 / 表格 / 树 ----
  List<KeyValuePair> pairs = <KeyValuePair>[];
  String sep = ' : ';
  bool header = true;
  List<TableColumn> columns = <TableColumn>[];
  List<List<TableCell>> rows = <List<TableCell>>[];
  bool connector = true;
  List<TreeNode> nodes = <TreeNode>[];

  // ---- 进度 / 趋势 ----
  /// `Progress.value`：数字字面量或值表达式（见 [ValueField]）
  ValueField value = ValueField.none;
  double total = 100;
  String unit = '';
  bool showValue = true;
  List<Threshold> thresholds = <Threshold>[];
  List<double> data = <double>[];
  int glyphHeight = 1;
  String glyphStyle = 'block';
  bool showLast = true;
  List<String> colors = <String>[];

  // ---- 控件 ----
  String control = '';
  TextValue help = TextValue.empty;
  List<ControlOption> options = <ControlOption>[];
  Object? controlValue;
  bool integer = false;
  bool multiline = false;
  bool hasMin = false;
  double minValue = 0;
  bool hasMax = false;
  double maxValue = 0;
  bool hasStep = false;
  double step = 0;

  // ---- Markdown / Diff / Diagram ----
  String markdown = '';
  String path = '';
  String oldStr = '';
  String newStr = '';
  String mermaid = '';

  // ---- 列表块（ListViewBase / ListView）----
  /// 列表项（`items`）
  List<ListItem> items = <ListItem>[];

  /// 空列表提示
  TextValue emptyText = TextValue.empty;

  /// 列表头 / 尾（任意块；对应列表组件的 `headerBuilder` / `footerBuilder`）
  ///
  /// 字段名故意与 `Table.header`（布尔）区分：描述里两者都叫 `header`，模型里不能重名。
  List<ItemData> headerBlocks = <ItemData>[];
  List<ItemData> footerBlocks = <ItemData>[];

  /// 顶部工具条中间的自定义内容（任意块，`ListView` 才有）
  List<ItemData> toolbar = <ItemData>[];

  /// 所有列表项共用的点击动作（项自己的 `action` 优先）
  UiAction? itemAction;

  /// 顶部“更多”菜单（完全由插件定义，组件内置项不显示）
  List<MenuItem> menu = <MenuItem>[];

  /// 每项的菜单（长按 / 右键）
  List<MenuItem> itemMenu = <MenuItem>[];

  /// 列表布局：`auto` / `list` / `grid` / `multiList`
  String layout = 'auto';

  // 列表工具条 / 编辑相关的动作（没写的就不出现对应按钮）
  // refreshAction / loadMoreAction 也给 musicxx.DirListView 用：给了就套下拉刷新 / 上拉加载更多。
  UiAction? editAction;
  UiAction? saveAction;
  UiAction? addAction;
  UiAction? removeAction;
  UiAction? removeCheckedAction;
  UiAction? positionAction;
  UiAction? refreshAction;
  UiAction? loadMoreAction;

  /// 编辑态删除选中项时的确认弹窗标题
  TextValue removeTipTitle = TextValue.empty;

  bool enableCheck = true;
  bool enableDrop = true;
  bool showCount = false;

  // ---- 图片 ----
  String source = 'file';
  String src = '';
  TextValue alt = TextValue.empty;

  // ---- 客户端专属块：musicxx.Shader ----
  String bundle = '';
  Object? shaderArgs;
  double speed = 1;
  int maxFps = 0;
  bool animate = true;
  double resolutionScale = 1;

  // ---- 客户端专属块：动画（musicxx.AnimatedBuilder / musicxx.*Transition）----
  /// 动画作用域的通道表（原始 JSON：名字 → 值表达式节点）
  Object? animValues;

  /// 过渡块的控制值（数字字面量或值表达式）
  ValueField animValue = ValueField.none;

  /// 过渡块的起止值（位移是 `[x, y]`，缩放/旋转是数字；也可以写值表达式）
  ValueField animFrom = ValueField.none;
  ValueField animTo = ValueField.none;
  String axis = 'vertical';
  double axisAlignment = -1;
  String curve = '';

  // ---- 客户端专属块：musicxx.DirListView ----
  /// 当前目录（顶部路径行显示的内容）
  TextValue dirPath = TextValue.empty;

  /// 是否多选（true 时每行尾一个勾选框，变化派发 [selectAction]）
  bool multi = false;

  /// 是否显示顶部路径行
  bool showPath = true;

  /// 路径行 / “上一级”派发的动作
  UiAction? pathAction;

  /// 勾选框变化派发的动作（参数带 `path` 与 `value`）
  UiAction? selectAction;

  // ---- 客户端专属块：musicxx.SongListView ----
  /// 结果还在取（true 时客户端只画列表的加载占位，不看 [items] 与 [emptyText]）
  bool loading = false;

  // ---- 客户端专属块：musicxx.AdaptLayout ----
  /// 竖屏（宽高比 < 1）用的内容
  List<ItemData> columnBody = <ItemData>[];

  /// 横屏用的内容
  List<ItemData> rowBody = <ItemData>[];

  /// 第二栏（可选）
  List<ItemData> columnSecondBody = <ItemData>[];
  List<ItemData> rowSecondBody = <ItemData>[];

  /// 主内容与第二栏的比例（0~1，默认 0.5）
  double rowBodyRatio = 0.5;
  double columnBodyRatio = 0.5;

  // ---- 客户端专属块的字段容器 ----
  ///
  /// 键 = JSON 字段名；值类型由客户端定义里该字段的 `type` 决定：
  /// - `text` → [TextValue]
  /// - `string` / `color` / `enum:*` → `String`
  /// - `bool` → `bool`，`int` / `float` → `num`
  /// - `size` → [SizeValue]，`edges` → [Edges]，`action` → [UiAction]，`value` → [ValueField]
  /// - `items` / `item` → `List<ItemData>`，`listItems` → `List<ListItem>`，
  ///   `menuItems` → `List<MenuItem>`
  /// - `json` → 原始 JSON
  ///
  /// 库只当通用容器携带：字段含义、渲染、回写都由客户端负责。取值用下面这组
  /// `client*` 方法：类型不符时返回默认值（不抛错），与“未知不致命”的解析规则一致。
  Map<String, Object?> client = <String, Object?>{};

  /// 一组子块（`items` / `item` 类型）
  List<ItemData> clientBlocks(String key) {
    final Object? value = client[key];
    return value is List<ItemData> ? value : const <ItemData>[];
  }

  /// 文本
  TextValue clientText(String key) {
    final Object? value = client[key];
    return value is TextValue ? value : TextValue.empty;
  }

  /// 动作
  UiAction? clientAction(String key) {
    final Object? value = client[key];
    return value is UiAction ? value : null;
  }

  /// 尺寸（没写或类型不符时为 null）
  SizeValue? clientSize(String key) {
    final Object? value = client[key];
    return value is SizeValue ? value : null;
  }

  /// 四边数值（没写或类型不符时为 null）
  Edges? clientEdges(String key) {
    final Object? value = client[key];
    return value is Edges ? value : null;
  }

  /// 值字段
  ValueField clientValue(String key) {
    final Object? value = client[key];
    return value is ValueField ? value : ValueField.none;
  }

  /// 列表项
  List<ListItem> clientListItems(String key) {
    final Object? value = client[key];
    return value is List<ListItem> ? value : const <ListItem>[];
  }

  /// 菜单项
  List<MenuItem> clientMenuItems(String key) {
    final Object? value = client[key];
    return value is List<MenuItem> ? value : const <MenuItem>[];
  }

  /// 字符串
  String clientString(String key, [String fallback = '']) {
    final Object? value = client[key];
    return value is String ? value : fallback;
  }

  /// 布尔
  bool clientBool(String key, [bool fallback = false]) {
    final Object? value = client[key];
    return value is bool ? value : fallback;
  }

  /// 数值
  double clientNumber(String key, [double fallback = 0]) {
    final Object? value = client[key];
    return value is num ? value.toDouble() : fallback;
  }

  /// 原始 JSON（`json` 类型的字段）
  Object? clientJson(String key) => client[key];

  // ---- 公共字段 ----
  /// `visible`：布尔字面量或值表达式；求值为假时客户端不画这一块
  ValueField visible = ValueField.none;

  // ---- 动作与兜底 ----
  UiAction? action;
  String fallback = '';

  // ---- 通用块：UISlot（在界面里嵌一个槽位） ----
  /// 要渲染的槽位 id（应用预留的 `musicxx.ui.*` 或插件声明的 `plugin.<插件id>.ui.*`）
  String slot = '';

  /// 传给这个嵌套槽位的上下文（作用域变量 `scope:musicxx.slot.args`）
  Object? slotArgs;

  /// 没有内容时画的块（没写就不占位）
  ItemData? slotFallback;

  // ---- 手势 / 指针 / 鼠标块（GestureDetector / GestureListener / MouseRegion）----
  //
  // 三个块各自只用自己的字段；没写任何回调动作时它们只是透明容器（不拦事件）。
  // 回调动作派发时，客户端会把指针信息合并进动作参数（参数里的 `pointer` 对象）。

  /// 命中行为：deferToChild / opaque / translucent（GestureDetector 与 GestureListener）
  String behavior = 'opaque';

  /// GestureDetector：单击
  UiAction? onTapDown;
  UiAction? onTapUp;
  UiAction? onTapCancel;
  UiAction? onTap;

  /// GestureDetector：双击
  UiAction? onDoubleTapDown;
  UiAction? onDoubleTapCancel;
  UiAction? onDoubleTap;

  /// GestureDetector：长按
  UiAction? onLongPressDown;
  UiAction? onLongPressCancel;
  UiAction? onLongPressStart;
  UiAction? onLongPressMoveUpdate;
  UiAction? onLongPressUp;
  UiAction? onLongPressEnd;
  UiAction? onLongPress;

  /// GestureDetector：右键（secondary tap）
  UiAction? onSecondaryTapDown;
  UiAction? onSecondaryTapUp;
  UiAction? onSecondaryTapCancel;
  UiAction? onSecondaryTap;

  /// GestureDetector：中键（tertiary tap）
  ///
  /// 与单击一样只有按下 / 抬起 / 取消三个过程回调（Flutter 没提供“中键单击完成”这个回调）。
  UiAction? onTertiaryTapDown;
  UiAction? onTertiaryTapUp;
  UiAction? onTertiaryTapCancel;

  /// GestureDetector：按下未抬起时的位置变化
  UiAction? onTapMove;

  /// GestureDetector：右键长按
  UiAction? onSecondaryLongPressDown;
  UiAction? onSecondaryLongPressCancel;
  UiAction? onSecondaryLongPressStart;
  UiAction? onSecondaryLongPressMoveUpdate;
  UiAction? onSecondaryLongPressUp;
  UiAction? onSecondaryLongPressEnd;
  UiAction? onSecondaryLongPress;

  /// GestureDetector：中键长按
  UiAction? onTertiaryLongPressDown;
  UiAction? onTertiaryLongPressCancel;
  UiAction? onTertiaryLongPressStart;
  UiAction? onTertiaryLongPressMoveUpdate;
  UiAction? onTertiaryLongPressUp;
  UiAction? onTertiaryLongPressEnd;
  UiAction? onTertiaryLongPress;

  /// GestureDetector：单向拖动
  ///
  /// 垂直与水平两组同时写时客户端只接一组（与 Flutter 的断言对应）。
  UiAction? onVerticalDragDown;
  UiAction? onVerticalDragStart;
  UiAction? onVerticalDragUpdate;
  UiAction? onVerticalDragEnd;
  UiAction? onVerticalDragCancel;
  UiAction? onHorizontalDragDown;
  UiAction? onHorizontalDragStart;
  UiAction? onHorizontalDragUpdate;
  UiAction? onHorizontalDragEnd;
  UiAction? onHorizontalDragCancel;

  /// GestureDetector：平移
  ///
  /// 与缩放、单向拖动互斥；同时写时客户端按「缩放 > 平移 > 单向拖动」只接一组。
  UiAction? onPanDown;
  UiAction? onPanStart;
  UiAction? onPanUpdate;
  UiAction? onPanEnd;
  UiAction? onPanCancel;

  /// GestureDetector：缩放
  UiAction? onScaleStart;
  UiAction? onScaleUpdate;
  UiAction? onScaleEnd;

  /// GestureDetector：压感（只在支持压感的屏幕上有事件）
  UiAction? onForcePressStart;
  UiAction? onForcePressPeak;
  UiAction? onForcePressUpdate;
  UiAction? onForcePressEnd;

  /// GestureListener：原始指针事件
  UiAction? onPointerDown;
  UiAction? onPointerMove;
  UiAction? onPointerUp;
  UiAction? onPointerCancel;
  UiAction? onPointerHover;
  UiAction? onPointerSignal;
  UiAction? onPointerPanZoomStart;
  UiAction? onPointerPanZoomUpdate;
  UiAction? onPointerPanZoomEnd;

  /// MouseRegion：鼠标指针形状（defer / basic / click / …，未知取 defer）
  String cursor = 'defer';

  /// MouseRegion.opaque：是否拦子块下方的悬停事件
  bool opaque = true;

  /// MouseRegion：进入 / 离开 / 悬停
  UiAction? onEnter;
  UiAction? onExit;
  UiAction? onHover;

  /// 手势块的回调动作（字段名 → 动作；没写的是 null）
  ///
  /// 键与 JSON 字段名一致：解析、序列化与 [interactive] 都按这张表，不另外手写一份名字。
  Map<String, UiAction?> get gestureActions => <String, UiAction?>{
    'onTapDown': onTapDown,
    'onTapUp': onTapUp,
    'onTapCancel': onTapCancel,
    'onTap': onTap,
    'onDoubleTapDown': onDoubleTapDown,
    'onDoubleTapCancel': onDoubleTapCancel,
    'onDoubleTap': onDoubleTap,
    'onLongPressDown': onLongPressDown,
    'onLongPressCancel': onLongPressCancel,
    'onLongPressStart': onLongPressStart,
    'onLongPressMoveUpdate': onLongPressMoveUpdate,
    'onLongPressUp': onLongPressUp,
    'onLongPressEnd': onLongPressEnd,
    'onLongPress': onLongPress,
    'onSecondaryTapDown': onSecondaryTapDown,
    'onSecondaryTapUp': onSecondaryTapUp,
    'onSecondaryTapCancel': onSecondaryTapCancel,
    'onSecondaryTap': onSecondaryTap,
    'onTertiaryTapDown': onTertiaryTapDown,
    'onTertiaryTapUp': onTertiaryTapUp,
    'onTertiaryTapCancel': onTertiaryTapCancel,
    'onTapMove': onTapMove,
    'onSecondaryLongPressDown': onSecondaryLongPressDown,
    'onSecondaryLongPressCancel': onSecondaryLongPressCancel,
    'onSecondaryLongPressStart': onSecondaryLongPressStart,
    'onSecondaryLongPressMoveUpdate': onSecondaryLongPressMoveUpdate,
    'onSecondaryLongPressUp': onSecondaryLongPressUp,
    'onSecondaryLongPressEnd': onSecondaryLongPressEnd,
    'onSecondaryLongPress': onSecondaryLongPress,
    'onTertiaryLongPressDown': onTertiaryLongPressDown,
    'onTertiaryLongPressCancel': onTertiaryLongPressCancel,
    'onTertiaryLongPressStart': onTertiaryLongPressStart,
    'onTertiaryLongPressMoveUpdate': onTertiaryLongPressMoveUpdate,
    'onTertiaryLongPressUp': onTertiaryLongPressUp,
    'onTertiaryLongPressEnd': onTertiaryLongPressEnd,
    'onTertiaryLongPress': onTertiaryLongPress,
    'onVerticalDragDown': onVerticalDragDown,
    'onVerticalDragStart': onVerticalDragStart,
    'onVerticalDragUpdate': onVerticalDragUpdate,
    'onVerticalDragEnd': onVerticalDragEnd,
    'onVerticalDragCancel': onVerticalDragCancel,
    'onHorizontalDragDown': onHorizontalDragDown,
    'onHorizontalDragStart': onHorizontalDragStart,
    'onHorizontalDragUpdate': onHorizontalDragUpdate,
    'onHorizontalDragEnd': onHorizontalDragEnd,
    'onHorizontalDragCancel': onHorizontalDragCancel,
    'onPanDown': onPanDown,
    'onPanStart': onPanStart,
    'onPanUpdate': onPanUpdate,
    'onPanEnd': onPanEnd,
    'onPanCancel': onPanCancel,
    'onScaleStart': onScaleStart,
    'onScaleUpdate': onScaleUpdate,
    'onScaleEnd': onScaleEnd,
    'onForcePressStart': onForcePressStart,
    'onForcePressPeak': onForcePressPeak,
    'onForcePressUpdate': onForcePressUpdate,
    'onForcePressEnd': onForcePressEnd,
    'onPointerDown': onPointerDown,
    'onPointerMove': onPointerMove,
    'onPointerUp': onPointerUp,
    'onPointerCancel': onPointerCancel,
    'onPointerHover': onPointerHover,
    'onPointerSignal': onPointerSignal,
    'onPointerPanZoomStart': onPointerPanZoomStart,
    'onPointerPanZoomUpdate': onPointerPanZoomUpdate,
    'onPointerPanZoomEnd': onPointerPanZoomEnd,
    'onEnter': onEnter,
    'onExit': onExit,
    'onHover': onHover,
  };

  /// 是否含可交互内容（控件 / 带动作的可点组件 / 写了回调的手势块）
  bool get interactive =>
      kind == 'Control' ||
      isListKind ||
      (action?.isNotEmpty ?? false) ||
      gestureActions.values.any((UiAction? a) => a?.isNotEmpty ?? false);

  /// 是否列表块（两个列表块的交互在项上，不算整块可点）
  bool get isListKind => kind == 'ListViewBase' || kind == 'ListView';

  /// 结构完全相同的副本（适配时不改动调用方给的原对象）
  ItemData clone() => ItemData(kind: kind)
    ..id = id
    ..known = known
    ..foreign = foreign
    ..text = text
    ..textType = textType
    ..color = color
    ..bold = bold
    ..dim = dim
    ..mono = mono
    ..wrap = wrap
    ..maxLines = maxLines
    ..align = align
    ..vertical = vertical
    ..main = main
    ..cross = cross
    ..size = size
    ..width = width
    ..height = height
    ..keyWidth = keyWidth
    ..aspect = aspect
    ..radius = radius
    ..blur = blur
    ..opacity = opacity
    ..fit = fit
    ..flex = flex
    ..hasGap = hasGap
    ..gap = gap
    ..hasPadding = hasPadding
    ..padding = padding
    ..hasMargin = hasMargin
    ..margin = margin
    ..children = children
    ..themeData = themeData
    ..label = label
    ..variant = variant
    ..icon = icon
    ..glyph = glyph
    ..disabled = disabled
    ..highlight = highlight
    ..title = title
    ..expanded = expanded
    ..pairs = pairs
    ..sep = sep
    ..header = header
    ..columns = columns
    ..rows = rows
    ..connector = connector
    ..nodes = nodes
    ..value = value
    ..total = total
    ..unit = unit
    ..showValue = showValue
    ..thresholds = thresholds
    ..data = data
    ..glyphHeight = glyphHeight
    ..glyphStyle = glyphStyle
    ..showLast = showLast
    ..colors = colors
    ..control = control
    ..help = help
    ..options = options
    ..controlValue = controlValue
    ..integer = integer
    ..multiline = multiline
    ..hasMin = hasMin
    ..minValue = minValue
    ..hasMax = hasMax
    ..maxValue = maxValue
    ..hasStep = hasStep
    ..step = step
    ..markdown = markdown
    ..path = path
    ..oldStr = oldStr
    ..newStr = newStr
    ..mermaid = mermaid
    ..items = items
    ..emptyText = emptyText
    ..headerBlocks = headerBlocks
    ..footerBlocks = footerBlocks
    ..toolbar = toolbar
    ..itemAction = itemAction
    ..menu = menu
    ..itemMenu = itemMenu
    ..layout = layout
    ..editAction = editAction
    ..saveAction = saveAction
    ..addAction = addAction
    ..removeAction = removeAction
    ..removeCheckedAction = removeCheckedAction
    ..positionAction = positionAction
    ..refreshAction = refreshAction
    ..loadMoreAction = loadMoreAction
    ..removeTipTitle = removeTipTitle
    ..enableCheck = enableCheck
    ..enableDrop = enableDrop
    ..showCount = showCount
    ..source = source
    ..src = src
    ..alt = alt
    ..bundle = bundle
    ..shaderArgs = shaderArgs
    ..speed = speed
    ..maxFps = maxFps
    ..animate = animate
    ..resolutionScale = resolutionScale
    ..animValues = animValues
    ..animValue = animValue
    ..animFrom = animFrom
    ..animTo = animTo
    ..axis = axis
    ..axisAlignment = axisAlignment
    ..curve = curve
    // 客户端专属块（musicxx.DirListView / SongListView / AdaptLayout）的字段同样要带上：适配对每个块
    // 都做一次 clone，漏掉就等于这条描述在适配后丢了内容
    ..dirPath = dirPath
    ..multi = multi
    ..showPath = showPath
    ..loading = loading
    ..pathAction = pathAction
    ..selectAction = selectAction
    ..columnBody = columnBody
    ..rowBody = rowBody
    ..columnSecondBody = columnSecondBody
    ..rowSecondBody = rowSecondBody
    ..rowBodyRatio = rowBodyRatio
    ..columnBodyRatio = columnBodyRatio
    ..client = Map<String, Object?>.of(client)
    ..visible = visible
    ..action = action
    ..behavior = behavior
    ..onTapDown = onTapDown
    ..onTapUp = onTapUp
    ..onTapCancel = onTapCancel
    ..onTap = onTap
    ..onDoubleTapDown = onDoubleTapDown
    ..onDoubleTapCancel = onDoubleTapCancel
    ..onDoubleTap = onDoubleTap
    ..onLongPressDown = onLongPressDown
    ..onLongPressCancel = onLongPressCancel
    ..onLongPressStart = onLongPressStart
    ..onLongPressMoveUpdate = onLongPressMoveUpdate
    ..onLongPressUp = onLongPressUp
    ..onLongPressEnd = onLongPressEnd
    ..onLongPress = onLongPress
    ..onSecondaryTapDown = onSecondaryTapDown
    ..onSecondaryTapUp = onSecondaryTapUp
    ..onSecondaryTapCancel = onSecondaryTapCancel
    ..onSecondaryTap = onSecondaryTap
    ..onTertiaryTapDown = onTertiaryTapDown
    ..onTertiaryTapUp = onTertiaryTapUp
    ..onTertiaryTapCancel = onTertiaryTapCancel
    ..onTapMove = onTapMove
    ..onSecondaryLongPressDown = onSecondaryLongPressDown
    ..onSecondaryLongPressCancel = onSecondaryLongPressCancel
    ..onSecondaryLongPressStart = onSecondaryLongPressStart
    ..onSecondaryLongPressMoveUpdate = onSecondaryLongPressMoveUpdate
    ..onSecondaryLongPressUp = onSecondaryLongPressUp
    ..onSecondaryLongPressEnd = onSecondaryLongPressEnd
    ..onSecondaryLongPress = onSecondaryLongPress
    ..onTertiaryLongPressDown = onTertiaryLongPressDown
    ..onTertiaryLongPressCancel = onTertiaryLongPressCancel
    ..onTertiaryLongPressStart = onTertiaryLongPressStart
    ..onTertiaryLongPressMoveUpdate = onTertiaryLongPressMoveUpdate
    ..onTertiaryLongPressUp = onTertiaryLongPressUp
    ..onTertiaryLongPressEnd = onTertiaryLongPressEnd
    ..onTertiaryLongPress = onTertiaryLongPress
    ..onVerticalDragDown = onVerticalDragDown
    ..onVerticalDragStart = onVerticalDragStart
    ..onVerticalDragUpdate = onVerticalDragUpdate
    ..onVerticalDragEnd = onVerticalDragEnd
    ..onVerticalDragCancel = onVerticalDragCancel
    ..onHorizontalDragDown = onHorizontalDragDown
    ..onHorizontalDragStart = onHorizontalDragStart
    ..onHorizontalDragUpdate = onHorizontalDragUpdate
    ..onHorizontalDragEnd = onHorizontalDragEnd
    ..onHorizontalDragCancel = onHorizontalDragCancel
    ..onPanDown = onPanDown
    ..onPanStart = onPanStart
    ..onPanUpdate = onPanUpdate
    ..onPanEnd = onPanEnd
    ..onPanCancel = onPanCancel
    ..onScaleStart = onScaleStart
    ..onScaleUpdate = onScaleUpdate
    ..onScaleEnd = onScaleEnd
    ..onForcePressStart = onForcePressStart
    ..onForcePressPeak = onForcePressPeak
    ..onForcePressUpdate = onForcePressUpdate
    ..onForcePressEnd = onForcePressEnd
    ..onPointerDown = onPointerDown
    ..onPointerMove = onPointerMove
    ..onPointerUp = onPointerUp
    ..onPointerCancel = onPointerCancel
    ..onPointerHover = onPointerHover
    ..onPointerSignal = onPointerSignal
    ..onPointerPanZoomStart = onPointerPanZoomStart
    ..onPointerPanZoomUpdate = onPointerPanZoomUpdate
    ..onPointerPanZoomEnd = onPointerPanZoomEnd
    ..cursor = cursor
    ..opaque = opaque
    ..onEnter = onEnter
    ..onExit = onExit
    ..onHover = onHover
    ..fallback = fallback
    ..slot = slot
    ..slotArgs = slotArgs
    ..slotFallback = slotFallback;
}

/// 一份界面内容：可选包装 + 块数组
class UiDocument {
  UiDocument({this.title = TextValue.empty, this.subtitle = TextValue.empty});

  TextValue title;
  TextValue subtitle;
  List<ItemData> blocks = <ItemData>[];

  bool get isEmpty => blocks.isEmpty && title.isEmpty && subtitle.isEmpty;
}
