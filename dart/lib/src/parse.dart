// 组件描述 → 规范模型（解析与序列化，Dart 绑定）
//
// 与 C++ 绑定同一套规则：未知组件 / 未知字段 / 未知枚举值 / 超限内容都不使整份描述失效，
// 按"跳过 / 默认值 / 截断"处理并记进 [ParseReport]。
import 'capabilities.dart';
import 'client.dart';
import 'gen/blocks.g.dart';
import 'model.dart';

/// 解析过程中的提示（客户端记日志；不影响结果）
class ParseReport {
  final List<String> warnings = <String>[];

  /// 是否存在任何截断
  bool truncated = false;

  void warn(String message) => warnings.add(message);
}

Map<String, Object?>? _asMap(Object? value) =>
    value is Map ? value.cast<String, Object?>() : null;

String _str(Map<String, Object?> json, String key) {
  final Object? value = json[key];
  return value is String ? value : '';
}

bool _has(Map<String, Object?> json, String key) =>
    json.containsKey(key) && null != json[key];

double _num(Map<String, Object?> json, String key, double fallback) {
  final Object? value = json[key];
  return value is num ? value.toDouble() : fallback;
}

bool _bool(Map<String, Object?> json, String key, bool fallback) {
  final Object? value = json[key];
  return value is bool ? value : fallback;
}

/// 枚举字段：忽略大小写匹配生成表，未命中用默认值
String _enum(Map<String, Object?> json, String key, List<String> values, String fallback) {
  final String raw = _str(json, key);
  if (raw.isEmpty) {
    return fallback;
  }
  for (final String value in values) {
    if (value.toLowerCase() == raw.toLowerCase()) {
      return value;
    }
  }
  return fallback;
}

String _color(Map<String, Object?> json, String key, [String fallback = 'normal']) =>
    _enum(json, key, kEnumColor, fallback);

/// 数值钳制（解析时的范围保护：NaN 与越界值都退化成边界值）
double _clampRange(double value, double min, double max) {
  if (value.isNaN || value < min) {
    return min;
  }
  if (value > max) {
    return max;
  }
  return value;
}

/// 取上限（0 = 不限制）：解析规模限制已移除，`Limits` 的默认值就是 0
int _limitCount(int value, int limit) =>
    (limit > 0 && value > limit) ? limit : value;

String _clampBytes(String text, int maxBytes) {
  if (maxBytes <= 0 || text.length <= maxBytes) {
    return text;
  }
  // Dart 字符串按 UTF-16 计，按字符边界截断不会切坏代理对
  int cut = maxBytes;
  if (cut > 0 && cut < text.length) {
    final int unit = text.codeUnitAt(cut);
    if (unit >= 0xDC00 && unit <= 0xDFFF) {
      cut -= 1;
    }
  }
  return text.substring(0, cut);
}

TextValue _textValue(Object? value) {
  if (value is String) {
    return TextValue.of(value);
  }
  final Map<String, Object?>? map = _asMap(value);
  if (null == map) {
    if (value is num || value is bool) {
      return TextValue.of(stringifyValue(value));
    }
    return TextValue.empty;
  }
  // 值表达式：文本字段也能写节点（每帧求值），原样保留
  if (map['kind'] is String) {
    return TextValue.ofExpr(value);
  }
  return TextValue(
    key: _str(map, 'key'),
    fallback: _str(map, 'fallback'),
    args: map['args'],
  );
}

SizeValue _sizeValue(Object? value, ParseReport? report, String what) {
  if (value is num) {
    final double v = value.toDouble();
    if (v < 0) {
      report?.warn('$what 给了负值 ${formatNumber(v)}，按 0 处理');
      return const SizeValue.value(0);
    }
    return SizeValue.value(v);
  }
  if (value is String) {
    final String text = value.toLowerCase();
    if (text == 'auto' || text == 'gap') {
      return SizeValue.autoValue;
    }
    report?.warn('$what 的尺寸写法 `$value` 无法识别，按 auto 处理');
    return SizeValue.autoValue;
  }
  final Map<String, Object?>? map = _asMap(value);
  if (null != map) {
    // 值表达式：带 `kind` 的对象交给客户端求值（GUI 每帧算；终端侧按 auto 忽略）
    if (map['kind'] is String) {
      return SizeValue.expr(value);
    }
    if (map.containsKey('percent')) {
      final Object? percent = map['percent'];
      final double p = percent is num ? percent.toDouble() : 0;
      if (p < 0) {
        report?.warn('$what 的 percent 为负，按 0 处理');
        return const SizeValue.percent(0);
      }
      return SizeValue.percent(p);
    }
  }
  return SizeValue.autoValue;
}

Edges _edges(Object? value, ParseReport? report, String what) {
  if (value is num) {
    final double v = value.toDouble();
    if (v < 0) {
      report?.warn('$what 给了负值 ${formatNumber(v)}，按 0 处理');
      return Edges.zero;
    }
    return Edges.all(v);
  }
  final Map<String, Object?>? map = _asMap(value);
  if (null == map) {
    return Edges.zero;
  }
  double pick(String key, double fallback) {
    final Object? raw = map[key];
    if (raw is! num) {
      return fallback;
    }
    final double v = raw.toDouble();
    if (v < 0) {
      report?.warn('$what.$key 给了负值，按 0 处理');
      return 0;
    }
    return v;
  }

  final double all = pick('all', 0);
  final double horizontal = pick('horizontal', all);
  final double vertical = pick('vertical', all);
  return Edges(
    left: pick('left', horizontal),
    top: pick('top', vertical),
    right: pick('right', horizontal),
    bottom: pick('bottom', vertical),
  );
}

UiAction? _action(Object? value) {
  if (value is String) {
    return UiAction(kind: ActionKind.call, name: value);
  }
  final Map<String, Object?>? map = _asMap(value);
  if (null == map) {
    return null;
  }
  final String kind = _enum(map, 'kind', kEnumActionKind, 'none');
  switch (kind) {
    case 'call':
      return UiAction(
        kind: ActionKind.call,
        name: _str(map, 'name'),
        args: map['args'],
        timeoutMs: _num(map, 'timeoutMs', 0).toInt(),
      );
    case 'route':
      return UiAction(kind: ActionKind.route, route: _str(map, 'route'));
    default:
      return null;
  }
}

/// 解析一个动作描述（块字段与客户端扩展点里的 `action` 共用同一套语义）
///
/// 允许字符串短写（= `{kind: call, name: <短名>}`）与 `{kind: call|route|none}`
/// （kind 忽略大小写；未知 kind 返回 `null`）。
UiAction? parseAction(Object? json) => _action(json);

/// 解析一个文本取值（块字段与客户端自己携带的 JSON 数据共用同一套语义）
///
/// 允许字符串、`{key, fallback, args}` 与值表达式节点（`{kind: …}`）；数字 / 布尔按文本处理。
/// 客户端解释自己的通用载体（例如列表项的 `data`）时用它，就能与块字段保持一致。
TextValue parseTextValue(Object? json) => _textValue(json);

class _Ctx {
  _Ctx(this.limits, this.report);

  final Limits limits;
  final ParseReport? report;

  void warn(String message) => report?.warn(message);

  void truncate(String message) {
    report
      ?..warn(message)
      ..truncated = true;
  }
}

/// 客户端块的字段 → 通用容器（按定义里的字段表，库不认字段含义）
///
/// [children] / [singleChild] 是块解析里的子块工具（带层级与数量上限）。
void _parseClientFields(
  ClientBlockMeta meta,
  Map<String, Object?> json,
  ItemData item,
  _Ctx ctx,
  List<ItemData> Function(String key, String what) children,
  List<ItemData> Function(String key, String what) singleChild,
) {
  final ClientDefinition? client = installedClientDefinition;
  for (final ClientFieldMeta field in meta.fields) {
    final String name = field.name;
    final String type = field.type;
    final String what = '${meta.kind}.$name';
    if (type == 'text') {
      item.client[name] = _textValue(json[name]);
    } else if (type == 'string') {
      item.client[name] = _str(json, name);
    } else if (type == 'color') {
      final List<String> values = client?.enumValues('color', kEnumColor) ?? kEnumColor;
      item.client[name] = _enum(
        json,
        name,
        values,
        field.def.isEmpty ? 'normal' : field.def,
      );
    } else if (field.isEnum) {
      final List<String> base = kEnums[field.enumName] ?? const <String>[];
      final List<String> values =
          client?.enumValues(field.enumName, base) ?? base;
      item.client[name] = _enum(json, name, values, field.def);
    } else if (type == 'bool') {
      item.client[name] = _bool(json, name, field.def == 'true');
    } else if (type == 'int' || type == 'float') {
      item.client[name] = _num(json, name, double.tryParse(field.def) ?? 0);
    } else if (type == 'size') {
      if (_has(json, name)) {
        item.client[name] = _sizeValue(json[name], ctx.report, what);
      }
    } else if (type == 'edges') {
      if (_has(json, name)) {
        item.client[name] = _edges(json[name], ctx.report, what);
      }
    } else if (type == 'action') {
      item.client[name] = _action(json[name]);
    } else if (type == 'value') {
      if (_has(json, name)) {
        item.client[name] = ValueField(json[name]);
      }
    } else if (type == 'json') {
      item.client[name] = json[name];
    } else if (type == 'items') {
      item.client[name] = children(name, what);
    } else if (type == 'item') {
      item.client[name] = singleChild(name, what);
    } else if (type == 'listItems') {
      item.client[name] = _listItems(json[name], ctx, what);
    } else if (type == 'menuItems') {
      item.client[name] = _menuItems(json[name], ctx, what);
    } else {
      ctx.warn('客户端块 $what 的字段类型 `$type` 不认识，已忽略');
    }
  }
}

