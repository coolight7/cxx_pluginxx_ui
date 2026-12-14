// 变量绑定（`{"var": …}` 与字符串里的 `{变量 id}`）与属性表达式（`{"$bind": …}`）
//
// 绑定是**纯 JSON 变换**：在解析（parse）之前做一次，解析 / 适配 / 纯文本 / 检查
// 都不需要认识变量。每帧才变的值不走这里，用值表达式（value_runtime.dart）。
import 'client.dart';
import 'expr.dart';
import 'model.dart' show TextValue, stringifyValue, uiHostNamespace;
import 'value_runtime.dart' show UiValueKinds;

/// 绑定的结果
class BindResult {
  const BindResult({required this.value, required this.missing});

  /// 绑定后的 JSON（需要删掉的键已经删掉）
  final Object? value;

  /// 取不到值的变量 id（同一份内容里去重，顺序按出现顺序）
  final List<String> missing;

  bool get hasMissing => missing.isNotEmpty;
}

/// 是不是一个变量 id（三种前缀之一）
///
/// - `<客户端命名空间>.*`：主程序状态；
/// - `scope:<客户端命名空间>.*`：槽位作用域内的状态；
/// - `plugin.<插件id>.*`：插件广播频道。
///
/// 客户端命名空间由 `installClientDefinition` 给出；没安装时只有插件广播算变量名。
bool isVariableName(String name) {
  if (name.startsWith('plugin.')) {
    return true;
  }
  final String host = uiHostNamespace;
  if (host.isEmpty) {
    return false;
  }
  return name.startsWith('$host.') || name.startsWith('scope:$host.');
}

/// 绑定值的来源
class BindValues {
  const BindValues([this.values = const <String, Object?>{}]);

  final Map<String, Object?> values;

  bool has(String name) => values.containsKey(name);

  Object? read(String name) => values[name];
}

/// 删掉这个键 / 这一项的标记（内部用）
class _Drop {
  const _Drop();
}

const _Drop _drop = _Drop();

/// 把 `{"var": …}` 与字符串里的 `{变量 id}` 换成值
///
/// 规则（与插件文档一致）：
/// - "只含 `var` / `default` / `unit` 的对象" → 取值替换；取不到时用 `default`，
///   没有 `default` 就把这个键（数组里的这一项）删掉，并记一条 `missing`；
/// - `unit = "percent"` 且值是数字 → `{"percent": 值}`；`unit = "u"`（或没写）→ 原值；
/// - 字符串里的 `{…}`：`{…}` 里是变量 id 就替换；否则看 [args] 里有没有同名参数
///   （`{n}` 这类旧写法继续可用）；都没有时换成空串并记 `missing`。
///   转义 `\{` → 字面量 `{`，`\\` → 字面量 `\`；
/// - 值表达式节点（带 `kind` 的对象）原样保留：它们的 `source` 每帧自己读变量；
/// - 客户端块里声明为 `noBind` 的字段不绑定（例如每帧求值的参数，不参与构建期的变量替换）。
BindResult bindVariables(
  Object? raw,
  Map<String, Object?> values, {
  Map<String, Object?>? args,
}) {
  final List<String> missing = <String>[];
  final Object? bound = _bind(raw, BindValues(values), args, missing);
  return BindResult(
    value: identical(bound, _drop) ? null : bound,
    missing: missing,
  );
}

/// 绑定一段文本里的 `{…}`（[bindVariables] 的字符串部分，单独导出便于复用）
String bindText(
  String text,
  Map<String, Object?> values, {
  Map<String, Object?>? args,
  List<String>? missing,
  bool keepUnknown = false,
}) => _bindString(
  text,
  BindValues(values),
  args,
  missing ?? <String>[],
  keepUnknown: keepUnknown,
);

