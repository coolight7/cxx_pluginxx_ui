// cxx_pluginxx_ui 定义生成器
//
// 一处定义（schema/*.def.json）→ 三份绑定（C++ / Dart / JS）的生成物 + 文档 + fixture。
//
// 用法（在库根目录）：
//   dart run tools/gen_ui.dart --check                # 校验生成物与定义一致（提交前/CI）
//   dart run tools/gen_ui.dart                        # 生成到 gen/、docs/、fixtures/
//   dart run tools/gen_ui.dart --ext-kit <扩展 kit> --prefix demo \
//       --namespace demo::ui::kit --targets cpp,js --out <目录> \
//       --source-note 'schema/demo-ui-kit.def.json'
//       # 扩展 kit：把基础 kit 与扩展 kit 合并后各自成篇（自包含，不引用基础 kit 头文件）
//       # --source-note 可选：写进生成物头部的"扩展 kit 定义"注释（用仓库内相对路径，
//       # 不要用绝对路径；缺省取定义文件名）
//
// 生成物：
//   gen/blocks.g.h / gen/blocks.g.dart            组件表、枚举表、默认值、上限
//   gen/adapt_rules.g.h / gen/adapt_rules.g.dart  适配规则表
//   gen/kit.g.h / gen/kit.g.dart / gen/pluginxx_ui_kit.js   基础 kit
//   docs/ui-schema.md / docs/kit.md               文档
//   fixtures/schema_samples.json                  组件样例（两端解析/降级测试共用）
//
// 校验（任何一项不通过则退出码 1）：枚举取值、level 合法、客户端专属块必须声明归属、
// adapt 覆盖全部组件、kit 模板只引用已声明组件与参数、尺寸取值非负、sample 结构自洽。

import 'dart:convert';
import 'dart:io';

const String _genHeader = '// 本文件由 tools/gen_ui.dart 生成，请勿手工修改。\n'
    '// 定义来源：schema/ui.def.json / schema/kit.def.json';

/// 生成物头部"定义来源"那一行（扩展 kit 要在它后面补上扩展定义文件）
const String _genHeaderSourceLine = '// 定义来源：schema/ui.def.json / schema/kit.def.json';

/// markdown 生成物的"本文件由…生成"那一行
const String _genDocSourceLine = '> 本文件由 `tools/gen_ui.dart` 生成。';

/// 允许的字段类型
const Set<String> _fieldTypes = <String>{
  'text',
  'string',
  'bool',
  'int',
  'float',
  'size',
  'value',
  'edges',
  'color',
  'action',
  'items',
  'item',
  'pairs',
  'columns',
  'rows',
  'nodes',
  'options',
  'thresholds',
  'numbers',
  'colors',
  'json',
  'listItems',
  'menuItems',
};

/// 允许的适配规则（只允许"降级到更简单的块或文本"，不做样式级微调）
const Map<String, String> _adaptRuleDoc = <String, String>{
  'terminal': '收敛终点（Text）：任何客户端都必须支持',
  'plainTextMono': '该节点的纯文本，包成 Text(mono=true)',
  'flatten': '展开子节点（容器不再成立，子节点各自降级）',
  'skip': '跳过（无降级形态）',
  'lastChild': '保留最后一个子节点',
  'glyphText': 'Text(glyph)（无 glyph 则跳过）',
  'altText': 'Text(alt)（无 alt 则跳过）',
};

const Set<String> _levels = <String>{'core', 'optional', 'client'};
const Set<String> _allTargets = <String>{'cpp', 'dart', 'js'};

class DefProblem implements Exception {
  DefProblem(this.message);
  final String message;
  @override
  String toString() => '定义校验失败：$message';
}

Never _fail(String message) => throw DefProblem(message);

Map<String, Object?> _readJson(String path) {
  final File file = File(path);
  if (!file.existsSync()) {
    _fail('找不到文件 $path');
  }
  final Object? value = jsonDecode(file.readAsStringSync());
  if (value is! Map) {
    _fail('$path 的根节点必须是对象');
  }
  return value.cast<String, Object?>();
}

List<Object?> _list(Object? value, String what) {
  if (value is! List) {
    _fail('$what 必须是数组');
  }
  return value;
}

Map<String, Object?> _map(Object? value, String what) {
  if (value is! Map) {
    _fail('$what 必须是对象');
  }
  return value.cast<String, Object?>();
}

String _str(Object? value, String what) {
  if (value is! String || value.isEmpty) {
    _fail('$what 必须是非空字符串');
  }
  return value;
}

String _pascal(String value) =>
    value.isEmpty ? value : '${value[0].toUpperCase()}${value.substring(1)}';

String _num(num value) =>
    value == value.roundToDouble() ? value.toInt().toString() : value.toString();

/// 模板里变量名的写法：字母或下划线开头，后面是字母、数字或下划线
bool _isParamName(String name) => RegExp(r'^[A-Za-z_][A-Za-z0-9_]*$').hasMatch(name);

/// 字段/参数类型：基本类型或 `enum:<枚举名>`
bool _isKnownType(String type) => _fieldTypes.contains(type) || type.startsWith('enum:');

/// 组件定义（schema/ui.def.json）
class UiDef {
  UiDef(this.raw);

  final Map<String, Object?> raw;

  late final int schemaVersion = raw['schemaVersion'] as int? ?? _fail('缺少 schemaVersion');
  late final int uiApiVersion = raw['uiApiVersion'] as int? ?? _fail('缺少 uiApiVersion');
  late final Map<String, Object?> defaults = _map(raw['defaults'], 'defaults');
  late final Map<String, List<String>> enums = <String, List<String>>{
    for (final MapEntry<String, Object?> entry in _map(raw['enums'], 'enums').entries)
      entry.key: _list(entry.value, 'enums.${entry.key}').cast<String>().toList(),
  };
  late final Map<String, String> adapt = <String, String>{
    for (final MapEntry<String, Object?> entry in _map(raw['adapt'], 'adapt').entries)
      entry.key: entry.value! as String,
  };
  late final List<Map<String, Object?>> blocks =
      _list(raw['blocks'], 'blocks').map((Object? v) => _map(v, 'blocks[]')).toList();

  late final Map<String, Map<String, Object?>> blockByName = <String, Map<String, Object?>>{
    for (final Map<String, Object?> b in blocks) b['kind']! as String: b,
  };

  /// 所有块都有的字段（定义里的 `commonFields`；校验按"每个块都有"处理，文档单独列一节）
  late final List<Map<String, Object?>> commonFields = _list(
    raw['commonFields'] ?? <Object?>[],
    'commonFields',
  ).map((Object? v) => _map(v, 'commonFields[]')).toList();

  /// 组件名 → （字段名 → 字段类型）
  late final Map<String, Map<String, String>> blockFieldTypes = <String, Map<String, String>>{
    for (final Map<String, Object?> b in blocks)
      b['kind']! as String: <String, String>{
        for (final Object? f in _list(b['fields'] ?? <Object?>[], 'blocks[].fields'))
          _map(f, 'field')['name']! as String: _map(f, 'field')['type']! as String,
        for (final Map<String, Object?> f in commonFields)
          f['name']! as String: f['type']! as String,
      },
  };

  late final Map<String, Set<String>> blockFields = <String, Set<String>>{
    for (final MapEntry<String, Map<String, String>> entry in blockFieldTypes.entries)
      entry.key: entry.value.keys.toSet(),
  };

  double get defaultGap => (defaults['gap']! as num).toDouble();
  double get defaultCellWidth => ((defaults['cell']! as Map)['width']! as num).toDouble();
  double get defaultCellHeight => ((defaults['cell']! as Map)['height']! as num).toDouble();

  late final List<String> controlKinds = enums['controlKind']!;

  void validate() {
    if (defaults['gap'] == null || defaults['cell'] == null) {
      _fail('defaults 必须包含 gap 与 cell');
    }
    if (defaultGap < 0 || defaultCellWidth <= 0 || defaultCellHeight <= 0) {
      _fail('defaults 取值非法（gap >= 0，cell 的宽高必须为正）');
    }
    for (final MapEntry<String, List<String>> entry in enums.entries) {
      if (entry.value.isEmpty) {
        _fail('枚举 ${entry.key} 不能为空');
      }
      if (entry.value.toSet().length != entry.value.length) {
        _fail('枚举 ${entry.key} 有重复取值');
      }
      for (final String v in entry.value) {
        if (v.isEmpty || v[0] != v[0].toLowerCase() || v.contains(RegExp(r'[^A-Za-z0-9]'))) {
          _fail('枚举 ${entry.key} 的取值 `$v` 必须是小驼峰（首字母小写、只含字母数字）');
        }
      }
    }
    final Set<String> kinds = <String>{};
    for (final Map<String, Object?> block in blocks) {
      final String kind = _str(block['kind'], 'blocks[].kind');
      if (!kinds.add(kind)) {
        _fail('组件 `$kind` 重复定义');
      }
      final String level = _str(block['level'], '$kind.level');
      if (!_levels.contains(level)) {
        _fail('$kind.level 非法：$level');
      }
      if (level == 'client' && (block['client'] as String?)?.isNotEmpty != true) {
        _fail('客户端专属组件 $kind 必须声明 client');
      }
      final String? rule = adapt[kind];
      if (null == rule) {
        _fail('组件 $kind 缺少适配规则（adapt 段）');
      }
      if (!_adaptRuleDoc.containsKey(rule)) {
        _fail('$kind 的适配规则 `$rule` 未定义');
      }
      if (kind == 'Text' && rule != 'terminal') {
        _fail('Text 必须是 terminal（降级收敛终点）');
      }
      if (kind != 'Text' && rule == 'terminal') {
        _fail('$kind 不是收敛终点，不能使用 terminal');
      }
      for (final MapEntry<String, String> field in blockFieldTypes[kind]!.entries) {
        final String type = field.value;
        if (!_isKnownType(type)) {
          _fail('$kind.${field.key} 的字段类型 `$type` 未定义');
        }
        if (type.startsWith('enum:') && !enums.containsKey(type.substring(5))) {
          _fail('$kind.${field.key} 引用了未声明的枚举 ${type.substring(5)}');
        }
      }
      for (final Object? f in _list(block['fields'] ?? <Object?>[], '$kind.fields')) {
        final Map<String, Object?> field = _map(f, '$kind.field');
        if (field['type'] == 'size') {
          _checkSize(field['default'], '$kind.${field['name']}.default');
        } else if (field['type'] == 'edges') {
          _checkEdges(field['default'], '$kind.${field['name']}.default');
        }
      }
      final Object? sample = block['sample'];
      if (sample == null) {
        _fail('组件 $kind 缺少 sample');
      }
      _checkNode(sample, '$kind.sample', 0);
    }
    for (final String kind in adapt.keys) {
      if (!blockByName.containsKey(kind)) {
        _fail('适配规则引用了未声明的组件 $kind');
      }
    }
    if (adapt.length != blocks.length) {
      _fail('适配规则数量与组件数量不一致（每个组件都要有降级路径）');
    }
  }

  /// 校验尺寸取值（size 字段）：数字（u）/ "auto" / "gap" / {"percent": n} / 值表达式（{"kind": …}）
  void _checkSize(Object? value, String what) {
    if (value == null) {
      return;
    }
    if (value is num) {
      if (value < 0) {
        _fail('$what 不允许负值：$value');
      }
      return;
    }
    if (value is String) {
      if (value != 'auto' && value != 'gap') {
        _fail('$what 的取值只能是数字 / "auto" / "gap" / {"percent":n} / {"kind":…}');
      }
      return;
    }
    if (value is Map) {
      // 值表达式：具体的节点校验在客户端（GUI）侧做，这里只认形状
      if (value['kind'] is String) {
        return;
      }
      final Object? percent = value['percent'];
      if (percent is! num || percent < 0) {
        _fail('$what 的 percent 必须是非负数');
      }
      return;
    }
    _fail('$what 的取值类型非法：$value');
  }

  /// 校验四边数值（edges 字段）：数字（四边相同）或 {all/horizontal/vertical/left/right/top/bottom}
  void _checkEdges(Object? value, String what) {
    if (value == null) {
      return;
    }
    if (value is num) {
      if (value < 0) {
        _fail('$what 不允许负值：$value');
      }
      return;
    }
    if (value is! Map) {
      _fail('$what 必须是数字或四边对象');
    }
    for (final MapEntry<Object?, Object?> entry in value.entries) {
      const Set<String> keys = <String>{
        'all',
        'horizontal',
        'vertical',
        'left',
        'right',
        'top',
        'bottom',
      };
      if (!keys.contains(entry.key)) {
        _fail('$what 里的 `${entry.key}` 不是合法的边名');
      }
      if (entry.value is! num || (entry.value! as num) < 0) {
        _fail('$what.${entry.key} 必须是非负数');
      }
    }
  }

    /// 公共字段的说明文本（文档用）
  static String commonFieldNote(String name) {
    switch (name) {
      case 'visible':
        return '是否渲染（字面量布尔或同步计算表达式；求值为假时不画这一块）';
      case 'action':
        return '整块可点（写法见「动作」一节）';
      default:
        return '';
    }
  }

  /// 校验"值"字段（`type: value`）：字面量（数字 / 布尔 / 字符串 / 数组 / 颜色串）或值表达式节点
  ///
  /// 值表达式节点是"带 `kind` 的对象"（具体节点由客户端校验，这里只认形状）。
  void _checkValue(Object? value, String what) {
    if (null == value) {
      return;
    }
    if (value is num || value is bool || value is String || value is List) {
      return;
    }
    if (value is Map) {
      if (value['kind'] is String) {
        return;
      }
      // 无 kind 的字面量对象：目前只认 {"percent": n}
      if (value['percent'] is num) {
        return;
      }
      _fail('$what 的字面量对象不认识（支持 {"percent": n}，要计算请写带 kind 的值表达式）');
    }
    _fail('$what 的取值类型非法：$value');
  }

  /// 校验列表项数组（`listItems` 字段）：每项是对象，至少给 `title`
  void _checkListItems(Object? value, String what) {
    final List<Object?> list = _list(value, what);
    int index = 0;
    for (final Object? element in list) {
      final String itemWhat = '$what[$index]';
      index++;
      final Map<String, Object?> item = _map(element, itemWhat);
      const Set<String> keys = <String>{
        'id',
        'title',
        'subtitle',
        'trailing',
        'image',
        'icon',
        'color',
        'selected',
        'path',
        'isDir',
        // 附加数据：通用载体，内容由客户端自己解释（库不校验里面有什么）
        'data',
        'custom',
        'action',
      };
      for (final MapEntry<String, Object?> entry in item.entries) {
        if (!keys.contains(entry.key)) {
          _fail('$itemWhat 使用了未声明的列表项字段 `${entry.key}`');
        }
      }
      // 写了 custom 就不要求 title（自定义行自己画），custom 里的节点按普通块校验
      final Object? custom = item['custom'];
      final bool hasCustom = custom is List && custom.isNotEmpty;
      if (!item.containsKey('title') && !hasCustom) {
        _fail('$itemWhat 缺少必填字段 title（写了 custom 的话可以不给）');
      }
      if (hasCustom) {
        for (final Object? child in custom) {
          _checkNode(child, '$itemWhat.custom[]', 1);
        }
      }
      final Object? color = item['color'];
      if (color is String && !enums['color']!.contains(color)) {
        _fail('$itemWhat.color 的取值 `$color` 不在枚举 color 中');
      }
      if (item.containsKey('action')) {
        _checkAction(item['action'], '$itemWhat.action');
      }
    }
  }

  /// 校验菜单项数组（`menuItems` 字段）：每项是对象，至少给 `title`
  void _checkMenuItems(Object? value, String what) {
    final List<Object?> list = _list(value, what);
    int index = 0;
    for (final Object? element in list) {
      final String itemWhat = '$what[$index]';
      index++;
      final Map<String, Object?> item = _map(element, itemWhat);
      const Set<String> keys = <String>{'title', 'icon', 'action'};
      for (final MapEntry<String, Object?> entry in item.entries) {
        if (!keys.contains(entry.key)) {
          _fail('$itemWhat 使用了未声明的菜单项字段 `${entry.key}`');
        }
      }
      if (!item.containsKey('title')) {
        _fail('$itemWhat 缺少必填字段 title');
      }
      if (item.containsKey('action')) {
        _checkAction(item['action'], '$itemWhat.action');
      }
    }
  }

  /// 校验动作取值：字符串短写（dispatch）或 `{kind: dispatch|route|command|none}`
  void _checkAction(Object? value, String what) {
    if (value is String) {
      return;
    }
    final Map<String, Object?> action = _map(value, what);
    final Object? kind = action['kind'];
    if (kind is! String || !enums['actionKind']!.contains(kind)) {
      _fail('$what 的 kind 必须是 ${enums['actionKind']!.join(' / ')}');
    }
  }

  /// 校验一个样例节点：组件存在、字段已声明、枚举取值合法、尺寸非负
  void _checkNode(Object? value, String what, int depth) {
    if (depth > 12) {
      _fail('$what 嵌套过深（样例不应超过 12 层）');
    }
    final Map<String, Object?> node = _map(value, what);
    final String kind = _str(node['kind'], '$what.kind');
    final Map<String, String>? fieldTypes = blockFieldTypes[kind];
    if (null == fieldTypes) {
      _fail('$what 引用了未声明的组件 $kind');
    }
    for (final MapEntry<String, Object?> entry in node.entries) {
      final String name = entry.key;
      if (name == 'kind' || name.startsWith(r'$')) {
        continue;
      }
      final String? type = fieldTypes[name];
      if (null == type) {
        _fail('$what（$kind）使用了未声明的字段 `$name`');
      }
      if (type.startsWith('enum:') && entry.value is String) {
        final String enumName = type.substring(5);
        if (!enums[enumName]!.contains(entry.value)) {
          _fail('$what.$name 的取值 `${entry.value}` 不在枚举 $enumName 中');
        }
      }
      if (type == 'size') {
        _checkSize(entry.value, '$what.$name');
      } else if (type == 'edges') {
        _checkEdges(entry.value, '$what.$name');
      } else if (type == 'value') {
        _checkValue(entry.value, '$what.$name');
      } else if (type == 'listItems') {
        _checkListItems(entry.value, '$what.$name');
      } else if (type == 'menuItems') {
        _checkMenuItems(entry.value, '$what.$name');
      }
      if (type == 'items') {
        for (final Object? child in _list(entry.value, '$what.$name')) {
          _checkNode(child, '$what.$name[]', depth + 1);
        }
      } else if (type == 'item') {
        _checkNode(entry.value, '$what.$name', depth + 1);
      }
    }
  }
}

