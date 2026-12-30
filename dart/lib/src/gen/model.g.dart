// 本文件由 tools/gen_ui.dart 生成，请勿手工修改。
// 定义来源：schema/ui.def.json / schema/kit.def.json

part of '../model.dart';


/// Text：一段文字
final class TextItem extends ItemData {
  TextValue text = TextValue.empty;
  String type = 'body';
  String color = 'normal';
  bool bold = false;
  bool dim = false;
  bool mono = false;
  bool wrap = true;
  int maxLines = 0;
  String align = 'start';

  @override
  String get kind => 'Text';


  @override
  TextItem clone() {
    final TextItem copy = TextItem();
    copyBaseInto(copy);
    copy.text = text;
    copy.type = type;
    copy.color = color;
    copy.bold = bold;
    copy.dim = dim;
    copy.mono = mono;
    copy.wrap = wrap;
    copy.maxLines = maxLines;
    copy.align = align;
    return copy;
  }
}

/// Divider：分隔线（样式由客户端主题决定）
final class DividerItem extends ItemData {

  @override
  String get kind => 'Divider';


  @override
  DividerItem clone() {
    final DividerItem copy = DividerItem();
    copyBaseInto(copy);
    return copy;
  }
}

/// Gap：竖直留白（缺省取 defaults.gap）
final class GapItem extends ItemData {
  SizeValue size = SizeValue.autoValue;

  @override
  String get kind => 'Gap';


  @override
  GapItem clone() {
    final GapItem copy = GapItem();
    copyBaseInto(copy);
    copy.size = size;
    return copy;
  }
}

/// Button：按钮（自己处理点击）：variant 定样式与宽度，highlight 定选中态，size 定高度；不写 label 就是纯图标按钮（图标与文字都没有时用 glyph 当文字），color 定内容色（会盖住选中 / 禁用态）
final class ButtonItem extends ItemData {
  TextValue label = TextValue.empty;
  String variant = 'normal';
  bool highlight = false;
  String icon = '';
  String glyph = '';
  String color = '';
  SizeValue size = SizeValue.autoValue;
  bool disabled = false;

  @override
  String get kind => 'Button';


  @override
  ButtonItem clone() {
    final ButtonItem copy = ButtonItem();
    copyBaseInto(copy);
    copy.label = label;
    copy.variant = variant;
    copy.highlight = highlight;
    copy.icon = icon;
    copy.glyph = glyph;
    copy.color = color;
    copy.size = size;
    copy.disabled = disabled;
    return copy;
  }
}

/// Block：卡片/内容块
final class BlockItem extends ItemData {
  TextValue title = TextValue.empty;
  String variant = 'card';
  Edges padding = Edges.zero;
  bool hasPadding = false;
  Edges margin = Edges.zero;
  bool hasMargin = false;

  @override
  String get kind => 'Block';


  @override
  BlockItem clone() {
    final BlockItem copy = BlockItem();
    copyBaseInto(copy);
    copy.title = title;
    copy.variant = variant;
    copy.padding = padding;
    copy.hasPadding = hasPadding;
    copy.margin = margin;
    copy.hasMargin = hasMargin;
    return copy;
  }
}

/// Row：横向排列
final class RowItem extends ItemData {
  SizeValue gap = SizeValue.autoValue;
  bool hasGap = false;
  String main = 'start';
  String cross = 'start';

  @override
  String get kind => 'Row';


  @override
  RowItem clone() {
    final RowItem copy = RowItem();
    copyBaseInto(copy);
    copy.gap = gap;
    copy.hasGap = hasGap;
    copy.main = main;
    copy.cross = cross;
    return copy;
  }
}

/// Column：纵向排列
final class ColumnItem extends ItemData {
  SizeValue gap = SizeValue.autoValue;
  bool hasGap = false;
  String main = 'start';
  String cross = 'start';

  @override
  String get kind => 'Column';