/// 一份界面 JSON 里有没有任何值位置（`$bind` / `{"var": …}` / `{<值 id>}` 插值）
///
/// 没有时求值只是把原文重新拼一遍；调用方可以据此跳过求值、保留原文
/// （与 C++ 侧 `hasValuePositions` 同名同义）。
bool hasValuePositions(Object? node) {
  if (node is String) {
    return _hasValuePositionInText(node);
  }
  if (node is List) {
    for (final Object? child in node) {
      if (hasValuePositions(child)) {
        return true;
      }
    }
    return false;
  }
  if (node is! Map) {
    return false;
  }
  if (node.containsKey(r'$bind')) {
    return true;
  }
  // 变量写法：`{"var": "<id>"}`
  if (node['var'] is String) {
    return true;
  }
  for (final Object? value in node.values) {
    if (hasValuePositions(value)) {
      return true;
    }
  }
  return false;
}

bool _hasValuePositionInText(String text) {
  if (!text.contains('{')) {
    return false;
  }
  int index = 0;
  while (true) {
    index = text.indexOf('{', index);
    if (index < 0) {
      return false;
    }
    final int close = text.indexOf('}', index + 1);
    if (close < 0) {
      return false;
    }
    if (isVariableName(text.substring(index + 1, close))) {
      return true;
    }
    index = close + 1;
  }
}

bool _isPureVariable(Map<Object?, Object?> map) {
  if (!map.containsKey('var') || map['var'] is! String) {
    return false;
  }
  for (final Object? key in map.keys) {
    if (key != 'var' && key != 'default' && key != 'unit') {
      return false;
    }
  }
  return true;
}

Object? _bind(
  Object? raw,
  BindValues values,
  Map<String, Object?>? args,
  List<String> missing,
) {
  if (raw is String) {
    return _bindString(raw, values, args, missing);
  }
  if (raw is List) {
    final List<Object?> out = <Object?>[];
    for (final Object? item in raw) {
      final Object? bound = _bind(item, values, args, missing);
      if (!identical(bound, _drop)) {
        out.add(bound);
      }
    }
    return out;
  }
  if (raw is! Map) {
    return raw;
  }

  // 变量绑定：只含 var / default / unit 的对象
  if (_isPureVariable(raw)) {
    final String name = raw['var']! as String;
    final bool percent = raw['unit'] == 'percent';
    if (!values.has(name)) {
      final Object? fallback = raw['default'];
      if (null == fallback) {
        _noteMissing(missing, name);
        return _drop;
      }
      return _unit(fallback, percent);
    }
    return _unit(values.read(name), percent);
  }

  // 值表达式节点（含 `kind`）：原样保留，不做绑定
  final Object? kind = raw['kind'];
  if (kind is String && UiValueKinds.all.contains(kind)) {
    return raw;
  }
  // 客户端块里“不参与变量绑定”的字段（例如每帧求值的参数）
  final ClientBlockMeta? clientMeta = installedClientDefinition?.metaOf(
    raw['kind'] is String ? raw['kind']! as String : '',
  );
  final List<String> noBindFields =
      clientMeta?.noBindFields ?? const <String>[];

  final Map<String, Object?> out = <String, Object?>{};
  for (final MapEntry<Object?, Object?> entry in raw.entries) {
    final String key = '${entry.key}';
    if (noBindFields.contains(key)) {
      out[key] = entry.value;
      continue;
    }
    final Object? bound = _bind(entry.value, values, args, missing);
    if (!identical(bound, _drop)) {
      out[key] = bound;
    }
  }
  return out;
}

Object? _unit(Object? value, bool percent) {
  if (!percent || value is! num) {
    return value;
  }
  return <String, Object?>{
    'percent': value is int ? value : value.toDouble(),
  };
}

void _noteMissing(List<String> missing, String name) {
  if (!missing.contains(name)) {
    missing.add(name);
  }
}