/// 客户端块的通用容器 → JSON（按定义里的字段表，缺省值不输出）
void _dumpClientFields(
  ClientBlockMeta meta,
  ItemData item,
  Map<String, Object?> out,
) {
  for (final ClientFieldMeta field in meta.fields) {
    final String name = field.name;
    final String type = field.type;
    if (null == item.client[name]) {
      continue;
    }
    if (type == 'text') {
      final TextValue text = item.clientText(name);
      if (!text.isEmpty) {
        out[name] = dumpTextValue(text);
      }
    } else if (type == 'string' || type == 'color' || field.isEnum) {
      final String text = item.clientString(name);
      if (text.isNotEmpty && text != field.def) {
        out[name] = text;
      }
    } else if (type == 'bool') {
      final bool flag = item.clientBool(name);
      if (flag != (field.def == 'true')) {
        out[name] = flag;
      }
    } else if (type == 'int' || type == 'float') {
      final double number = item.clientNumber(name);
      if (number != (double.tryParse(field.def) ?? 0)) {
        out[name] = number;
      }
    } else if (type == 'size') {
      final SizeValue? size = item.clientSize(name);
      if (null != size && !size.isAuto) {
        out[name] = dumpSizeValue(size);
      }
    } else if (type == 'edges') {
      final Edges? edges = item.clientEdges(name);
      if (null != edges) {
        out[name] = dumpEdges(edges);
      }
    } else if (type == 'action') {
      final Object? action = dumpAction(item.clientAction(name));
      if (null != action) {
        out[name] = action;
      }
    } else if (type == 'value') {
      final ValueField field2 = item.clientValue(name);
      if (false == field2.isEmpty) {
        out[name] = dumpValueField(field2);
      }
    } else if (type == 'json') {
      out[name] = item.client[name];
    } else if (type == 'items') {
      final List<ItemData> blocks = item.clientBlocks(name);
      if (blocks.isNotEmpty) {
        out[name] = dumpBlocks(blocks);
      }
    } else if (type == 'item') {
      final List<ItemData> blocks = item.clientBlocks(name);
      if (blocks.isNotEmpty) {
        out[name] = dumpItem(blocks.first);
      }
    } else if (type == 'listItems') {
      final List<ListItem> listItems = item.clientListItems(name);
      if (listItems.isNotEmpty) {
        out[name] = <Object?>[
          for (final ListItem listItem in listItems) dumpListItem(listItem),
        ];
      }
    } else if (type == 'menuItems') {
      final List<MenuItem> menuItems = item.clientMenuItems(name);
      if (menuItems.isNotEmpty) {
        out[name] = <Object?>[
          for (final MenuItem menuItem in menuItems) dumpMenuItem(menuItem),
        ];
      }
    }
  }
}

