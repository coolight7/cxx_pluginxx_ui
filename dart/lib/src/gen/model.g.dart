// 本文件由 tools/gen_ui.dart 生成，请勿手工修改。
// 定义来源：schema/ui.def.json / schema/kit.def.json

part of '../model.dart';


/// Text：一段文字
final class TextItem extends ItemData {
  const TextItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.text = TextValue.empty,
    this.type = 'body',
    this.color = 'normal',
    this.bold = false,
    this.dim = false,
    this.mono = false,
    this.wrap = true,
    this.maxLines = 0,
    this.align = 'start',
  });

  final TextValue text;
  final String type;
  final String color;
  final bool bold;
  final bool dim;
  final bool mono;
  final bool wrap;
  final int maxLines;
  final String align;

  @override
  String get kind => 'Text';

  @override
  TextItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    TextValue? text,
    String? type,
    String? color,
    bool? bold,
    bool? dim,
    bool? mono,
    bool? wrap,
    int? maxLines,
    String? align,
  }) => TextItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    text: text ?? this.text,
    type: type ?? this.type,
    color: color ?? this.color,
    bold: bold ?? this.bold,
    dim: dim ?? this.dim,
    mono: mono ?? this.mono,
    wrap: wrap ?? this.wrap,
    maxLines: maxLines ?? this.maxLines,
    align: align ?? this.align,
  );

  @override
  TextItem clone() => copyWith();
}

/// Divider：分隔线（样式由客户端主题决定）
final class DividerItem extends ItemData {
  const DividerItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
  });

  @override
  String get kind => 'Divider';

  @override
  DividerItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
  }) => DividerItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
  );

  @override
  DividerItem clone() => copyWith();
}

/// Gap：竖直留白（缺省取 defaults.gap）
final class GapItem extends ItemData {
  const GapItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.size = SizeValue.autoValue,
  });

  final SizeValue size;

  @override
  String get kind => 'Gap';

  @override
  GapItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    SizeValue? size,
  }) => GapItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    size: size ?? this.size,
  );

  @override
  GapItem clone() => copyWith();
}

/// Button：按钮（自己处理点击）：variant 定样式与宽度，highlight 定选中态，size 定高度；不写 label 就是纯图标按钮（图标与文字都没有时用 glyph 当文字），color 定内容色（会盖住选中 / 禁用态）
final class ButtonItem extends ItemData {
  const ButtonItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.label = TextValue.empty,
    this.variant = 'normal',
    this.highlight = false,
    this.icon = '',
    this.glyph = '',
    this.color = '',
    this.size = SizeValue.autoValue,
    this.disabled = false,
  });

  final TextValue label;
  final String variant;
  final bool highlight;
  final String icon;
  final String glyph;
  final String color;
  final SizeValue size;
  final bool disabled;

  @override
  String get kind => 'Button';

  @override
  ButtonItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    TextValue? label,
    String? variant,
    bool? highlight,
    String? icon,
    String? glyph,
    String? color,
    SizeValue? size,
    bool? disabled,
  }) => ButtonItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    label: label ?? this.label,
    variant: variant ?? this.variant,
    highlight: highlight ?? this.highlight,
    icon: icon ?? this.icon,
    glyph: glyph ?? this.glyph,
    color: color ?? this.color,
    size: size ?? this.size,
    disabled: disabled ?? this.disabled,
  );

  @override
  ButtonItem clone() => copyWith();
}

/// Block：卡片/内容块
final class BlockItem extends ItemData {
  const BlockItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.title = TextValue.empty,
    this.variant = 'card',
    this.padding = Edges.zero,
    this.hasPadding = false,
    this.margin = Edges.zero,
    this.hasMargin = false,
  });

  final TextValue title;
  final String variant;
  final Edges padding;
  final bool hasPadding;
  final Edges margin;
  final bool hasMargin;

  @override
  String get kind => 'Block';

  @override
  BlockItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    TextValue? title,
    String? variant,
    Edges? padding,
    bool? hasPadding,
    Edges? margin,
    bool? hasMargin,
  }) => BlockItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    title: title ?? this.title,
    variant: variant ?? this.variant,
    padding: padding ?? this.padding,
    hasPadding: hasPadding ?? this.hasPadding,
    margin: margin ?? this.margin,
    hasMargin: hasMargin ?? this.hasMargin,
  );

  @override
  BlockItem clone() => copyWith();
}

/// Row：横向排列
final class RowItem extends ItemData {
  const RowItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.gap = SizeValue.autoValue,
    this.hasGap = false,
    this.main = 'start',
    this.cross = 'start',
  });

  final SizeValue gap;
  final bool hasGap;
  final String main;
  final String cross;

  @override
  String get kind => 'Row';

  @override
  RowItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    SizeValue? gap,
    bool? hasGap,
    String? main,
    String? cross,
  }) => RowItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    gap: gap ?? this.gap,
    hasGap: hasGap ?? this.hasGap,
    main: main ?? this.main,
    cross: cross ?? this.cross,
  );

  @override
  RowItem clone() => copyWith();
}

/// Column：纵向排列
final class ColumnItem extends ItemData {
  const ColumnItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.gap = SizeValue.autoValue,
    this.hasGap = false,
    this.main = 'start',
    this.cross = 'start',
  });

  final SizeValue gap;
  final bool hasGap;
  final String main;
  final String cross;

  @override
  String get kind => 'Column';

  @override
  ColumnItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    SizeValue? gap,
    bool? hasGap,
    String? main,
    String? cross,
  }) => ColumnItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    gap: gap ?? this.gap,
    hasGap: hasGap ?? this.hasGap,
    main: main ?? this.main,
    cross: cross ?? this.cross,
  );

  @override
  ColumnItem clone() => copyWith();
}