  @override
  ColumnItem clone() {
    final ColumnItem copy = ColumnItem();
    copyBaseInto(copy);
    copy.gap = gap;
    copy.hasGap = hasGap;
    copy.main = main;
    copy.cross = cross;
    return copy;
  }
}

/// Expanded：按比例分剩余空间
final class ExpandedItem extends ItemData {
  int flex = 1;

  @override
  String get kind => 'Expanded';


  @override
  ExpandedItem clone() {
    final ExpandedItem copy = ExpandedItem();
    copyBaseInto(copy);
    copy.flex = flex;
    return copy;
  }
}

/// Spacer：纯占位（撑开）
final class SpacerItem extends ItemData {
  int flex = 1;

  @override
  String get kind => 'Spacer';


  @override
  SpacerItem clone() {
    final SpacerItem copy = SpacerItem();
    copyBaseInto(copy);
    copy.flex = flex;
    return copy;
  }
}

/// SizedBox：固定尺寸/占位
final class SizedBoxItem extends ItemData {
  SizeValue width = SizeValue.autoValue;
  SizeValue height = SizeValue.autoValue;
  double aspect = 0;

  @override
  String get kind => 'SizedBox';


  @override
  SizedBoxItem clone() {
    final SizedBoxItem copy = SizedBoxItem();
    copyBaseInto(copy);
    copy.width = width;
    copy.height = height;
    copy.aspect = aspect;
    return copy;
  }
}

/// Padding：内边距
final class PaddingItem extends ItemData {
  Edges padding = Edges.zero;
  bool hasPadding = false;

  @override
  String get kind => 'Padding';


  @override
  PaddingItem clone() {
    final PaddingItem copy = PaddingItem();
    copyBaseInto(copy);
    copy.padding = padding;
    copy.hasPadding = hasPadding;
    return copy;
  }
}

/// Align：对齐（终端垂直分量尽力而为）
final class AlignItem extends ItemData {
  String align = 'center';
  String vertical = 'center';

  @override
  String get kind => 'Align';


  @override
  AlignItem clone() {
    final AlignItem copy = AlignItem();
    copyBaseInto(copy);
    copy.align = align;
    copy.vertical = vertical;
    return copy;
  }
}

/// Collapse：折叠分组（展开状态由客户端按 id 维护）；前导标记与 loading 的加载动画由客户端决定，形态可能随版本变化；loading 为真时仍可点击展开/折叠
final class CollapseItem extends ItemData {
  TextValue title = TextValue.empty;
  bool expanded = true;
  bool loading = false;

  @override
  String get kind => 'Collapse';


  @override
  CollapseItem clone() {
    final CollapseItem copy = CollapseItem();
    copyBaseInto(copy);
    copy.title = title;
    copy.expanded = expanded;
    copy.loading = loading;
    return copy;
  }
}

/// Spinner：加载动画的一帧：帧由客户端动画时钟推进，不支持的客户端不画（不占位）
final class SpinnerItem extends ItemData {
  bool active = true;
  int intervalMs = 0;
  String color = 'hint';

  @override
  String get kind => 'Spinner';


  @override
  SpinnerItem clone() {
    final SpinnerItem copy = SpinnerItem();
    copyBaseInto(copy);
    copy.active = active;
    copy.intervalMs = intervalMs;
    copy.color = color;
    return copy;
  }
}

/// ThemeScope：子树样式作用域：包住一块内容，子树按 data 里声明的配色取色；data 的含义由客户端定义（客户端不支持时展开 child，样式不生效，内容照常显示）
final class ThemeScopeItem extends ItemData {
  Object? data;

  @override
  String get kind => 'ThemeScope';


  @override
  ThemeScopeItem clone() {
    final ThemeScopeItem copy = ThemeScopeItem();
    copyBaseInto(copy);
    copy.data = data;
    return copy;
  }
}