ItemData _parseBlockImpl(Object? value, _Ctx ctx, int depth) {
  final Map<String, Object?>? json = _asMap(value);
  if (null == json) {
    final ItemData item = ItemData();
    item.known = false;
    return item;
  }

  final String rawKind = _str(json, 'kind');
  final ClientDefinition? client = installedClientDefinition;
  final ClientBlockMeta? clientMeta = client?.metaOf(rawKind);
  final String? canonical =
      null != clientMeta ? clientMeta.kind : canonicalKind(rawKind);
  if (null == canonical) {
    final ItemData item = ItemData(kind: rawKind.isEmpty ? 'Text' : rawKind);
    item.known = false;
    // 别的客户端的块：整块忽略（不是“本客户端不支持”），不参与降级
    item.foreign = null != client && client.isForeign(rawKind);
    item.fallback = _str(json, 'fallback');
    return item;
  }

  final ItemData item = ItemData(kind: canonical);
  item.id = _str(json, 'id');
  item.fallback = _str(json, 'fallback');
  item.action = _action(json['action']);
  // 公共字段：`visible`（布尔字面量或值表达式；求值为假时客户端不画这一块）
  if (_has(json, 'visible')) {
    item.visible = ValueField(json['visible']);
  }

  if (_has(json, 'text')) {
    final Object? raw = json['text'];
    item.text = raw is String
        ? TextValue.of(_clampBytes(raw, ctx.limits.maxTextBytes))
        : _textValue(raw);
  }

  List<ItemData> children(String key, String what) {
    final Object? raw = json[key];
    if (raw is! List) {
      return <ItemData>[];
    }
    // 顶层块算第 1 层：块自身在第 depth 层（0 起），子块在第 depth+1 层
    if (ctx.limits.maxDepth > 0 && depth >= ctx.limits.maxDepth) {
      ctx.truncate('$what 超过层级上限 ${ctx.limits.maxDepth}，子块被丢弃');
      return <ItemData>[];
    }
    final int count = _limitCount(raw.length, ctx.limits.maxItems);
    if (count < raw.length) {
      ctx.truncate('$what 的子块超过上限 ${ctx.limits.maxItems}，已截断');
    }
    return <ItemData>[
      for (int i = 0; i < count; i++) _parseBlockImpl(raw[i], ctx, depth + 1),
    ];
  }

  /// 单块容器的子块（字段 `child`，模型里也存进 [ItemData.children]，最多一项）
  ///
  /// 写成数组时按第一块处理（旧的 `children` 写法）并记一条提示；空数组与其它类型都当作没有子块。
  List<ItemData> singleChild(String key, String what) {
    Object? raw = json[key];
    if (raw is List) {
      if (raw.isEmpty) {
        return <ItemData>[];
      }
      ctx.warn('$what 只收一块（$key），给了 ${raw.length} 块，只画第一块');
      raw = raw.first;
    }
    if (raw is! Map) {
      return <ItemData>[];
    }
    if (ctx.limits.maxDepth > 0 && depth >= ctx.limits.maxDepth) {
      ctx.truncate('$what 超过层级上限 ${ctx.limits.maxDepth}，子块被丢弃');
      return <ItemData>[];
    }
    return <ItemData>[_parseBlockImpl(raw, ctx, depth + 1)];
  }

  // 客户端专属块：公共字段已经写好，其余字段按定义里的字段表解析
  if (null != clientMeta) {
    _parseClientFields(clientMeta, json, item, ctx, children, singleChild);
    return item;
  }

  switch (canonical) {
    case 'Text':
      item.textType = _enum(json, 'type', kEnumTextType, 'body');
      item.color = _color(json, 'color');
      item.bold = _bool(json, 'bold', false);
      item.dim = _bool(json, 'dim', false);
      item.mono = _bool(json, 'mono', false);
      item.wrap = _bool(json, 'wrap', true);
      item.maxLines = _num(json, 'maxLines', 0).toInt();
      item.align = _enum(json, 'align', kEnumAlignH, 'start');
      return item;
    case 'Divider':
      return item;
    case 'Gap':
      item.size = _has(json, 'size')
          ? _sizeValue(json['size'], ctx.report, 'Gap.size')
          : SizeValue.autoValue;
      return item;
    case 'Button':
      item.label = _textValue(json['label']);
      item.variant = _enum(json, 'variant', kEnumButtonVariant, 'normal');
      item.highlight = _bool(json, 'highlight', false);
      item.icon = _str(json, 'icon');
      item.glyph = _str(json, 'glyph');
      // 不写 color 就是空串（按主题取色）；写了就用它当内容色
      item.color = _color(json, 'color', '');
      item.size = _has(json, 'size')
          ? _sizeValue(json['size'], ctx.report, 'Button.size')
          : SizeValue.autoValue;
      item.disabled = _bool(json, 'disabled', false);
      return item;
    case 'Block':
      item.title = _textValue(json['title']);
      item.variant = _enum(json, 'variant', kEnumBlockVariant, 'card');
      if (_has(json, 'padding')) {
        item.padding = _edges(json['padding'], ctx.report, 'Block.padding');
        item.hasPadding = true;
      }
      if (_has(json, 'margin')) {
        item.margin = _edges(json['margin'], ctx.report, 'Block.margin');
        item.hasMargin = true;
      }
      item.children = singleChild('child', 'Block.child');
      return item;
    case 'Row':
    case 'Column':
      if (_has(json, 'gap')) {
        item.gap = _sizeValue(json['gap'], ctx.report, '${item.kind}.gap');
        item.hasGap = true;
      }
      item.main = _enum(json, 'main', kEnumMainAxis, 'start');
      item.cross = _enum(json, 'cross', kEnumAlignHV, 'start');
      item.children = children('children', '${item.kind}.children');
      return item;
    case 'Expanded':
    case 'Spacer':
      final int flex = _num(json, 'flex', 1).toInt();
      if (flex < 1) {
        ctx.warn('${item.kind}.flex 小于 1 没有意义，按 1 处理');
        item.flex = 1;
      } else {
        item.flex = flex;
      }
      if (canonical == 'Expanded') {
        item.children = singleChild('child', 'Expanded.child');
      }
      return item;
    case 'SizedBox':
      if (_has(json, 'width')) {
        item.width = _sizeValue(json['width'], ctx.report, 'SizedBox.width');
      }
      if (_has(json, 'height')) {
        item.height = _sizeValue(json['height'], ctx.report, 'SizedBox.height');
      }
      item.aspect = _num(json, 'aspect', 0);
      item.children = singleChild('child', 'SizedBox.child');
      return item;
    case 'Padding':
      item.padding = _edges(json['padding'], ctx.report, 'Padding.padding');
      item.hasPadding = true;
      item.children = singleChild('child', 'Padding.child');
      return item;
    case 'Align':
      item.align = _enum(json, 'align', kEnumAlignHV, 'center');
      item.vertical = _enum(json, 'vertical', kEnumAlignHV, 'center');
      item.children = singleChild('child', 'Align.child');
      return item;
    case 'Collapse':
      item.title = _textValue(json['title']);
      item.expanded = _bool(json, 'expanded', true);
      item.children = singleChild('child', 'Collapse.child');
      return item;
    case 'ThemeScope':
      // data 的意思由客户端定义（musicxx 用 lib/src/ui_theme.dart 里的配色规格）
      item.themeData = json['data'];
      item.children = singleChild('child', 'ThemeScope.child');
      return item;
    case 'GestureDetector':
      item.behavior = _enum(json, 'behavior', kEnumHitTestBehavior, 'opaque');
      item.onTapDown = _action(json['onTapDown']);
      item.onTapUp = _action(json['onTapUp']);
      item.onTapCancel = _action(json['onTapCancel']);
      item.onTap = _action(json['onTap']);
      item.onDoubleTapDown = _action(json['onDoubleTapDown']);
      item.onDoubleTapCancel = _action(json['onDoubleTapCancel']);
      item.onDoubleTap = _action(json['onDoubleTap']);
      item.onLongPressDown = _action(json['onLongPressDown']);
      item.onLongPressCancel = _action(json['onLongPressCancel']);
      item.onLongPressStart = _action(json['onLongPressStart']);
      item.onLongPressMoveUpdate = _action(json['onLongPressMoveUpdate']);
      item.onLongPressUp = _action(json['onLongPressUp']);
      item.onLongPressEnd = _action(json['onLongPressEnd']);
      item.onLongPress = _action(json['onLongPress']);
      item.onSecondaryTapDown = _action(json['onSecondaryTapDown']);
      item.onSecondaryTapUp = _action(json['onSecondaryTapUp']);
      item.onSecondaryTapCancel = _action(json['onSecondaryTapCancel']);
      item.onSecondaryTap = _action(json['onSecondaryTap']);
      item.onTapMove = _action(json['onTapMove']);
      item.onTertiaryTapDown = _action(json['onTertiaryTapDown']);
      item.onTertiaryTapUp = _action(json['onTertiaryTapUp']);
      item.onTertiaryTapCancel = _action(json['onTertiaryTapCancel']);
      item.onSecondaryLongPressDown = _action(json['onSecondaryLongPressDown']);
      item.onSecondaryLongPressCancel = _action(json['onSecondaryLongPressCancel']);
      item.onSecondaryLongPressStart = _action(json['onSecondaryLongPressStart']);
      item.onSecondaryLongPressMoveUpdate = _action(
        json['onSecondaryLongPressMoveUpdate'],
      );
      item.onSecondaryLongPressUp = _action(json['onSecondaryLongPressUp']);
      item.onSecondaryLongPressEnd = _action(json['onSecondaryLongPressEnd']);
      item.onSecondaryLongPress = _action(json['onSecondaryLongPress']);
      item.onTertiaryLongPressDown = _action(json['onTertiaryLongPressDown']);
      item.onTertiaryLongPressCancel = _action(json['onTertiaryLongPressCancel']);
      item.onTertiaryLongPressStart = _action(json['onTertiaryLongPressStart']);
      item.onTertiaryLongPressMoveUpdate = _action(
        json['onTertiaryLongPressMoveUpdate'],
      );
      item.onTertiaryLongPressUp = _action(json['onTertiaryLongPressUp']);
      item.onTertiaryLongPressEnd = _action(json['onTertiaryLongPressEnd']);
      item.onTertiaryLongPress = _action(json['onTertiaryLongPress']);
      item.onVerticalDragDown = _action(json['onVerticalDragDown']);
      item.onVerticalDragStart = _action(json['onVerticalDragStart']);
      item.onVerticalDragUpdate = _action(json['onVerticalDragUpdate']);
      item.onVerticalDragEnd = _action(json['onVerticalDragEnd']);
      item.onVerticalDragCancel = _action(json['onVerticalDragCancel']);
      item.onHorizontalDragDown = _action(json['onHorizontalDragDown']);
      item.onHorizontalDragStart = _action(json['onHorizontalDragStart']);
      item.onHorizontalDragUpdate = _action(json['onHorizontalDragUpdate']);
      item.onHorizontalDragEnd = _action(json['onHorizontalDragEnd']);
      item.onHorizontalDragCancel = _action(json['onHorizontalDragCancel']);
      item.onPanDown = _action(json['onPanDown']);
      item.onPanStart = _action(json['onPanStart']);
      item.onPanUpdate = _action(json['onPanUpdate']);
      item.onPanEnd = _action(json['onPanEnd']);
      item.onPanCancel = _action(json['onPanCancel']);
      item.onScaleStart = _action(json['onScaleStart']);
      item.onScaleUpdate = _action(json['onScaleUpdate']);
      item.onScaleEnd = _action(json['onScaleEnd']);
      item.onForcePressStart = _action(json['onForcePressStart']);
      item.onForcePressPeak = _action(json['onForcePressPeak']);
      item.onForcePressUpdate = _action(json['onForcePressUpdate']);
      item.onForcePressEnd = _action(json['onForcePressEnd']);
      item.children = singleChild('child', 'GestureDetector.child');
      return item;
    case 'GestureListener':
      item.behavior = _enum(json, 'behavior', kEnumHitTestBehavior, 'opaque');
      item.onPointerDown = _action(json['onPointerDown']);
      item.onPointerMove = _action(json['onPointerMove']);
      item.onPointerUp = _action(json['onPointerUp']);
      item.onPointerCancel = _action(json['onPointerCancel']);
      item.onPointerHover = _action(json['onPointerHover']);
      item.onPointerSignal = _action(json['onPointerSignal']);
      item.onPointerPanZoomStart = _action(json['onPointerPanZoomStart']);
      item.onPointerPanZoomUpdate = _action(json['onPointerPanZoomUpdate']);
      item.onPointerPanZoomEnd = _action(json['onPointerPanZoomEnd']);
      item.children = singleChild('child', 'GestureListener.child');
      return item;
    case 'MouseRegion':
      item.cursor = _enum(json, 'cursor', kEnumMouseCursor, 'defer');
      item.opaque = _bool(json, 'opaque', true);
      item.onEnter = _action(json['onEnter']);
      item.onExit = _action(json['onExit']);
      item.onHover = _action(json['onHover']);
      item.children = singleChild('child', 'MouseRegion.child');
      return item;
    case 'KV':
      item.pairs = _pairs(json['pairs'], ctx, 'KV.pairs');
      item.sep = _has(json, 'sep') ? _str(json, 'sep') : ' : ';
      item.keyWidth = _has(json, 'keyWidth')
          ? _sizeValue(json['keyWidth'], ctx.report, 'KV.keyWidth')
          : SizeValue.autoValue;
      return item;
    case 'Table':
      item.header = _bool(json, 'header', true);
      item.columns = _columns(json['columns'], ctx, 'Table.columns');
      item.rows = _rows(json['rows'], ctx, 'Table.rows');
      return item;
    case 'Tree':
      item.connector = _bool(json, 'connector', true);
      item.nodes = _nodes(json['nodes'], ctx, 'Tree.nodes');
      return item;
    case 'Progress':
      item.value = ValueField(null == json['value'] ? 0 : json['value']);
      item.total = _num(json, 'total', 100);
      item.label = _textValue(json['label']);
      item.unit = _has(json, 'unit') ? _str(json, 'unit') : '%';
      item.showValue = _bool(json, 'showValue', true);
      item.color = _color(json, 'color', 'accent');
      item.thresholds = _thresholds(json['thresholds'], ctx);
      if (_has(json, 'width')) {
        item.width = _sizeValue(json['width'], ctx.report, 'Progress.width');
      }
      return item;
    case 'Badge':
      item.color = _color(json, 'color', 'accent');
      return item;
    case 'Control':
      item.control = _enum(json, 'control', kEnumControlKind, '');
      item.label = _textValue(json['label']);
      item.help = _textValue(json['help']);
      item.options = _options(json['options'], ctx, 'Control.options');
      item.controlValue = json['value'];
      item.disabled = _bool(json, 'disabled', false);
      item.integer = _bool(json, 'integer', false);
      item.multiline = _bool(json, 'multiline', false);
      if (_has(json, 'min')) {
        item.hasMin = true;
        item.minValue = _num(json, 'min', 0);
      }
      if (_has(json, 'max')) {
        item.hasMax = true;
        item.maxValue = _num(json, 'max', 0);
      }
      if (_has(json, 'step')) {
        item.hasStep = true;
        item.step = _num(json, 'step', 0);
      }
      return item;
    case 'Markdown':
      final String source = _str(json, 'text');
      item.markdown = _clampBytes(source, ctx.limits.maxTextBytes);
      if (item.markdown.length < source.length) {
        ctx.truncate('Markdown 文本超过长度上限，已截断');
      }
      return item;
    case 'Icon':
      item.icon = _str(json, 'name');
      item.glyph = _str(json, 'glyph');
      item.color = _color(json, 'color');
      item.alt = _textValue(json['alt']);
      if (_has(json, 'size')) {
        item.size = _sizeValue(json['size'], ctx.report, 'Icon.size');
      }
      return item;
    case 'Stack':
      item.align = _enum(json, 'align', kEnumAlignHV, 'start');
      item.vertical = _enum(json, 'vertical', kEnumAlignHV, 'start');
      item.children = children('children', 'Stack.children');
      return item;
    case 'Image':
      item.source = _has(json, 'source') ? _str(json, 'source') : 'file';
      item.src = _str(json, 'src');
      item.aspect = _num(json, 'aspect', 0);
      item.radius = _num(json, 'radius', 0);
      // 模糊与不透明度：写错值只退化成边界值（负数按 0、超过上限按上限）
      item.blur = _clampRange(_num(json, 'blur', 0), 0, 64);
      item.opacity = _clampRange(_num(json, 'opacity', 1), 0, 1);
      item.fit = _enum(json, 'fit', kEnumImageFit, 'contain');
      item.alt = _textValue(json['alt']);
      if (_has(json, 'width')) {
        item.width = _sizeValue(json['width'], ctx.report, 'Image.width');
      }
      if (_has(json, 'height')) {
        item.height = _sizeValue(json['height'], ctx.report, 'Image.height');
      }
      return item;
    case 'Diff':
      item.path = _clampBytes(_str(json, 'path'), ctx.limits.maxTextBytes);
      item.oldStr = _clampBytes(_str(json, 'oldStr'), ctx.limits.maxTextBytes);
      item.newStr = _clampBytes(_str(json, 'newStr'), ctx.limits.maxTextBytes);
      return item;
    case 'Sparkline':
      item.data = _numbers(json['data'], ctx, 'Sparkline.data');
      item.glyphHeight = _num(json, 'height', 1).toInt();
      item.glyphStyle = _enum(json, 'glyphStyle', kEnumSparkStyle, 'block');
      item.color = _color(json, 'color', 'accent');
      item.showLast = _bool(json, 'showLast', true);
      item.colors = _colors(json['colors'], ctx);
      if (_has(json, 'min')) {
        item.hasMin = true;
        item.minValue = _num(json, 'min', 0);
      }
      if (_has(json, 'max')) {
        item.hasMax = true;
        item.maxValue = _num(json, 'max', 0);
      }
      return item;
    case 'Diagram':
      item.mermaid = _clampBytes(_str(json, 'mermaid'), ctx.limits.maxTextBytes);
      return item;
    case 'ListViewBase':
    case 'ListView':
      item.items = _listItems(json['items'], ctx, '$canonical.items');
      item.layout = _enum(json, 'layout', kEnumListLayout, 'auto');
      item.variant = _enum(json, 'variant', kEnumListVariant, 'card');
      if (_has(json, 'height')) {
        item.height = _sizeValue(json['height'], ctx.report, '$canonical.height');
      }
      if (_has(json, 'padding')) {
        item.padding = _edges(json['padding'], ctx.report, '$canonical.padding');
        item.hasPadding = true;
      }
      item.headerBlocks = children('header', '$canonical.header');
      item.footerBlocks = children('footer', '$canonical.footer');
      item.emptyText = _textValue(json['emptyText']);
      item.itemAction = _action(json['itemAction']);
      if (canonical == 'ListView') {
        item.toolbar = children('toolbar', 'ListView.toolbar');
        item.menu = _menuItems(json['menu'], ctx, 'ListView.menu');
        item.itemMenu = _menuItems(json['itemMenu'], ctx, 'ListView.itemMenu');
        item.editAction = _action(json['editAction']);
        item.saveAction = _action(json['saveAction']);
        item.addAction = _action(json['addAction']);
        item.removeAction = _action(json['removeAction']);
        item.removeCheckedAction = _action(json['removeCheckedAction']);
        item.positionAction = _action(json['positionAction']);
        item.refreshAction = _action(json['refreshAction']);
        item.loadMoreAction = _action(json['loadMoreAction']);
        item.removeTipTitle = _textValue(json['removeTipTitle']);
        item.enableCheck = _bool(json, 'enableCheck', true);
        item.enableDrop = _bool(json, 'enableDrop', true);
        item.showCount = _bool(json, 'showCount', false);
      }
      return item;
    case 'musicxx.DirListView':
      item.items = _listItems(json['items'], ctx, 'musicxx.DirListView.items');
      item.dirPath = _textValue(json['path']);
      item.multi = _bool(json, 'multi', false);
      item.showPath = _bool(json, 'showPath', true);
      item.variant = _enum(json, 'variant', kEnumListVariant, 'card');
      if (_has(json, 'height')) {
        item.height = _sizeValue(json['height'], ctx.report, 'musicxx.DirListView.height');
      }
      if (_has(json, 'padding')) {
        item.padding =
            _edges(json['padding'], ctx.report, 'musicxx.DirListView.padding');
        item.hasPadding = true;
      }
      item.emptyText = _textValue(json['emptyText']);
      item.itemAction = _action(json['itemAction']);
      item.pathAction = _action(json['pathAction']);
      item.selectAction = _action(json['selectAction']);
      item.refreshAction = _action(json['refreshAction']);
      item.loadMoreAction = _action(json['loadMoreAction']);
      return item;
    case 'musicxx.SongListView':
      // 歌曲结果模板：条目字段与 ListView 一样，但没有逐条的 action（点行就是播放）
      item.items = _listItems(
        json['items'],
        ctx,
        'musicxx.SongListView.items',
      );
      item.layout = _enum(json, 'layout', kEnumListLayout, 'auto');
      item.variant = _enum(json, 'variant', kEnumListVariant, 'card');
      if (_has(json, 'height')) {
        item.height = _sizeValue(
          json['height'],
          ctx.report,
          'musicxx.SongListView.height',
        );
      }
      if (_has(json, 'padding')) {
        item.padding = _edges(
          json['padding'],
          ctx.report,
          'musicxx.SongListView.padding',
        );
        item.hasPadding = true;
      }
      item.emptyText = _textValue(json['emptyText']);
      // 结果还在取：客户端只画列表的加载占位（闪光骨架）
      item.loading = _bool(json, 'loading', false);
      item.itemMenu = _menuItems(
        json['itemMenu'],
        ctx,
        'musicxx.SongListView.itemMenu',
      );
      return item;
    case 'musicxx.AdaptLayout':
      item.columnBody = children('columnBody', 'musicxx.AdaptLayout.columnBody');
      item.rowBody = children('rowBody', 'musicxx.AdaptLayout.rowBody');
      item.columnSecondBody =
          children('columnSecondBody', 'musicxx.AdaptLayout.columnSecondBody');
      item.rowSecondBody =
          children('rowSecondBody', 'musicxx.AdaptLayout.rowSecondBody');
      item.rowBodyRatio = _num(json, 'rowBodyRatio', 0.5);
      item.columnBodyRatio = _num(json, 'columnBodyRatio', 0.5);
      item.animate = _bool(json, 'enableAnimations', false);
      return item;
    case 'UISlot':
      // 槽位 id 接受简称（`playing.lyric.top`）与全名（`musicxx.ui.…` / `plugin.<插件>.ui.…`）；
      // 这里只补全主程序的简称，插件槽位的合法性由客户端的槽位表判定
      item.slot = _str(json, 'slot');
      if (item.slot.isEmpty) {
        ctx.warn('UISlot 缺少 slot（槽位 id），这一块不渲染');
      }
      item.slotArgs = json['args'];
      // `fallback` 是一块（不是文本）：没有内容时画它
      final List<ItemData> fallbackBlocks = singleChild('fallback', 'UISlot.fallback');
      item.slotFallback = fallbackBlocks.isEmpty ? null : fallbackBlocks.first;
      return item;
    case 'musicxx.Shader':
      item.bundle = _str(json, 'bundle');
      item.speed = _num(json, 'speed', 1);
      item.maxFps = _num(json, 'maxFps', 0).toInt();
      item.animate = _bool(json, 'animate', true);
      item.resolutionScale = _num(json, 'resolutionScale', 1);
      item.shaderArgs = json['args'];
      return item;
    case 'musicxx.AnimatedBuilder':
      // 通道表与过渡控制值都保留原始 JSON：值表达式由客户端（GUI）求值
      item.animValues = json['values'];
      item.maxFps = _num(json, 'maxFps', 0).toInt();
      item.children = singleChild('child', 'musicxx.AnimatedBuilder.child');
      return item;
    case 'musicxx.SizeTransition':
    case 'musicxx.FadeTransition':
    case 'musicxx.SlideTransition':
    case 'musicxx.ScaleTransition':
    case 'musicxx.RotationTransition':
      // 控制值与起止值都保留原始 JSON：字面量直接用，值表达式由客户端每帧求值
      item.animValue = ValueField(null == json['value'] ? 1 : json['value']);
      item.curve = _enum(json, 'curve', kEnumEase, '');
      final bool numericFromTo = canonical == 'musicxx.ScaleTransition' ||
          canonical == 'musicxx.RotationTransition';
      item.animFrom = ValueField(json['from'] ?? (numericFromTo ? 0 : null));
      item.animTo = ValueField(json['to'] ?? (numericFromTo ? 1 : null));
      if (canonical == 'musicxx.SizeTransition') {
        item.axis = _enum(json, 'axis', kEnumAxis, 'vertical');
        item.axisAlignment = _num(json, 'axisAlignment', -1);
      }
      item.children = singleChild('child', '$canonical.child');
      return item;
    default:
      return item;
  }
}