/// Expanded：按比例分剩余空间
final class ExpandedItem extends ItemData {
  const ExpandedItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.flex = 1,
  });

  final int flex;

  @override
  String get kind => 'Expanded';

  @override
  ExpandedItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    int? flex,
  }) => ExpandedItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    flex: flex ?? this.flex,
  );

  @override
  ExpandedItem clone() => copyWith();
}

/// Spacer：纯占位（撑开）
final class SpacerItem extends ItemData {
  const SpacerItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.flex = 1,
  });

  final int flex;

  @override
  String get kind => 'Spacer';

  @override
  SpacerItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    int? flex,
  }) => SpacerItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    flex: flex ?? this.flex,
  );

  @override
  SpacerItem clone() => copyWith();
}

/// SizedBox：固定尺寸/占位
final class SizedBoxItem extends ItemData {
  const SizedBoxItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.width = SizeValue.autoValue,
    this.height = SizeValue.autoValue,
    this.aspect = 0,
  });

  final SizeValue width;
  final SizeValue height;
  final double aspect;

  @override
  String get kind => 'SizedBox';

  @override
  SizedBoxItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    SizeValue? width,
    SizeValue? height,
    double? aspect,
  }) => SizedBoxItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    width: width ?? this.width,
    height: height ?? this.height,
    aspect: aspect ?? this.aspect,
  );

  @override
  SizedBoxItem clone() => copyWith();
}

/// Padding：内边距
final class PaddingItem extends ItemData {
  const PaddingItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.padding = Edges.zero,
    this.hasPadding = false,
  });

  final Edges padding;
  final bool hasPadding;

  @override
  String get kind => 'Padding';

  @override
  PaddingItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    Edges? padding,
    bool? hasPadding,
  }) => PaddingItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    padding: padding ?? this.padding,
    hasPadding: hasPadding ?? this.hasPadding,
  );

  @override
  PaddingItem clone() => copyWith();
}

/// Align：对齐（终端垂直分量尽力而为）
final class AlignItem extends ItemData {
  const AlignItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.align = 'center',
    this.vertical = 'center',
  });

  final String align;
  final String vertical;

  @override
  String get kind => 'Align';

  @override
  AlignItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    String? align,
    String? vertical,
  }) => AlignItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    align: align ?? this.align,
    vertical: vertical ?? this.vertical,
  );

  @override
  AlignItem clone() => copyWith();
}

/// Collapse：折叠分组（展开状态由客户端按 id 维护）；前导标记与 loading 的加载动画由客户端决定，形态可能随版本变化；loading 为真时仍可点击展开/折叠
final class CollapseItem extends ItemData {
  const CollapseItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.title = TextValue.empty,
    this.expanded = true,
    this.loading = false,
  });

  final TextValue title;
  final bool expanded;
  final bool loading;

  @override
  String get kind => 'Collapse';

  @override
  CollapseItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    TextValue? title,
    bool? expanded,
    bool? loading,
  }) => CollapseItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    title: title ?? this.title,
    expanded: expanded ?? this.expanded,
    loading: loading ?? this.loading,
  );

  @override
  CollapseItem clone() => copyWith();
}

/// Spinner：加载动画的一帧：帧由客户端动画时钟推进，不支持的客户端不画（不占位）
final class SpinnerItem extends ItemData {
  const SpinnerItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.active = true,
    this.intervalMs = 0,
    this.color = 'hint',
  });

  final bool active;
  final int intervalMs;
  final String color;

  @override
  String get kind => 'Spinner';

  @override
  SpinnerItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    bool? active,
    int? intervalMs,
    String? color,
  }) => SpinnerItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    active: active ?? this.active,
    intervalMs: intervalMs ?? this.intervalMs,
    color: color ?? this.color,
  );

  @override
  SpinnerItem clone() => copyWith();
}

/// ThemeScope：子树样式作用域：包住一块内容，子树按 data 里声明的配色取色；data 的含义由客户端定义（客户端不支持时展开 child，样式不生效，内容照常显示）
final class ThemeScopeItem extends ItemData {
  const ThemeScopeItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.data,
  });

  final Object? data;

  @override
  String get kind => 'ThemeScope';

  @override
  ThemeScopeItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    Object? data,
  }) => ThemeScopeItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    data: data ?? this.data,
  );

  @override
  ThemeScopeItem clone() => copyWith();
}

/// ValueScope：值作用域：在子树里声明一组具名值。块 id 是可写值的保存键（有可写条目时必填，由客户端保留）；values 每项 { id, value, final? }：id 是作用域里的名字，value 是字面量或同步计算表达式，final 缺省 false 是可写值（第一次出现时用 value 当初值，之后由客户端的写入动作修改），final 为 true 是只读值（用当前上下文求值，不能写、不存状态）。子树里的同步计算表达式用 source 读这些名字。客户端不实现时展开 child
final class ValueScopeItem extends ItemData {
  const ValueScopeItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.values,
  });

  final Object? values;

  @override
  String get kind => 'ValueScope';

  @override
  ValueScopeItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    Object? values,
  }) => ValueScopeItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    values: values ?? this.values,
  );

  @override
  ValueScopeItem clone() => copyWith();
}