/// ValueScope：值作用域：在子树里声明一组具名值。块 id 是可写值的保存键（有可写条目时必填，由客户端保留）；values 每项 { id, value, final? }：id 是作用域里的名字，value 是字面量或同步计算表达式，final 缺省 false 是可写值（第一次出现时用 value 当初值，之后由客户端的写入动作修改），final 为 true 是只读值（用当前上下文求值，不能写、不存状态）。子树里的同步计算表达式用 source 读这些名字。客户端不实现时展开 child
final class ValueScopeItem extends ItemData {
  Object? values;

  @override
  String get kind => 'ValueScope';


  @override
  ValueScopeItem clone() {
    final ValueScopeItem copy = ValueScopeItem();
    copyBaseInto(copy);
    copy.values = values;
    return copy;
  }
}

/// GestureDetector：手势容器（对应 GestureDetector）：单击、双击、长按、右键、中键、拖动（垂直 / 水平 / 平移）、缩放、压感各自可接动作，另带按下、抬起、移动、取消这些过程回调；没写任何回调时只是个透明容器。行为默认 opaque（整块接收，与 Flutter 的 deferToChild 不同：透明子块也能点到）；同时写单击与双击时，单击要等双击判定超时（约 300 毫秒）。缩放、平移、单向拖动三组不能同时生效（与 Flutter 相同），同时写了按「缩放 > 平移 > 单向拖动」只接一组，其余忽略并记一条警告。回调动作会带上指针位置（参数里的 pointer 对象）
final class GestureDetectorItem extends ItemData {
  String behavior = 'opaque';
  UiAction? onTapDown;
  UiAction? onTapUp;
  UiAction? onTapCancel;
  UiAction? onTap;
  UiAction? onDoubleTapDown;
  UiAction? onDoubleTapCancel;
  UiAction? onDoubleTap;
  UiAction? onLongPressDown;
  UiAction? onLongPressCancel;
  UiAction? onLongPressStart;
  UiAction? onLongPressMoveUpdate;
  UiAction? onLongPressUp;
  UiAction? onLongPressEnd;
  UiAction? onLongPress;
  UiAction? onSecondaryTapDown;
  UiAction? onSecondaryTapUp;
  UiAction? onSecondaryTapCancel;
  UiAction? onSecondaryTap;
  UiAction? onTapMove;
  UiAction? onTertiaryTapDown;
  UiAction? onTertiaryTapUp;
  UiAction? onTertiaryTapCancel;
  UiAction? onSecondaryLongPressDown;
  UiAction? onSecondaryLongPressCancel;
  UiAction? onSecondaryLongPressStart;
  UiAction? onSecondaryLongPressMoveUpdate;
  UiAction? onSecondaryLongPressUp;
  UiAction? onSecondaryLongPressEnd;
  UiAction? onSecondaryLongPress;
  UiAction? onTertiaryLongPressDown;
  UiAction? onTertiaryLongPressCancel;
  UiAction? onTertiaryLongPressStart;
  UiAction? onTertiaryLongPressMoveUpdate;
  UiAction? onTertiaryLongPressUp;
  UiAction? onTertiaryLongPressEnd;
  UiAction? onTertiaryLongPress;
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
  UiAction? onPanDown;
  UiAction? onPanStart;
  UiAction? onPanUpdate;
  UiAction? onPanEnd;
  UiAction? onPanCancel;
  UiAction? onScaleStart;
  UiAction? onScaleUpdate;
  UiAction? onScaleEnd;
  UiAction? onForcePressStart;
  UiAction? onForcePressPeak;
  UiAction? onForcePressUpdate;
  UiAction? onForcePressEnd;

  @override
  String get kind => 'GestureDetector';