List<KeyValuePair> _pairs(Object? value, _Ctx ctx, String what) {
  if (value is! List) {
    return <KeyValuePair>[];
  }
  final int count = _limitCount(value.length, ctx.limits.maxItems);
  if (count < value.length) {
    ctx.truncate('$what 的条目超过上限，已截断');
  }
  final List<KeyValuePair> out = <KeyValuePair>[];
  for (int i = 0; i < count; i++) {
    final Map<String, Object?>? map = _asMap(value[i]);
    if (null == map) {
      continue;
    }
    out.add(
      KeyValuePair(
        key: _textValue(map['k']),
        value: _textValue(map['v']),
        kColor: _color(map, 'kColor', ''),
        vColor: _color(map, 'vColor', ''),
      ),
    );
  }
  return out;
}

List<TableColumn> _columns(Object? value, _Ctx ctx, String what) {
  if (value is! List) {
    return <TableColumn>[];
  }
  final int count = _limitCount(value.length, ctx.limits.maxTableColumns);
  if (count < value.length) {
    ctx.truncate('$what 的列数超过上限 ${ctx.limits.maxTableColumns}，已截断');
  }
  final List<TableColumn> out = <TableColumn>[];
  for (int i = 0; i < count; i++) {
    final Map<String, Object?>? map = _asMap(value[i]);
    if (null == map) {
      out.add(TableColumn(title: _textValue(value[i])));
      continue;
    }
    out.add(
      TableColumn(
        title: _textValue(map['title']),
        align: _enum(map, 'align', kEnumAlignH, 'start'),
        width: _has(map, 'width')
            ? _sizeValue(map['width'], ctx.report, '$what[$i].width')
            : SizeValue.autoValue,
        color: _color(map, 'color', ''),
      ),
    );
  }
  return out;
}