String _bindString(
  String text,
  BindValues values,
  Map<String, Object?>? args,
  List<String> missing, {
  bool keepUnknown = false,
}) {
  if (!text.contains('{') && !text.contains('\\')) {
    return text;
  }
  final StringBuffer out = StringBuffer();
  int index = 0;
  while (index < text.length) {
    final String ch = text[index];
    if (ch == '\\' && index + 1 < text.length) {
      final String next = text[index + 1];
      if (next == '{' || next == '\\') {
        out.write(next);
        index += 2;
        continue;
      }
      out.write(ch);
      index += 1;
      continue;
    }
    if (ch != '{') {
      out.write(ch);
      index += 1;
      continue;
    }
    final int close = text.indexOf('}', index + 1);
    if (close < 0) {
      out.write(text.substring(index));
      break;
    }
    final String name = text.substring(index + 1, close);
    if (isVariableName(name)) {
      if (values.has(name)) {
        out.write(stringifyValue(values.read(name)));
      } else {
        // 变量取不到：换成空串，并记一条
        _noteMissing(missing, name);
      }
      index = close + 1;
      continue;
    }
    if (null != args && args.containsKey(name)) {
      out.write(stringifyValue(args[name]));
      index = close + 1;
      continue;
    }
    if (keepUnknown) {
      // 留给 `TextValue` 自己的占位替换（`{n}` 这种写法）
      out.write(text.substring(index, close + 1));
    } else {
      _noteMissing(missing, name);
    }
    index = close + 1;
  }
  return out.toString();
}

/// 绑定一个文本取值（`TextValue` 的 key / fallback / args 都可能带变量）
///
/// [keepUnknown] 为真时，既不是变量也不是参数、又不在 [args] 里的 `{…}` 原样保留，
/// 留给 `TextValue` 自己的占位替换（`{n}` 这种写法）。
TextValue bindTextValue(
  TextValue value,
  Map<String, Object?> values, {
  Map<String, Object?>? args,
  List<String>? missing,
}) {
  if (value.isEmpty && null == value.expr) {
    return value;
  }
  final List<String> sink = missing ?? <String>[];
  final Map<String, Object?>? rawArgs = switch (args ?? value.args) {
    final Map<Object?, Object?> map => map.cast<String, Object?>(),
    _ => null,
  };
  Map<String, Object?>? boundArgs;
  if (null != rawArgs) {
    final BindResult result = bindVariables(rawArgs, values);
    boundArgs = switch (result.value) {
      final Map<Object?, Object?> map => map.cast<String, Object?>(),
      _ => <String, Object?>{},
    };
  }
  return TextValue(
    key: _bindString(
      value.key,
      BindValues(values),
      boundArgs,
      sink,
      keepUnknown: true,
    ),
    fallback: _bindString(
      value.fallback,
      BindValues(values),
      boundArgs,
      sink,
      keepUnknown: true,
    ),
    args: boundArgs ?? value.args,
    expr: value.expr,
  );
}

/* ==================== 属性表达式（$bind） ==================== */

/// `$bind` 求值的结果
class ApplyBindsResult {
  const ApplyBindsResult({
    required this.value,
    this.missing = const <String>[],
    this.refs = const <String>[],
    this.problems = const <String>[],
  });

  /// 求值后的 JSON（写法认不出 / 客户端不支持时是 `default` 或 null）
  final Object? value;

  /// 表达式引用了、但 [values] 里没有的名字（同一份内容里去重）
  final List<String> missing;

  /// 表达式引用的顶层名字（按出现顺序去重；`follow: false` 的也在这里）
  final List<String> refs;

  /// 写法或语法上的问题（给日志用，不影响其它位置）
  final List<String> problems;

  bool get hasMissing => missing.isNotEmpty;

  bool get hasProblems => problems.isNotEmpty;
}