/// kit 定义（schema/kit.def.json 或扩展 kit）
/// 组件参数默认值表（默认值是 `"gap"` 表示"用客户端默认行距" → 缺省为空）
///
/// 传组件定义本身，而不是"kit + 名字"：扩展 kit 用的是**合并后**的组件列表，
/// 其中既有扩展新增的组件，也有基础 kit 的组件。
Map<String, Object?> defaultsOfComponent(Map<String, Object?> component) {
  final String name = component['name']! as String;
  final Map<String, Object?> out = <String, Object?>{};
  for (final Object? p in _list(component['params'] ?? <Object?>[], '$name.params')) {
    final Map<String, Object?> param = _map(p, '$name.param');
    final Object? def = param['default'];
    out[param['name']! as String] = def == 'gap' ? null : def;
  }
  return out;
}

class KitDef {
  KitDef(this.raw, this.ui);

  final Map<String, Object?> raw;
  final UiDef ui;

  late final int kitVersion = raw['kitVersion'] as int? ?? 1;
  late final List<Map<String, Object?>> components =
      _list(raw['components'], 'kit.components')
          .map((Object? v) => _map(v, 'kit.components[]'))
          .toList();
  late final List<Map<String, Object?>> runtime =
      _list(raw['runtime'] ?? <Object?>[], 'kit.runtime')
          .map((Object? v) => _map(v, 'kit.runtime[]'))
          .toList();

  late final Map<String, Map<String, Object?>> byName = <String, Map<String, Object?>>{
    for (final Map<String, Object?> c in components) _str(c['name'], 'kit.name'): c,
  };

  void validate() {
    final Set<String> names = <String>{};
    for (final Map<String, Object?> c in components) {
      final String name = _str(c['name'], 'kit.components[].name');
      if (!names.add(name)) {
        _fail('kit 组件 $name 重复定义');
      }
      final Set<String> params = paramNamesOf(name);
      final String returns = (c['returns'] as String?) ?? 'block';
      if (returns != 'block' && returns != 'object') {
        _fail('$name 的 returns 只能是 block / object');
      }
      for (final Object? p in _list(c['params'] ?? <Object?>[], '$name.params')) {
        final Map<String, Object?> param = _map(p, '$name.param');
        _str(param['name'], '$name.param.name');
        final String type = _str(param['type'], '$name.${param['name']}.type');
        if (!_isKnownType(type)) {
          _fail('$name 的参数 ${param['name']} 类型 `$type` 未声明');
        }
      }
      final List<Object?> variants = _list(c['variants'], '$name.variants');
      if (variants.isEmpty) {
        _fail('$name 至少需要一个变体');
      }
      bool hasFallback = false;
      for (final Object? v in variants) {
        final Map<String, Object?> variant = _map(v, '$name.variants[]');
        final List<Object?> requires =
            _list(variant['requires'] ?? <Object?>[], '$name.requires');
        for (final Object? need in requires) {
          if (!ui.blockByName.containsKey(need)) {
            _fail('$name 的变体要求了未声明的组件 $need');
          }
        }
        hasFallback = hasFallback || requires.isEmpty;
        _checkTemplate(variant['template'], name, params, 0);
      }
      if (!hasFallback) {
        _fail('$name 缺少无条件的兜底变体');
      }
    }
    final Set<String> runtimeNames = <String>{};
    for (final Map<String, Object?> r in runtime) {
      final String name = _str(r['name'], 'kit.runtime[].name');
      if (!runtimeNames.add(name)) {
        _fail('kit 运行时辅助 $name 重复定义');
      }
    }
  }

  Set<String> paramNamesOf(String name) => <String>{
        for (final Object? p in _list(byName[name]!['params'] ?? <Object?>[], '$name.params'))
          _map(p, '$name.param')['name']! as String,
      };

  /// 组件产出的是块（`has kind`）还是普通数据对象（没有 `kind`，例如列表项）
  String returnsOf(String name) => (byName[name]?['returns'] as String?) ?? 'block';

  /// 参数默认值表（默认值是 `"gap"` 表示"用客户端默认行距" → 缺省为空）
  Map<String, Object?> defaultsOf(String name) =>
      defaultsOfComponent(byName[name]!);

  void _checkTemplate(Object? value, String name, Set<String> params, int depth) {
    if (depth > 12) {
      _fail('kit 组件 $name 的模板嵌套过深');
    }
    if (value is List) {
      for (final Object? item in value) {
        _checkTemplate(item, name, params, depth + 1);
      }
      return;
    }
    if (value is! Map) {
      return;
    }
    final Map<String, Object?> node = value.cast<String, Object?>();
    final Object? mapParam = node[r'$map'];
    if (null != mapParam) {
      if (mapParam is! String || !params.contains(mapParam)) {
        _fail('$name 的 \$map 引用了未声明的参数 `$mapParam`');
      }
      if (null == node['wrap']) {
        _fail('$name 的 \$map 缺少 wrap（每一项要展开成的节点）');
      }
      // 当前项默认叫 `item`；写 `item` 可以换名，嵌套映射据此保留外层项
      String itemName = 'item';
      if (node.containsKey('item')) {
        final Object? named = node['item'];
        if (named is! String || !_isParamName(named)) {
          _fail('$name 的 \$map 的 item 必须是合法的变量名');
        }
        itemName = named;
      }
      if (params.contains(itemName)) {
        _fail('$name 的 \$map 的 item 与已有参数或外层项重名：`$itemName`');
      }
      _checkTemplate(node['wrap'], name, <String>{...params, itemName}, depth + 1);
      return;
    }
    final Object? require = node[r'$require'];
    if (null != require && (require is! String || !params.contains(require))) {
      _fail('$name 的 \$require 引用了未声明的参数 `$require`');
    }
    final Object? kind = node['kind'];
    if (null != kind && kind is! String) {
      _fail('$name 的模板里 kind 必须是字符串');
    }
    if (kind is String) {
      final Set<String>? fields = ui.blockFields[kind];
      if (null == fields) {
        _fail('$name 的模板引用了未声明的组件 $kind');
      }
      for (final String key in node.keys) {
        if (key == 'kind' || key == r'$require' || fields.contains(key)) {
          continue;
        }
        _fail('$name 的模板里 $kind 使用了未声明的字段 `$key`');
      }
      // 动作字段写成对象时，里面的 `kind` 是**动作类型**（dispatch / route / command），
      // 不是块：只查参数引用，不当成块节点校验
      final Map<String, String> fieldTypes = ui.blockFieldTypes[kind]!;
      for (final MapEntry<String, Object?> entry in node.entries) {
        if (entry.key == 'kind' || entry.key == r'$require') {
          continue;
        }
        if (fieldTypes[entry.key] == 'action') {
          _checkParamRefs(entry.value, name, params);
          continue;
        }
        _checkParamRefs(entry.value, name, params);
        _checkTemplate(entry.value, name, params, depth + 1);
      }
      return;
    }
    for (final MapEntry<String, Object?> entry in node.entries) {
      if (entry.key == 'kind' || entry.key == r'$require') {
        continue;
      }
      _checkParamRefs(entry.value, name, params);
      _checkTemplate(entry.value, name, params, depth + 1);
    }
  }

  void _checkParamRefs(Object? value, String name, Set<String> params) {
    if (value is! String) {
      return;
    }
    if (value.startsWith(r'$') && !value.contains('{')) {
      final String param = value.substring(1);
      if (!_isParamName(param)) {
        // 不是变量名（例如 `$100`）就按普通文本处理
        return;
      }
      if (!params.contains(param)) {
        _fail('$name 的模板引用了未声明的参数 `$param`');
      }
      return;
    }
    for (final RegExpMatch match in RegExp(r'\$\{([A-Za-z0-9_]+)\}').allMatches(value)) {
      final String param = match.group(1)!;
      if (!params.contains(param)) {
        _fail('$name 的模板引用了未声明的参数 `$param`');
      }
    }
  }
}

/// 客户端专属块定义（`--ext-ui`）
///
/// 与基础定义同一套写法，少了 `level`（统一当 `client`）；多三个本层专用的键：
/// `adapt`（这个块不支持时的降级规则）、`flattenFrom`（`flatten` 时展开哪个字段）、
/// `plainText`（纯文本配方）、`noBind`（不参与变量绑定的字段）。
class ClientUiDef {
  ClientUiDef(this.raw);

  final Map<String, Object?> raw;

  late final String client = _str(raw['client'], 'client');

  late final List<Map<String, Object?>> blocks =
      _list(raw['blocks'], 'blocks').map((Object? v) => _map(v, 'blocks[]')).toList();

  /// 追加的枚举取值（枚举名 → 取值）
  late final Map<String, List<String>> enums = <String, List<String>>{
    for (final MapEntry<String, Object?> entry
        in _map(raw['enums'] ?? <String, Object?>{}, 'enums').entries)
      entry.key: _list(entry.value, 'enums.${entry.key}').cast<String>().toList(),
  };

  /// 组件片段（补上 `level` / `client`）
  List<Map<String, Object?>> asBlocks() => <Map<String, Object?>>[
    for (final Map<String, Object?> block in blocks)
      <String, Object?>{...block, 'level': 'client', 'client': client},
  ];

  /// 适配规则片段
  Map<String, Object?> adaptRules() => <String, Object?>{
    for (final Map<String, Object?> block in blocks)
      _str(block['kind'], 'blocks[].kind'): _str(block['adapt'], '${block['kind']}.adapt'),
  };

  /// 校验本层专用的键（组件/字段/枚举/样例由 [UiDef.validate] 在合并后的定义上校验）
  void validate(UiDef merged) {
    if (!RegExp(r'^[a-z][a-z0-9]*$').hasMatch(client)) {
      _fail('client 只能是小写字母开头的字母数字：$client');
    }
    final Set<String> kinds = <String>{};
    for (final Map<String, Object?> block in blocks) {
      final String kind = _str(block['kind'], 'blocks[].kind');
      if (!kinds.add(kind)) {
        _fail('客户端组件 $kind 重复定义');
      }
      if (!kind.startsWith('$client.')) {
        _fail('客户端组件 $kind 必须以 `$client.` 开头');
      }
      final String rule = _str(block['adapt'], '$kind.adapt');
      if (!_adaptRuleDoc.containsKey(rule)) {
        _fail('$kind 的适配规则 `$rule` 未定义');
      }
      final Map<String, String> fieldTypes = merged.blockFieldTypes[kind] ?? <String, String>{};
      final String flattenFrom = (block['flattenFrom'] as String?) ?? '';
      if (flattenFrom.isNotEmpty) {
        final String? type = fieldTypes[flattenFrom];
        if (type != 'items' && type != 'item') {
          _fail('$kind.flattenFrom 必须是 items / item 类型的字段（现在是 `$flattenFrom`）');
        }
      }
      final Object? plainText = block['plainText'];
      if (null != plainText) {
        final Map<String, Object?> recipe = _map(plainText, '$kind.plainText');
        final String kind2 = _str(recipe['kind'], '$kind.plainText.kind');
        if (!const <String>{'none', 'fallback', 'items', 'blocks'}.contains(kind2)) {
          _fail('$kind.plainText.kind 只能是 none / fallback / items / blocks');
        }
        final String field = (recipe['field'] as String?) ?? '';
        if (kind2 == 'items' && fieldTypes[field] != 'listItems') {
          _fail('$kind.plainText.field 必须是 listItems 类型的字段（现在是 `$field`）');
        }
        if (kind2 == 'blocks' && fieldTypes[field] != 'items' && fieldTypes[field] != 'item') {
          _fail('$kind.plainText.field 必须是 items / item 类型的字段（现在是 `$field`）');
        }
      }
      for (final Object? name in _list(block['noBind'] ?? <Object?>[], '$kind.noBind')) {
        if (name is! String || !fieldTypes.containsKey(name)) {
          _fail('$kind.noBind 里的字段 `$name` 未声明');
        }
      }
    }
  }
}

/// 把客户端块定义合并进基础定义（供 [UiDef] 校验与 kit 模板校验使用）
Map<String, Object?> _mergeClientIntoUi(
  Map<String, Object?> base,
  ClientUiDef client,
) {
  final Map<String, Object?> out = Map<String, Object?>.from(base);
  // 同名时客户端定义优先（客户端定义与基础定义可以同时描述一个块，正在搬迁时就是这种情况）
  final Set<String> clientKinds = <String>{
    for (final Map<String, Object?> block in client.blocks)
      _str(block['kind'], 'blocks[].kind'),
  };
  out['blocks'] = <Object?>[
    for (final Object? block in base['blocks']! as List<Object?>)
      if (!clientKinds.contains((block! as Map)['kind'])) block,
    ...client.asBlocks(),
  ];
  out['adapt'] = <String, Object?>{
    ...(base['adapt']! as Map).cast<String, Object?>(),
    ...client.adaptRules(),
  };
  final Map<String, Object?> enums = <String, Object?>{
    for (final MapEntry<String, Object?> entry
        in (base['enums']! as Map).cast<String, Object?>().entries)
      entry.key: List<Object?>.from(entry.value! as List<Object?>),
  };
  for (final MapEntry<String, List<String>> entry in client.enums.entries) {
    final List<Object?> values =
        (enums[entry.key] as List<Object?>?) ?? <Object?>[];
    for (final String value in entry.value) {
      if (!values.contains(value)) {
        values.add(value);
      }
    }
    enums[entry.key] = values;
  }
  out['enums'] = enums;
  return out;
}

/// 生成器
class Generator {
  Generator({required this.ui, this.extKit, this.clientDef});

  final UiDef ui;
  final KitDef? extKit;

  /// 客户端块定义（`--ext-ui`）
  final ClientUiDef? clientDef;

  String namespace = 'pluginxx::ui::kit';

  /// 客户端块表的 C++ 命名空间（`--blocks-namespace`）
  String blocksNamespace = 'pluginxx::ui::gen';
  String prefix = '';
  Set<String> targets = _allTargets;

  /// 扩展 kit 定义文件在生成物头部注释里的写法（`--source-note`；空 = 不改头部）
  ///
  /// 用仓库内相对路径，生成物因此在任何机器上重新生成都一致（绝对路径会带来
  /// "换台机器重新生成就整文件 diff"的麻烦）。
  String sourceNote = '';

  late final KitDef baseKit = KitDef(_readJson('schema/kit.def.json'), ui);

  /// 扩展 kit 与基础 kit 合并后的组件列表（同名覆盖，扩展新增的追加在后面）
  List<Map<String, Object?>> mergedComponents(KitDef kit) {
    if (identical(kit, baseKit)) {
      return baseKit.components;
    }
    final List<Map<String, Object?>> out = <Map<String, Object?>>[];
    final Set<String> replaced = <String>{};
    for (final Map<String, Object?> c in baseKit.components) {
      final String name = c['name']! as String;
      final Map<String, Object?>? replacement = kit.byName[name];
      out.add(replacement ?? c);
      if (null != replacement) {
        replaced.add(name);
      }
    }
    for (final Map<String, Object?> c in kit.components) {
      final String name = c['name']! as String;
      if (!replaced.contains(name) && !baseKit.byName.containsKey(name)) {
        out.add(c);
      }
    }
    return out;
  }

  void run({required bool check, bool extOnly = false, String? outDir}) {
    ui.validate();
    clientDef?.validate(ui);
    baseKit.validate();
    extKit?.validate();

    final KitDef kit = extKit ?? baseKit;
    final String base = prefix.isEmpty ? 'kit' : '${prefix}_ui_kit';
    final Map<String, String> files = <String, String>{};
    if (extOnly) {
      final String dir = outDir ?? '.';
      if (null != clientDef) {
        if (targets.contains('cpp')) {
          files['$dir/$_clientBase.g.h'] = _clientBlocksH();
        }
        if (targets.contains('dart')) {
          files['$dir/$_clientBase.g.dart'] = _clientBlocksDart();
        }
        files['$dir/$_clientBase.md'] = _clientBlocksDoc();
        files['$dir/$_clientBase.samples.json'] = _clientSamples();
      }
      if (null != extKit) {
        // 扩展 kit 的生成物头部补上"由哪份定义产出"（`--source-note`）
        if (targets.contains('cpp')) {
          files['$dir/$base.g.h'] = _withSourceNote(_kitH(kit, mergedComponents(kit)));
        }
        if (targets.contains('dart')) {
          files['$dir/$base.g.dart'] = _withSourceNote(_kitDart(kit, mergedComponents(kit)));
        }
        if (targets.contains('js')) {
          files['$dir/$base.js'] = _withSourceNote(_kitJs(kit, mergedComponents(kit)));
        }
        files['$dir/$base.md']
            = _withSourceNote(_kitDoc(kit, mergedComponents(kit), '扩展 kit（$prefix）'));
      }
    } else {
      files['include/pluginxx/ui/gen/blocks.g.h'] = _blocksH();
      files['dart/lib/src/gen/blocks.g.dart'] = _blocksDart();
      files['include/pluginxx/ui/gen/adapt_rules.g.h'] = _adaptH();
      files['dart/lib/src/gen/adapt_rules.g.dart'] = _adaptDart();
      files['include/pluginxx/ui/gen/kit.g.h'] = _kitH(baseKit, baseKit.components);
      files['dart/lib/src/gen/kit.g.dart'] = _kitDart(baseKit, baseKit.components);
      files['js/pluginxx_ui_kit.js'] = _kitJs(baseKit, baseKit.components);
      files['docs/ui-schema.md'] = _schemaDoc();
      files['docs/kit.md'] = _kitDoc(baseKit, baseKit.components, '基础 kit');
      files['fixtures/schema_samples.json'] = _samplesFixture();
      files['include/pluginxx/ui/gen/kinds.g.h'] = _kindsH();
      files['include/pluginxx/ui/gen/model.g.h'] = _modelH();
      files['dart/lib/src/gen/model.g.dart'] = _modelDart();
    }

    if (check) {
      int failed = 0;
      for (final MapEntry<String, String> entry in files.entries) {
        final File file = File(entry.key);
        if (!file.existsSync()) {
          stdout.writeln('缺失生成物：${entry.key}');
          failed++;
          continue;
        }
        if (file.readAsStringSync() != entry.value) {
          stdout.writeln('生成物与定义不一致：${entry.key}');
          failed++;
        }
      }
      if (failed > 0) {
        stderr.writeln('生成物校验失败（重跑 `dart run tools/gen_ui.dart` 后提交）');
        exitCode = 1;
      } else {
        stdout.writeln('生成物与定义一致（${files.length} 个文件）');
      }
      return;
    }

    for (final MapEntry<String, String> entry in files.entries) {
      final File file = File(entry.key);
      file.parent.createSync(recursive: true);
      file.writeAsStringSync(entry.value);
      stdout.writeln('写入 ${entry.key}');
    }
  }