List<List<TableCell>> _rows(Object? value, _Ctx ctx, String what) {
  if (value is! List) {
    return <List<TableCell>>[];
  }
  final int count = _limitCount(value.length, ctx.limits.maxTableRows);
  if (count < value.length) {
    ctx.truncate('$what 的行数超过上限 ${ctx.limits.maxTableRows}，已截断');
  }
  final List<List<TableCell>> out = <List<TableCell>>[];
  for (int i = 0; i < count; i++) {
    final Object? row = value[i];
    final List<TableCell> cells = <TableCell>[];
    if (row is List) {
      final int cellCount = _limitCount(row.length, ctx.limits.maxTableColumns);
      if (cellCount < row.length) {
        ctx.truncate('$what[$i] 的单元格超过列数上限，已截断');
      }
      for (int c = 0; c < cellCount; c++) {
        final Map<String, Object?>? map = _asMap(row[c]);
        if (null == map) {
          cells.add(TableCell(text: _textValue(row[c])));
          continue;
        }
        cells.add(
          TableCell(
            text: _textValue(map['text']),
            color: _color(map, 'color', ''),
            action: _action(map['action']),
          ),
        );
      }
    }
    out.add(cells);
  }
  return out;
}

TreeNode _treeNode(Object? value, _Ctx ctx, int depth, List<int> budget) {
  final Map<String, Object?>? map = _asMap(value);
  if (null == map || budget[0] <= 0) {
    return const TreeNode();
  }
  budget[0] -= 1;
  final Object? rawChildren = map['children'];
  final List<TreeNode> children = <TreeNode>[];
  if (rawChildren is List &&
      (ctx.limits.maxDepth <= 0 || depth < ctx.limits.maxDepth)) {
    final int count = _limitCount(rawChildren.length, ctx.limits.maxItems);
    if (count < rawChildren.length) {
      ctx.truncate('树节点的子节点超过上限，已截断');
    }
    for (int i = 0; i < count; i++) {
      children.add(_treeNode(rawChildren[i], ctx, depth + 1, budget));
    }
  }
  return TreeNode(
    label: _textValue(map['label']),
    color: _color(map, 'color', ''),
    action: _action(map['action']),
    children: children,
  );
}

List<TreeNode> _nodes(Object? value, _Ctx ctx, String what) {
  if (value is! List) {
    return <TreeNode>[];
  }
  /// 节点总数上限：0 = 不限制
  final List<int> budget = <int>[
    ctx.limits.maxTreeNodes > 0 ? ctx.limits.maxTreeNodes : 0x7FFFFFFF,
  ];
  final int count = _limitCount(value.length, ctx.limits.maxItems);
  if (count < value.length) {
    ctx.truncate('$what 的节点超过上限，已截断');
  }
  final List<TreeNode> out = <TreeNode>[];
  for (int i = 0; i < count && budget[0] > 0; i++) {
    out.add(_treeNode(value[i], ctx, 0, budget));
  }
  if (budget[0] <= 0) {
    ctx.truncate('$what 的节点总数超过上限 ${ctx.limits.maxTreeNodes}，已截断');
  }
  return out;
}

List<Threshold> _thresholds(Object? value, _Ctx ctx) {
  if (value is! List) {
    return <Threshold>[];
  }
  final List<Threshold> out = <Threshold>[];
  for (final Object? node in value) {
    final Map<String, Object?>? map = _asMap(node);
    if (null == map) {
      continue;
    }
    out.add(Threshold(at: _num(map, 'at', 0), color: _color(map, 'color', 'accent')));
  }
  return out;
}

List<double> _numbers(Object? value, _Ctx ctx, String what) {
  if (value is! List) {
    return <double>[];
  }
  final int count = _limitCount(value.length, ctx.limits.maxDataPoints);
  if (count < value.length) {
    ctx.truncate('$what 的数据点超过上限，已截断');
  }
  return <double>[
    for (int i = 0; i < count; i++)
      if (value[i] is num) (value[i] as num).toDouble(),
  ];
}

List<String> _colors(Object? value, _Ctx ctx) {
  if (value is! List) {
    return <String>[];
  }
  final List<String> out = <String>[];
  for (final Object? node in value) {
    if (node is! String) {
      continue;
    }
    for (final String color in kEnumColor) {
      if (color.toLowerCase() == node.toLowerCase()) {
        out.add(color);
        break;
      }
    }
  }
  return out;
}

/// 列表项数组（`listItems`）：非对象元素直接忽略（列表项没有短写形态）
List<ListItem> _listItems(Object? value, _Ctx ctx, String what) {
  if (value is! List) {
    return <ListItem>[];
  }
  final int count = _limitCount(value.length, ctx.limits.maxItems);
  if (count < value.length) {
    ctx.truncate('$what 的条目超过上限，已截断');
  }
  final List<ListItem> out = <ListItem>[];
  for (int i = 0; i < count; i++) {
    final Map<String, Object?>? map = _asMap(value[i]);
    if (null == map) {
      ctx.warn('$what[$i] 不是对象，已跳过');
      continue;
    }
    out.add(
      ListItem(
        id: _str(map, 'id'),
        title: _textValue(map['title']),
        subtitle: _textValue(map['subtitle']),
        trailing: _textValue(map['trailing']),
        image: _str(map, 'image'),
        icon: _str(map, 'icon'),
        color: _color(map, 'color'),
        selected: _bool(map, 'selected', false),
        path: _str(map, 'path'),
        isDir: _bool(map, 'isDir', false),
        // 附加数据：原文携带（客户端自己解释）
        data: map['data'],
        custom: _childBlocks(map['custom'], ctx, '$what[$i].custom'),
        action: _action(map['action']),
      ),
    );
  }
  return out;
}

/// 列表项里的自定义块（`ListItem.custom`）：算第 1 层（列表块自身是第 0 层）
List<ItemData> _childBlocks(Object? value, _Ctx ctx, String what) {
  if (value is! List) {
    return <ItemData>[];
  }
  if (ctx.limits.maxDepth > 0 && 1 >= ctx.limits.maxDepth) {
    ctx.truncate('$what 超过层级上限 ${ctx.limits.maxDepth}，子块被丢弃');
    return <ItemData>[];
  }
  final int count = _limitCount(value.length, ctx.limits.maxItems);
  if (count < value.length) {
    ctx.truncate('$what 的子块超过上限 ${ctx.limits.maxItems}，已截断');
  }
  return <ItemData>[
    for (int i = 0; i < count; i++) _parseBlockImpl(value[i], ctx, 1),
  ];
}

/// 菜单项数组（`menuItems`）：非对象元素直接忽略
List<MenuItem> _menuItems(Object? value, _Ctx ctx, String what) {
  if (value is! List) {
    return <MenuItem>[];
  }
  final int count = _limitCount(value.length, ctx.limits.maxItems);
  if (count < value.length) {
    ctx.truncate('$what 的条目超过上限，已截断');
  }
  final List<MenuItem> out = <MenuItem>[];
  for (int i = 0; i < count; i++) {
    final Map<String, Object?>? map = _asMap(value[i]);
    if (null == map) {
      ctx.warn('$what[$i] 不是对象，已跳过');
      continue;
    }
    out.add(
      MenuItem(
        title: _textValue(map['title']),
        icon: _str(map, 'icon'),
        action: _action(map['action']),
      ),
    );
  }
  return out;
}

List<ControlOption> _options(Object? value, _Ctx ctx, String what) {
  if (value is! List) {
    return <ControlOption>[];
  }
  final int count = _limitCount(value.length, ctx.limits.maxItems);
  if (count < value.length) {
    ctx.truncate('$what 的候选项超过上限，已截断');
  }
  final List<ControlOption> out = <ControlOption>[];
  for (int i = 0; i < count; i++) {
    final Map<String, Object?>? map = _asMap(value[i]);
    if (null == map) {
      out.add(ControlOption(value: value[i], label: _textValue(value[i])));
      continue;
    }
    out.add(
      ControlOption(
        value: map['value'],
        label: _textValue(map['label']),
        color: _color(map, 'color', ''),
      ),
    );
  }
  return out;
}

/// 解析单个块
ItemData parseBlock(Object? json, {Limits limits = const Limits(), ParseReport? report}) =>
    _parseBlockImpl(json, _Ctx(limits, report), 0);

/// 解析块数组（也接受 `{blocks:[…]}` / `{items:[…]}` 包装）
List<ItemData> parseBlocks(
  Object? json, {
  Limits limits = const Limits(),
  ParseReport? report,
}) {
  final _Ctx ctx = _Ctx(limits, report);
  Object? array = json;
  final Map<String, Object?>? map = _asMap(json);
  if (null != map) {
    array = map['blocks'] ?? map['items'];
  }
  if (array is! List) {
    return <ItemData>[];
  }
  return _parseBlockImplList(array, ctx);
}