/// GestureDetector：手势容器（对应 GestureDetector）：单击、双击、长按、右键、中键、拖动（垂直 / 水平 / 平移）、缩放、压感各自可接动作，另带按下、抬起、移动、取消这些过程回调；没写任何回调时只是个透明容器。行为默认 opaque（整块接收，与 Flutter 的 deferToChild 不同：透明子块也能点到）；同时写单击与双击时，单击要等双击判定超时（约 300 毫秒）。缩放、平移、单向拖动三组不能同时生效（与 Flutter 相同），同时写了按「缩放 > 平移 > 单向拖动」只接一组，其余忽略并记一条警告。回调动作会带上指针位置（参数里的 pointer 对象）
final class GestureDetectorItem extends ItemData {
  const GestureDetectorItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.behavior = 'opaque',
    this.onTapDown,
    this.onTapUp,
    this.onTapCancel,
    this.onTap,
    this.onDoubleTapDown,
    this.onDoubleTapCancel,
    this.onDoubleTap,
    this.onLongPressDown,
    this.onLongPressCancel,
    this.onLongPressStart,
    this.onLongPressMoveUpdate,
    this.onLongPressUp,
    this.onLongPressEnd,
    this.onLongPress,
    this.onSecondaryTapDown,
    this.onSecondaryTapUp,
    this.onSecondaryTapCancel,
    this.onSecondaryTap,
    this.onTapMove,
    this.onTertiaryTapDown,
    this.onTertiaryTapUp,
    this.onTertiaryTapCancel,
    this.onSecondaryLongPressDown,
    this.onSecondaryLongPressCancel,
    this.onSecondaryLongPressStart,
    this.onSecondaryLongPressMoveUpdate,
    this.onSecondaryLongPressUp,
    this.onSecondaryLongPressEnd,
    this.onSecondaryLongPress,
    this.onTertiaryLongPressDown,
    this.onTertiaryLongPressCancel,
    this.onTertiaryLongPressStart,
    this.onTertiaryLongPressMoveUpdate,
    this.onTertiaryLongPressUp,
    this.onTertiaryLongPressEnd,
    this.onTertiaryLongPress,
    this.onVerticalDragDown,
    this.onVerticalDragStart,
    this.onVerticalDragUpdate,
    this.onVerticalDragEnd,
    this.onVerticalDragCancel,
    this.onHorizontalDragDown,
    this.onHorizontalDragStart,
    this.onHorizontalDragUpdate,
    this.onHorizontalDragEnd,
    this.onHorizontalDragCancel,
    this.onPanDown,
    this.onPanStart,
    this.onPanUpdate,
    this.onPanEnd,
    this.onPanCancel,
    this.onScaleStart,
    this.onScaleUpdate,
    this.onScaleEnd,
    this.onForcePressStart,
    this.onForcePressPeak,
    this.onForcePressUpdate,
    this.onForcePressEnd,
  });

  final String behavior;
  final UiAction? onTapDown;
  final UiAction? onTapUp;
  final UiAction? onTapCancel;
  final UiAction? onTap;
  final UiAction? onDoubleTapDown;
  final UiAction? onDoubleTapCancel;
  final UiAction? onDoubleTap;
  final UiAction? onLongPressDown;
  final UiAction? onLongPressCancel;
  final UiAction? onLongPressStart;
  final UiAction? onLongPressMoveUpdate;
  final UiAction? onLongPressUp;
  final UiAction? onLongPressEnd;
  final UiAction? onLongPress;
  final UiAction? onSecondaryTapDown;
  final UiAction? onSecondaryTapUp;
  final UiAction? onSecondaryTapCancel;
  final UiAction? onSecondaryTap;
  final UiAction? onTapMove;
  final UiAction? onTertiaryTapDown;
  final UiAction? onTertiaryTapUp;
  final UiAction? onTertiaryTapCancel;
  final UiAction? onSecondaryLongPressDown;
  final UiAction? onSecondaryLongPressCancel;
  final UiAction? onSecondaryLongPressStart;
  final UiAction? onSecondaryLongPressMoveUpdate;
  final UiAction? onSecondaryLongPressUp;
  final UiAction? onSecondaryLongPressEnd;
  final UiAction? onSecondaryLongPress;
  final UiAction? onTertiaryLongPressDown;
  final UiAction? onTertiaryLongPressCancel;
  final UiAction? onTertiaryLongPressStart;
  final UiAction? onTertiaryLongPressMoveUpdate;
  final UiAction? onTertiaryLongPressUp;
  final UiAction? onTertiaryLongPressEnd;
  final UiAction? onTertiaryLongPress;
  final UiAction? onVerticalDragDown;
  final UiAction? onVerticalDragStart;
  final UiAction? onVerticalDragUpdate;
  final UiAction? onVerticalDragEnd;
  final UiAction? onVerticalDragCancel;
  final UiAction? onHorizontalDragDown;
  final UiAction? onHorizontalDragStart;
  final UiAction? onHorizontalDragUpdate;
  final UiAction? onHorizontalDragEnd;
  final UiAction? onHorizontalDragCancel;
  final UiAction? onPanDown;
  final UiAction? onPanStart;
  final UiAction? onPanUpdate;
  final UiAction? onPanEnd;
  final UiAction? onPanCancel;
  final UiAction? onScaleStart;
  final UiAction? onScaleUpdate;
  final UiAction? onScaleEnd;
  final UiAction? onForcePressStart;
  final UiAction? onForcePressPeak;
  final UiAction? onForcePressUpdate;
  final UiAction? onForcePressEnd;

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
  GestureDetectorItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    String? behavior,
    UiAction? onTapDown,
    UiAction? onTapUp,
    UiAction? onTapCancel,
    UiAction? onTap,
    UiAction? onDoubleTapDown,
    UiAction? onDoubleTapCancel,
    UiAction? onDoubleTap,
    UiAction? onLongPressDown,
    UiAction? onLongPressCancel,
    UiAction? onLongPressStart,
    UiAction? onLongPressMoveUpdate,
    UiAction? onLongPressUp,
    UiAction? onLongPressEnd,
    UiAction? onLongPress,
    UiAction? onSecondaryTapDown,
    UiAction? onSecondaryTapUp,
    UiAction? onSecondaryTapCancel,
    UiAction? onSecondaryTap,
    UiAction? onTapMove,
    UiAction? onTertiaryTapDown,
    UiAction? onTertiaryTapUp,
    UiAction? onTertiaryTapCancel,
    UiAction? onSecondaryLongPressDown,
    UiAction? onSecondaryLongPressCancel,
    UiAction? onSecondaryLongPressStart,
    UiAction? onSecondaryLongPressMoveUpdate,
    UiAction? onSecondaryLongPressUp,
    UiAction? onSecondaryLongPressEnd,
    UiAction? onSecondaryLongPress,
    UiAction? onTertiaryLongPressDown,
    UiAction? onTertiaryLongPressCancel,
    UiAction? onTertiaryLongPressStart,
    UiAction? onTertiaryLongPressMoveUpdate,
    UiAction? onTertiaryLongPressUp,
    UiAction? onTertiaryLongPressEnd,
    UiAction? onTertiaryLongPress,
    UiAction? onVerticalDragDown,
    UiAction? onVerticalDragStart,
    UiAction? onVerticalDragUpdate,
    UiAction? onVerticalDragEnd,
    UiAction? onVerticalDragCancel,
    UiAction? onHorizontalDragDown,
    UiAction? onHorizontalDragStart,
    UiAction? onHorizontalDragUpdate,
    UiAction? onHorizontalDragEnd,
    UiAction? onHorizontalDragCancel,
    UiAction? onPanDown,
    UiAction? onPanStart,
    UiAction? onPanUpdate,
    UiAction? onPanEnd,
    UiAction? onPanCancel,
    UiAction? onScaleStart,
    UiAction? onScaleUpdate,
    UiAction? onScaleEnd,
    UiAction? onForcePressStart,
    UiAction? onForcePressPeak,
    UiAction? onForcePressUpdate,
    UiAction? onForcePressEnd,
  }) => GestureDetectorItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    behavior: behavior ?? this.behavior,
    onTapDown: onTapDown ?? this.onTapDown,
    onTapUp: onTapUp ?? this.onTapUp,
    onTapCancel: onTapCancel ?? this.onTapCancel,
    onTap: onTap ?? this.onTap,
    onDoubleTapDown: onDoubleTapDown ?? this.onDoubleTapDown,
    onDoubleTapCancel: onDoubleTapCancel ?? this.onDoubleTapCancel,
    onDoubleTap: onDoubleTap ?? this.onDoubleTap,
    onLongPressDown: onLongPressDown ?? this.onLongPressDown,
    onLongPressCancel: onLongPressCancel ?? this.onLongPressCancel,
    onLongPressStart: onLongPressStart ?? this.onLongPressStart,
    onLongPressMoveUpdate: onLongPressMoveUpdate ?? this.onLongPressMoveUpdate,
    onLongPressUp: onLongPressUp ?? this.onLongPressUp,
    onLongPressEnd: onLongPressEnd ?? this.onLongPressEnd,
    onLongPress: onLongPress ?? this.onLongPress,
    onSecondaryTapDown: onSecondaryTapDown ?? this.onSecondaryTapDown,
    onSecondaryTapUp: onSecondaryTapUp ?? this.onSecondaryTapUp,
    onSecondaryTapCancel: onSecondaryTapCancel ?? this.onSecondaryTapCancel,
    onSecondaryTap: onSecondaryTap ?? this.onSecondaryTap,
    onTapMove: onTapMove ?? this.onTapMove,
    onTertiaryTapDown: onTertiaryTapDown ?? this.onTertiaryTapDown,
    onTertiaryTapUp: onTertiaryTapUp ?? this.onTertiaryTapUp,
    onTertiaryTapCancel: onTertiaryTapCancel ?? this.onTertiaryTapCancel,
    onSecondaryLongPressDown: onSecondaryLongPressDown ?? this.onSecondaryLongPressDown,
    onSecondaryLongPressCancel: onSecondaryLongPressCancel ?? this.onSecondaryLongPressCancel,
    onSecondaryLongPressStart: onSecondaryLongPressStart ?? this.onSecondaryLongPressStart,
    onSecondaryLongPressMoveUpdate: onSecondaryLongPressMoveUpdate ?? this.onSecondaryLongPressMoveUpdate,
    onSecondaryLongPressUp: onSecondaryLongPressUp ?? this.onSecondaryLongPressUp,
    onSecondaryLongPressEnd: onSecondaryLongPressEnd ?? this.onSecondaryLongPressEnd,
    onSecondaryLongPress: onSecondaryLongPress ?? this.onSecondaryLongPress,
    onTertiaryLongPressDown: onTertiaryLongPressDown ?? this.onTertiaryLongPressDown,
    onTertiaryLongPressCancel: onTertiaryLongPressCancel ?? this.onTertiaryLongPressCancel,
    onTertiaryLongPressStart: onTertiaryLongPressStart ?? this.onTertiaryLongPressStart,
    onTertiaryLongPressMoveUpdate: onTertiaryLongPressMoveUpdate ?? this.onTertiaryLongPressMoveUpdate,
    onTertiaryLongPressUp: onTertiaryLongPressUp ?? this.onTertiaryLongPressUp,
    onTertiaryLongPressEnd: onTertiaryLongPressEnd ?? this.onTertiaryLongPressEnd,
    onTertiaryLongPress: onTertiaryLongPress ?? this.onTertiaryLongPress,
    onVerticalDragDown: onVerticalDragDown ?? this.onVerticalDragDown,
    onVerticalDragStart: onVerticalDragStart ?? this.onVerticalDragStart,
    onVerticalDragUpdate: onVerticalDragUpdate ?? this.onVerticalDragUpdate,
    onVerticalDragEnd: onVerticalDragEnd ?? this.onVerticalDragEnd,
    onVerticalDragCancel: onVerticalDragCancel ?? this.onVerticalDragCancel,
    onHorizontalDragDown: onHorizontalDragDown ?? this.onHorizontalDragDown,
    onHorizontalDragStart: onHorizontalDragStart ?? this.onHorizontalDragStart,
    onHorizontalDragUpdate: onHorizontalDragUpdate ?? this.onHorizontalDragUpdate,
    onHorizontalDragEnd: onHorizontalDragEnd ?? this.onHorizontalDragEnd,
    onHorizontalDragCancel: onHorizontalDragCancel ?? this.onHorizontalDragCancel,
    onPanDown: onPanDown ?? this.onPanDown,
    onPanStart: onPanStart ?? this.onPanStart,
    onPanUpdate: onPanUpdate ?? this.onPanUpdate,
    onPanEnd: onPanEnd ?? this.onPanEnd,
    onPanCancel: onPanCancel ?? this.onPanCancel,
    onScaleStart: onScaleStart ?? this.onScaleStart,
    onScaleUpdate: onScaleUpdate ?? this.onScaleUpdate,
    onScaleEnd: onScaleEnd ?? this.onScaleEnd,
    onForcePressStart: onForcePressStart ?? this.onForcePressStart,
    onForcePressPeak: onForcePressPeak ?? this.onForcePressPeak,
    onForcePressUpdate: onForcePressUpdate ?? this.onForcePressUpdate,
    onForcePressEnd: onForcePressEnd ?? this.onForcePressEnd,
  );

  @override
  GestureDetectorItem clone() => copyWith();
}