  // ---------- 客户端专属块 ----------

  String get _clientBase => prefix.isEmpty ? 'client_blocks' : '${prefix}_ui_blocks';

  String get _clientHeader {
    final String source = sourceNote.isEmpty
        ? 'schema/ui.def.json + 客户端块定义'
        : 'schema/ui.def.json + 客户端块定义（$sourceNote）';
    return '// 本文件由 tools/gen_ui.dart 生成，请勿手工修改。\n'
        '// 定义来源：$source\n';
  }

  String _clientPlainTextExpr(Map<String, Object?> block) {
    final Object? recipe = block['plainText'];
    if (null == recipe) {
      return 'ClientPlainTextKind.fallback';
    }
    final Map<String, Object?> map = _map(recipe, 'plainText');
    return 'ClientPlainTextKind.${map['kind']}';
  }

  String _clientPlainTextField(Map<String, Object?> block) {
    final Object? recipe = block['plainText'];
    if (null == recipe) {
      return '';
    }
    return (_map(recipe, 'plainText')['field'] as String?) ?? '';
  }

  String _clientBlocksH() {
    final StringBuffer out = StringBuffer()
      ..writeln(_clientHeader)
      ..writeln('#pragma once')
      ..writeln()
      ..writeln('// 客户端专属块与追加的枚举取值：组件名、降级规则、展开字段、纯文本配方。')
      ..writeln('// 字段解析与回写按下面的字段表完成（见 pluginxx/ui/client.h）。')
      ..writeln()
      ..writeln('#include <pluginxx/ui/client.h>')
      ..writeln()
      ..writeln('#include <cstddef>')
      ..writeln('#include <string>')
      ..writeln('#include <string_view>')
      ..writeln('#include <utility>')
      ..writeln();
    final List<String> parts = blocksNamespace.split('::');
    for (final String part in parts) {
      out.writeln('namespace $part {');
    }
    out
      ..writeln()
      ..writeln('/// 客户端命名空间（能力名 / 变量名 / 块名前缀）')
      ..writeln('inline constexpr std::string_view kClientNamespace = "${clientDef!.client}";');
    // 没声明块时（只追加枚举取值）不生成块表：空数组是零长度的，标准化不了
    if (clientDef!.blocks.isNotEmpty) {
      out
        ..writeln()
        ..writeln('/// 字段声明（解析与回写按它来）')
        ..writeln('inline constexpr pluginxx::ui::ClientFieldMeta kClientFields[] = {');
    }
    for (final Map<String, Object?> block in clientDef!.blocks) {
      out.writeln('    // ${block['kind']}');
      for (final Object? field in _list(block['fields'] ?? <Object?>[], 'fields')) {
        final Map<String, Object?> map = _map(field, 'field');
        final String name = map['name']! as String;
        final String type = map['type']! as String;
        final String enumName = type.startsWith('enum:') ? type.substring(5) : '';
        final String def = map.containsKey('default') ? '${map['default']}' : '';
        out.writeln('    {"$name", "$type", "$enumName", "$def"},');
      }
    }
    if (clientDef!.blocks.isNotEmpty) {
      out
        ..writeln('};')
        ..writeln()
        ..writeln('/// 客户端专属块（顺序与定义文件一致）')
        ..writeln('inline constexpr pluginxx::ui::ClientBlockMeta kClientBlocks[] = {');
      int offset = 0;
      for (final Map<String, Object?> block in clientDef!.blocks) {
        final String kind = block['kind']! as String;
        final String rule = block['adapt']! as String;
        final String flattenFrom = (block['flattenFrom'] as String?) ?? '';
        final String plainText =
            _clientPlainTextExpr(block).substring('ClientPlainTextKind.'.length);
        final String plainTextField = _clientPlainTextField(block);
        final String noBind = ((block['noBind'] as List<Object?>?) ?? <Object?>[]).join(',');
        final int count = _list(block['fields'] ?? <Object?>[], 'fields').length;
        out.writeln(
          '    {"$kind", "${clientDef!.client}", pluginxx::ui::AdaptRule::${_pascal(rule)}, '
          '"$flattenFrom", pluginxx::ui::ClientPlainTextKind::${_pascal(plainText)}, '
          '"$plainTextField", "$noBind", kClientFields + $offset, $count},',
        );
        offset += count;
      }
      out
        ..writeln('};')
        ..writeln('inline constexpr std::size_t kClientBlockCount =')
        ..writeln('    sizeof(kClientBlocks) / sizeof(kClientBlocks[0]);');
    }
    if (clientDef!.enums.isNotEmpty) {
      out
        ..writeln()
        ..writeln('/// 追加的枚举取值（枚举名 / 取值）')
        ..writeln('inline constexpr pluginxx::ui::ClientEnumValue kClientEnums[] = {');
      for (final MapEntry<String, List<String>> entry in clientDef!.enums.entries) {
        for (final String value in entry.value) {
          out.writeln('    {"${entry.key}", "$value"},');
        }
      }
      out
        ..writeln('};')
        ..writeln('inline constexpr std::size_t kClientEnumCount =')
        ..writeln('    sizeof(kClientEnums) / sizeof(kClientEnums[0]);');
    }
    out
      ..writeln()
      ..writeln('/// 安装这份定义')
      ..writeln('///')
      ..writeln('/// 解析、回写、适配、纯文本都按这张表来；插件进程里用 kit 拼界面时也会走')
      ..writeln('/// `parseBlock`，所以要在用到之前装好（下面自动装一次）。')
      ..writeln('inline void installClientBlocks() {')
      ..writeln('    pluginxx::ui::ClientDefinition definition;')
      ..writeln('    definition.host.assign(kClientNamespace);');
    if (clientDef!.blocks.isNotEmpty) {
      out.writeln(
        '    definition.blocks.assign(kClientBlocks, kClientBlocks + kClientBlockCount);',
      );
    }
    if (clientDef!.enums.isNotEmpty) {
      out
        ..writeln('    for (const pluginxx::ui::ClientEnumValue& entry : kClientEnums) {')
        ..writeln('        definition.enums[std::string(entry.enumName)].emplace_back(entry.value);')
        ..writeln('    }');
    }
    out
      ..writeln('    pluginxx::ui::installClientDefinition(std::move(definition));')
      ..writeln('}')
      ..writeln()
      ..writeln('namespace detail {')
      ..writeln()
      ..writeln('/// 包含本头文件即安装（inline 变量：整个程序里只构造一次）')
      ..writeln('struct ClientBlocksInstaller {')
      ..writeln('    ClientBlocksInstaller() {')
      ..writeln('        installClientBlocks();')
      ..writeln('    }')
      ..writeln('};')
      ..writeln('inline const ClientBlocksInstaller kClientBlocksInstaller;')
      ..writeln()
      ..writeln('} // namespace detail')
      ..writeln();
    for (int i = parts.length - 1; i >= 0; i--) {
      out.writeln('} // namespace ${parts[i]}');
    }
    return out.toString();
  }

  String _clientBlocksDart() {
    final StringBuffer out = StringBuffer()
      ..writeln(_clientHeader)
      ..writeln('// 客户端专属块：命名空间、组件表、追加的枚举取值。')
      ..writeln()
      ..writeln("import 'package:pluginxx_ui/pluginxx_ui.dart';")
      ..writeln()
      ..writeln('/// 客户端命名空间（能力名 / 变量名 / 块名前缀）')
      ..writeln("const String kClientNamespace = '${clientDef!.client}';")
      ..writeln()
      ..writeln('/// 客户端专属块（顺序与定义文件一致）')
      ..writeln('const List<ClientBlockMeta> kClientBlocks = <ClientBlockMeta>[');
    for (final Map<String, Object?> block in clientDef!.blocks) {
      final String kind = block['kind']! as String;
      final String rule = block['adapt']! as String;
      final String flattenFrom = (block['flattenFrom'] as String?) ?? '';
      final String plainText = _clientPlainTextExpr(block).substring('ClientPlainTextKind.'.length);
      final String plainTextField = _clientPlainTextField(block);
      final List<Object?> noBind = (block['noBind'] as List<Object?>?) ?? <Object?>[];
      out
        ..writeln('  ClientBlockMeta(')
        ..writeln("    kind: '$kind',")
        ..writeln("    client: '${clientDef!.client}',")
        ..writeln('    rule: AdaptRule.$rule,');
      if (flattenFrom.isNotEmpty) {
        out.writeln("    flattenFrom: '$flattenFrom',");
      }
      if (plainText != 'fallback') {
        out.writeln('    plainText: ClientPlainTextKind.$plainText,');
      }
      if (plainTextField.isNotEmpty) {
        out.writeln("    plainTextField: '$plainTextField',");
      }
      if (noBind.isNotEmpty) {
        out.writeln(
          '    noBindFields: <String>[${noBind.map((Object? v) => "'$v'").join(', ')}],',
        );
      }
      final List<Object?> fields = _list(block['fields'] ?? <Object?>[], 'fields');
      if (fields.isNotEmpty) {
        out.writeln('    fields: <ClientFieldMeta>[');
        for (final Object? field in fields) {
          final Map<String, Object?> map = _map(field, 'field');
          final String name = map['name']! as String;
          final String type = map['type']! as String;
          final String enumName = type.startsWith('enum:') ? type.substring(5) : '';
          final String def = map.containsKey('default') ? '${map['default']}' : '';
          out.write("      ClientFieldMeta(name: '$name', type: '$type'");
          if (enumName.isNotEmpty) {
            out.write(", enumName: '$enumName'");
          }
          if (def.isNotEmpty) {
            out.write(", def: '$def'");
          }
          out.writeln('),');
        }
        out.writeln('    ],');
      }
      out.writeln('  ),');
    }
    out.writeln('];');
    if (clientDef!.enums.isNotEmpty) {
      out
        ..writeln()
        ..writeln('/// 追加的枚举取值（枚举名 → 取值）')
        ..writeln('const Map<String, List<String>> kClientEnums = <String, List<String>>{');
      for (final MapEntry<String, List<String>> entry in clientDef!.enums.entries) {
        final String values = entry.value.map((String v) => "'$v'").join(', ');
        out.writeln("  '${entry.key}': <String>[$values],");
      }
      out.writeln('};');
    }
    return out.toString();
  }

  String _clientBlocksDoc() {
    final String note = sourceNote.isEmpty ? '' : '\n> 定义来源：`$sourceNote`';
    // 没声明块时（只追加枚举取值）标题写“客户端定义”，不写“客户端专属块”
    final String title = clientDef!.blocks.isEmpty
        ? '# ${clientDef!.client} 客户端定义'
        : '# ${clientDef!.client} 客户端专属块';
    final StringBuffer out = StringBuffer()
      ..writeln(title)
      ..writeln()
      ..writeln('> 本文件由 `tools/gen_ui.dart` 生成，请勿手工修改。$note')
      ..writeln();
    if (clientDef!.blocks.isEmpty) {
      out.writeln('这份定义没有声明专属块，只追加了文末的枚举取值（词表上的扩展）。');
    } else {
      out
        ..writeln('这些块只属于 `${clientDef!.client}`：其它客户端遇到它们会整块忽略（不是“不支持”，'
            '而是不属于自己）。字段解析与回写按定义里的字段表完成。')
        ..writeln()
        ..writeln('| 块 | 不支持时的降级 | 展开字段 | 纯文本配方 |')
        ..writeln('|---|---|---|---|');
      for (final Map<String, Object?> block in clientDef!.blocks) {
        final String kind = block['kind']! as String;
        final String rule = block['adapt']! as String;
        final String flattenFrom = (block['flattenFrom'] as String?) ?? '—';
        final String plainText =
            _clientPlainTextExpr(block).substring('ClientPlainTextKind.'.length);
        final String plainTextField = _clientPlainTextField(block);
        final String recipe = plainTextField.isEmpty ? plainText : '$plainText（$plainTextField）';
        out.writeln('| `$kind` | $rule | $flattenFrom | $recipe |');
      }
    }
    if (clientDef!.enums.isNotEmpty) {
      out
        ..writeln()
        ..writeln('## 追加的枚举取值')
        ..writeln()
        ..writeln('这些取值只在 `${clientDef!.client}` 里有效（基础取值仍然可用）。')
        ..writeln()
        ..writeln('| 枚举 | 追加取值 |')
        ..writeln('|---|---|');
      for (final MapEntry<String, List<String>> entry in clientDef!.enums.entries) {
        final String values = entry.value.map((String v) => '`$v`').join(' / ');
        out.writeln('| `${entry.key}` | $values |');
      }
    }
    for (final Map<String, Object?> block in clientDef!.blocks) {
      final String kind = block['kind']! as String;
      final String doc = (block['doc'] as String?) ?? '';
      out
        ..writeln()
        ..writeln('## `$kind`')
        ..writeln();
      if (doc.isNotEmpty) {
        out
          ..writeln(doc)
          ..writeln();
      }
      out
        ..writeln('| 字段 | 类型 | 必填 | 默认值 |')
        ..writeln('|---|---|---|---|');
      for (final Object? field in _list(block['fields'] ?? <Object?>[], '$kind.fields')) {
        final Map<String, Object?> map = _map(field, '$kind.field');
        final String name = map['name']! as String;
        final String type = map['type']! as String;
        final bool required = map['required'] == true;
        final String def = map.containsKey('default') ? '${map['default']}' : '—';
        out.writeln('| `$name` | $type | ${required ? '是' : '否'} | $def |');
      }
    }
    return out.toString();
  }

  String _clientSamples() {
    final List<Object?> samples = <Object?>[
      for (final Map<String, Object?> block in clientDef!.blocks)
        if (null != block['sample']) block['sample']!,
    ];
    return jsonEncode(<String, Object?>{
      'title': '${clientDef!.client} blocks',
      'blocks': samples,
    });
  }

  // ---------- C++ ----------

  String _blocksH() {
    final StringBuffer out = StringBuffer()
      ..writeln(_genHeader)
      ..writeln('#pragma once')
      ..writeln()
      ..writeln('// 组件表（kind / 级别 / 归属客户端 / 适配规则）、枚举取值、默认值与解析上限。')
      ..writeln()
      ..writeln('#include <pluginxx/ui/item.h>')
      ..writeln()
      ..writeln('#include <cstddef>')
      ..writeln('#include <string_view>')
      ..writeln()
      ..writeln('namespace pluginxx {')
      ..writeln('namespace ui {')
      ..writeln('namespace gen {')
      ..writeln()
      ..writeln('/// 定义文件结构版本（字段/组件结构变化时递增）')
      ..writeln('inline constexpr int kSchemaVersion = ${ui.schemaVersion};')
      ..writeln('/// 组件词汇版本（新增 kind / 字段 / 枚举值时递增，只增不改）')
      ..writeln('inline constexpr int kUiApiVersion = ${ui.uiApiVersion};')
      ..writeln()
      ..writeln('/// 默认留白（u）：Gap.size 的缺省值与基础 kit 的默认行距')
      ..writeln('inline constexpr double kDefaultGap = ${_num(ui.defaultGap)};')
      ..writeln('/// 终端"每个字符格相当于多少 u"的默认值（横向）')
      ..writeln('inline constexpr double kDefaultCellWidth = ${_num(ui.defaultCellWidth)};')
      ..writeln('/// 终端"每个字符格相当于多少 u"的默认值（纵向）')
      ..writeln('inline constexpr double kDefaultCellHeight = ${_num(ui.defaultCellHeight)};')
      ..writeln()
      ..writeln('/// 组件表（顺序与定义文件一致）')
      ..writeln('inline constexpr BlockMeta kBlockTable[] = {');
    for (final Map<String, Object?> block in ui.blocks) {
      final String kind = block['kind']! as String;
      out
        ..writeln('    {"$kind", BlockLevel::${_pascal(block['level']! as String)},')
        ..writeln('     "${_pascal((block['client'] as String?) ?? '')}", AdaptRule::${_pascal(ui.adapt[kind]!)},')
        ..writeln('     "${_escapeCpp((block['doc'] as String?) ?? '')}"},');
    }
    out
      ..writeln('};')
      ..writeln('inline constexpr std::size_t kBlockCount = sizeof(kBlockTable) / sizeof(kBlockTable[0]);')
      ..writeln()
      ..writeln('/// 支持的控制形态（第一版）')
      ..writeln('inline constexpr std::string_view kControlKinds[] = {');
    for (final String control in ui.controlKinds) {
      out.writeln('    "$control",');
    }
    out
      ..writeln('};')
      ..writeln()
      ..writeln('/// 枚举取值表（解析时校验，未知取值退到默认值）');
    for (final MapEntry<String, List<String>> entry in ui.enums.entries) {
      out.writeln('inline constexpr std::string_view ${_enumIdent(entry.key)}[] = {');
      for (final String value in entry.value) {
        out.writeln('    "$value",');
      }
      out.writeln('};');
    }
    out
      ..writeln()
      ..writeln('} // namespace gen')
      ..writeln('} // namespace ui')
      ..writeln('} // namespace pluginxx');
    return out.toString();
  }