/// 把 `{"$bind": …}` 换成表达式的值
///
/// 与 [bindVariables] 一样是纯 JSON 变换，在解析（parse）之前做一次。建议顺序：
/// 先 [applyBinds] 再 [bindVariables] —— 绑定的 `default` 里可以写 `{"var": …}`，
/// 由后一步换成真正的值。
///
/// 写法（与 C++ 侧 `parse.cpp` 的 `bindingOf` 一致）：
/// - `{"$bind": "<表达式>"}`：最简写法；
/// - `{"$bind": {"expr": "…", "default": …, "follow": false}}`：`default` 是求值
///   失败或取不到值时的字面量（旧键 `fallback` 仍能读），`follow` 表示这条绑定
///   引用到的名字要不要触发重算（只影响调用方订阅，不影响取值）。
///
/// [enabled] 为假（客户端能力段没声明支持 `$bind`）时只铺 `default`，不求值；
/// 表达式语法错时同样用 `default`，并记一条 [ApplyBindsResult.problems]。
///
/// [values] 的键是变量 id，可以带点（`demo.song.name`）：求值前会按点铺成嵌套
/// 对象，所以表达式里写 `demo.song.name` 就能直接取到（与 `{"var": …}` 的 id 一致）。
/// 作用域里的名字（`args` / `data` / 作用域变量）由调用方并进 [values]。
///
/// [broadcasts] 是文档顶层的广播表（见 [broadcastTableOfJson]）：表达式根名在表里时
/// 按表把它当广播短名，取 `values[表里的 id]`，[ApplyBindsResult.refs] 也记广播 id
/// （与 C++ 侧 `collectValueRefs` 一致）。
ApplyBindsResult applyBinds(
  Object? raw,
  Map<String, Object?> values, {
  bool enabled = true,
  Map<String, String> broadcasts = const <String, String>{},
}) {
  final _BindWalk walk = _BindWalk(values, enabled, broadcasts);
  final Object? value = walk.walk(raw);
  return ApplyBindsResult(
    value: value,
    missing: walk.missing,
    refs: walk.refs,
    problems: walk.problems,
  );
}

/// [applyValues] 的结果
class ApplyValuesResult {
  const ApplyValuesResult({
    required this.value,
    this.missing = const <String>[],
    this.refs = const <String>[],
    this.problems = const <String>[],
  });

  /// 求值后的 JSON
  final Object? value;

  /// 取不到值的名字（同一份内容里去重）
  final List<String> missing;

  /// 表达式引用的名字（给了广播表时是广播 id；`follow: false` 的也在这里）
  final List<String> refs;

  /// 写法或语法上的问题（给日志用，不影响其它位置）
  final List<String> problems;

  bool get hasMissing => missing.isNotEmpty;

  bool get hasProblems => problems.isNotEmpty;
}

/// 把一份界面 JSON 的值位置全部换掉：先 `$bind` 表达式，再 `{"var": …}` 与 `{…}` 插值
///
/// 与 C++ 侧 `applyValues` 同名同义；[broadcasts] 是文档顶层的广播表
/// （见 `broadcastTableOfJson`），给定时表达式里的短名按它换成广播 id。
ApplyValuesResult applyValues(
  Object? raw,
  Map<String, Object?> values, {
  Map<String, String> broadcasts = const <String, String>{},
  bool enabled = true,
}) {
  final ApplyBindsResult binds = applyBinds(
    raw,
    values,
    enabled: enabled,
    broadcasts: broadcasts,
  );
  final BindResult bound = bindVariables(binds.value, values);
  final List<String> missing = <String>[...binds.missing];
  for (final String name in bound.missing) {
    if (!missing.contains(name)) {
      missing.add(name);
    }
  }
  return ApplyValuesResult(
    value: bound.value,
    missing: missing,
    refs: binds.refs,
    problems: binds.problems,
  );
}