  @override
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
    'onTapMove': onTapMove,
    'onTertiaryTapDown': onTertiaryTapDown,
    'onTertiaryTapUp': onTertiaryTapUp,
    'onTertiaryTapCancel': onTertiaryTapCancel,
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
  };

  @override
  GestureDetectorItem clone() {
    final GestureDetectorItem copy = GestureDetectorItem();
    copyBaseInto(copy);
    copy.behavior = behavior;
    copy.onTapDown = onTapDown;
    copy.onTapUp = onTapUp;
    copy.onTapCancel = onTapCancel;
    copy.onTap = onTap;
    copy.onDoubleTapDown = onDoubleTapDown;
    copy.onDoubleTapCancel = onDoubleTapCancel;
    copy.onDoubleTap = onDoubleTap;
    copy.onLongPressDown = onLongPressDown;
    copy.onLongPressCancel = onLongPressCancel;
    copy.onLongPressStart = onLongPressStart;
    copy.onLongPressMoveUpdate = onLongPressMoveUpdate;
    copy.onLongPressUp = onLongPressUp;
    copy.onLongPressEnd = onLongPressEnd;
    copy.onLongPress = onLongPress;
    copy.onSecondaryTapDown = onSecondaryTapDown;
    copy.onSecondaryTapUp = onSecondaryTapUp;
    copy.onSecondaryTapCancel = onSecondaryTapCancel;
    copy.onSecondaryTap = onSecondaryTap;
    copy.onTapMove = onTapMove;
    copy.onTertiaryTapDown = onTertiaryTapDown;
    copy.onTertiaryTapUp = onTertiaryTapUp;
    copy.onTertiaryTapCancel = onTertiaryTapCancel;
    copy.onSecondaryLongPressDown = onSecondaryLongPressDown;
    copy.onSecondaryLongPressCancel = onSecondaryLongPressCancel;
    copy.onSecondaryLongPressStart = onSecondaryLongPressStart;
    copy.onSecondaryLongPressMoveUpdate = onSecondaryLongPressMoveUpdate;
    copy.onSecondaryLongPressUp = onSecondaryLongPressUp;
    copy.onSecondaryLongPressEnd = onSecondaryLongPressEnd;
    copy.onSecondaryLongPress = onSecondaryLongPress;
    copy.onTertiaryLongPressDown = onTertiaryLongPressDown;
    copy.onTertiaryLongPressCancel = onTertiaryLongPressCancel;
    copy.onTertiaryLongPressStart = onTertiaryLongPressStart;
    copy.onTertiaryLongPressMoveUpdate = onTertiaryLongPressMoveUpdate;
    copy.onTertiaryLongPressUp = onTertiaryLongPressUp;
    copy.onTertiaryLongPressEnd = onTertiaryLongPressEnd;
    copy.onTertiaryLongPress = onTertiaryLongPress;
    copy.onVerticalDragDown = onVerticalDragDown;
    copy.onVerticalDragStart = onVerticalDragStart;
    copy.onVerticalDragUpdate = onVerticalDragUpdate;
    copy.onVerticalDragEnd = onVerticalDragEnd;
    copy.onVerticalDragCancel = onVerticalDragCancel;
    copy.onHorizontalDragDown = onHorizontalDragDown;
    copy.onHorizontalDragStart = onHorizontalDragStart;
    copy.onHorizontalDragUpdate = onHorizontalDragUpdate;
    copy.onHorizontalDragEnd = onHorizontalDragEnd;
    copy.onHorizontalDragCancel = onHorizontalDragCancel;
    copy.onPanDown = onPanDown;
    copy.onPanStart = onPanStart;
    copy.onPanUpdate = onPanUpdate;
    copy.onPanEnd = onPanEnd;
    copy.onPanCancel = onPanCancel;
    copy.onScaleStart = onScaleStart;
    copy.onScaleUpdate = onScaleUpdate;
    copy.onScaleEnd = onScaleEnd;
    copy.onForcePressStart = onForcePressStart;
    copy.onForcePressPeak = onForcePressPeak;
    copy.onForcePressUpdate = onForcePressUpdate;
    copy.onForcePressEnd = onForcePressEnd;
    return copy;
  }
}