  String _adaptH() {
    final StringBuffer out = StringBuffer()
      ..writeln(_genHeader)
      ..writeln('#pragma once')
      ..writeln()
      ..writeln('// 适配规则表：客户端不支持某个块时怎么降级（规则实现在 adapt.cpp）。')
      ..writeln()
      ..writeln('#include <pluginxx/ui/item.h>')
      ..writeln()
      ..writeln('#include <cstddef>')
      ..writeln('#include <string_view>')
      ..writeln()
      ..writeln('namespace pluginxx {')
      ..writeln('namespace ui {')
      ..writeln('namespace gen {')
      ..writeln()
      ..writeln('struct AdaptRuleEntry {')
      ..writeln('    std::string_view kind;')
      ..writeln('    AdaptRule        rule;')
      ..writeln('};')
      ..writeln()
      ..writeln('/// 适配规则表（见 schema/ui.def.json 的 adapt 段）')
      ..writeln('inline constexpr AdaptRuleEntry kAdaptRules[] = {');
    for (final MapEntry<String, String> entry in ui.adapt.entries) {
      out.writeln('    {"${entry.key}", AdaptRule::${_pascal(entry.value)}},');
    }
    out
      ..writeln('};')
      ..writeln('inline constexpr std::size_t kAdaptRuleCount =')
      ..writeln('    sizeof(kAdaptRules) / sizeof(kAdaptRules[0]);')
      ..writeln()
      ..writeln('} // namespace gen')
      ..writeln('} // namespace ui')
      ..writeln('} // namespace pluginxx');
    return out.toString();
  }

  // ---------- Dart ----------

  String _blocksDart() {
    final StringBuffer out = StringBuffer()
      ..writeln(_genHeader)
      ..writeln('// 组件表、枚举取值、默认值与解析上限（Dart 绑定）。')
      ..writeln()
      ..writeln("import '../model.dart';")
      ..writeln()
      ..writeln('/// 定义文件结构版本')
      ..writeln('const int kSchemaVersion = ${ui.schemaVersion};')
      ..writeln('/// 组件词汇版本（新增 kind / 字段 / 枚举值时递增，只增不改）')
      ..writeln('const int kUiApiVersion = ${ui.uiApiVersion};')
      ..writeln()
      ..writeln('/// 默认留白（u）：Gap.size 的缺省值与基础 kit 的默认行距')
      ..writeln('const double kDefaultGap = ${_num(ui.defaultGap)};')
      ..writeln('/// 终端"每个字符格相当于多少 u"的默认值（横向）')
      ..writeln('const double kDefaultCellWidth = ${_num(ui.defaultCellWidth)};')
      ..writeln('/// 终端"每个字符格相当于多少 u"的默认值（纵向）')
      ..writeln('const double kDefaultCellHeight = ${_num(ui.defaultCellHeight)};')
      ..writeln()
      ..writeln('/// 组件表（组件名 / 级别 / 归属客户端 / 适配规则）')
      ..writeln('const List<BlockMeta> kBlockTable = <BlockMeta>[');
    for (final Map<String, Object?> block in ui.blocks) {
      final String kind = block['kind']! as String;
      final String level = block['level']! as String;
      final String client = (block['client'] as String?) ?? '';
      out.writeln("  BlockMeta('$kind', BlockLevel.$level, '$client', AdaptRule.${ui.adapt[kind]}),");
    }
    out
      ..writeln('];')
      ..writeln()
      ..writeln('/// 全部组件的名字（顺序与定义文件一致）')
      ..writeln('const List<String> kBlockNames = <String>[');
    for (final Map<String, Object?> block in ui.blocks) {
      out.writeln("  '${block['kind']}',");
    }
    out
      ..writeln('];')
      ..writeln()
      ..writeln('/// 支持的控制形态（第一版）')
      ..writeln('const List<String> kControlKinds = <String>[');
    for (final String control in ui.controlKinds) {
      out.writeln("  '$control',");
    }
    out.writeln('];');
    for (final MapEntry<String, List<String>> entry in ui.enums.entries) {
      out
        ..writeln()
        ..writeln('/// 枚举 ${entry.key} 的取值')
        ..writeln('const List<String> ${_enumIdent(entry.key)} = <String>[');
      for (final String value in entry.value) {
        out.writeln("  '$value',");
      }
      out.writeln('];');
    }
    out
      ..writeln()
      ..writeln('/// 枚举名 → 取值列表')
      ..writeln('const Map<String, List<String>> kEnums = <String, List<String>>{');
    for (final String name in ui.enums.keys) {
      out.writeln("  '$name': ${_enumIdent(name)},");
    }
    out.writeln('};');
    return out.toString();
  }

  String _adaptDart() {
    final StringBuffer out = StringBuffer()
      ..writeln(_genHeader)
      ..writeln('// 适配规则表：客户端不支持某个块时怎么降级（规则实现在 adapt.dart）。')
      ..writeln("import '../model.dart';")
      ..writeln()
      ..writeln('/// 适配规则表（组件名 → 规则）')
      ..writeln('const Map<String, AdaptRule> kAdaptRules = <String, AdaptRule>{');
    for (final MapEntry<String, String> entry in ui.adapt.entries) {
      out.writeln("  '${entry.key}': AdaptRule.${entry.value},");
    }
    out.writeln('};');
    return out.toString();
  }

  // ---------- kit ----------

  /// 把扩展 kit 的定义文件写进生成物头部（`--source-note` 为空时原样返回）
  ///
  /// 代码产物改写"定义来源"那一行；markdown 产物在引用行里补一句（两者本来是
  /// 不同的头部格式）。
  String _withSourceNote(String text) {
    if (sourceNote.isEmpty) {
      return text;
    }
    if (text.contains(_genHeaderSourceLine)) {
      return text.replaceFirst(
        _genHeaderSourceLine,
        '$_genHeaderSourceLine；扩展 kit 定义：$sourceNote',
      );
    }
    return text.replaceFirst(
      _genDocSourceLine,
      '$_genDocSourceLine定义来源：`schema/ui.def.json` / `schema/kit.def.json`；'
          '扩展 kit 定义：`$sourceNote`。',
    );
  }

  String _kitH(KitDef kit, List<Map<String, Object?>> components) {
    // 扩展 kit 用客户端自己的命名空间（默认 pluginxx::ui::kit）：同名组件不会与
    // 基础 kit 冲突，插件可以同时包含两个头文件。库里的名字一律写全限定名，
    // 因此在任何命名空间深度下都能编译。
    final List<String> ns = namespace
        .split('::')
        .map((String v) => v.trim())
        .where((String v) => v.isNotEmpty)
        .toList();
    final StringBuffer out = StringBuffer()
      ..writeln(_genHeader)
      ..writeln('#pragma once')
      ..writeln()
      ..writeln(null == clientDef
          ? '// kit：共享便捷组件。只加载、不含逻辑，也不引用客户端专属块。'
          : '// kit：共享便捷组件。只加载、不含逻辑；客户端专属块的模板在展开时会解析成块。')
      ..writeln('// 参数用 utilxx_base::Json 传（对象），键即组件参数名：')
      ..writeln('//   $namespace::listRow({{"title", "切歌次数"}, {"trailing", "3"}})')
      ..writeln('// 传 env（客户端能力摘要）时按目标选择更合适的变体；不传 env 时产出中立描述，')
      ..writeln('// 由客户端的 adapt() 决定最终形态。')
      ..writeln()
      ..writeln('#include <pluginxx/ui/item.h>')
      ..writeln('#include <pluginxx/ui/kit_runtime.h>')
      ..writeln()
      ..writeln('#include <utilxx_base/json.h>')
      ..writeln()
      ..writeln('#include <cstddef>')
      ..writeln('#include <map>')
      ..writeln('#include <string>')
      ..writeln('#include <string_view>');
    if (null != clientDef) {
      // 带客户端专属块时，kit 展开也要认那些块：引客户端块表头（同目录，自动安装）
      out
        ..writeln()
        ..writeln('// 客户端专属块的定义与安装（本文件里的模板要用到它们）')
        ..writeln('#include "${_clientBase}.g.h"');
    }
    out.writeln();
    for (final String part in ns) {
      out.writeln('namespace $part {');
    }
    out
      ..writeln()
      ..writeln('/// kit 版本')
      ..writeln('inline constexpr int kKitVersion = ${kit.kitVersion};')
      ..writeln()
      ..writeln('/// 组件模板（键 = 组件名，值是 {variants, params} 的 JSON 文本）')
      ..writeln('inline pluginxx::ui::Json kitTemplate(const std::string_view name) {')
      ..writeln('    static const std::map<std::string_view, std::string_view> kTable = {');
    for (final Map<String, Object?> c in components) {
      final String cname = c['name']! as String;
      final Map<String, Object?> payload = <String, Object?>{
        'variants': c['variants'],
        'params': defaultsOfComponent(c),
      };
      out
        ..writeln('        {"$cname",')
        ..writeln('         R"KIT(${jsonEncode(payload)})KIT"},');
    }
    out
      ..writeln('    };')
      ..writeln('    const auto it = kTable.find(name);')
      ..writeln('    if (it == kTable.end()) {')
      ..writeln('        return pluginxx::ui::Json::object();')
      ..writeln('    }')
      ..writeln('    return pluginxx::ui::Json::parse(it->second);')
      ..writeln('}')
      ..writeln()
      ..writeln('/// 按格换算成 u（count 列），env 为空时用库默认格大小')
      ..writeln('inline double cols(const int count,'
          ' const pluginxx::ui::Capabilities* env = nullptr) {')
      ..writeln('    return static_cast<double>(count) *')
      ..writeln('           (env != nullptr ? env->cell.width'
          ' : pluginxx::ui::gen::kDefaultCellWidth);')
      ..writeln('}')
      ..writeln('/// 按格换算成 u（count 行），env 为空时用库默认格大小')
      ..writeln('inline double rows(const int count,'
          ' const pluginxx::ui::Capabilities* env = nullptr) {')
      ..writeln('    return static_cast<double>(count) *')
      ..writeln('           (env != nullptr ? env->cell.height'
          ' : pluginxx::ui::gen::kDefaultCellHeight);')
      ..writeln('}')
      ..writeln()
      ..writeln('/// kit 组件（参数说明见生成的 docs/kit.md）');
    for (final Map<String, Object?> c in components) {
      final String cname = c['name']! as String;
      // 数据对象（没有 kind 的模板，例如列表项）：C++ 侧返回 Json，其余两端本来就返回对象
      final bool asObject = ((c['returns'] as String?) ?? 'block') == 'object';
      out
        ..writeln()
        ..writeln('/// ${c['doc'] as String? ?? ''}')
        ..writeln('/// 参数：${_paramDoc(c)}')
        ..writeln(asObject
            ? 'inline utilxx_base::Json $cname('
            : 'inline pluginxx::ui::ItemPtr $cname(')
        ..writeln('    const pluginxx::ui::Json& params = pluginxx::ui::Json::object(),')
        ..writeln('    const pluginxx::ui::Capabilities* env = nullptr')
        ..writeln(') {')
        ..writeln(asObject
            ? '    return pluginxx::ui::detail::expandKitJson('
                '"$cname", params, env, &kitTemplate);'
            : '    return pluginxx::ui::detail::expandKit('
                '"$cname", params, env, &kitTemplate);')
        ..writeln('}');
    }
    out.writeln();
    for (final String part in ns.reversed) {
      out.writeln('} // namespace $part');
    }
    return out.toString();
  }

  String _kitDart(KitDef kit, List<Map<String, Object?>> components) {
    final StringBuffer out = StringBuffer()
      ..writeln(_genHeader)
      ..writeln('// kit：共享便捷组件。只加载、不含逻辑，也不引用客户端专属块。')
      ..writeln('// 每个组件返回一个节点（Map），交给解析层的 parseBlock() 使用；')
      ..writeln('// 传 env（客户端能力摘要）时按目标选择更合适的变体。')
      ..writeln()
      ..writeln("import '../capabilities.dart';")
      ..writeln("import '../kit_runtime.dart';")
      ..writeln("import 'blocks.g.dart';")
      ..writeln()
      ..writeln('/// kit 版本')
      ..writeln('const int kKitVersion = ${kit.kitVersion};')
      ..writeln()
      ..writeln('/// 组件模板（组件名 → {variants, params}）')
      ..writeln('const Map<String, Map<String, Object?>> kKitTemplates = '
          '<String, Map<String, Object?>>{');
    for (final Map<String, Object?> c in components) {
      final String cname = c['name']! as String;
      out
        ..writeln("  '$cname': <String, Object?>{")
        ..writeln("    'params': ${_dartLiteral(defaultsOfComponent(c))},")
        ..writeln("    'variants': ${_dartLiteral(c['variants'])},")
        ..writeln('  },');
    }
    out
      ..writeln('};')
      ..writeln()
      ..writeln('/// 按格换算成 u（count 列），env 为空时用库默认格大小')
      ..writeln('double cols(int count, {PluginCapabilities? env}) =>')
      ..writeln('    count * (env?.cell.width ?? kDefaultCellWidth);')
      ..writeln('/// 按格换算成 u（count 行），env 为空时用库默认格大小')
      ..writeln('double rows(int count, {PluginCapabilities? env}) =>')
      ..writeln('    count * (env?.cell.height ?? kDefaultCellHeight);')
      ..writeln()
      ..writeln('/// kit 组件（参数说明见生成的 docs/kit.md）');
    for (final Map<String, Object?> c in components) {
      final String cname = c['name']! as String;
      out
        ..writeln()
        ..writeln('/// ${c['doc'] as String? ?? ''}')
        ..writeln('/// 参数：${_paramDoc(c)}')
        ..writeln('Map<String, Object?> $cname({${_dartParams(c)}PluginCapabilities? env}) =>')
        ..writeln("    KitRuntime.expand('$cname', <String, Object?>{${_dartArgs(c)}}, env, kKitTemplates) ??")
        ..writeln('        <String, Object?>{};');
    }
    out.writeln();
    return out.toString();
  }

  String _kitJs(KitDef kit, List<Map<String, Object?>> components) {
    final StringBuffer out = StringBuffer()
      ..writeln(_genHeader)
      ..writeln('// kit（JS 插件用）：随插件目录分发，脚本里直接用全局 pluginxx.ui.kit。')
      ..writeln('//   const kit = pluginxx.ui.kit;')
      ..writeln("//   const row = kit.listRow({ title: '切歌次数', trailing: '3' }, env);")
      ..writeln('(function (global) {')
      ..writeln("  'use strict';")
      ..writeln('  var root = global.pluginxx || (global.pluginxx = {});')
      ..writeln('  var ui = root.ui || (root.ui = {});')
      ..writeln('  var kit = ui.kit || (ui.kit = {});')
      // 版本常量与 C++ / Dart 产物取自同一份定义（kit 定义 + ui.def.json）
      ..writeln('  // 版本常量：由生成器从同一份定义写入（kit 定义 + ui.def.json）')
      ..writeln('  kit.kitVersion = ${kit.kitVersion};')
      ..writeln('  kit.apiVersion = ${ui.uiApiVersion};')
      ..writeln('  kit.defaultGap = ${_num(ui.defaultGap)};')
      ..writeln('  kit.cell = { width: ${_num(ui.defaultCellWidth)}, '
          'height: ${_num(ui.defaultCellHeight)} };')
      ..writeln()
      ..writeln('  // 组件模板：变体数组 + 参数默认值（一个组件一行）')
      ..writeln('  var TEMPLATES = {');
    for (int i = 0; i < components.length; i++) {
      final Map<String, Object?> c     = components[i];
      final Map<String, Object?> entry = <String, Object?>{
        'variants': c['variants'],
        'params': defaultsOfComponent(c),
      };
      final String suffix = i + 1 < components.length ? ',' : '';
      out.writeln('    ${jsonEncode(c['name'])}: ${jsonEncode(entry)}$suffix');
    }
    out
      ..writeln('  };')
      ..writeln()
      ..writeln(_jsExpander)
      ..writeln()
      ..writeln('  // 按格换算成 u（n 列）')
      ..writeln('  kit.cols = function (count, env) {')
      ..writeln('    return count * ((env && env.cell && env.cell.width) || kit.cell.width);')
      ..writeln('  };')
      ..writeln('  // 按格换算成 u（n 行）')
      ..writeln('  kit.rows = function (count, env) {')
      ..writeln('    return count * ((env && env.cell && env.cell.height) || kit.cell.height);')
      ..writeln('  };');
    for (final Map<String, Object?> c in components) {
      final String cname = c['name']! as String;
      out
        ..writeln()
        ..writeln('  // ${c['doc'] as String? ?? ''}')
        ..writeln('  // 参数：${_paramDoc(c)}')
        ..writeln('  kit.$cname = function (params, env) { return expand("$cname", params || {}, env); };');
    }
    out
      ..writeln('})(')
      ..writeln("  typeof globalThis !== 'undefined' ? globalThis : this")
      ..writeln(');');
    return out.toString();
  }

  // ---------- 文档与 fixture ----------

  // ---------- 按 kind 拆分的模型（C++ / Dart） ----------

  /// 字段的「有没有给」标记（对应旧扁平模型的 hasGap / hasPadding / …）
  static const Map<String, String> _hasFlagFields = <String, String>{
    'Row.gap': 'hasGap',
    'Column.gap': 'hasGap',
    'Block.padding': 'hasPadding',
    'Block.margin': 'hasMargin',
    'Padding.padding': 'hasPadding',
    'ListViewBase.padding': 'hasPadding',
    'ListView.padding': 'hasPadding',
    'Control.min': 'hasMin',
    'Control.max': 'hasMax',
    'Control.step': 'hasStep',
    'Sparkline.min': 'hasMin',
    'Sparkline.max': 'hasMax',
  };

  /// 一个块的字段声明（不含公共字段 visible / action）
  List<Map<String, Object?>> _blockFields(String kind) =>
      _list(ui.blockByName[kind]!['fields'] ?? <Object?>[], '$kind.fields')
          .map((Object? v) => _map(v, '$kind.field'))
          .toList();

  /// 字段是不是基类成员（基类已有 id / children，子类与字段表都不再重复）
  bool _isBaseField(String name) => name == 'id' || name == 'child' || name == 'children';

  /// 成员名：与 JSON 字段名一致；只有 UISlot 的回退块（字段名 fallback）改名，
  /// 避开基类那段 fallback 文本（Item::fallback / ItemData.fallback）
  String _modelMemberOf(String kind, String name) =>
      (kind == 'UISlot' && name == 'fallback') ? 'slotFallback' : name;