/// 求值一份界面文档（保持原文形态）
///
/// 与 C++ 侧 `applyDocumentValues` 同名同义：
/// - 没有值位置：原样返回（字段顺序与未知字段不变）；
/// - 有：按 [applyValues] 求值；原文是对象时去掉顶层的 `broadcasts` / `vars`
///   （它们是输入，不是展示内容），数组原样。
///
/// 求值后的文档交给解析（`parseDocument`）前调用。
ApplyValuesResult applyDocumentValues(
  Object? raw,
  Map<String, Object?> values, {
  Map<String, String> broadcasts = const <String, String>{},
  bool enabled = true,
}) {
  if (!hasValuePositions(raw)) {
    return ApplyValuesResult(value: raw);
  }
  final ApplyValuesResult result = applyValues(
    raw,
    values,
    broadcasts: broadcasts,
    enabled: enabled,
  );
  Object? value = result.value;
  if (raw is Map && value is Map) {
    final Map<String, Object?> stripped = <String, Object?>{};
    for (final MapEntry<Object?, Object?> entry in value.entries) {
      final String key = '${entry.key}';
      if (key == 'broadcasts' || key == 'vars') {
        continue;
      }
      stripped[key] = entry.value;
    }
    value = stripped;
  }
  return ApplyValuesResult(
    value: value,
    missing: result.missing,
    refs: result.refs,
    problems: result.problems,
  );
}

/// 一条 `$bind` 的写法
class _BindSpec {
  String expr = '';

  /// 旧写法：内联广播 id（表达式里叫 `payload`）
  String src = '';
  Object? fallback;
  bool hasFallback = false;
  bool follow = true;
}

class _BindWalk {
  _BindWalk(this._values, this._enabled, this._broadcasts);

  final Map<String, Object?> _values;
  final bool _enabled;
  final Map<String, String> _broadcasts;
  final List<String> missing = <String>[];
  final List<String> refs = <String>[];
  final List<String> problems = <String>[];

  Object? walk(Object? raw) {
    if (raw is List) {
      return <Object?>[for (final Object? item in raw) walk(item)];
    }
    if (raw is! Map) {
      return raw;
    }
    final Object? bind = raw[r'$bind'];
    if (raw.containsKey(r'$bind')) {
      return _resolve(bind);
    }
    // 值表达式节点（含 `kind`）：原样保留，由值运行时每帧求值
    final Object? kind = raw['kind'];
    if (kind is String && UiValueKinds.all.contains(kind)) {
      return raw;
    }
    // 客户端块里“不参与构建期求值”的字段
    final ClientBlockMeta? clientMeta = installedClientDefinition?.metaOf(
      kind is String ? kind : '',
    );
    final List<String> noBindFields =
        clientMeta?.noBindFields ?? const <String>[];
    final Map<String, Object?> out = <String, Object?>{};
    for (final MapEntry<Object?, Object?> entry in raw.entries) {
      final String key = '${entry.key}';
      out[key] = noBindFields.contains(key) ? entry.value : walk(entry.value);
    }
    return out;
  }

  /// 求一条绑定：[spec] 是 `$bind` 里的内容
  Object? _resolve(Object? spec) {
    final _BindSpec parsed = _BindSpec();
    if (!_specOf(spec, parsed)) {
      return null;
    }
    final Object? fallback = parsed.hasFallback ? parsed.fallback : null;
    if (!_enabled) {
      return fallback;
    }
    final UiExpr expr = UiExpr.parse(
      parsed.expr,
      onError: (String error) {
        problems.add('绑定的表达式有误：$error');
      },
    );
    if (!expr.valid) {
      return fallback;
    }
    // 变量 id 本身带点，而表达式里的 `.` 是取成员：先按点把 id 铺成嵌套对象
    final Map<String, Object?> vars = _nestedVars(_values);
    if (parsed.src.isNotEmpty) {
      // 旧写法：表达式里用 `payload` 拿这条广播的当前值
      vars['payload'] = _values[parsed.src];
    }
    // 广播短名：按文档的 broadcasts 表换成广播 id 再取值（表里的短名优先）
    for (final MapEntry<String, String> entry in _broadcasts.entries) {
      vars[entry.key] = _readId(vars, entry.value);
    }
    for (final String name in expr.rootNames) {
      final String? mapped = _broadcasts[name];
      final String recorded = mapped ?? name;
      if (!refs.contains(recorded)) {
        refs.add(recorded);
      }
      final bool present = null != mapped
          ? _values.containsKey(mapped)
          : vars.containsKey(name);
      if (!present && !missing.contains(recorded)) {
        missing.add(recorded);
      }
    }
    final UiExprValue value = expr.eval(vars);
    if (value.isNull) {
      return fallback;
    }
    return value.toJson();
  }