List<ItemData> _parseBlockImplList(List<Object?> array, _Ctx ctx) {
  final int count = _limitCount(array.length, ctx.limits.maxItems);
  if (count < array.length) {
    ctx.truncate('blocks 的子块超过上限 ${ctx.limits.maxItems}，已截断');
  }
  return <ItemData>[
    for (int i = 0; i < count; i++) _parseBlockImpl(array[i], ctx, 0),
  ];
}

/// 解析一份界面内容（`{title, subtitle, blocks}` 或裸块数组）
UiDocument parseDocument(
  Object? json, {
  Limits limits = const Limits(),
  ParseReport? report,
}) {
  final UiDocument doc = UiDocument();
  final _Ctx ctx = _Ctx(limits, report);
  if (json is List) {
    doc.blocks = _parseBlockImplList(json, ctx);
    return doc;
  }
  final Map<String, Object?>? map = _asMap(json);
  if (null == map) {
    return doc;
  }
  doc.title = _textValue(map['title']);
  doc.subtitle = _textValue(map['subtitle']);
  final Object? blocks = map['blocks'] ?? map['items'];
  if (blocks is List) {
    doc.blocks = _parseBlockImplList(blocks, ctx);
  }
  return doc;
}

// ===== 序列化 =====

Object? _textValueToJson(TextValue value) {
  if (value.isExpr) {
    return value.expr;
  }
  if (value.key.isEmpty && null == value.args) {
    return value.fallback;
  }
  return <String, Object?>{
    if (value.key.isNotEmpty) 'key': value.key,
    if (value.fallback.isNotEmpty) 'fallback': value.fallback,
    if (null != value.args) 'args': value.args,
  };
}

Object _sizeValueToJson(SizeValue value) {
  switch (value.mode) {
    case SizeMode.value:
      return value.value;
    case SizeMode.percent:
      return <String, Object?>{'percent': value.value};
    case SizeMode.expr:
      return value.expr ?? 'auto';
    case SizeMode.auto:
      return 'auto';
  }
}

Map<String, Object?> _edgesToJson(Edges edges) => <String, Object?>{
      'left': edges.left,
      'top': edges.top,
      'right': edges.right,
      'bottom': edges.bottom,
    };

Object? _actionToJson(UiAction? action) {
  if (null == action || action.isEmpty) {
    return null;
  }
  switch (action.kind) {
    case ActionKind.call:
      if (null == action.args && action.timeoutMs <= 0) {
        return action.name;
      }
      return <String, Object?>{
        'kind': 'call',
        'name': action.name,
        if (null != action.args) 'args': action.args,
        if (action.timeoutMs > 0) 'timeoutMs': action.timeoutMs,
      };
    case ActionKind.route:
      return <String, Object?>{'kind': 'route', 'route': action.route};
    case ActionKind.none:
      return null;
  }
}

/// 手势块的回调动作写进序列化结果（空动作不写）
///
/// 同一个块类型只用得到自己那几个字段，但统一按 [ItemData.gestureActions] 过一遍最简单：
/// 没写的动作是 null，不会写进结果。
void _putGestureActions(Map<String, Object?> out, ItemData item) {
  for (final MapEntry<String, UiAction?> entry in item.gestureActions.entries) {
    final Object? value = _actionToJson(entry.value);
    if (null != value) {
      out[entry.key] = value;
    }
  }
}