/// GestureListener：原始指针事件容器（对应 Listener）：按下 / 移动 / 抬起 / 取消 / 悬停 / 滚轮 / 触控板平移缩放各自可接一个动作；没有回调时不拦截任何事件。动作参数带 pointer 对象（本地坐标、设备类型、按键位，移动类回调还有位移、滚轮还有滚动量）；移动类回调触发很密，插件自己节流
final class GestureListenerItem extends ItemData {
  const GestureListenerItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.behavior = 'opaque',
    this.onPointerDown,
    this.onPointerMove,
    this.onPointerUp,
    this.onPointerCancel,
    this.onPointerHover,
    this.onPointerSignal,
    this.onPointerPanZoomStart,
    this.onPointerPanZoomUpdate,
    this.onPointerPanZoomEnd,
  });

  final String behavior;
  final UiAction? onPointerDown;
  final UiAction? onPointerMove;
  final UiAction? onPointerUp;
  final UiAction? onPointerCancel;
  final UiAction? onPointerHover;
  final UiAction? onPointerSignal;
  final UiAction? onPointerPanZoomStart;
  final UiAction? onPointerPanZoomUpdate;
  final UiAction? onPointerPanZoomEnd;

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
  GestureListenerItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    String? behavior,
    UiAction? onPointerDown,
    UiAction? onPointerMove,
    UiAction? onPointerUp,
    UiAction? onPointerCancel,
    UiAction? onPointerHover,
    UiAction? onPointerSignal,
    UiAction? onPointerPanZoomStart,
    UiAction? onPointerPanZoomUpdate,
    UiAction? onPointerPanZoomEnd,
  }) => GestureListenerItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    behavior: behavior ?? this.behavior,
    onPointerDown: onPointerDown ?? this.onPointerDown,
    onPointerMove: onPointerMove ?? this.onPointerMove,
    onPointerUp: onPointerUp ?? this.onPointerUp,
    onPointerCancel: onPointerCancel ?? this.onPointerCancel,
    onPointerHover: onPointerHover ?? this.onPointerHover,
    onPointerSignal: onPointerSignal ?? this.onPointerSignal,
    onPointerPanZoomStart: onPointerPanZoomStart ?? this.onPointerPanZoomStart,
    onPointerPanZoomUpdate: onPointerPanZoomUpdate ?? this.onPointerPanZoomUpdate,
    onPointerPanZoomEnd: onPointerPanZoomEnd ?? this.onPointerPanZoomEnd,
  );

  @override
  GestureListenerItem clone() => copyWith();
}