/// GestureListener：原始指针事件容器（对应 Listener）：按下 / 移动 / 抬起 / 取消 / 悬停 / 滚轮 / 触控板平移缩放各自可接一个动作；没有回调时不拦截任何事件。动作参数带 pointer 对象（本地坐标、设备类型、按键位，移动类回调还有位移、滚轮还有滚动量）；移动类回调触发很密，插件自己节流
final class GestureListenerItem extends ItemData {
  String behavior = 'opaque';
  UiAction? onPointerDown;
  UiAction? onPointerMove;
  UiAction? onPointerUp;
  UiAction? onPointerCancel;
  UiAction? onPointerHover;
  UiAction? onPointerSignal;
  UiAction? onPointerPanZoomStart;
  UiAction? onPointerPanZoomUpdate;
  UiAction? onPointerPanZoomEnd;

  @override
  String get kind => 'GestureListener';

  @override
  Map<String, UiAction?> get gestureActions => <String, UiAction?>{
    'onPointerDown': onPointerDown,
    'onPointerMove': onPointerMove,
    'onPointerUp': onPointerUp,
    'onPointerCancel': onPointerCancel,
    'onPointerHover': onPointerHover,
    'onPointerSignal': onPointerSignal,
    'onPointerPanZoomStart': onPointerPanZoomStart,
    'onPointerPanZoomUpdate': onPointerPanZoomUpdate,
    'onPointerPanZoomEnd': onPointerPanZoomEnd,
  };

  @override
  GestureListenerItem clone() {
    final GestureListenerItem copy = GestureListenerItem();
    copyBaseInto(copy);
    copy.behavior = behavior;
    copy.onPointerDown = onPointerDown;
    copy.onPointerMove = onPointerMove;
    copy.onPointerUp = onPointerUp;
    copy.onPointerCancel = onPointerCancel;
    copy.onPointerHover = onPointerHover;
    copy.onPointerSignal = onPointerSignal;
    copy.onPointerPanZoomStart = onPointerPanZoomStart;
    copy.onPointerPanZoomUpdate = onPointerPanZoomUpdate;
    copy.onPointerPanZoomEnd = onPointerPanZoomEnd;
    return copy;
  }
}

/// MouseRegion：鼠标区域（对应 MouseRegion）：进入 / 离开 / 悬停各自可接一个动作，cursor 定鼠标指针形状（默认 defer = 交给外层）；opaque 为真（默认）时拦截子块下方的悬停事件。悬停只在桌面端有效，触屏不会触发
final class MouseRegionItem extends ItemData {
  String cursor = 'defer';
  bool opaque = true;
  UiAction? onEnter;
  UiAction? onExit;
  UiAction? onHover;

  @override
  String get kind => 'MouseRegion';

  @override
  Map<String, UiAction?> get gestureActions => <String, UiAction?>{
    'onEnter': onEnter,
    'onExit': onExit,
    'onHover': onHover,
  };

  @override
  MouseRegionItem clone() {
    final MouseRegionItem copy = MouseRegionItem();
    copyBaseInto(copy);
    copy.cursor = cursor;
    copy.opaque = opaque;
    copy.onEnter = onEnter;
    copy.onExit = onExit;
    copy.onHover = onHover;
    return copy;
  }
}

/// KV：键值两列
final class KVItem extends ItemData {
  List<KeyValuePair> pairs = const <KeyValuePair>[];
  SizeValue keyWidth = SizeValue.autoValue;
  String sep = ' : ';

  @override
  String get kind => 'KV';


  @override
  KVItem clone() {
    final KVItem copy = KVItem();
    copyBaseInto(copy);
    copy.pairs = pairs;
    copy.keyWidth = keyWidth;
    copy.sep = sep;
    return copy;
  }
}

/// Table：表格（未指定宽度的列按内容比例分剩余空间）
final class TableItem extends ItemData {
  bool header = true;
  List<TableColumn> columns = const <TableColumn>[];
  List<List<TableCell>> rows = const <List<TableCell>>[];