  /// C++ 字段存储类型
  String _cppStorageOf(String kind, String name, String type) {
    // 这两个字段按 kind 取不同形态：Progress.value 存数字（节点原文进 valueNodes），
    // Control.value 存原始 JSON 文本（初始值原样回写）
    if (kind == 'Progress' && name == 'value') {
      return 'double';
    }
    if (kind == 'Control' && name == 'value') {
      return 'std::string';
    }
    if (type == 'value') {
      return 'double';
    }
    if (type.startsWith('enum:')) {
      return 'std::string';
    }
    switch (type) {
      case 'text':
        return 'TextValue';
      case 'string':
      case 'color':
      case 'json':
        return 'std::string';
      case 'bool':
        return 'bool';
      case 'int':
        return 'int';
      case 'float':
        return 'double';
      case 'size':
        return 'SizeValue';
      case 'edges':
        return 'Edges';
      case 'action':
        return 'Action';
      case 'items':
      case 'item':
        return 'std::vector<ItemPtr>';
      case 'pairs':
        return 'std::vector<KeyValuePair>';
      case 'columns':
        return 'std::vector<TableColumn>';
      case 'rows':
        return 'std::vector<std::vector<TableCell>>';
      case 'nodes':
        return 'std::vector<TreeNode>';
      case 'options':
        return 'std::vector<ControlOption>';
      case 'thresholds':
        return 'std::vector<Threshold>';
      case 'numbers':
        return 'std::vector<double>';
      case 'colors':
        return 'std::vector<std::string>';
      case 'listItems':
        return 'std::vector<ListItem>';
      case 'menuItems':
        return 'std::vector<MenuItem>';
    }
    _fail('$kind.$name 的字段类型 $type 没有对应的 C++ 存储类型');
  }

  /// 字段表里的类型标签
  String _fieldTypeOf(String kind, String name, String type) {
    if (kind == 'Progress' && name == 'value') {
      return 'Float';
    }
    if (kind == 'Control' && name == 'value') {
      return 'ValueJson';
    }
    if (type == 'value') {
      return 'Float';
    }
    if (type.startsWith('enum:')) {
      return 'String';
    }
    switch (type) {
      case 'text':
        return 'Text';
      case 'string':
      case 'color':
        return 'String';
      case 'bool':
        return 'Bool';
      case 'int':
        return 'Int';
      case 'float':
        return 'Float';
      case 'size':
        return 'Size';
      case 'edges':
        return 'Edges';
      case 'action':
        return 'Action';
      case 'items':
      case 'item':
        return 'Blocks';
      case 'pairs':
        return 'Pairs';
      case 'columns':
        return 'Columns';
      case 'rows':
        return 'Rows';
      case 'nodes':
        return 'Nodes';
      case 'options':
        return 'Options';
      case 'thresholds':
        return 'Thresholds';
      case 'numbers':
        return 'Numbers';
      case 'colors':
        return 'Colors';
      case 'json':
        return 'ValueJson';
      case 'listItems':
        return 'ListItems';
      case 'menuItems':
        return 'MenuItems';
    }
    _fail('$kind.$name 的字段类型 $type 没有对应的字段表标签');
  }

  /// C++ 成员默认值（按定义文件的 default；没有就交给 C++ 默认构造）
  String _cppFieldInit(String type, Object? def) {
    if (def == null) {
      return '';
    }
    if (type.startsWith('enum:')) {
      return ' = "${_escapeCpp(def as String)}"';
    }
    switch (type) {
      case 'bool':
        return def == true ? ' = true' : ' = false';
      case 'int':
        return ' = ${(def as num).toInt()}';
      case 'float':
        return ' = ${_num(def as num)}';
      case 'string':
      case 'color':
      case 'json':
        return ' = "${_escapeCpp(def as String)}"';
    }
    return ''; // size / edges / action / 列表：默认构造就是对的
  }

  /// Dart 字段存储类型
  String _dartStorageOf(String kind, String name, String type) {
    if (kind == 'Progress' && name == 'value') {
      return 'ValueField';
    }
    if (kind == 'Control' && name == 'value') {
      return 'Object?';
    }
    if (kind == 'UISlot' && name == 'fallback') {
      return 'ItemData?';
    }
    if (type == 'value') {
      return 'ValueField';
    }
    if (type.startsWith('enum:')) {
      return 'String';
    }
    switch (type) {
      case 'text':
        return 'TextValue';
      case 'string':
      case 'color':
        return 'String';
      case 'bool':
        return 'bool';
      case 'int':
        return 'int';
      case 'float':
        return 'double';
      case 'size':
        return 'SizeValue';
      case 'edges':
        return 'Edges';
      case 'action':
        return 'UiAction?';
      case 'items':
      case 'item':
        return 'List<ItemData>';
      case 'pairs':
        return 'List<KeyValuePair>';
      case 'columns':
        return 'List<TableColumn>';
      case 'rows':
        return 'List<List<TableCell>>';
      case 'nodes':
        return 'List<TreeNode>';
      case 'options':
        return 'List<ControlOption>';
      case 'thresholds':
        return 'List<Threshold>';
      case 'numbers':
        return 'List<double>';
      case 'colors':
        return 'List<String>';
      case 'json':
        return 'Object?';
      case 'listItems':
        return 'List<ListItem>';
      case 'menuItems':
        return 'List<MenuItem>';
    }
    _fail('$kind.$name 的字段类型 $type 没有对应的 Dart 存储类型');
  }

  /// Dart 成员默认值（空表一律 const，避免每个对象各建一张可增长空表）
  String _dartFieldInit(String kind, String name, String type, Object? def) {
    if (kind == 'Control' && name == 'value') {
      return ''; // 原始 JSON：没写就是 null
    }
    if (kind == 'Progress' && name == 'value') {
      return ' = ValueField.none';
    }
    if (kind == 'UISlot' && name == 'fallback') {
      return '';
    }
    if (type == 'value') {
      return ' = ValueField.none';
    }
    if (type.startsWith('enum:')) {
      return def == null ? " = ''" : " = '${_escapeDollar(def as String)}'";
    }
    switch (type) {
      case 'text':
        return ' = TextValue.empty';
      case 'string':
      case 'color':
        return def == null ? " = ''" : " = '${_escapeDollar(def as String)}'";
      case 'bool':
        return def == true ? ' = true' : ' = false';
      case 'int':
        return ' = ${(def as num?)?.toInt() ?? 0}';
      case 'float':
        return ' = ${def == null ? '0' : _num(def as num)}';
      case 'size':
        return ' = SizeValue.autoValue';
      case 'edges':
        return ' = Edges.zero';
      case 'items':
      case 'item':
        return ' = const <ItemData>[]';
      case 'pairs':
        return ' = const <KeyValuePair>[]';
      case 'columns':
        return ' = const <TableColumn>[]';
      case 'rows':
        return ' = const <List<TableCell>>[]';
      case 'nodes':
        return ' = const <TreeNode>[]';
      case 'options':
        return ' = const <ControlOption>[]';
      case 'thresholds':
        return ' = const <Threshold>[]';
      case 'numbers':
        return ' = const <double>[]';
      case 'colors':
        return ' = const <String>[]';
      case 'listItems':
        return ' = const <ListItem>[]';
      case 'menuItems':
        return ' = const <MenuItem>[]';
    }
    return ''; // action / json：可空，默认 null
  }

  /// 组件类型枚举（C++）：BlockKind + 名字表
  String _kindsH() {
    final StringBuffer out = StringBuffer()
      ..writeln(_genHeader)
      ..writeln('#pragma once')
      ..writeln()
      ..writeln('// 组件类型枚举（按 kind 拆分的模型用它的数值区分类型；顺序与 gen::kBlockTable 一致）。')
      ..writeln()
      ..writeln('#include <cstddef>')
      ..writeln('#include <cstdint>')
      ..writeln('#include <string_view>')
      ..writeln()
      ..writeln('namespace pluginxx {')
      ..writeln('namespace ui {')
      ..writeln()
      ..writeln('/// 组件类型（内置块按定义文件顺序；另外两个是客户端定义块与未识别块）')
      ..writeln('enum class BlockKind : std::uint8_t {');
    int index = 0;
    for (final Map<String, Object?> block in ui.blocks) {
      out.writeln('    ${block['kind']} = $index,');
      index++;
    }
    out
      ..writeln('    Client = $index, ///< 客户端定义里的块（`musicxx.*` 等）')
      ..writeln('    Unknown = ${index + 1}, ///< 认不出的 kind（走 fallback）')
      ..writeln('};')
      ..writeln()
      ..writeln('/// 内置块的数量（不含 Client / Unknown）')
      ..writeln('inline constexpr std::size_t kBuiltinBlockKindCount = $index;')
      ..writeln()
      ..writeln('/// 内置块的规范名（下标与 BlockKind 数值一致）')
      ..writeln('inline constexpr std::string_view kBlockKindNames[kBuiltinBlockKindCount] = {');
    for (final Map<String, Object?> block in ui.blocks) {
      out.writeln('    "${block['kind']}",');
    }
    out
      ..writeln('};')
      ..writeln()
      ..writeln('} // namespace ui')
      ..writeln('} // namespace pluginxx');
    return out.toString();
  }