/// MouseRegion：鼠标区域（对应 MouseRegion）：进入 / 离开 / 悬停各自可接一个动作，cursor 定鼠标指针形状（默认 defer = 交给外层）；opaque 为真（默认）时拦截子块下方的悬停事件。悬停只在桌面端有效，触屏不会触发
final class MouseRegionItem extends ItemData {
  const MouseRegionItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.cursor = 'defer',
    this.opaque = true,
    this.onEnter,
    this.onExit,
    this.onHover,
  });

  final String cursor;
  final bool opaque;
  final UiAction? onEnter;
  final UiAction? onExit;
  final UiAction? onHover;

  @override
  String get kind => 'MouseRegion';

  @override
  Map<String, UiAction?> get gestureActions => <String, UiAction?>{
    'onEnter': onEnter,
    'onExit': onExit,
    'onHover': onHover,
  };

  @override
  MouseRegionItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    String? cursor,
    bool? opaque,
    UiAction? onEnter,
    UiAction? onExit,
    UiAction? onHover,
  }) => MouseRegionItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    cursor: cursor ?? this.cursor,
    opaque: opaque ?? this.opaque,
    onEnter: onEnter ?? this.onEnter,
    onExit: onExit ?? this.onExit,
    onHover: onHover ?? this.onHover,
  );

  @override
  MouseRegionItem clone() => copyWith();
}

/// KV：键值两列
final class KVItem extends ItemData {
  const KVItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.pairs = const <KeyValuePair>[],
    this.keyWidth = SizeValue.autoValue,
    this.sep = ' : ',
  });

  final List<KeyValuePair> pairs;
  final SizeValue keyWidth;
  final String sep;

  @override
  String get kind => 'KV';

  @override
  KVItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    List<KeyValuePair>? pairs,
    SizeValue? keyWidth,
    String? sep,
  }) => KVItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    pairs: pairs ?? this.pairs,
    keyWidth: keyWidth ?? this.keyWidth,
    sep: sep ?? this.sep,
  );

  @override
  KVItem clone() => copyWith();
}