/// 组件项 → JSON（字段取缺省值时不输出）
Map<String, Object?> dumpItem(ItemData item) {
  final Map<String, Object?> out = <String, Object?>{'kind': item.kind};
  if (!item.known) {
    if (item.fallback.isNotEmpty) {
      out['fallback'] = item.fallback;
    }
    return out;
  }
  if (item.id.isNotEmpty) {
    out['id'] = item.id;
  }
  // 公共字段：`visible`（非 false 时不输出，保持往返最小）
  if (false == item.visible.isEmpty) {
    out['visible'] = item.visible.raw;
  }
  void putChildren() {
    if (item.children.isNotEmpty) {
      out['children'] = <Object?>[for (final ItemData child in item.children) dumpItem(child)];
    }
  }

  /// 单块容器：子块写在 `child`（模型里的 [ItemData.children] 最多一项）
  void putChild() {
    if (item.children.isNotEmpty) {
      out['child'] = dumpItem(item.children.first);
    }
  }

  // 客户端专属块：字段按定义里的字段表回写（命中时不再走下面按块名写的分支）
  final ClientBlockMeta? clientMeta =
      installedClientDefinition?.metaOf(item.kind);
  if (null != clientMeta) {
    _dumpClientFields(clientMeta, item, out);
    final Object? clientAction = _actionToJson(item.action);
    if (null != clientAction) {
      out['action'] = clientAction;
    }
    return out;
  }

  switch (item.kind) {
    case 'Text':
      if (item.text.isNotEmpty) {
        out['text'] = _textValueToJson(item.text);
      }
      out['type'] = item.textType;
      out['color'] = item.color;
      if (item.bold) {
        out['bold'] = true;
      }
      if (item.dim) {
        out['dim'] = true;
      }
      if (item.mono) {
        out['mono'] = true;
      }
      out['wrap'] = item.wrap;
      if (item.maxLines > 0) {
        out['maxLines'] = item.maxLines;
      }
      out['align'] = item.align;
      break;
    case 'Gap':
      out['size'] = _sizeValueToJson(item.size);
      break;
    case 'Button':
      if (item.label.isNotEmpty) {
        out['label'] = _textValueToJson(item.label);
      }
      out['variant'] = item.variant;
      if (item.icon.isNotEmpty) {
        out['icon'] = item.icon;
      }
      if (item.glyph.isNotEmpty) {
        out['glyph'] = item.glyph;
      }
      if (item.color.isNotEmpty) {
        out['color'] = item.color;
      }
      if (!item.size.isAuto) {
        out['size'] = _sizeValueToJson(item.size);
      }
      if (item.highlight) {
        out['highlight'] = true;
      }
      if (item.disabled) {
        out['disabled'] = true;
      }
      break;
    case 'Block':
      if (item.title.isNotEmpty) {
        out['title'] = _textValueToJson(item.title);
      }
      out['variant'] = item.variant;
      if (item.hasPadding) {
        out['padding'] = _edgesToJson(item.padding);
      }
      if (item.hasMargin) {
        out['margin'] = _edgesToJson(item.margin);
      }
      putChild();
      break;
    case 'Row':
    case 'Column':
      if (item.hasGap) {
        out['gap'] = _sizeValueToJson(item.gap);
      }
      out['main'] = item.main;
      out['cross'] = item.cross;
      putChildren();
      break;
    case 'Expanded':
    case 'Spacer':
      out['flex'] = item.flex;
      if (item.kind == 'Expanded') {
        putChild();
      }
      break;
    case 'SizedBox':
      if (!item.width.isAuto) {
        out['width'] = _sizeValueToJson(item.width);
      }
      if (!item.height.isAuto) {
        out['height'] = _sizeValueToJson(item.height);
      }
      if (item.aspect > 0) {
        out['aspect'] = item.aspect;
      }
      putChild();
      break;
    case 'Padding':
      out['padding'] = _edgesToJson(item.padding);
      putChild();
      break;
    case 'Align':
      out['align'] = item.align;
      out['vertical'] = item.vertical;
      putChild();
      break;
    case 'Collapse':
      if (item.title.isNotEmpty) {
        out['title'] = _textValueToJson(item.title);
      }
      out['expanded'] = item.expanded;
      putChild();
      break;
    case 'ThemeScope':
      if (null != item.themeData) {
        out['data'] = item.themeData;
      }
      putChild();
      break;
    case 'GestureDetector':
      if (item.behavior != 'opaque') {
        out['behavior'] = item.behavior;
      }
      _putGestureActions(out, item);
      putChild();
      break;
    case 'GestureListener':
      if (item.behavior != 'opaque') {
        out['behavior'] = item.behavior;
      }
      _putGestureActions(out, item);
      putChild();
      break;
    case 'MouseRegion':
      if (item.cursor != 'defer') {
        out['cursor'] = item.cursor;
      }
      if (!item.opaque) {
        out['opaque'] = false;
      }
      _putGestureActions(out, item);
      putChild();
      break;
    case 'KV':
      out['pairs'] = <Object?>[
        for (final KeyValuePair pair in item.pairs)
          <String, Object?>{
            'k': _textValueToJson(pair.key),
            'v': _textValueToJson(pair.value),
            if (pair.kColor.isNotEmpty) 'kColor': pair.kColor,
            if (pair.vColor.isNotEmpty) 'vColor': pair.vColor,
          },
      ];
      out['keyWidth'] = _sizeValueToJson(item.keyWidth);
      out['sep'] = item.sep;
      break;
    case 'Table':
      out['header'] = item.header;
      out['columns'] = <Object?>[
        for (final TableColumn column in item.columns)
          <String, Object?>{
            if (column.title.isNotEmpty) 'title': _textValueToJson(column.title),
            'align': column.align,
            if (!column.width.isAuto) 'width': _sizeValueToJson(column.width),
            if (column.color.isNotEmpty) 'color': column.color,
          },
      ];
      out['rows'] = <Object?>[
        for (final List<TableCell> row in item.rows)
          <Object?>[
            for (final TableCell cell in row)
              if (cell.color.isEmpty && null == cell.action)
                _textValueToJson(cell.text)
              else
                <String, Object?>{
                  'text': _textValueToJson(cell.text),
                  if (cell.color.isNotEmpty) 'color': cell.color,
                  if (null != _actionToJson(cell.action)) 'action': _actionToJson(cell.action),
                },
          ],
      ];
      break;
    case 'Tree':
      out['connector'] = item.connector;
      out['nodes'] = <Object?>[
        for (final TreeNode node in item.nodes) _treeNodeToJson(node),
      ];
      break;
    case 'Progress':
      out['value'] = item.value.raw ?? 0;
      out['total'] = item.total;
      if (item.label.isNotEmpty) {
        out['label'] = _textValueToJson(item.label);
      }
      out['unit'] = item.unit;
      out['showValue'] = item.showValue;
      out['color'] = item.color;
      if (item.thresholds.isNotEmpty) {
        out['thresholds'] = <Object?>[
          for (final Threshold threshold in item.thresholds)
            <String, Object?>{'at': threshold.at, 'color': threshold.color},
        ];
      }
      if (!item.width.isAuto) {
        out['width'] = _sizeValueToJson(item.width);
      }
      break;
    case 'Badge':
      if (item.text.isNotEmpty) {
        out['text'] = _textValueToJson(item.text);
      }
      out['color'] = item.color;
      break;
    case 'Control':
      out['control'] = item.control;
      if (item.label.isNotEmpty) {
        out['label'] = _textValueToJson(item.label);
      }
      if (item.help.isNotEmpty) {
        out['help'] = _textValueToJson(item.help);
      }
      if (item.options.isNotEmpty) {
        out['options'] = <Object?>[
          for (final ControlOption option in item.options)
            <String, Object?>{
              'value': option.value,
              'label': _textValueToJson(option.label),
              if (option.color.isNotEmpty) 'color': option.color,
            },
        ];
      }
      if (null != item.controlValue) {
        out['value'] = item.controlValue;
      }
      if (item.disabled) {
        out['disabled'] = true;
      }
      if (item.integer) {
        out['integer'] = true;
      }
      if (item.multiline) {
        out['multiline'] = true;
      }
      if (item.hasMin) {
        out['min'] = item.minValue;
      }
      if (item.hasMax) {
        out['max'] = item.maxValue;
      }
      if (item.hasStep) {
        out['step'] = item.step;
      }
      break;
    case 'Markdown':
      out['text'] = item.markdown;
      break;
    case 'Icon':
      if (item.icon.isNotEmpty) {
        out['name'] = item.icon;
      }
      if (item.glyph.isNotEmpty) {
        out['glyph'] = item.glyph;
      }
      if (!item.size.isAuto) {
        out['size'] = _sizeValueToJson(item.size);
      }
      out['color'] = item.color;
      break;
    case 'Stack':
      out['align'] = item.align;
      out['vertical'] = item.vertical;
      putChildren();
      break;
    case 'Image':
      out['source'] = item.source;
      out['src'] = item.src;
      if (!item.width.isAuto) {
        out['width'] = _sizeValueToJson(item.width);
      }
      if (!item.height.isAuto) {
        out['height'] = _sizeValueToJson(item.height);
      }
      if (item.aspect > 0) {
        out['aspect'] = item.aspect;
      }
      if (item.radius > 0) {
        out['radius'] = item.radius;
      }
      if (item.blur > 0) {
        out['blur'] = item.blur;
      }
      if (item.opacity < 1) {
        out['opacity'] = item.opacity;
      }
      out['fit'] = item.fit;
      if (item.alt.isNotEmpty) {
        out['alt'] = _textValueToJson(item.alt);
      }
      break;
    case 'Diff':
      if (item.path.isNotEmpty) {
        out['path'] = item.path;
      }
      out['oldStr'] = item.oldStr;
      out['newStr'] = item.newStr;
      break;
    case 'Sparkline':
      out['data'] = item.data;
      out['height'] = item.glyphHeight;
      out['glyphStyle'] = item.glyphStyle;
      if (item.hasMin) {
        out['min'] = item.minValue;
      }
      if (item.hasMax) {
        out['max'] = item.maxValue;
      }
      out['color'] = item.color;
      out['showLast'] = item.showLast;
      if (item.colors.isNotEmpty) {
        out['colors'] = item.colors;
      }
      break;
    case 'Diagram':
      out['mermaid'] = item.mermaid;
      break;
    case 'ListViewBase':
    case 'ListView':
      out['items'] = <Object?>[
        for (final ListItem listItem in item.items) _listItemToJson(listItem),
      ];
      out['layout'] = item.layout;
      out['variant'] = item.variant;
      if (!item.height.isAuto) {
        out['height'] = _sizeValueToJson(item.height);
      }
      if (item.hasPadding) {
        out['padding'] = _edgesToJson(item.padding);
      }
      if (item.headerBlocks.isNotEmpty) {
        out['header'] = dumpBlocks(item.headerBlocks);
      }
      if (item.footerBlocks.isNotEmpty) {
        out['footer'] = dumpBlocks(item.footerBlocks);
      }
      if (item.emptyText.isNotEmpty) {
        out['emptyText'] = _textValueToJson(item.emptyText);
      }
      if (null != _actionToJson(item.itemAction)) {
        out['itemAction'] = _actionToJson(item.itemAction);
      }
      if (item.kind == 'ListView') {
        if (item.toolbar.isNotEmpty) {
          out['toolbar'] = dumpBlocks(item.toolbar);
        }
        if (item.menu.isNotEmpty) {
          out['menu'] = <Object?>[
            for (final MenuItem menuItem in item.menu) _menuItemToJson(menuItem),
          ];
        }
        if (item.itemMenu.isNotEmpty) {
          out['itemMenu'] = <Object?>[
            for (final MenuItem menuItem in item.itemMenu) _menuItemToJson(menuItem),
          ];
        }
        void putAction(String key, UiAction? action) {
          final Object? value = _actionToJson(action);
          if (null != value) {
            out[key] = value;
          }
        }

        putAction('editAction', item.editAction);
        putAction('saveAction', item.saveAction);
        putAction('addAction', item.addAction);
        putAction('removeAction', item.removeAction);
        putAction('removeCheckedAction', item.removeCheckedAction);
        putAction('positionAction', item.positionAction);
        putAction('refreshAction', item.refreshAction);
        putAction('loadMoreAction', item.loadMoreAction);
        if (item.removeTipTitle.isNotEmpty) {
          out['removeTipTitle'] = _textValueToJson(item.removeTipTitle);
        }
        out['enableCheck'] = item.enableCheck;
        out['enableDrop'] = item.enableDrop;
        out['showCount'] = item.showCount;
      }
      break;
    case 'musicxx.DirListView':
      out['items'] = <Object?>[
        for (final ListItem listItem in item.items) _listItemToJson(listItem),
      ];
      if (item.dirPath.isNotEmpty) {
        out['path'] = _textValueToJson(item.dirPath);
      }
      out['multi'] = item.multi;
      out['showPath'] = item.showPath;
      out['variant'] = item.variant;
      if (!item.height.isAuto) {
        out['height'] = _sizeValueToJson(item.height);
      }
      if (item.hasPadding) {
        out['padding'] = _edgesToJson(item.padding);
      }
      if (item.emptyText.isNotEmpty) {
        out['emptyText'] = _textValueToJson(item.emptyText);
      }
      for (final MapEntry<String, UiAction?> entry in <MapEntry<String, UiAction?>>[
        MapEntry<String, UiAction?>('itemAction', item.itemAction),
        MapEntry<String, UiAction?>('pathAction', item.pathAction),
        MapEntry<String, UiAction?>('selectAction', item.selectAction),
        MapEntry<String, UiAction?>('refreshAction', item.refreshAction),
        MapEntry<String, UiAction?>('loadMoreAction', item.loadMoreAction),
      ]) {
        final Object? value = _actionToJson(entry.value);
        if (null != value) {
          out[entry.key] = value;
        }
      }
      break;
    case 'musicxx.SongListView':
      out['items'] = <Object?>[
        for (final ListItem listItem in item.items) _listItemToJson(listItem),
      ];
      out['layout'] = item.layout;
      out['variant'] = item.variant;
      if (!item.height.isAuto) {
        out['height'] = _sizeValueToJson(item.height);
      }
      if (item.hasPadding) {
        out['padding'] = _edgesToJson(item.padding);
      }
      if (item.emptyText.isNotEmpty) {
        out['emptyText'] = _textValueToJson(item.emptyText);
      }
      if (item.loading) {
        out['loading'] = true;
      }
      if (item.itemMenu.isNotEmpty) {
        out['itemMenu'] = <Object?>[
          for (final MenuItem menuItem in item.itemMenu)
            _menuItemToJson(menuItem),
        ];
      }
      break;
    case 'musicxx.AdaptLayout':
      out['columnBody'] = dumpBlocks(item.columnBody);
      out['rowBody'] = dumpBlocks(item.rowBody);
      if (item.columnSecondBody.isNotEmpty) {
        out['columnSecondBody'] = dumpBlocks(item.columnSecondBody);
      }
      if (item.rowSecondBody.isNotEmpty) {
        out['rowSecondBody'] = dumpBlocks(item.rowSecondBody);
      }
      out['rowBodyRatio'] = item.rowBodyRatio;
      out['columnBodyRatio'] = item.columnBodyRatio;
      if (item.animate) {
        out['enableAnimations'] = true;
      }
      break;
    case 'UISlot':
      out['slot'] = item.slot;
      if (null != item.slotArgs) {
        out['args'] = item.slotArgs;
      }
      if (null != item.slotFallback) {
        out['fallback'] = dumpItem(item.slotFallback!);
      }
      break;
    case 'musicxx.Shader':
      out['bundle'] = item.bundle;
      if (null != item.shaderArgs) {
        out['args'] = item.shaderArgs;
      }
      out['speed'] = item.speed;
      out['animate'] = item.animate;
      out['resolutionScale'] = item.resolutionScale;
      if (item.maxFps > 0) {
        out['maxFps'] = item.maxFps;
      }
      break;
    case 'musicxx.AnimatedBuilder':
      if (null != item.animValues) {
        out['values'] = item.animValues;
      }
      if (item.maxFps > 0) {
        out['maxFps'] = item.maxFps;
      }
      putChild();
      break;
    case 'musicxx.SizeTransition':
      out['axis'] = item.axis;
      out['axisAlignment'] = item.axisAlignment;
      out['value'] = item.animValue.raw ?? item.value.raw ?? 1;
      if (item.curve.isNotEmpty) {
        out['curve'] = item.curve;
      }
      putChild();
      break;
    case 'musicxx.FadeTransition':
      out['value'] = item.animValue.raw ?? item.value.raw ?? 1;
      if (item.curve.isNotEmpty) {
        out['curve'] = item.curve;
      }
      putChild();
      break;
    case 'musicxx.SlideTransition':
    case 'musicxx.ScaleTransition':
    case 'musicxx.RotationTransition':
      if (false == item.animFrom.isEmpty) {
        out['from'] = item.animFrom.raw;
      }
      if (false == item.animTo.isEmpty) {
        out['to'] = item.animTo.raw;
      }
      out['value'] = item.animValue.raw ?? item.value.raw ?? 1;
      if (item.curve.isNotEmpty) {
        out['curve'] = item.curve;
      }
      putChild();
      break;
    default:
      break;
  }
  final Object? action = _actionToJson(item.action);
  if (null != action) {
    out['action'] = action;
  }
  return out;
}