  @override
  String get kind => 'Table';


  @override
  TableItem clone() {
    final TableItem copy = TableItem();
    copyBaseInto(copy);
    copy.header = header;
    copy.columns = columns;
    copy.rows = rows;
    return copy;
  }
}

/// Tree：层级列表
final class TreeItem extends ItemData {
  bool connector = true;
  List<TreeNode> nodes = const <TreeNode>[];

  @override
  String get kind => 'Tree';


  @override
  TreeItem clone() {
    final TreeItem copy = TreeItem();
    copyBaseInto(copy);
    copy.connector = connector;
    copy.nodes = nodes;
    return copy;
  }
}

/// Progress：进度/计量
final class ProgressItem extends ItemData {
  ValueField value = ValueField.none;
  double total = 100;
  TextValue label = TextValue.empty;
  String unit = '%';
  bool showValue = true;
  String color = 'accent';
  List<Threshold> thresholds = const <Threshold>[];
  SizeValue width = SizeValue.autoValue;

  @override
  String get kind => 'Progress';


  @override
  ProgressItem clone() {
    final ProgressItem copy = ProgressItem();
    copyBaseInto(copy);
    copy.value = value;
    copy.total = total;
    copy.label = label;
    copy.unit = unit;
    copy.showValue = showValue;
    copy.color = color;
    copy.thresholds = thresholds;
    copy.width = width;
    return copy;
  }
}

/// Badge：状态小标签
final class BadgeItem extends ItemData {
  TextValue text = TextValue.empty;
  String color = 'accent';

  @override
  String get kind => 'Badge';


  @override
  BadgeItem clone() {
    final BadgeItem copy = BadgeItem();
    copyBaseInto(copy);
    copy.text = text;
    copy.color = color;
    return copy;
  }
}

/// Control：交互控件（值变化即派发）
final class ControlItem extends ItemData {
  String control = '';
  TextValue label = TextValue.empty;
  TextValue help = TextValue.empty;
  List<ControlOption> options = const <ControlOption>[];
  Object? value;
  bool disabled = false;
  bool integer = false;
  double min = 0;
  bool hasMin = false;
  double max = 0;
  bool hasMax = false;
  double step = 0;
  bool hasStep = false;
  bool multiline = false;

  @override
  String get kind => 'Control';


  @override
  ControlItem clone() {
    final ControlItem copy = ControlItem();
    copyBaseInto(copy);
    copy.control = control;
    copy.label = label;
    copy.help = help;
    copy.options = options;
    copy.value = value;
    copy.disabled = disabled;
    copy.integer = integer;
    copy.min = min;
    copy.hasMin = hasMin;
    copy.max = max;
    copy.hasMax = hasMax;
    copy.step = step;
    copy.hasStep = hasStep;
    copy.multiline = multiline;
    return copy;
  }
}

/// Markdown：markdown 源码
final class MarkdownItem extends ItemData {
  String text = '';

  @override
  String get kind => 'Markdown';


  @override
  MarkdownItem clone() {
    final MarkdownItem copy = MarkdownItem();
    copyBaseInto(copy);
    copy.text = text;
    return copy;
  }
}

/// Icon：图标：GUI 用 name，终端用 glyph（都没有就跳过）
final class IconItem extends ItemData {
  String name = '';
  String glyph = '';
  SizeValue size = SizeValue.autoValue;
  String color = 'normal';
  TextValue alt = TextValue.empty;

  @override
  String get kind => 'Icon';


  @override
  IconItem clone() {
    final IconItem copy = IconItem();
    copyBaseInto(copy);
    copy.name = name;
    copy.glyph = glyph;
    copy.size = size;
    copy.color = color;
    copy.alt = alt;
    return copy;
  }
}

/// Stack：叠放（终端适配为取最后一个子节点）
final class StackItem extends ItemData {
  String align = 'start';
  String vertical = 'start';