  /// 读一个完整 id 的当前值：先查扁平表，再按点从已经铺开的嵌套结构里找
  Object? _readId(Map<String, Object?> vars, String id) {
    if (_values.containsKey(id)) {
      return _values[id];
    }
    Object? node = vars;
    for (final String part in id.split('.')) {
      if (node is! Map || !node.containsKey(part)) {
        return null;
      }
      node = node[part];
    }
    return node;
  }

  /// 读 `$bind` 里的内容；写法认不出时记一条问题并返回 false
  bool _specOf(Object? spec, _BindSpec out) {
    if (spec is String) {
      out.expr = spec;
      return true;
    }
    if (spec is! Map) {
      problems.add(r'$bind 只能是表达式字符串或对象，已忽略');
      return false;
    }
    final Object? expr = spec['expr'];
    if (expr is String) {
      out.expr = expr;
    }
    final Object? src = spec['src'];
    if (src is String) {
      out.src = src;
    }
    if (spec.containsKey('default')) {
      out.fallback = spec['default'];
      out.hasFallback = true;
    } else if (spec.containsKey('fallback')) {
      // 旧键：只作为读别名
      out.fallback = spec['fallback'];
      out.hasFallback = true;
    }
    final Object? follow = spec['follow'];
    if (follow is bool) {
      out.follow = follow;
    } else if (null != follow) {
      problems.add(r'$bind 的 follow 只能是布尔值，按 true 处理');
    }
    if (out.expr.isEmpty && out.src.isEmpty) {
      problems.add(r'$bind 对象里没有 expr，已忽略');
      return false;
    }
    return true;
  }
}
/// 把扁平的“完整 id → 值”表补成嵌套结构，供表达式按 `demo.song.name` 这样读
///
/// 表达式里的 `.` 是取成员，而变量 id 本身带点（`demo.song.name`）。所以先按点把 id
/// 铺成嵌套对象：`demo.song.name` → `{"demo": {"song": {"name": …}}}`。
/// 同一个前缀既有对象又有更长的 id 时合并成员；前缀已经是标量时保留标量、跳过更长的 id。
Map<String, Object?> _nestedVars(Map<String, Object?> values) {
  final Map<String, Object?> out = <String, Object?>{};
  for (final MapEntry<String, Object?> entry in values.entries) {
    final List<String> parts = entry.key.split('.');
    if (parts.length <= 1) {
      out[entry.key] = _mergeMember(out[entry.key], entry.value);
      continue;
    }
    Map<String, Object?> node = out;
    bool blocked = false;
    for (int i = 0; i < parts.length - 1; ++i) {
      final Object? existing = node[parts[i]];
      if (null == existing) {
        final Map<String, Object?> created = <String, Object?>{};
        node[parts[i]] = created;
        node = created;
        continue;
      }
      if (existing is Map) {
        // 复制一份再往里塞：不改调用方传进来的对象
        final Map<String, Object?> copy = <String, Object?>{};
        for (final MapEntry<Object?, Object?> item in existing.entries) {
          copy['${item.key}'] = item.value;
        }
        node[parts[i]] = copy;
        node = copy;
        continue;
      }
      blocked = true;
      break;
    }
    if (blocked) {
      continue;
    }
    node[parts.last] = _mergeMember(node[parts.last], entry.value);
  }
  return out;
}

/// 同一个键上先有对象、后又来对象时合并成员
Object? _mergeMember(Object? existing, Object? value) {
  if (existing is Map && value is Map) {
    final Map<String, Object?> merged = <String, Object?>{};
    for (final MapEntry<Object?, Object?> item in existing.entries) {
      merged['${item.key}'] = item.value;
    }
    for (final MapEntry<Object?, Object?> item in value.entries) {
      merged['${item.key}'] = item.value;
    }
    return merged;
  }
  return value;
}