  /// 按 kind 拆分的 C++ 模型：33 个 final 子类 + ClientItem + UnknownItem + 字段表 + 通用访问器
  String _modelH() {
    final StringBuffer out = StringBuffer()
      ..writeln(_genHeader)
      ..writeln('#pragma once')
      ..writeln()
      ..writeln('// 按 kind 拆分的界面模型（C++ 绑定）：一个 kind 一个子类 + 字段表 + 通用访问器。')
      ..writeln('//')
      ..writeln('// 每个块只带自己 kind 的字段（成员名 = JSON 字段名）；公共字段在 Item（item.h）。')
      ..writeln('// 字段表给绑定写回、每帧值与跨 kind 的通用逻辑按名字读写字段用。')
      ..writeln()
      ..writeln('#include "pluginxx/ui/item.h"')
      ..writeln()
      ..writeln('#include <cstddef>')
      ..writeln('#include <map>')
      ..writeln('#include <memory>')
      ..writeln('#include <string>')
      ..writeln('#include <string_view>')
      ..writeln('#include <vector>')
      ..writeln()
      ..writeln('namespace pluginxx {')
      ..writeln('namespace ui {')
      ..writeln();

    for (final Map<String, Object?> block in ui.blocks) {
      final String kind = block['kind']! as String;
      final String doc = _escapeCpp((block['doc'] as String?) ?? '');
      final List<Map<String, Object?>> fields = _blockFields(kind);
      final List<String> members = <String>[];
      final List<String> blockMembers = <String>[];
      out
        ..writeln('/// $kind：$doc')
        ..writeln('struct ${kind}Item final : Item {')
        ..writeln('    static constexpr BlockKind kKind = BlockKind::$kind;')
        ..writeln();
      for (final Map<String, Object?> f in fields) {
        final String name = f['name']! as String;
        if (_isBaseField(name)) {
          continue;
        }
        final String type = f['type']! as String;
        final String member = _modelMemberOf(kind, name);
        final String storage = _cppStorageOf(kind, name, type);
        members.add(member);
        if (storage == 'std::vector<ItemPtr>') {
          blockMembers.add(member);
        }
        out.writeln('    $storage $member'
            '${_cppFieldInit(type, f['default'])};');
        final String? flag = _hasFlagFields['$kind.$name'];
        if (null != flag) {
          out.writeln('    bool $flag = false; ///< $name 有没有给');
          // 「有没有给」标记也是成员：带子块数组的 kind 要逐项抄进拷贝构造与赋值
          members.add(flag);
        }
      }
      out
        ..writeln()
        ..writeln('    ${kind}Item() { kind = BlockKind::$kind; }');
      if (blockMembers.isNotEmpty) {
        // 带子块数组的 kind：拷贝与赋值逐块克隆（unique_ptr 不能直接拷贝），
        // 默认的拷贝与移动会被删除，这里显式补上
        final String inits = members.map((String m) {
          return blockMembers.contains(m)
              ? '$m(cloneItems(other.$m))'
              : '$m(other.$m)';
        }).join(', ');
        out
          ..writeln('    ${kind}Item(const ${kind}Item& other) : Item(other), $inits {}')
          ..writeln('    ${kind}Item& operator=(const ${kind}Item& other) {')
          ..writeln('        if (this != &other) {')
          ..writeln('            Item::operator=(other);');
        for (final String m in members) {
          out.writeln(blockMembers.contains(m)
              ? '            $m = cloneItems(other.$m);'
              : '            $m = other.$m;');
        }
        out
          ..writeln('        }')
          ..writeln('        return *this;')
          ..writeln('    }')
          ..writeln('    ${kind}Item(${kind}Item&&) = default;')
          ..writeln('    ${kind}Item& operator=(${kind}Item&&) = default;');
      }
      out
        ..writeln('    ItemPtr clone() const override {')
        ..writeln('        return std::make_unique<${kind}Item>(*this);')
        ..writeln('    }')
        ..writeln('    std::string_view kindName() const override { return "$kind"; }')
        ..writeln('};')
        ..writeln();
    }

    out
      ..writeln('/// 客户端定义里的块（`musicxx.*` 等）：字段按客户端定义的字段表放进通用容器')
      ..writeln('struct ClientItem final : Item {')
      ..writeln('    static constexpr BlockKind kKind = BlockKind::Client;')
      ..writeln()
      ..writeln('    /// 规范名（`musicxx.Xxx` 这种全名）')
      ..writeln('    std::string kindText;')
      ..writeln()
      ..writeln('    /// 键 = JSON 字段名；值类型由客户端定义里该字段的 `type` 决定（见 item.h 的 ClientField）')
      ..writeln('    std::map<std::string, ClientField, std::less<>> fields;')
      ..writeln()
      ..writeln('    ClientItem() { kind = BlockKind::Client; }')
      ..writeln('    ItemPtr clone() const override {')
      ..writeln('        return std::make_unique<ClientItem>(*this);')
      ..writeln('    }')
      ..writeln('    std::string_view kindName() const override { return kindText; }')
      ..writeln()
      ..writeln('    /// 一组子块（`items` / `item` 类型）')
      ..writeln('    const std::vector<ItemPtr>& clientBlocks(std::string_view key) const {')
      ..writeln('        static const std::vector<ItemPtr> empty;')
      ..writeln('        const auto it = fields.find(key);')
      ..writeln('        if (it == fields.end() || it->second.type != ClientFieldType::Blocks) {')
      ..writeln('            return empty;')
      ..writeln('        }')
      ..writeln('        return it->second.blocks;')
      ..writeln('    }')
      ..writeln()
      ..writeln('    /// 文本')
      ..writeln('    const TextValue& clientText(std::string_view key) const {')
      ..writeln('        static const TextValue empty;')
      ..writeln('        const auto it = fields.find(key);')
      ..writeln('        if (it == fields.end() || it->second.type != ClientFieldType::Text) {')
      ..writeln('            return empty;')
      ..writeln('        }')
      ..writeln('        return it->second.text;')
      ..writeln('    }')
      ..writeln()
      ..writeln('    /// 动作（没给返回 nullptr）')
      ..writeln('    const Action* clientAction(std::string_view key) const {')
      ..writeln('        const auto it = fields.find(key);')
      ..writeln('        if (it == fields.end() || it->second.type != ClientFieldType::Action) {')
      ..writeln('            return nullptr;')
      ..writeln('        }')
      ..writeln('        return &it->second.action;')
      ..writeln('    }')
      ..writeln()
      ..writeln('    /// 尺寸（没给返回 nullptr）')
      ..writeln('    const SizeValue* clientSize(std::string_view key) const {')
      ..writeln('        const auto it = fields.find(key);')
      ..writeln('        if (it == fields.end() || it->second.type != ClientFieldType::Size) {')
      ..writeln('            return nullptr;')
      ..writeln('        }')
      ..writeln('        return &it->second.size;')
      ..writeln('    }')
      ..writeln()
      ..writeln('    /// 四边数值（没给返回 nullptr）')
      ..writeln('    const Edges* clientEdges(std::string_view key) const {')
      ..writeln('        const auto it = fields.find(key);')
      ..writeln('        if (it == fields.end() || it->second.type != ClientFieldType::Edges) {')
      ..writeln('            return nullptr;')
      ..writeln('        }')
      ..writeln('        return &it->second.edges;')
      ..writeln('    }')
      ..writeln()
      ..writeln('    /// 列表项')
      ..writeln('    const std::vector<ListItem>& clientListItems(std::string_view key) const {')
      ..writeln('        static const std::vector<ListItem> empty;')
      ..writeln('        const auto it = fields.find(key);')
      ..writeln('        if (it == fields.end() || it->second.type != ClientFieldType::ListItems) {')
      ..writeln('            return empty;')
      ..writeln('        }')
      ..writeln('        return it->second.listItems;')
      ..writeln('    }')
      ..writeln()
      ..writeln('    /// 菜单项')
      ..writeln('    const std::vector<MenuItem>& clientMenuItems(std::string_view key) const {')
      ..writeln('        static const std::vector<MenuItem> empty;')
      ..writeln('        const auto it = fields.find(key);')
      ..writeln('        if (it == fields.end() || it->second.type != ClientFieldType::MenuItems) {')
      ..writeln('            return empty;')
      ..writeln('        }')
      ..writeln('        return it->second.menuItems;')
      ..writeln('    }')
      ..writeln()
      ..writeln('    /// 字符串')
      ..writeln('    std::string_view clientString(std::string_view key) const {')
      ..writeln('        const auto it = fields.find(key);')
      ..writeln('        if (it == fields.end() || it->second.type != ClientFieldType::String) {')
      ..writeln('            return {};')
      ..writeln('        }')
      ..writeln('        return it->second.str;')
      ..writeln('    }')
      ..writeln()
      ..writeln('    /// 布尔')
      ..writeln('    bool clientBool(std::string_view key, const bool fallback = false) const {')
      ..writeln('        const auto it = fields.find(key);')
      ..writeln('        if (it == fields.end() || it->second.type != ClientFieldType::Bool) {')
      ..writeln('            return fallback;')
      ..writeln('        }')
      ..writeln('        return it->second.flag;')
      ..writeln('    }')
      ..writeln()
      ..writeln('    /// 数值')
      ..writeln('    double clientNumber(std::string_view key, const double fallback = 0.0) const {')
      ..writeln('        const auto it = fields.find(key);')
      ..writeln('        if (it == fields.end() || it->second.type != ClientFieldType::Number) {')
      ..writeln('            return fallback;')
      ..writeln('        }')
      ..writeln('        return it->second.number;')
      ..writeln('    }')
      ..writeln()
      ..writeln('    /// 原始 JSON（`json` / `value` 类型；紧凑 JSON 文本，没给返回空串）')
      ..writeln('    std::string_view clientJson(std::string_view key) const {')
      ..writeln('        const auto it = fields.find(key);')
      ..writeln('        if (it == fields.end() ||')
      ..writeln('            (it->second.type != ClientFieldType::Json &&')
      ..writeln('             it->second.type != ClientFieldType::Value)) {')
      ..writeln('            return {};')
      ..writeln('        }')
      ..writeln('        return it->second.str;')
      ..writeln('    }')
      ..writeln()
      ..writeln('    /// 字符串字段（拼内容时用）')
      ..writeln('    void setClientString(std::string_view key, std::string text) {')
      ..writeln('        ClientField& field = fields[std::string(key)];')
      ..writeln('        field.type         = ClientFieldType::String;')
      ..writeln('        field.str          = std::move(text);')
      ..writeln('    }')
      ..writeln()
      ..writeln('    /// 布尔字段')
      ..writeln('    void setClientBool(std::string_view key, const bool flag) {')
      ..writeln('        ClientField& field = fields[std::string(key)];')
      ..writeln('        field.type         = ClientFieldType::Bool;')
      ..writeln('        field.flag         = flag;')
      ..writeln('    }')
      ..writeln()
      ..writeln('    /// 数值字段')
      ..writeln('    void setClientNumber(std::string_view key, const double number) {')
      ..writeln('        ClientField& field = fields[std::string(key)];')
      ..writeln('        field.type         = ClientFieldType::Number;')
      ..writeln('        field.number       = number;')
      ..writeln('    }')
      ..writeln('};')
      ..writeln()
      ..writeln('/// 认不出的 kind（走 fallback）')
      ..writeln('struct UnknownItem final : Item {')
      ..writeln('    static constexpr BlockKind kKind = BlockKind::Unknown;')
      ..writeln()
      ..writeln('    /// 记下来的 kind 原文（`raw` 为空时是 `Text`）')
      ..writeln('    std::string kindText;')
      ..writeln()
      ..writeln('    UnknownItem() { kind = BlockKind::Unknown; }')
      ..writeln('    ItemPtr clone() const override {')
      ..writeln('        return std::make_unique<UnknownItem>(*this);')
      ..writeln('    }')
      ..writeln('    std::string_view kindName() const override { return kindText; }')
      ..writeln('};')
      ..writeln()
      ..writeln('/// 按 kind 建一个该 kind 的空块（Client 给 ClientItem，认不出的 kind 给 UnknownItem）')
      ..writeln('inline ItemPtr makeItem(const BlockKind kind) {')
      ..writeln('    switch (kind) {');
    for (final Map<String, Object?> block in ui.blocks) {
      final String kind = block['kind']! as String;
      out
        ..writeln('        case BlockKind::$kind:')
        ..writeln('            return std::make_unique<${kind}Item>();');
    }
    out
      ..writeln('        case BlockKind::Client:')
      ..writeln('            return std::make_unique<ClientItem>();')
      ..writeln('        case BlockKind::Unknown:')
      ..writeln('        default:')
      ..writeln('            return std::make_unique<UnknownItem>();')
      ..writeln('    }')
      ..writeln('}')
      ..writeln()
      ..writeln('namespace detail {')
      ..writeln()
      ..writeln('/// 字段表的类型标签（按存储类型区分；绑定写回与按名读字段靠它）')
      ..writeln('enum class FieldType : std::uint8_t {')
      ..writeln('    Text,       ///< TextValue')
      ..writeln('    String,     ///< std::string（枚举 / 颜色也是它）')
      ..writeln('    Bool,       ///< bool')
      ..writeln('    Int,        ///< int')
      ..writeln('    Float,      ///< double')
      ..writeln('    Size,       ///< SizeValue')
      ..writeln('    Edges,      ///< Edges')
      ..writeln('    Action,     ///< Action')
      ..writeln('    Blocks,     ///< std::vector<ItemPtr>')
      ..writeln('    ListItems,  ///< std::vector<ListItem>')
      ..writeln('    MenuItems,  ///< std::vector<MenuItem>')
      ..writeln('    Pairs,      ///< std::vector<KeyValuePair>')
      ..writeln('    Columns,    ///< std::vector<TableColumn>')
      ..writeln('    Rows,       ///< std::vector<std::vector<TableCell>>')
      ..writeln('    Nodes,      ///< std::vector<TreeNode>')
      ..writeln('    Thresholds, ///< std::vector<Threshold>')
      ..writeln('    Options,    ///< std::vector<ControlOption>')
      ..writeln('    Numbers,    ///< std::vector<double>')
      ..writeln('    Colors,     ///< std::vector<std::string>')
      ..writeln('    ValueJson,  ///< std::string（原始 JSON 文本）')
      ..writeln('};')
      ..writeln()
      ..writeln('struct FieldDef {')
      ..writeln('    std::string_view name;')
      ..writeln('    FieldType        type;')
      ..writeln('    void*      (*ptr)(Item&);')
      ..writeln('    const void* (*cptr)(const Item&);')
      ..writeln('};')
      ..writeln()
      ..writeln('struct KindFields {')
      ..writeln('    const FieldDef* fields = nullptr;')
      ..writeln('    std::size_t     count  = 0;')
      ..writeln('};')
      ..writeln();

    int kindIndex = 0;
    for (final Map<String, Object?> block in ui.blocks) {
      final String kind = block['kind']! as String;
      final String table = 'kFields$kind';
      final List<String> rows = <String>[];
      for (final Map<String, Object?> f in _blockFields(kind)) {
        final String name = f['name']! as String;
        if (_isBaseField(name)) {
          continue;
        }
        final String type = f['type']! as String;
        final String member = _modelMemberOf(kind, name);
        rows.add('    {"$name", FieldType::${_fieldTypeOf(kind, name, type)},\n'
            '     [](Item& i) -> void* { return &static_cast<${kind}Item&>(i).$member; },\n'
            '     [](const Item& i) -> const void* {\n'
            '         return &static_cast<const ${kind}Item&>(i).$member;\n'
            '     }},\n');
      }
      if (rows.isEmpty) {
        out.writeln('inline constexpr FieldDef $table[1] = {{}}; // $kind 没有自己的字段');
      } else {
        out
          ..writeln('inline constexpr FieldDef $table[] = {')
          ..write(rows.join())
          ..writeln('};');
      }
      kindIndex++;
    }
    out.writeln();
    out.writeln('} // namespace detail');
    out.writeln();
    out.writeln('/// 一个按名字查到的字段');
    out.writeln('struct FieldRef {');
    out.writeln('    detail::FieldType type = detail::FieldType::Text;');
    out.writeln('    void*             ptr  = nullptr; ///< 非 const 访问（const 查询时为空）');
    out.writeln('    const void*       cptr = nullptr; ///< const 访问');
    out.writeln('    bool found() const { return cptr != nullptr; }');
    out.writeln('};');
    out.writeln();
    out.writeln('namespace detail {');
    out.writeln();
    out.writeln('/// 内置块的字段表（下标 = BlockKind 数值；Client / Unknown 没有表）');
    out.writeln('inline constexpr KindFields kKindFields[kBuiltinBlockKindCount] = {');
    int i2 = 0;
    for (final Map<String, Object?> block in ui.blocks) {
      final String kind = block['kind']! as String;
      final int count = _blockFields(kind).where((Map<String, Object?> f) =>
          !_isBaseField(f['name']! as String)).length;
      out.writeln('    {kFields$kind, $count}, // $kind');
      i2++;
    }
    out.writeln('};');
    out.writeln();
    out.writeln('} // namespace detail');
    out.writeln();
    out.writeln('/// 按名字找字段（这个 kind 没有这个字段时 `found()` 为假）');
    out.writeln('inline FieldRef fieldOf(Item& item, const std::string_view name) {');
    out.writeln('    const std::size_t kindIndex = static_cast<std::size_t>(item.kind);');
    out.writeln('    if (kindIndex >= kBuiltinBlockKindCount) {');
    out.writeln('        return {};');
    out.writeln('    }');
    out.writeln('    const detail::KindFields& table = detail::kKindFields[kindIndex];');
    out.writeln('    for (std::size_t i = 0; i < table.count; ++i) {');
    out.writeln('        const detail::FieldDef& def = table.fields[i];');
    out.writeln('        if (def.name == name) {');
    out.writeln('            return FieldRef{def.type, def.ptr(item), def.cptr(item)};');
    out.writeln('        }');
    out.writeln('    }');
    out.writeln('    return {};');
    out.writeln('}');
    out.writeln();
    out.writeln('/// 同上（只读）');
    out.writeln('inline FieldRef fieldOf(const Item& item, const std::string_view name) {');
    out.writeln('    const std::size_t kindIndex = static_cast<std::size_t>(item.kind);');
    out.writeln('    if (kindIndex >= kBuiltinBlockKindCount) {');
    out.writeln('        return {};');
    out.writeln('    }');
    out.writeln('    const detail::KindFields& table = detail::kKindFields[kindIndex];');
    out.writeln('    for (std::size_t i = 0; i < table.count; ++i) {');
    out.writeln('        if (table.fields[i].name == name) {');
    out.writeln('            return FieldRef{table.fields[i].type, nullptr, table.fields[i].cptr(item)};');
    out.writeln('        }');
    out.writeln('    }');
    out.writeln('    return {};');
    out.writeln('}');
    out.writeln();

    // 按类型取字段指针（类型不符或没有这个字段 → nullptr）
    // 每项：[类型标签, 可写指针类型, 只读指针类型, 函数后缀, 字段类说明]
    const List<List<String>> getters = <List<String>>[
      <String>['Text', 'TextValue*', 'const TextValue*', 'text', '文本'],
      <String>['String', 'std::string*', 'const std::string*', 'string', '字符串'],
      <String>['Bool', 'bool*', 'const bool*', 'bool', '布尔'],
      <String>['Int', 'int*', 'const int*', 'int', '整数'],
      <String>['Float', 'double*', 'const double*', 'float', '数值'],
      <String>['Size', 'SizeValue*', 'const SizeValue*', 'size', '尺寸'],
      <String>['Edges', 'Edges*', 'const Edges*', 'edges', '四边数值'],
      <String>['Action', 'Action*', 'const Action*', 'action', '动作'],
      <String>['Blocks', 'std::vector<ItemPtr>*', 'const std::vector<ItemPtr>*', 'blocks', '子块'],
      <String>['ListItems', 'std::vector<ListItem>*', 'const std::vector<ListItem>*', 'listItems', '列表项'],
      <String>['MenuItems', 'std::vector<MenuItem>*', 'const std::vector<MenuItem>*', 'menuItems', '菜单项'],
      <String>['Pairs', 'std::vector<KeyValuePair>*', 'const std::vector<KeyValuePair>*', 'pairs', '键值对'],
      <String>['Columns', 'std::vector<TableColumn>*', 'const std::vector<TableColumn>*', 'columns', '表格列'],
      <String>['Rows', 'std::vector<std::vector<TableCell>>*', 'const std::vector<std::vector<TableCell>>*', 'rows', '表格行'],
      <String>['Nodes', 'std::vector<TreeNode>*', 'const std::vector<TreeNode>*', 'nodes', '树节点'],
      <String>['Thresholds', 'std::vector<Threshold>*', 'const std::vector<Threshold>*', 'thresholds', '阈值'],
      <String>['Options', 'std::vector<ControlOption>*', 'const std::vector<ControlOption>*', 'options', '候选项'],
      <String>['Numbers', 'std::vector<double>*', 'const std::vector<double>*', 'numbers', '数值数组'],
      <String>['Colors', 'std::vector<std::string>*', 'const std::vector<std::string>*', 'colors', '颜色数组'],
      <String>['ValueJson', 'std::string*', 'const std::string*', 'valueJson', '原始 JSON 文本'],
    ];
    for (final List<String> g in getters) {
      final String tag = g[0];
      final String mutableType = g[1];
      final String constType = g[2];
      final String fn = 'field${_pascal(g[3])}';
      out
        ..writeln('/// 按名字取${g[4]}字段（类型不符或这个 kind 没有该字段 → nullptr）')
        ..writeln('inline $mutableType $fn(Item& item, const std::string_view name) {')
        ..writeln('    const FieldRef ref = fieldOf(item, name);')
        ..writeln('    return ref.type == detail::FieldType::$tag && ref.ptr != nullptr')
        ..writeln('               ? static_cast<$mutableType>(ref.ptr)')
        ..writeln('               : nullptr;')
        ..writeln('}')
        ..writeln('inline $constType $fn(const Item& item, const std::string_view name) {')
        ..writeln('    const FieldRef ref = fieldOf(item, name);')
        ..writeln('    return ref.type == detail::FieldType::$tag && ref.cptr != nullptr')
        ..writeln('               ? static_cast<$constType>(ref.cptr)')
        ..writeln('               : nullptr;')
        ..writeln('}');
    }

    // 容器字段访问器：返回 nullptr 表示这个 kind 没有该字段
    const List<List<String>> containers = <List<String>>[
      <String>['itemHeader', 'header', 'std::vector<ItemPtr>'],
      <String>['itemFooter', 'footer', 'std::vector<ItemPtr>'],
      <String>['itemToolbar', 'toolbar', 'std::vector<ItemPtr>'],
      <String>['itemSlotFallback', 'slotFallback', 'std::vector<ItemPtr>'],
      <String>['itemListItems', 'items', 'std::vector<ListItem>'],
      <String>['itemMenu', 'menu', 'std::vector<MenuItem>'],
      <String>['itemItemMenu', 'itemMenu', 'std::vector<MenuItem>'],
      <String>['itemPairs', 'pairs', 'std::vector<KeyValuePair>'],
      <String>['itemColumns', 'columns', 'std::vector<TableColumn>'],
      <String>['itemRows', 'rows', 'std::vector<std::vector<TableCell>>'],
      <String>['itemNodes', 'nodes', 'std::vector<TreeNode>'],
    ];
    for (final List<String> c in containers) {
      final String fn = c[0];
      final String member = c[1];
      final String cppType = c[2];
      // 哪些 kind 有这个字段（按 schema 字段名找成员名对得上的块）
      final List<String> kinds = <String>[];
      for (final Map<String, Object?> block in ui.blocks) {
        final String kind = block['kind']! as String;
        for (final Map<String, Object?> f in _blockFields(kind)) {
          final String name = f['name']! as String;
          if (_isBaseField(name)) {
            continue;
          }
          if (_modelMemberOf(kind, name) == member && _cppStorageOf(kind, name, f['type']! as String) == cppType) {
            kinds.add(kind);
          }
        }
      }
      out
        ..writeln('/// $member 字段（没有该字段的 kind 返回 nullptr）')
        ..writeln('inline $cppType* $fn(Item& item) {')
        ..writeln('    switch (item.kind) {');
      for (final String kind in kinds) {
        out.writeln('        case BlockKind::$kind:');
        out.writeln('            return &static_cast<${kind}Item&>(item).$member;');
      }
      out
        ..writeln('        default:')
        ..writeln('            return nullptr;')
        ..writeln('    }')
        ..writeln('}')
        ..writeln('inline const $cppType* $fn(const Item& item) {')
        ..writeln('    switch (item.kind) {');
      for (final String kind in kinds) {
        out.writeln('        case BlockKind::$kind:');
        out.writeln('            return &static_cast<const ${kind}Item&>(item).$member;');
      }
      out
        ..writeln('        default:')
        ..writeln('            return nullptr;')
        ..writeln('    }')
        ..writeln('}');
    }
    out
      ..writeln('/// 客户端块的字段容器（不是客户端块返回 nullptr）')
      ..writeln('inline std::map<std::string, ClientField, std::less<>>* itemClientFields(Item& item) {')
      ..writeln('    return item.kind == BlockKind::Client')
      ..writeln('               ? &static_cast<ClientItem&>(item).fields')
      ..writeln('               : nullptr;')
      ..writeln('}')
      ..writeln('inline const std::map<std::string, ClientField, std::less<>>* itemClientFields(')
      ..writeln('    const Item& item) {')
      ..writeln('    return item.kind == BlockKind::Client')
      ..writeln('               ? &static_cast<const ClientItem&>(item).fields')
      ..writeln('               : nullptr;')
      ..writeln('}')
      ..writeln()
      ..writeln('/// 遍历一个块直接持有的全部子块数组（children / 列表头尾 / 工具条 / 插槽回退块 /')
      ..writeln('/// 客户端块的块字段与列表项），回调签名 fn(std::vector<ItemPtr>&)')
      ..writeln('template <typename Fn>')
      ..writeln('void forEachChildBlocks(Item& item, Fn&& fn) {')
      ..writeln('    fn(item.children);')
      ..writeln('    if (auto* v = itemHeader(item)) {')
      ..writeln('        fn(*v);')
      ..writeln('    }')
      ..writeln('    if (auto* v = itemFooter(item)) {')
      ..writeln('        fn(*v);')
      ..writeln('    }')
      ..writeln('    if (auto* v = itemToolbar(item)) {')
      ..writeln('        fn(*v);')
      ..writeln('    }')
      ..writeln('    if (auto* v = itemSlotFallback(item)) {')
      ..writeln('        fn(*v);')
      ..writeln('    }')
      ..writeln('    if (auto* listItems = itemListItems(item)) {')
      ..writeln('        for (ListItem& listItem : *listItems) {')
      ..writeln('            fn(listItem.custom);')
      ..writeln('        }')
      ..writeln('    }')
      ..writeln('    if (auto* fields = itemClientFields(item)) {')
      ..writeln('        for (auto& entry : *fields) {')
      ..writeln('            if (entry.second.type == ClientFieldType::Blocks) {')
      ..writeln('                fn(entry.second.blocks);')
      ..writeln('            } else if (entry.second.type == ClientFieldType::ListItems) {')
      ..writeln('                for (ListItem& listItem : entry.second.listItems) {')
      ..writeln('                    fn(listItem.custom);')
      ..writeln('                }')
      ..writeln('            }')
      ..writeln('        }')
      ..writeln('    }')
      ..writeln('}')
      ..writeln()
      ..writeln('/// 同上（只读）')
      ..writeln('template <typename Fn>')
      ..writeln('void forEachChildBlocks(const Item& item, Fn&& fn) {')
      ..writeln('    fn(item.children);')
      ..writeln('    if (const auto* v = itemHeader(item)) {')
      ..writeln('        fn(*v);')
      ..writeln('    }')
      ..writeln('    if (const auto* v = itemFooter(item)) {')
      ..writeln('        fn(*v);')
      ..writeln('    }')
      ..writeln('    if (const auto* v = itemToolbar(item)) {')
      ..writeln('        fn(*v);')
      ..writeln('    }')
      ..writeln('    if (const auto* v = itemSlotFallback(item)) {')
      ..writeln('        fn(*v);')
      ..writeln('    }')
      ..writeln('    if (const auto* listItems = itemListItems(item)) {')
      ..writeln('        for (const ListItem& listItem : *listItems) {')
      ..writeln('            fn(listItem.custom);')
      ..writeln('        }')
      ..writeln('    }')
      ..writeln('    if (const auto* fields = itemClientFields(item)) {')
      ..writeln('        for (const auto& entry : *fields) {')
      ..writeln('            if (entry.second.type == ClientFieldType::Blocks) {')
      ..writeln('                fn(entry.second.blocks);')
      ..writeln('            } else if (entry.second.type == ClientFieldType::ListItems) {')
      ..writeln('                for (const ListItem& listItem : entry.second.listItems) {')
      ..writeln('                    fn(listItem.custom);')
      ..writeln('                }')
      ..writeln('            }')
      ..writeln('        }')
      ..writeln('    }')
      ..writeln('}')
      ..writeln()
      ..writeln('} // namespace ui')
      ..writeln('} // namespace pluginxx');
    return out.toString();
  }