/// Table：表格（未指定宽度的列按内容比例分剩余空间）
final class TableItem extends ItemData {
  const TableItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.header = true,
    this.columns = const <TableColumn>[],
    this.rows = const <List<TableCell>>[],
  });

  final bool header;
  final List<TableColumn> columns;
  final List<List<TableCell>> rows;

  @override
  String get kind => 'Table';

  @override
  TableItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    bool? header,
    List<TableColumn>? columns,
    List<List<TableCell>>? rows,
  }) => TableItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    header: header ?? this.header,
    columns: columns ?? this.columns,
    rows: rows ?? this.rows,
  );

  @override
  TableItem clone() => copyWith();
}

/// Tree：层级列表
final class TreeItem extends ItemData {
  const TreeItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.connector = true,
    this.nodes = const <TreeNode>[],
  });

  final bool connector;
  final List<TreeNode> nodes;

  @override
  String get kind => 'Tree';

  @override
  TreeItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    bool? connector,
    List<TreeNode>? nodes,
  }) => TreeItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    connector: connector ?? this.connector,
    nodes: nodes ?? this.nodes,
  );

  @override
  TreeItem clone() => copyWith();
}

/// Progress：进度/计量
final class ProgressItem extends ItemData {
  const ProgressItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.value = ValueField.none,
    this.total = 100,
    this.label = TextValue.empty,
    this.unit = '%',
    this.showValue = true,
    this.color = 'accent',
    this.thresholds = const <Threshold>[],
    this.width = SizeValue.autoValue,
  });

  final ValueField value;
  final double total;
  final TextValue label;
  final String unit;
  final bool showValue;
  final String color;
  final List<Threshold> thresholds;
  final SizeValue width;

  @override
  String get kind => 'Progress';

  @override
  ProgressItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    ValueField? value,
    double? total,
    TextValue? label,
    String? unit,
    bool? showValue,
    String? color,
    List<Threshold>? thresholds,
    SizeValue? width,
  }) => ProgressItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    value: value ?? this.value,
    total: total ?? this.total,
    label: label ?? this.label,
    unit: unit ?? this.unit,
    showValue: showValue ?? this.showValue,
    color: color ?? this.color,
    thresholds: thresholds ?? this.thresholds,
    width: width ?? this.width,
  );

  @override
  ProgressItem clone() => copyWith();
}

/// Badge：状态小标签
final class BadgeItem extends ItemData {
  const BadgeItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.text = TextValue.empty,
    this.color = 'accent',
  });

  final TextValue text;
  final String color;

  @override
  String get kind => 'Badge';

  @override
  BadgeItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    TextValue? text,
    String? color,
  }) => BadgeItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    text: text ?? this.text,
    color: color ?? this.color,
  );

  @override
  BadgeItem clone() => copyWith();
}

/// Control：交互控件（值变化即派发）
final class ControlItem extends ItemData {
  const ControlItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.control = '',
    this.label = TextValue.empty,
    this.help = TextValue.empty,
    this.options = const <ControlOption>[],
    this.value,
    this.disabled = false,
    this.integer = false,
    this.min = 0,
    this.hasMin = false,
    this.max = 0,
    this.hasMax = false,
    this.step = 0,
    this.hasStep = false,
    this.multiline = false,
  });

  final String control;
  final TextValue label;
  final TextValue help;
  final List<ControlOption> options;
  final Object? value;
  final bool disabled;
  final bool integer;
  final double min;
  final bool hasMin;
  final double max;
  final bool hasMax;
  final double step;
  final bool hasStep;
  final bool multiline;

  @override
  String get kind => 'Control';

  @override
  ControlItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    String? control,
    TextValue? label,
    TextValue? help,
    List<ControlOption>? options,
    Object? value,
    bool? disabled,
    bool? integer,
    double? min,
    bool? hasMin,
    double? max,
    bool? hasMax,
    double? step,
    bool? hasStep,
    bool? multiline,
  }) => ControlItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    control: control ?? this.control,
    label: label ?? this.label,
    help: help ?? this.help,
    options: options ?? this.options,
    value: value ?? this.value,
    disabled: disabled ?? this.disabled,
    integer: integer ?? this.integer,
    min: min ?? this.min,
    hasMin: hasMin ?? this.hasMin,
    max: max ?? this.max,
    hasMax: hasMax ?? this.hasMax,
    step: step ?? this.step,
    hasStep: hasStep ?? this.hasStep,
    multiline: multiline ?? this.multiline,
  );

  @override
  ControlItem clone() => copyWith();
}

/// Markdown：markdown 源码
final class MarkdownItem extends ItemData {
  const MarkdownItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.text = '',
  });

  final String text;

  @override
  String get kind => 'Markdown';

  @override
  MarkdownItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    String? text,
  }) => MarkdownItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    text: text ?? this.text,
  );

  @override
  MarkdownItem clone() => copyWith();
}

/// Icon：图标：GUI 用 name，终端用 glyph（都没有就跳过）
final class IconItem extends ItemData {
  const IconItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.name = '',
    this.glyph = '',
    this.size = SizeValue.autoValue,
    this.color = 'normal',
    this.alt = TextValue.empty,
  });

  final String name;
  final String glyph;
  final SizeValue size;
  final String color;
  final TextValue alt;

  @override
  String get kind => 'Icon';

  @override
  IconItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    String? name,
    String? glyph,
    SizeValue? size,
    String? color,
    TextValue? alt,
  }) => IconItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    name: name ?? this.name,
    glyph: glyph ?? this.glyph,
    size: size ?? this.size,
    color: color ?? this.color,
    alt: alt ?? this.alt,
  );

  @override
  IconItem clone() => copyWith();
}

/// Stack：叠放（终端适配为取最后一个子节点）
final class StackItem extends ItemData {
  const StackItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.align = 'start',
    this.vertical = 'start',
  });

  final String align;
  final String vertical;

  @override
  String get kind => 'Stack';

  @override
  StackItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    String? align,
    String? vertical,
  }) => StackItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    align: align ?? this.align,
    vertical: vertical ?? this.vertical,
  );

  @override
  StackItem clone() => copyWith();
}