  @override
  String get kind => 'Stack';


  @override
  StackItem clone() {
    final StackItem copy = StackItem();
    copyBaseInto(copy);
    copy.align = align;
    copy.vertical = vertical;
    return copy;
  }
}

/// Image：图片：source 不做限制（惯例 cover/file/asset/url），取不到用 alt 替代；支持圆角、模糊与不透明度
final class ImageItem extends ItemData {
  String source = 'file';
  String src = '';
  SizeValue width = SizeValue.autoValue;
  SizeValue height = SizeValue.autoValue;
  double aspect = 0;
  double radius = 0;
  double blur = 0;
  double opacity = 1;
  String fit = 'contain';
  TextValue alt = TextValue.empty;

  @override
  String get kind => 'Image';


  @override
  ImageItem clone() {
    final ImageItem copy = ImageItem();
    copyBaseInto(copy);
    copy.source = source;
    copy.src = src;
    copy.width = width;
    copy.height = height;
    copy.aspect = aspect;
    copy.radius = radius;
    copy.blur = blur;
    copy.opacity = opacity;
    copy.fit = fit;
    copy.alt = alt;
    return copy;
  }
}

/// Sparkline：迷你趋势图（未实现时适配为末值文本）
final class SparklineItem extends ItemData {
  List<double> data = const <double>[];
  int height = 1;
  String glyphStyle = 'block';
  double min = 0;
  bool hasMin = false;
  double max = 0;
  bool hasMax = false;
  String color = 'accent';
  List<String> colors = const <String>[];
  bool showLast = true;

  @override
  String get kind => 'Sparkline';


  @override
  SparklineItem clone() {
    final SparklineItem copy = SparklineItem();
    copyBaseInto(copy);
    copy.data = data;
    copy.height = height;
    copy.glyphStyle = glyphStyle;
    copy.min = min;
    copy.hasMin = hasMin;
    copy.max = max;
    copy.hasMax = hasMax;
    copy.color = color;
    copy.colors = colors;
    copy.showLast = showLast;
    return copy;
  }
}

/// ListViewBase：按应用的列表组件显示多条数据（只显示，没有工具条与编辑）。列表项除了 title/subtitle/trailing/image/icon/color/selected/action，还可写 custom（任意块，写了就整项内容由它画，行内自动插入的编辑/多选/拖拽按钮不受影响）、path（路径/身份）、isDir（目录项）与 data（附加数据，任意 JSON：本库只当原文携带，由客户端自己解释）
final class ListViewBaseItem extends ItemData {
  List<ListItem> items = const <ListItem>[];
  String layout = 'auto';
  String variant = 'card';
  SizeValue height = SizeValue.autoValue;
  Edges padding = Edges.zero;
  bool hasPadding = false;
  List<ItemData> header = const <ItemData>[];
  List<ItemData> footer = const <ItemData>[];
  TextValue emptyText = TextValue.empty;
  UiAction? itemAction;

  @override
  String get kind => 'ListViewBase';


  @override
  ListViewBaseItem clone() {
    final ListViewBaseItem copy = ListViewBaseItem();
    copyBaseInto(copy);
    copy.items = items;
    copy.layout = layout;
    copy.variant = variant;
    copy.height = height;
    copy.padding = padding;
    copy.hasPadding = hasPadding;
    copy.header = header;
    copy.footer = footer;
    copy.emptyText = emptyText;
    copy.itemAction = itemAction;
    return copy;
  }
}