  /// 手势 / 指针 / 鼠标块：它们的 Action 字段都是回调（模型上的 `gestureActions` 按这张表列）
  static const Set<String> _gestureKinds = <String>{
    'GestureDetector',
    'GestureListener',
    'MouseRegion',
  };

  /// 按 kind 拆分的 Dart 模型：sealed 基类在 model.dart，子类在这里
  ///
  /// 字段全部 `final`：构造时一次赋值（默认值都是 const 对象），要改字段用生成的 `copyWith`。
  String _modelDart() {
    final StringBuffer out = StringBuffer()
      ..writeln('// 本文件由 tools/gen_ui.dart 生成，请勿手工修改。')
      ..writeln('// 定义来源：schema/ui.def.json / schema/kit.def.json')
      ..writeln()
      ..writeln("part of '../model.dart';")
      ..writeln();

    // 基类（ItemData）的公开字段：子类构造函数用 super.x 接，copyWith 的签名也要带
    const List<String> baseNames = <String>[
      'id',
      'known',
      'foreign',
      'children',
      'visible',
      'action',
      'fallback',
    ];
    const List<String> baseParams = <String>[
      'String? id',
      'bool? known',
      'bool? foreign',
      'List<ItemData>? children',
      'ValueField? visible',
      'UiAction? action',
      'String? fallback',
    ];

    /// 生成 copyWith 的参数表（基类字段写在前面）
    void writeCopyWith(List<String> names, List<String> types) {
      for (final String p in baseParams) {
        out.writeln('    $p,');
      }
      for (int i = 0; i < names.length; i++) {
        final String t = types[i];
        out.writeln('    ${t.endsWith('?') ? t : '$t?'} ${names[i]},');
      }
    }

    void writeCopyWithArgs(List<String> names) {
      for (final String b in baseNames) {
        out.writeln('    $b: $b ?? this.$b,');
      }
      for (final String n in names) {
        out.writeln('    $n: $n ?? this.$n,');
      }
    }

    for (final Map<String, Object?> block in ui.blocks) {
      final String kind = block['kind']! as String;
      final String doc = _escapeDollar((block['doc'] as String?) ?? '');
      final List<Map<String, Object?>> fields = _blockFields(kind);
      // 本 kind 自己的字段（基类字段不重复），顺序与定义文件一致；`hasXxx` 标记紧跟在它那个字段后面
      final List<String> names = <String>[];
      final List<String> types = <String>[];
      final List<String> inits = <String>[];
      for (final Map<String, Object?> f in fields) {
        final String name = f['name']! as String;
        if (_isBaseField(name)) {
          continue;
        }
        final String type = f['type']! as String;
        final String member = _modelMemberOf(kind, name);
        names.add(member);
        types.add(_dartStorageOf(kind, name, type));
        inits.add(_dartFieldInit(kind, name, type, f['default']));
        final String? flag = _hasFlagFields['$kind.$name'];
        if (null != flag) {
          names.add(flag);
          types.add('bool');
          inits.add(' = false');
        }
      }

      out
        ..writeln()
        ..writeln('/// $kind：$doc')
        ..writeln('final class ${kind}Item extends ItemData {')
        ..writeln('  const ${kind}Item({');
      for (final String b in baseNames) {
        out.writeln('    super.$b,');
      }
      for (int i = 0; i < names.length; i++) {
        out.writeln('    this.${names[i]}${inits[i]},');
      }
      out.writeln('  });');
      if (names.isNotEmpty) {
        out.writeln();
        for (int i = 0; i < names.length; i++) {
          out.writeln('  final ${types[i]} ${names[i]};');
        }
      }
      out
        ..writeln()
        ..writeln('  @override')
        ..writeln("  String get kind => '$kind';");
      if (_gestureKinds.contains(kind)) {
        // 回调动作表：键与 JSON 字段名一致（解析、回写与 `interactive` 都按它）
        out
          ..writeln()
          ..writeln('  @override')
          ..writeln('  Map<String, UiAction?> get gestureActions => <String, UiAction?>{');
        for (final Map<String, Object?> f in fields) {
          if (f['type'] != 'action' || _isBaseField(f['name']! as String)) {
            continue;
          }
          final String name = f['name']! as String;
          out.writeln("    '$name': $name,");
        }
        out.writeln('  };');
      }
      out
        ..writeln()
        ..writeln('  @override')
        ..writeln('  ${kind}Item copyWith({');
      writeCopyWith(names, types);
      out
        ..writeln('  }) => ${kind}Item(');
      writeCopyWithArgs(names);
      out
        ..writeln('  );')
        ..writeln()
        ..writeln('  @override')
        ..writeln('  ${kind}Item clone() => copyWith();')
        ..writeln('}');
    }

    out
      ..writeln()
      ..writeln('/// 客户端定义里的块（`musicxx.*` 等）：字段按客户端定义的字段表放进通用容器')
      ..writeln('final class ClientItem extends ItemData {')
      ..writeln('  /// [client] 不给时新建一张空表（解析要往里写字段）')
      ..writeln('  ClientItem({');
    for (final String b in baseNames) {
      out.writeln('    super.$b,');
    }
    out
      ..writeln("    this.kindText = '',")
      ..writeln('    Map<String, Object?>? client,')
      ..writeln('  }) : client = client ?? <String, Object?>{};')
      ..writeln()
      ..writeln('  /// 规范名（`musicxx.Xxx` 这种全名）')
      ..writeln('  final String kindText;')
      ..writeln()
      ..writeln('  /// 键 = JSON 字段名；值类型由客户端定义里该字段的 `type` 决定')
      ..writeln('  final Map<String, Object?> client;')
      ..writeln()
      ..writeln('  @override')
      ..writeln('  String get kind => kindText;')
      ..writeln()
      ..writeln('  @override')
      ..writeln('  ClientItem copyWith({');
    writeCopyWith(<String>['kindText', 'client'], <String>['String', 'Map<String, Object?>']);
    out
      ..writeln('  }) => ClientItem(');
    writeCopyWithArgs(<String>['kindText', 'client']);
    out
      ..writeln('  );')
      ..writeln()
      ..writeln('  @override')
      ..writeln('  ClientItem clone() =>')
      ..writeln('      copyWith(client: Map<String, Object?>.of(client));')
      ..writeln()
      ..writeln('  /// 一组子块（`items` / `item` 类型）')
      ..writeln('  List<ItemData> clientBlocks(String key) {')
      ..writeln('    final Object? value = client[key];')
      ..writeln('    return value is List<ItemData> ? value : const <ItemData>[];')
      ..writeln('  }')
      ..writeln()
      ..writeln('  /// 文本')
      ..writeln('  TextValue clientText(String key) {')
      ..writeln('    final Object? value = client[key];')
      ..writeln('    return value is TextValue ? value : TextValue.empty;')
      ..writeln('  }')
      ..writeln()
      ..writeln('  /// 动作')
      ..writeln('  UiAction? clientAction(String key) {')
      ..writeln('    final Object? value = client[key];')
      ..writeln('    return value is UiAction ? value : null;')
      ..writeln('  }')
      ..writeln()
      ..writeln('  /// 尺寸（没写或类型不符时为 null）')
      ..writeln('  SizeValue? clientSize(String key) {')
      ..writeln('    final Object? value = client[key];')
      ..writeln('    return value is SizeValue ? value : null;')
      ..writeln('  }')
      ..writeln()
      ..writeln('  /// 四边数值（没写或类型不符时为 null）')
      ..writeln('  Edges? clientEdges(String key) {')
      ..writeln('    final Object? value = client[key];')
      ..writeln('    return value is Edges ? value : null;')
      ..writeln('  }')
      ..writeln()
      ..writeln('  /// 值字段')
      ..writeln('  ValueField clientValue(String key) {')
      ..writeln('    final Object? value = client[key];')
      ..writeln('    return value is ValueField ? value : ValueField.none;')
      ..writeln('  }')
      ..writeln()
      ..writeln('  /// 列表项')
      ..writeln('  List<ListItem> clientListItems(String key) {')
      ..writeln('    final Object? value = client[key];')
      ..writeln('    return value is List<ListItem> ? value : const <ListItem>[];')
      ..writeln('  }')
      ..writeln()
      ..writeln('  /// 菜单项')
      ..writeln('  List<MenuItem> clientMenuItems(String key) {')
      ..writeln('    final Object? value = client[key];')
      ..writeln('    return value is List<MenuItem> ? value : const <MenuItem>[];')
      ..writeln('  }')
      ..writeln()
      ..writeln('  /// 字符串')
      ..writeln("  String clientString(String key, [String fallback = '']) {")
      ..writeln('    final Object? value = client[key];')
      ..writeln('    return value is String ? value : fallback;')
      ..writeln('  }')
      ..writeln()
      ..writeln('  /// 布尔')
      ..writeln('  bool clientBool(String key, [bool fallback = false]) {')
      ..writeln('    final Object? value = client[key];')
      ..writeln('    return value is bool ? value : fallback;')
      ..writeln('  }')
      ..writeln()
      ..writeln('  /// 数值')
      ..writeln('  double clientNumber(String key, [double fallback = 0]) {')
      ..writeln('    final Object? value = client[key];')
      ..writeln('    return value is num ? value.toDouble() : fallback;')
      ..writeln('  }')
      ..writeln()
      ..writeln('  /// 原始 JSON（`json` 类型的字段）')
      ..writeln('  Object? clientJson(String key) => client[key];')
      ..writeln('}')
      ..writeln()
      ..writeln('/// 认不出的 kind（走 fallback）')
      ..writeln('final class UnknownItem extends ItemData {')
      ..writeln('  const UnknownItem({');
    for (final String b in baseNames) {
      out.writeln('    super.$b,');
    }
    out
      ..writeln("    this.kindText = '',")
      ..writeln('  });')
      ..writeln()
      ..writeln('  /// 记下来的 kind 原文')
      ..writeln('  final String kindText;')
      ..writeln()
      ..writeln('  @override')
      ..writeln('  String get kind => kindText;')
      ..writeln()
      ..writeln('  @override')
      ..writeln('  UnknownItem copyWith({');
    writeCopyWith(<String>['kindText'], <String>['String']);
    out
      ..writeln('  }) => UnknownItem(');
    writeCopyWithArgs(<String>['kindText']);
    out
      ..writeln('  );')
      ..writeln()
      ..writeln('  @override')
      ..writeln('  UnknownItem clone() => copyWith();')
      ..writeln('}');
    return out.toString();
  }