/// Image：图片：source 不做限制（惯例 cover/file/asset/url），取不到用 alt 替代；支持圆角、模糊与不透明度
final class ImageItem extends ItemData {
  const ImageItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.source = 'file',
    this.src = '',
    this.width = SizeValue.autoValue,
    this.height = SizeValue.autoValue,
    this.aspect = 0,
    this.radius = 0,
    this.blur = 0,
    this.opacity = 1,
    this.fit = 'contain',
    this.alt = TextValue.empty,
  });

  final String source;
  final String src;
  final SizeValue width;
  final SizeValue height;
  final double aspect;
  final double radius;
  final double blur;
  final double opacity;
  final String fit;
  final TextValue alt;

  @override
  String get kind => 'Image';

  @override
  ImageItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    String? source,
    String? src,
    SizeValue? width,
    SizeValue? height,
    double? aspect,
    double? radius,
    double? blur,
    double? opacity,
    String? fit,
    TextValue? alt,
  }) => ImageItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    source: source ?? this.source,
    src: src ?? this.src,
    width: width ?? this.width,
    height: height ?? this.height,
    aspect: aspect ?? this.aspect,
    radius: radius ?? this.radius,
    blur: blur ?? this.blur,
    opacity: opacity ?? this.opacity,
    fit: fit ?? this.fit,
    alt: alt ?? this.alt,
  );

  @override
  ImageItem clone() => copyWith();
}

/// Sparkline：迷你趋势图（未实现时适配为末值文本）
final class SparklineItem extends ItemData {
  const SparklineItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.data = const <double>[],
    this.height = 1,
    this.glyphStyle = 'block',
    this.min = 0,
    this.hasMin = false,
    this.max = 0,
    this.hasMax = false,
    this.color = 'accent',
    this.colors = const <String>[],
    this.showLast = true,
  });

  final List<double> data;
  final int height;
  final String glyphStyle;
  final double min;
  final bool hasMin;
  final double max;
  final bool hasMax;
  final String color;
  final List<String> colors;
  final bool showLast;

  @override
  String get kind => 'Sparkline';

  @override
  SparklineItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    List<double>? data,
    int? height,
    String? glyphStyle,
    double? min,
    bool? hasMin,
    double? max,
    bool? hasMax,
    String? color,
    List<String>? colors,
    bool? showLast,
  }) => SparklineItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    data: data ?? this.data,
    height: height ?? this.height,
    glyphStyle: glyphStyle ?? this.glyphStyle,
    min: min ?? this.min,
    hasMin: hasMin ?? this.hasMin,
    max: max ?? this.max,
    hasMax: hasMax ?? this.hasMax,
    color: color ?? this.color,
    colors: colors ?? this.colors,
    showLast: showLast ?? this.showLast,
  );

  @override
  SparklineItem clone() => copyWith();
}

/// ListViewBase：按应用的列表组件显示多条数据（只显示，没有工具条与编辑）。列表项除了 title/subtitle/trailing/image/icon/color/selected/action，还可写 custom（任意块，写了就整项内容由它画，行内自动插入的编辑/多选/拖拽按钮不受影响）、path（路径/身份）、isDir（目录项）与 data（附加数据，任意 JSON：本库只当原文携带，由客户端自己解释）
final class ListViewBaseItem extends ItemData {
  const ListViewBaseItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.items = const <ListItem>[],
    this.layout = 'auto',
    this.variant = 'card',
    this.height = SizeValue.autoValue,
    this.padding = Edges.zero,
    this.hasPadding = false,
    this.header = const <ItemData>[],
    this.footer = const <ItemData>[],
    this.emptyText = TextValue.empty,
    this.itemAction,
  });

  final List<ListItem> items;
  final String layout;
  final String variant;
  final SizeValue height;
  final Edges padding;
  final bool hasPadding;
  final List<ItemData> header;
  final List<ItemData> footer;
  final TextValue emptyText;
  final UiAction? itemAction;

  @override
  String get kind => 'ListViewBase';

  @override
  ListViewBaseItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    List<ListItem>? items,
    String? layout,
    String? variant,
    SizeValue? height,
    Edges? padding,
    bool? hasPadding,
    List<ItemData>? header,
    List<ItemData>? footer,
    TextValue? emptyText,
    UiAction? itemAction,
  }) => ListViewBaseItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    items: items ?? this.items,
    layout: layout ?? this.layout,
    variant: variant ?? this.variant,
    height: height ?? this.height,
    padding: padding ?? this.padding,
    hasPadding: hasPadding ?? this.hasPadding,
    header: header ?? this.header,
    footer: footer ?? this.footer,
    emptyText: emptyText ?? this.emptyText,
    itemAction: itemAction ?? this.itemAction,
  );

  @override
  ListViewBaseItem clone() => copyWith();
}