/// 列表项 → JSON（没给的可选字段不输出）
Map<String, Object?> _listItemToJson(ListItem item) => <String, Object?>{
      if (item.id.isNotEmpty) 'id': item.id,
      'title': _textValueToJson(item.title),
      if (item.subtitle.isNotEmpty) 'subtitle': _textValueToJson(item.subtitle),
      if (item.trailing.isNotEmpty) 'trailing': _textValueToJson(item.trailing),
      if (item.image.isNotEmpty) 'image': item.image,
      if (item.icon.isNotEmpty) 'icon': item.icon,
      if (item.color != 'normal') 'color': item.color,
      if (item.selected) 'selected': true,
      if (item.path.isNotEmpty) 'path': item.path,
      if (item.isDir) 'isDir': true,
      if (null != item.data) 'data': item.data,
      if (item.custom.isNotEmpty) 'custom': dumpBlocks(item.custom),
      if (null != _actionToJson(item.action)) 'action': _actionToJson(item.action),
    };

/// 菜单项 → JSON
Map<String, Object?> _menuItemToJson(MenuItem item) => <String, Object?>{
      'title': _textValueToJson(item.title),
      if (item.icon.isNotEmpty) 'icon': item.icon,
      if (null != _actionToJson(item.action)) 'action': _actionToJson(item.action),
    };

Map<String, Object?> _treeNodeToJson(TreeNode node) => <String, Object?>{
      'label': _textValueToJson(node.label),
      if (node.color.isNotEmpty) 'color': node.color,
      if (node.action?.isNotEmpty ?? false) 'action': _actionToJson(node.action),
      if (node.children.isNotEmpty)
        'children': <Object?>[for (final TreeNode child in node.children) _treeNodeToJson(child)],
    };

/// 组件列表 → JSON 数组
List<Object?> dumpBlocks(List<ItemData> items) =>
    <Object?>[for (final ItemData item in items) dumpItem(item)];

/// 整份内容 → JSON
Map<String, Object?> dumpDocument(UiDocument doc) => <String, Object?>{
      if (doc.title.isNotEmpty) 'title': _textValueToJson(doc.title),
      if (doc.subtitle.isNotEmpty) 'subtitle': _textValueToJson(doc.subtitle),
      'blocks': dumpBlocks(doc.blocks),
    };

// ===== 值 → JSON（客户端回写自己的块时用） =====
//
// 客户端块的回写函数在客户端仓库里，需要把通用容器里的值变回 JSON。
// 与 C++ 侧的 `dumpTextValue` / `dumpSizeValue` … 一一对应。

/// 文本取值 → JSON
Object? dumpTextValue(TextValue value) => _textValueToJson(value);

/// 尺寸 → JSON
Object dumpSizeValue(SizeValue value) => _sizeValueToJson(value);

/// 四边数值 → JSON
Map<String, Object?> dumpEdges(Edges edges) => _edgesToJson(edges);

/// 动作 → JSON（空动作返回 null）
Object? dumpAction(UiAction? action) => _actionToJson(action);

/// 值字段 → JSON（没写返回 null）
Object? dumpValueField(ValueField value) => value.raw;

/// 列表项 → JSON
Map<String, Object?> dumpListItem(ListItem item) => _listItemToJson(item);

/// 菜单项 → JSON
Map<String, Object?> dumpMenuItem(MenuItem item) => _menuItemToJson(item);

// ===== 组件表查询与能力段 =====

/// 按名字查组件元信息（忽略大小写；未找到返回 null）
///
/// 客户端块优先（它由客户端定义提供），其次是基础组件表。
BlockMeta? findBlockMeta(String kind) {
  if (kind.isEmpty) {
    return null;
  }
  final ClientBlockMeta? client = installedClientDefinition?.metaOf(kind);
  if (null != client) {
    return BlockMeta(client.kind, BlockLevel.client, client.client, client.rule);
  }
  for (final BlockMeta meta in kBlockTable) {
    if (meta.kind.toLowerCase() == kind.toLowerCase()) {
      return meta;
    }
  }
  return null;
}

/// 组件名是否在组件表里（忽略大小写）
bool isKnownBlock(String kind) => null != findBlockMeta(kind);

/// 组件名的规范写法（未找到返回 null）
String? canonicalKind(String kind) => findBlockMeta(kind)?.kind;

/// 能力段 → JSON（客户端发布通道用它）
Map<String, Object?> capabilitiesToJson(PluginCapabilities caps) => <String, Object?>{
      'apiVersion': caps.apiVersion,
      'kind': caps.kind,
      'blocks': caps.blocks,
      'controls': caps.controls,
      if (caps.kind == 'tui')
        'cell': <String, Object?>{'width': caps.cell.width, 'height': caps.cell.height},
      'gap': caps.gap,
      if (caps.icons.isNotEmpty) 'icons': caps.icons,
      'percent': caps.percent,
      'aspect': caps.aspect,
      'limits': <String, Object?>{
        'maxDepth': caps.limits.maxDepth,
        'maxItems': caps.limits.maxItems,
        'maxTextBytes': caps.limits.maxTextBytes,
        'maxDocumentBytes': caps.limits.maxDocumentBytes,
        'maxTableRows': caps.limits.maxTableRows,
        'maxTableColumns': caps.limits.maxTableColumns,
        'maxTreeNodes': caps.limits.maxTreeNodes,
        'maxDataPoints': caps.limits.maxDataPoints,
      },
    };

/// JSON → 能力段（缺字段取默认值；未知字段忽略）
PluginCapabilities capabilitiesFromJson(Object? json) {
  final Map<String, Object?>? map = _asMap(json);
  final PluginCapabilities full = PluginCapabilities.full();
  if (null == map) {
    return full;
  }
  final List<Object?>? blocks = map['blocks'] is List ? map['blocks']! as List : null;
  final List<Object?>? controls = map['controls'] is List ? map['controls']! as List : null;
  final Map<String, Object?>? cell = _asMap(map['cell']);
  final Map<String, Object?>? limits = _asMap(map['limits']);
  return PluginCapabilities(
    apiVersion: _num(map, 'apiVersion', kUiApiVersion.toDouble()).toInt(),
    kind: _str(map, 'kind').toLowerCase() == 'tui' ? 'tui' : 'gui',
    blocks: null == blocks
        ? full.blocks
        : <String>[
            for (final Object? value in blocks)
              if (value is String) value,
          ],
    controls: null == controls
        ? full.controls
        : <String>[
            for (final Object? value in controls)
              if (value is String) value,
          ],
    cell: CellSize(
      width: null == cell ? kDefaultCellWidth : _num(cell, 'width', kDefaultCellWidth),
      height: null == cell ? kDefaultCellHeight : _num(cell, 'height', kDefaultCellHeight),
    ),
    gap: _num(map, 'gap', kDefaultGap),
    icons: map['icons'] is List
        ? <String>[
            for (final Object? value in (map['icons']! as List))
              if (value is String) value,
          ]
        : <String>[],
    percent: _bool(map, 'percent', true),
    aspect: _bool(map, 'aspect', true),
    limits: null == limits
        ? const Limits()
        : Limits(
            maxDepth: _num(limits, 'maxDepth', 0).toInt(),
            maxItems: _num(limits, 'maxItems', 0).toInt(),
            maxTextBytes: _num(limits, 'maxTextBytes', 0).toInt(),
            maxDocumentBytes: _num(limits, 'maxDocumentBytes', 0).toInt(),
            maxTableRows: _num(limits, 'maxTableRows', 0).toInt(),
            maxTableColumns: _num(limits, 'maxTableColumns', 0).toInt(),
            maxTreeNodes: _num(limits, 'maxTreeNodes', 0).toInt(),
            maxDataPoints: _num(limits, 'maxDataPoints', 0).toInt(),
          ),
  );
}

/// 默认能力：全部组件与控件都支持
PluginCapabilities fullCapabilities() => PluginCapabilities.full();

/// 最小能力：只支持 Text
PluginCapabilities minimalCapabilities() => PluginCapabilities.minimal();