  String _schemaDoc() {
    final StringBuffer out = StringBuffer()
      ..writeln('# 组件描述 schema v${ui.uiApiVersion}')
      ..writeln()
      ..writeln('> 本文件由 `tools/gen_ui.dart` 生成，源是 `schema/ui.def.json`。')
      ..writeln()
      ..writeln('一份界面内容 = 可选包装（`title` / `subtitle`）+ 块数组（也可以直接给块数组）：')
      ..writeln()
      ..writeln('```jsonc')
      ..writeln('{')
      ..writeln('  "title": "我的插件设置",')
      ..writeln('  "subtitle": { "key": "demo.subtitle", "fallback": "值保存在 config.json" },')
      ..writeln('  "blocks": [ { "kind": "Text", "text": "一段文字" } ]')
      ..writeln('}')
      ..writeln('```')
      ..writeln()
      ..writeln('解析规则：kind 忽略大小写；未知 kind 走 `fallback` 或跳过；未知字段忽略；未知枚举值取默认值。')
      ..writeln()
      ..writeln('## 尺寸（长度单位 u）')
      ..writeln()
      ..writeln('| 形态 | 写法 | 含义 |')
      ..writeln('|---|---|---|')
      ..writeln('| 数值（u） | `12`、`8.5` | 逻辑长度：GUI 1u = 1 逻辑像素；终端按 `caps.cell` 换算成列/行 |')
      ..writeln('| percent | `{ "percent": 50 }` | 占**直接父容器**可分配空间的比例 |')
      ..writeln('| auto | `"auto"` 或省略 | 由内容决定 |')
      ..writeln('| 同步计算表达式 | `{ "kind": "lfo", "periodMs": 1600, "from": 40, "to": 72 }` | GUI 侧在构建 / 每帧同步求值（节点表见 `plugin-shader-bundle.md` §7）；终端侧按 auto 忽略 |')
      ..writeln()
      ..writeln('相对关系用节点表达：`Expanded{flex}` / `Spacer{flex}` / `Row.main` / `Align`。')
      ..writeln('数值不允许为负（解析时负数按 0 处理并记一条日志）。')
      ..writeln()
      ..writeln('尺寸字段（以及 `Progress.value`）除了字面量还能写**同步计算表达式**（值表达式：'
          '一个带 `kind` 的对象）：GUI 用与着色器参数同一套引擎在构建或每一帧同步求值'
          '（来源、过渡、动画、组合都在一份声明里，见 `plugin-shader-bundle.md` §7）。'
          '求值结果按 u 解释；写 `unit: "percent"` 就是"父容器比例"。')
      ..writeln()
      ..writeln('复数字段用 `Edges`：`12` / `{ "horizontal": 20, "vertical": 8 }` / `{ "left": 20, "top": 8 }`。')
      ..writeln()
      ..writeln('默认值（生成到三份绑定）：`defaults.gap = ${_num(ui.defaultGap)}`、'
          '`defaults.cell = { width: ${_num(ui.defaultCellWidth)}, height: ${_num(ui.defaultCellHeight)} }`。')
      ..writeln()
      ..writeln('## 文本（TextValue）')
      ..writeln()
      ..writeln('字符串，或 `{ "key": "i18n.key", "fallback": "缺键时的文本", "args": { "n": 3 } }`。')
      ..writeln('客户端优先按 `key` 取自己的语言表，取不到用 `fallback`；`args` 用于 `{n}` 这类命名占位替换。')
      ..writeln()
      ..writeln('## 值位置：字面量 / 变量 / 插值 / 计算表达式')
      ..writeln()
      ..writeln('尺寸、`visible`、`Progress.value`、文本、过渡块的 `value`、`AnimatedBuilder` 的通道、'
          '着色器参数这类"值位置"接受**四种写法**；属性上还可以写 `{"\$bind": …}`（异步计算表达式）：')
      ..writeln()
      ..writeln('```jsonc')
      ..writeln('12                                       // 1. 字面量')
      ..writeln('{ "var": "demo.song.name" }            // 2. 变量绑定（渲染前算一次）')
      ..writeln('"当前歌曲 {demo.song.name}"             // 3. 字符串插值（渲染前算一次）')
      ..writeln('{ "kind": "smooth", "of": { "kind": "source", "name": "demo.spectrum.level" } }  // 4. 同步计算表达式（构建 / 每帧求值）')
      ..writeln('```')
      ..writeln()
      ..writeln('| 写法 | 什么时候算 | 说明 |')
      ..writeln('|---|---|---|')
      ..writeln('| 字面量 | —— | 原值 |')
      ..writeln('| `{"var": id, "default"?, "unit"?}` | 每次构建前 | 取不到值时用 `default`，没有 `default` 就按"这个键没写"处理；`unit: "percent"` 把数字变成 `{"percent": n}` |')
      ..writeln('| 字符串里的 `{变量 id}` | 每次构建前 | 转义：`\\{` → 字面量 `{`，`\\\\` → 字面量 `\\`；不是变量 id 时按 `TextValue.args` 的同名参数替换（`{n}` 继续可用），都没有就换空串并记一条 `missing` |')
      ..writeln('| `{"kind": …}`（同步计算表达式） | 构建 / 每帧 | 与着色器参数同一套引擎（节点表见 `docs/value-runtime.md`）；`source` 先按变量表解析，再回落到客户端提供的派生来源 |')
      ..writeln('| `{"\$bind": …}`（异步计算表达式） | 内容刷新时（解析前） | 结果写回属性，随新内容异步推到界面；见 `docs/ui-schema.md` 的「异步计算表达式」 |')
      ..writeln()
      ..writeln('**"异步 / 同步"说的是界面拿到结果的时机，不是表达式能做异步操作**：两种都是纯计算，'
          '没有 Promise 或 `await`；同步计算表达式由客户端渲染层在本次构建或每一帧当场求值，'
          '异步计算表达式由插件框架在内容生成 / 刷新时算好、随新内容推到界面。')
      ..writeln()
      ..writeln('变量 id 三种前缀：`<客户端>.*`（客户端状态）、`scope:<客户端>.*`（当前插槽作用域）、'
          '`plugin.<插件 id>.*`（插件广播频道，可跨插件）。声明用到的变量（内容的 `deps`）才会被订阅，'
          '也只有它们进 `context`。')
      ..writeln()
      ..writeln('## 动作')
      ..writeln()
      ..writeln('```jsonc')
      ..writeln('"action": "openSettings"                                  // 短写 = call（回自己）')
      ..writeln('"action": { "kind": "call", "name": "openSettings" }')
      ..writeln('"action": { "kind": "call", "name": "plugin.other.refresh", "args": {}, "timeoutMs": 800 }')
      ..writeln('"action": { "kind": "call", "name": "demo.player.play" }')
      ..writeln('"action": { "kind": "route", "route": "ext://demo/settings" }')
      ..writeln('"action": { "kind": "none" }')
      ..writeln('```')
      ..writeln()
      ..writeln('`call` 的能力名按前缀决定交给谁：短名回自己、`plugin.<插件 id>.<名字>` 找那个插件、'
          '`<客户端>.*` 找客户端。`timeoutMs` 只收紧这一次的等待（不写 = 由客户端声明与实现者决定）。')
      ..writeln()
      ..writeln('动作**不返回界面**：要改画面就重新生成内容（`<客户端>.ui.slot.update` 或 `push`）。')
      ..writeln()
      ..writeln('控件只在**值变化时立即派发**自己的动作，客户端把 `{"id":…,"value":…}` 合并进参数')
      ..writeln('（冲突时以客户端补的为准）；库不提供表单提交层，需要"保存"就自己放一个 `Button`。')
      ..writeln()
        ..writeln('## 公共字段')
      ..writeln()
      ..writeln('每个块都可以写这两个字段（不必在下面的组件表里逐个列出）：')
      ..writeln()
      ..writeln('| 字段 | 类型 | 说明 |')
      ..writeln('|---|---|---|')
      ..writeAll(
        <String>[
          for (final Map<String, Object?> field in ui.commonFields)
            '| `${field['name']}` | `${field['type']}` | '
                '${UiDef.commonFieldNote(field['name']! as String)} |',
        ],
        '\n',
      )
      ..writeln()
      ..writeln('`value` 类型 = 字面量（数字 / 布尔 / 字符串 / 数组 / 颜色串 / `{"percent":n}`）'
          '**或同步计算表达式**（值表达式：`{"kind": …}` 节点，见 `plugin-shader-bundle.md` §7）；')
      ..writeln('`visible` 求值为假时这一块**不渲染**（表达式由客户端现算：客户端按自己的刷新节奏求值，'
          '就能做显隐动画）。')
      ..writeln()
      ..writeln('## 组件全集')
      ..writeln()
      ..writeln('级别：**core** = 两个渲染目标都必须实现；**optional** = 允许客户端不实现（按适配规则降级）；')
      ..writeln('**client** = 客户端专属（`<client>.<Name>` 命名空间）。')
      ..writeln()
      ..writeln('| kind | 级别 | 归属 | 字段 | 说明 |')
      ..writeln('|---|---|---|---|---|');
    for (final Map<String, Object?> block in ui.blocks) {
      final StringBuffer fields = StringBuffer();
      for (final Object? f in _list(block['fields'] ?? <Object?>[], 'fields')) {
        final Map<String, Object?> field = _map(f, 'field');
        fields.write('`${field['name']}`');
        if (field['required'] == true) {
          fields.write('*');
        }
        fields.write(' ');
      }
      final String fieldText = fields.toString().trim();
      out.writeln('| `${block['kind']}` | ${block['level']} | ${(block['client'] as String?) ?? '—'} '
          '| ${fieldText.isEmpty ? '—' : fieldText} | ${block['doc'] ?? ''} |');
    }
    out
      ..writeln()
      ..writeln('`*` = 必填。字段类型：`size` = 上面三种尺寸形态；`edges` = 四边数值；`text` = TextValue；')
      ..writeln('`action` = 上面四种动作；`item` = 一个子块（对象）；`items` = 子块数组；其余同名。')
      ..writeln()
      ..writeln('## 适配规则（客户端不支持的块怎么降级）')
      ..writeln()
      ..writeln('| kind | 规则 | 含义 |')
      ..writeln('|---|---|---|');
    for (final MapEntry<String, String> entry in ui.adapt.entries) {
      out.writeln('| `${entry.key}` | `${entry.value}` | ${_adaptRuleDoc[entry.value]} |');
    }
    out
      ..writeln()
      ..writeln('适配保证收敛：降级结果只包含客户端声明支持的块，最多降到 `Text`（`terminal` 规则）。')
      ..writeln()
      ..writeln('## 能力段（客户端如实上报）')
      ..writeln()
      ..writeln('```jsonc')
      ..writeln('{')
      ..writeln('  "apiVersion": ${ui.uiApiVersion},')
      ..writeln('  "kind": "gui",                       // tui / gui，只用于粗判断')
      ..writeln('  "blocks": ["Text", "Divider", "…"],  // 实际支持的块')
      ..writeln('  "controls": ["buttons", "select", "…"],')
      ..writeln('  "cell": { "width": ${_num(ui.defaultCellWidth)}, height: ${_num(ui.defaultCellHeight)} },'
          '  // 终端才有；GUI 省略（1u = 1 逻辑像素）')
      ..writeln('  "gap": ${_num(ui.defaultGap)},                          // 本客户端的默认行距')
      ..writeln('  "icons": ["play", "pause"],          // 可选：认识的图标名')
      ..writeln('  "percent": true, "aspect": true,     // 尺寸形态支持')
      ..writeln('}')
      ..writeln('```')
      ..writeln()
      ..writeln('> 解析规模不设上限（早期版本的层级 / 数量 / 文本字节 / 表格行列等限制已移除）。')
      ..writeln()
      ..writeln('## 越界处理')
      ..writeln()
      ..writeln('没有"按上限截断"这回事了：整份描述按原样解析，只有结构性错误（JSON 非法、')
      ..writeln('字段类型不符、组件不认识）才按规则跳过或降级。')
      ..writeln()
      ..writeln('---')
      ..writeln()
      ..writeln('本文件由 `tools/gen_ui.dart` 生成，请勿手改。');
    return out.toString();
  }

  String _kitDoc(KitDef kit, List<Map<String, Object?>> components, String title) {
    final StringBuffer out = StringBuffer()
      ..writeln('# $title（v${kit.kitVersion}）')
      ..writeln()
      ..writeln('> 本文件由 `tools/gen_ui.dart` 生成。')
      ..writeln()
      ..writeln('纪律：① 只写数值单位 u（8 / 12 / 20 这类）；② 不引用客户端专属块；③ 不含逻辑（只加载）。')
      ..writeln('需要项目特有的间距规则时，由扩展 kit 覆盖同名组件实现。')
      ..writeln()
      ..writeln('| 组件 | 参数 | 说明 |')
      ..writeln('|---|---|---|');
    for (final Map<String, Object?> c in components) {
      final StringBuffer params = StringBuffer();
      for (final Object? p in _list(c['params'] ?? <Object?>[], 'params')) {
        final Map<String, Object?> param = _map(p, 'param');
        params.write('`${param['name']}`');
        if (param['required'] == true) {
          params.write('*');
        }
        if (param.containsKey('default')) {
          params.write('=${param['default']}');
        }
        params.write(' ');
      }
      final String paramText = params.toString().trim();
      out.writeln('| `${c['name']}` | ${paramText.isEmpty ? '—' : paramText} | ${c['doc'] ?? ''} |');
    }
    out
      ..writeln()
      ..writeln('按格换算的辅助函数（用客户端 `cell`，缺省取 `defaults.cell`）：')
      ..writeln();
    for (final Map<String, Object?> r in kit.runtime) {
      out.writeln('- `${r['name']}(n, env)`：${r['doc'] ?? ''}');
    }
    return out.toString();
  }

  String _samplesFixture() =>
      '${jsonEncode(<String, Object?>{
        'title': 'schema samples',
        'blocks': <Object?>[
          for (final Map<String, Object?> block in ui.blocks) block['sample'],
        ],
      })}\n';

  String _paramDoc(Map<String, Object?> component) {
    final List<String> out = <String>[];
    for (final Object? p in _list(component['params'] ?? <Object?>[], 'params')) {
      final Map<String, Object?> param = _map(p, 'param');
      final StringBuffer item = StringBuffer('${param['name']}(${param['type']}');
      if (param['required'] == true) {
        item.write(', 必填');
      } else if (param.containsKey('default')) {
        item.write(', 默认 ${param['default']}');
      }
      item.write(')');
      out.add(item.toString());
    }
    return out.join('、');
  }

  String _dartParams(Map<String, Object?> component) {
    final List<String> out = <String>[];
    for (final Object? p in _list(component['params'] ?? <Object?>[], 'params')) {
      final Map<String, Object?> param = _map(p, 'param');
      final String name = param['name']! as String;
      final String dartType = switch (param['type']! as String) {
        'bool' => 'bool',
        'int' => 'int',
        'float' => 'num',
        'items' => 'List<Object?>',
        'listItems' => 'List<Object?>',
        'menuItems' => 'List<Object?>',
        'numbers' => 'List<num>',
        'item' => 'Map<String, Object?>',
        'color' => 'String',
        'string' => 'String',
        _ => 'Object',
      };
      if (param['required'] == true) {
        out.add('required $dartType $name, ');
      } else if (dartType == 'Object') {
        out.add('Object? $name, ');
      } else {
        out.add('$dartType? $name, ');
      }
    }
    return out.join();
  }

  String _dartArgs(Map<String, Object?> component) {
    final List<String> out = <String>[];
    for (final Object? p in _list(component['params'] ?? <Object?>[], 'params')) {
      out.add("'${_map(p, 'param')['name']}': ${_map(p, 'param')['name']}");
    }
    return out.join(', ');
  }

  String _dartLiteral(Object? value) {
    if (value == null) {
      return 'null';
    }
    if (value is bool || value is num) {
      return '$value';
    }
    if (value is String) {
      // Dart 字符串里 `$` 是插值起头：模板里的 `$param` 必须转义
      return "'${value
          .replaceAll(r'\', r'\\')
          .replaceAll("'", r"\'")
          .replaceAll('\n', r'\n')
          .replaceAll(r'$', r'\$')}'";
    }
    if (value is List) {
      return '<Object?>[${value.map(_dartLiteral).join(', ')}]';
    }
    if (value is Map) {
      final List<String> entries = <String>[];
      for (final MapEntry<Object?, Object?> entry in value.entries) {
        entries.add("'${_escapeDollar(entry.key.toString())}': ${_dartLiteral(entry.value)}");
      }
      return '<String, Object?>{${entries.join(', ')}}';
    }
    return 'null';
  }

  /// Dart 字符串里的 `$` 是插值起头，模板键名里的 `$map` / `$require` 要转义
  static String _escapeDollar(String text) => text.replaceAll(r'$', r'\$');

  static String _enumIdent(String name) => 'kEnum${_pascal(name)}';

  static String _escapeCpp(String value) =>
      value.replaceAll(r'\', r'\\').replaceAll('"', r'\"');
}

/// JS 展开器（三个绑定语义一致：整值替换 `$p`、字符串插值 `${p}`、
/// 条件节点 `$require`、列表映射 `$map` / `$item`；`$map` 节点可写 `item` 给当前项换名）
const String _jsExpander = r'''
  function present(v) {
    if (v === undefined || v === null) return false;
    if (typeof v === 'string') return v.length > 0;
    return true;
  }

  function isEmpty(v) {
    if (!present(v)) return true;
    return Array.isArray(v) && v.length === 0;
  }

  function pickVariant(name, env) {
    var t = TEMPLATES[name];
    if (!t) return null;
    var variants = t.variants;
    // 目标未知（没有 env）：用第一个变体（插件作者认为最合适的那一个）
    if (!env) return variants.length ? variants[0].template : null;
    var fallback = null;
    for (var i = 0; i < variants.length; i++) {
      var need = variants[i].requires || [];
      if (need.length === 0) {
        if (fallback === null) fallback = variants[i];
        continue;
      }
      var ok = true;
      for (var j = 0; j < need.length; j++) {
        if (!env.blocks || env.blocks.indexOf(need[j]) < 0) { ok = false; break; }
      }
      if (ok) return variants[i].template;
    }
    var chosen = fallback !== null ? fallback : variants[0];
    return chosen ? chosen.template : null;
  }

  function stringify(v) {
    if (v === undefined || v === null) return '';
    if (typeof v === 'string') return v;
    if (typeof v === 'number' || typeof v === 'boolean') return String(v);
    return JSON.stringify(v);
  }

  function interpolate(text, values) {
    return text.replace(/\$\{([A-Za-z0-9_]+)\}/g, function (_, name) {
      return stringify(values[name]);
    });
  }

  function expandMap(node, values) {
    var out = [];
    if (node === null || typeof node !== 'object' || Array.isArray(node) || node.$map === undefined) {
      var single = expandNode(node, values);
      if (single !== undefined) out.push(single);
      return out;
    }
    var list = values[node.$map];
    if (!Array.isArray(list)) return out;
    // 当前项默认叫 item；节点写 item 可以换名，嵌套时外层项仍然能读到
    var itemKey = typeof node.item === 'string' && isParamName(node.item) ? node.item : 'item';
    for (var i = 0; i < list.length; i++) {
      var scope = {};
      for (var key in values) scope[key] = values[key];
      scope[itemKey] = list[i];
      var item = expandNode(node.wrap, scope);
      if (item !== undefined) out.push(item);
    }
    return out;
  }

  // 变量名：字母或下划线开头，后面是字母、数字或下划线
  function isParamName(name) {
    return /^[A-Za-z_][A-Za-z0-9_]*$/.test(name);
  }

  function expandNode(node, values) {
    if (typeof node === 'string') {
      if (node.length > 1 && node.charAt(0) === '$' && node.indexOf('{') < 0) {
        var name = node.substring(1);
        // 只有合法变量名才算引用；`$100` 这类当成普通文本
        if (!isParamName(name)) return node;
        var value = values[name];
        return value === undefined ? null : value;
      }
      return node.indexOf('${') >= 0 ? interpolate(node, values) : node;
    }
    if (Array.isArray(node)) {
      var list = [];
      for (var i = 0; i < node.length; i++) list = list.concat(expandMap(node[i], values));
      return list;
    }
    if (node === null || typeof node !== 'object') return node;
    if (node.$map !== undefined) return expandMap(node, values);
    if (node.$require !== undefined && isEmpty(values[node.$require])) return undefined;
    var obj = {};
    for (var key in node) {
      if (key === '$require') continue;
      var child = expandNode(node[key], values);
      if (child === undefined || child === null) continue;
      obj[key] = child;
    }
    return obj;
  }

  function expand(name, params, env) {
    var template = pickVariant(name, env);
    if (template === null) return null;
    var declared = (TEMPLATES[name] || {}).params || {};
    var values = {};
    for (var key in declared) {
      values[key] = params[key] === undefined ? declared[key] : params[key];
    }
    for (var given in params) {
      if (values[given] === undefined) values[given] = params[given];
    }
    var result = expandNode(template, values);
    return result === undefined ? null : result;
  }

  kit.expand = expand;
  kit.expandTemplate = expandNode;
''';

void main(List<String> args) {
  bool check = false;
  String? extKitPath;
  String? extUiPath;
  String prefix = '';
  String? outDir;
  String namespace = 'pluginxx::ui::kit';
  String blocksNamespace = 'pluginxx::ui::gen';
  String sourceNote = '';
  Set<String> targets = _allTargets;
  for (int i = 0; i < args.length; i++) {
    switch (args[i]) {
      case '--check':
        check = true;
      case '--ext-kit':
        extKitPath = args[++i];
      case '--ext-ui':
        extUiPath = args[++i];
      case '--blocks-namespace':
        blocksNamespace = args[++i];
      case '--source-note':
        sourceNote = args[++i];
      case '--prefix':
        prefix = args[++i];
      case '--out':
        outDir = args[++i];
      case '--namespace':
        namespace = args[++i];
      case '--targets':
        targets = args[++i]
            .split(',')
            .map((String v) => v.trim())
            .where((String v) => v.isNotEmpty)
            .toSet();
      default:
        stderr.writeln('未知参数：${args[i]}');
        exitCode = 2;
        return;
    }
  }
  for (final String target in targets) {
    if (!_allTargets.contains(target)) {
      stderr.writeln('未知的生成目标：$target');
      exitCode = 2;
      return;
    }
  }
  try {
    final Map<String, Object?> baseRaw = _readJson('schema/ui.def.json');
    final ClientUiDef? client =
        extUiPath == null ? null : ClientUiDef(_readJson(extUiPath));
    final UiDef ui =
        UiDef(null == client ? baseRaw : _mergeClientIntoUi(baseRaw, client));
    final KitDef? ext = extKitPath == null ? null : KitDef(_readJson(extKitPath), ui);
    // 没给 --source-note 时退回定义文件名（不带目录，避免把本机绝对路径写进生成物）
    final String note = sourceNote.isNotEmpty
        ? sourceNote
        : (extKitPath != null
              ? Uri.file(extKitPath).pathSegments.last
              : (extUiPath == null ? '' : Uri.file(extUiPath).pathSegments.last));
    Generator(ui: ui, extKit: ext, clientDef: client)
      ..namespace = namespace
      ..blocksNamespace = blocksNamespace
      ..prefix = prefix
      ..targets = targets
      ..sourceNote = note
      ..run(
        check: check,
        extOnly: null != ext || null != client,
        outDir: outDir,
      );
  } on DefProblem catch (error) {
    stderr.writeln(error.message);
    exitCode = 1;
  }
}