/// ListView：带工具条的列表（编辑 / 多选 / 加删 / 定位 / 菜单 / 下拉刷新 / 加载更多）。列表项除 title/subtitle/trailing/image/icon/color/selected/action 外还可写 custom（任意块，整项内容由它画；行内自动插入的编辑/多选/拖拽按钮保留）、path、isDir、data
final class ListViewItem extends ItemData {
  List<ListItem> items = const <ListItem>[];
  String layout = 'auto';
  String variant = 'card';
  SizeValue height = SizeValue.autoValue;
  Edges padding = Edges.zero;
  bool hasPadding = false;
  List<ItemData> header = const <ItemData>[];
  List<ItemData> footer = const <ItemData>[];
  TextValue emptyText = TextValue.empty;
  UiAction? itemAction;
  List<ItemData> toolbar = const <ItemData>[];
  List<MenuItem> menu = const <MenuItem>[];
  List<MenuItem> itemMenu = const <MenuItem>[];
  UiAction? editAction;
  UiAction? saveAction;
  UiAction? addAction;
  UiAction? removeAction;
  UiAction? removeCheckedAction;
  TextValue removeTipTitle = TextValue.empty;
  UiAction? positionAction;
  UiAction? refreshAction;
  UiAction? loadMoreAction;
  bool enableCheck = true;
  bool enableDrop = true;
  bool showCount = false;

  @override
  String get kind => 'ListView';


  @override
  ListViewItem clone() {
    final ListViewItem copy = ListViewItem();
    copyBaseInto(copy);
    copy.items = items;
    copy.layout = layout;
    copy.variant = variant;
    copy.height = height;
    copy.padding = padding;
    copy.hasPadding = hasPadding;
    copy.header = header;
    copy.footer = footer;
    copy.emptyText = emptyText;
    copy.itemAction = itemAction;
    copy.toolbar = toolbar;
    copy.menu = menu;
    copy.itemMenu = itemMenu;
    copy.editAction = editAction;
    copy.saveAction = saveAction;
    copy.addAction = addAction;
    copy.removeAction = removeAction;
    copy.removeCheckedAction = removeCheckedAction;
    copy.removeTipTitle = removeTipTitle;
    copy.positionAction = positionAction;
    copy.refreshAction = refreshAction;
    copy.loadMoreAction = loadMoreAction;
    copy.enableCheck = enableCheck;
    copy.enableDrop = enableDrop;
    copy.showCount = showCount;
    return copy;
  }
}

/// UISlot：在那位置渲染另一个插槽的内容：可以是应用预留的插槽，也可以是插件自己声明（`<客户端>.ui.slot.define`）的插槽。作用域变量继续有效，并额外提供 scope:<客户端>.slot.args（块上的 args）；没有注册内容、内容解析不出来、插槽被撤销或嵌套循环时画 fallback，没有 fallback 就不占位。只接受 insert / replace 两种插槽，嵌套深度最多 4 层
final class UISlotItem extends ItemData {
  String slot = '';
  Object? args;
  ItemData? slotFallback;

  @override
  String get kind => 'UISlot';


  @override
  UISlotItem clone() {
    final UISlotItem copy = UISlotItem();
    copyBaseInto(copy);
    copy.slot = slot;
    copy.args = args;
    copy.slotFallback = slotFallback;
    return copy;
  }
}

/// 客户端定义里的块（`musicxx.*` 等）：字段按客户端定义的字段表放进通用容器
final class ClientItem extends ItemData {

  /// 规范名（`musicxx.Xxx` 这种全名）
  String kindText = '';

  /// 键 = JSON 字段名；值类型由客户端定义里该字段的 `type` 决定
  Map<String, Object?> client = <String, Object?>{};

  @override
  String get kind => kindText;

  @override
  ClientItem clone() {
    final ClientItem copy = ClientItem();
    copyBaseInto(copy);
    copy.kindText = kindText;
    copy.client = Map<String, Object?>.of(client);
    return copy;
  }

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
}

/// 认不出的 kind（走 fallback）
final class UnknownItem extends ItemData {

  /// 记下来的 kind 原文
  String kindText = '';

  @override
  String get kind => kindText;

  @override
  UnknownItem clone() {
    final UnknownItem copy = UnknownItem();
    copyBaseInto(copy);
    copy.kindText = kindText;
    return copy;
  }
}