/// ListView：带工具条的列表（编辑 / 多选 / 加删 / 定位 / 菜单 / 下拉刷新 / 加载更多）。列表项除 title/subtitle/trailing/image/icon/color/selected/action 外还可写 custom（任意块，整项内容由它画；行内自动插入的编辑/多选/拖拽按钮保留）、path、isDir、data
final class ListViewItem extends ItemData {
  const ListViewItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.items = const <ListItem>[],
    this.layout = 'auto',
    this.variant = 'card',
    this.height = SizeValue.autoValue,
    this.padding = Edges.zero,
    this.hasPadding = false,
    this.header = const <ItemData>[],
    this.footer = const <ItemData>[],
    this.emptyText = TextValue.empty,
    this.itemAction,
    this.toolbar = const <ItemData>[],
    this.menu = const <MenuItem>[],
    this.itemMenu = const <MenuItem>[],
    this.editAction,
    this.saveAction,
    this.addAction,
    this.removeAction,
    this.removeCheckedAction,
    this.removeTipTitle = TextValue.empty,
    this.positionAction,
    this.refreshAction,
    this.loadMoreAction,
    this.enableCheck = true,
    this.enableDrop = true,
    this.showCount = false,
  });

  final List<ListItem> items;
  final String layout;
  final String variant;
  final SizeValue height;
  final Edges padding;
  final bool hasPadding;
  final List<ItemData> header;
  final List<ItemData> footer;
  final TextValue emptyText;
  final UiAction? itemAction;
  final List<ItemData> toolbar;
  final List<MenuItem> menu;
  final List<MenuItem> itemMenu;
  final UiAction? editAction;
  final UiAction? saveAction;
  final UiAction? addAction;
  final UiAction? removeAction;
  final UiAction? removeCheckedAction;
  final TextValue removeTipTitle;
  final UiAction? positionAction;
  final UiAction? refreshAction;
  final UiAction? loadMoreAction;
  final bool enableCheck;
  final bool enableDrop;
  final bool showCount;

  @override
  String get kind => 'ListView';

  @override
  ListViewItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    List<ListItem>? items,
    String? layout,
    String? variant,
    SizeValue? height,
    Edges? padding,
    bool? hasPadding,
    List<ItemData>? header,
    List<ItemData>? footer,
    TextValue? emptyText,
    UiAction? itemAction,
    List<ItemData>? toolbar,
    List<MenuItem>? menu,
    List<MenuItem>? itemMenu,
    UiAction? editAction,
    UiAction? saveAction,
    UiAction? addAction,
    UiAction? removeAction,
    UiAction? removeCheckedAction,
    TextValue? removeTipTitle,
    UiAction? positionAction,
    UiAction? refreshAction,
    UiAction? loadMoreAction,
    bool? enableCheck,
    bool? enableDrop,
    bool? showCount,
  }) => ListViewItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    items: items ?? this.items,
    layout: layout ?? this.layout,
    variant: variant ?? this.variant,
    height: height ?? this.height,
    padding: padding ?? this.padding,
    hasPadding: hasPadding ?? this.hasPadding,
    header: header ?? this.header,
    footer: footer ?? this.footer,
    emptyText: emptyText ?? this.emptyText,
    itemAction: itemAction ?? this.itemAction,
    toolbar: toolbar ?? this.toolbar,
    menu: menu ?? this.menu,
    itemMenu: itemMenu ?? this.itemMenu,
    editAction: editAction ?? this.editAction,
    saveAction: saveAction ?? this.saveAction,
    addAction: addAction ?? this.addAction,
    removeAction: removeAction ?? this.removeAction,
    removeCheckedAction: removeCheckedAction ?? this.removeCheckedAction,
    removeTipTitle: removeTipTitle ?? this.removeTipTitle,
    positionAction: positionAction ?? this.positionAction,
    refreshAction: refreshAction ?? this.refreshAction,
    loadMoreAction: loadMoreAction ?? this.loadMoreAction,
    enableCheck: enableCheck ?? this.enableCheck,
    enableDrop: enableDrop ?? this.enableDrop,
    showCount: showCount ?? this.showCount,
  );

  @override
  ListViewItem clone() => copyWith();
}

/// UISlot：在那位置渲染另一个插槽的内容：可以是应用预留的插槽，也可以是插件自己声明（`<客户端>.ui.slot.define`）的插槽。作用域变量继续有效，并额外提供 scope:<客户端>.slot.args（块上的 args）；没有注册内容、内容解析不出来、插槽被撤销或嵌套循环时画 fallback，没有 fallback 就不占位。只接受 insert / replace 两种插槽，嵌套深度最多 4 层
final class UISlotItem extends ItemData {
  const UISlotItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.slot = '',
    this.args,
    this.slotFallback,
  });

  final String slot;
  final Object? args;
  final ItemData? slotFallback;

  @override
  String get kind => 'UISlot';

  @override
  UISlotItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    String? slot,
    Object? args,
    ItemData? slotFallback,
  }) => UISlotItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    slot: slot ?? this.slot,
    args: args ?? this.args,
    slotFallback: slotFallback ?? this.slotFallback,
  );

  @override
  UISlotItem clone() => copyWith();
}

/// 客户端定义里的块（`musicxx.*` 等）：字段按客户端定义的字段表放进通用容器
final class ClientItem extends ItemData {
  /// [client] 不给时新建一张空表（解析要往里写字段）
  ClientItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.kindText = '',
    Map<String, Object?>? client,
  }) : client = client ?? <String, Object?>{};

  /// 规范名（`musicxx.Xxx` 这种全名）
  final String kindText;

  /// 键 = JSON 字段名；值类型由客户端定义里该字段的 `type` 决定
  final Map<String, Object?> client;

  @override
  String get kind => kindText;

  @override
  ClientItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    String? kindText,
    Map<String, Object?>? client,
  }) => ClientItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    kindText: kindText ?? this.kindText,
    client: client ?? this.client,
  );

  @override
  ClientItem clone() =>
      copyWith(client: Map<String, Object?>.of(client));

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
  const UnknownItem({
    super.id,
    super.known,
    super.foreign,
    super.children,
    super.visible,
    super.action,
    super.fallback,
    this.kindText = '',
  });

  /// 记下来的 kind 原文
  final String kindText;

  @override
  String get kind => kindText;

  @override
  UnknownItem copyWith({
    String? id,
    bool? known,
    bool? foreign,
    List<ItemData>? children,
    ValueField? visible,
    UiAction? action,
    String? fallback,
    String? kindText,
  }) => UnknownItem(
    id: id ?? this.id,
    known: known ?? this.known,
    foreign: foreign ?? this.foreign,
    children: children ?? this.children,
    visible: visible ?? this.visible,
    action: action ?? this.action,
    fallback: fallback ?? this.fallback,
    kindText: kindText ?? this.kindText,
  );

  @override
  UnknownItem clone() => copyWith();
}
