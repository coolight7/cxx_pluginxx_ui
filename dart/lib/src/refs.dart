// 自动收集一份界面引用到的值（与 C++ 侧 `value.cpp` 的 `collectValueRefs` 同一套规则）。
//
// 生成结果写进缓存后由内容运行时扫一遍，用来决定两件事：
// - 要订阅哪些值（[ValueRefs.all]）：取值表里要有它们，值变了能拿到新值；
// - 哪些值变化会触发重画（[ValueRefs.live]）：`$bind`（`follow: true`）、`{"var": …}`、
//   文本里的 `{值 id}` 插值；每帧节点的 `name` / `source` 只取值，不算触发。
//
// 这样插件不用再把"只用于重画的值"写进注册的 `watched`。
library;

import 'bind.dart' show isVariableName;
import 'expr.dart' show UiExpr;
import 'value_runtime.dart' show UiValueKinds;

/// 一份界面引用到的值
class ValueRefs {
  const ValueRefs({this.all = const <String>[], this.live = const <String>[]});

  /// 求值要读的全部 id（字典序去重）
  final List<String> all;

  /// 变化时要触发重算与重画的 id（字典序去重）
  final List<String> live;

  bool get isEmpty => all.isEmpty && live.isEmpty;

  @override
  String toString() => 'ValueRefs(all: $all, live: $live)';
}

/// 一份界面文档顶层的广播表（`broadcasts`，兼容旧键 `vars`）
///
/// 只收 `名字 → 广播 id` 的字符串对；其余写法忽略。
Map<String, String> broadcastTableOfJson(Object? raw) {
  final Map<String, String> table = <String, String>{};
  if (raw is! Map) {
    return table;
  }
  final Object? source = raw.containsKey('broadcasts')
      ? raw['broadcasts']
      : raw['vars'];
  if (source is! Map) {
    return table;
  }
  for (final MapEntry<Object?, Object?> entry in source.entries) {
    // `local` 是表达式里的固定名字，不是广播短名
    if ('${entry.key}' == 'local') {
      continue;
    }
    final Object? value = entry.value;
    if (value is! String || value.isEmpty) {
      continue;
    }
    table['${entry.key}'] = value;
  }
  return table;
}

/// 自动收集一份界面引用到的值（不解析成模型，直接走 JSON）
///
/// [table] 是文档的 `broadcasts` 表（见 [broadcastTableOfJson]）：表达式里的短名
/// 按它换成广播 id。不给时只认识写全的值 id。
ValueRefs collectValueRefs(
  Object? raw, [
  Map<String, String> table = const <String, String>{},
]) {
  final _RefWalker walker = _RefWalker(table);
  walker.walk(raw);
  return walker.finish();
}

/// 名字 → 广播 id：短名先查表，再按全 id 判断（作用域值不参与订阅）
String? _idOfName(String name, Map<String, String> table) {
  if (name.startsWith('scope:')) {
    return null;
  }
  final String? mapped = table[name];
  if (null != mapped) {
    return mapped;
  }
  if (isVariableName(name)) {
    return name;
  }
  return null;
}

/// “只含 var / default / unit 的对象”：值位置的变量写法
String? _pureVariableOf(Map<Object?, Object?> node) {
  String? name;
  for (final MapEntry<Object?, Object?> entry in node.entries) {
    final String key = '${entry.key}';
    if (key == 'var') {
      if (entry.value is! String) {
        return null;
      }
      name = entry.value as String;
      continue;
    }
    if (key != 'default' && key != 'unit') {
      return null;
    }
  }
  return name;
}

class _RefWalker {
  _RefWalker(this._table);

  final Map<String, String> _table;
  final List<String> _all = <String>[];
  final List<String> _live = <String>[];

  void walk(Object? node) {
    if (node is String) {
      _walkText(node);
      return;
    }
    if (node is List) {
      for (final Object? child in node) {
        walk(child);
      }
      return;
    }
    if (node is! Map) {
      return;
    }
    final Map<Object?, Object?> map = node.cast<Object?, Object?>();
    // 每帧节点：内部的 `name` / `source` 只算"要读"，不算"要重算"
    final Object? kind = map['kind'];
    if (kind is String && UiValueKinds.all.contains(kind)) {
      _walkNode(map);
      return;
    }
    if (map.containsKey(r'$bind')) {
      _walkBind(map[r'$bind']);
      return;
    }
    final String? variable = _pureVariableOf(map);
    if (null != variable) {
      final String? id = _idOfName(variable, _table);
      if (null != id) {
        _all.add(id);
        _live.add(id);
      }
      return;
    }
    for (final Object? value in map.values) {
      walk(value);
    }
  }

  void _walkNode(Object? node) {
    if (node is List) {
      for (final Object? child in node) {
        _walkNode(child);
      }
      return;
    }
    if (node is! Map) {
      return;
    }
    for (final MapEntry<Object?, Object?> entry in node.entries) {
      final String key = '${entry.key}';
      final Object? value = entry.value;
      if ((key == 'name' || key == 'source') && value is String) {
        final String? id = _idOfName(value, _table);
        if (null != id) {
          _all.add(id);
        }
        continue;
      }
      _walkNode(value);
    }
  }

  void _walkBind(Object? spec) {
    String text = '';
    bool follow = true;
    String src = '';
    if (spec is String) {
      text = spec;
    } else if (spec is Map) {
      final Object? expr = spec['expr'];
      if (expr is String) {
        text = expr;
      }
      final Object? followRaw = spec['follow'];
      if (followRaw is bool) {
        follow = followRaw;
      }
      final Object? srcRaw = spec['src'];
      if (srcRaw is String) {
        src = srcRaw;
      }
    }
    if (src.isNotEmpty) {
      _all.add(src);
      if (follow) {
        _live.add(src);
      }
    }
    if (text.isEmpty) {
      return;
    }
    final UiExpr expr = UiExpr.parse(text);
    if (!expr.valid) {
      return;
    }
    for (final String name in expr.rootNames) {
      if (name == 'local' || name == 'payload') {
        continue;
      }
      final String? id = _idOfName(name, _table);
      if (null != id) {
        _all.add(id);
        if (follow) {
          _live.add(id);
        }
      }
    }
  }

  void _walkText(String text) {
    if (!text.contains('{')) {
      return;
    }
    int index = 0;
    while (index < text.length) {
      if (text[index] == '\\') {
        index += 2;
        continue;
      }
      if (text[index] != '{') {
        index += 1;
        continue;
      }
      final int close = text.indexOf('}', index + 1);
      if (close < 0) {
        return;
      }
      final String name = text.substring(index + 1, close);
      if (name.isNotEmpty) {
        final String? id = _idOfName(name, _table);
        if (null != id) {
          _all.add(id);
          _live.add(id);
        }
      }
      index = close + 1;
    }
  }

  ValueRefs finish() {
    return ValueRefs(all: _sortedUnique(_all), live: _sortedUnique(_live));
  }

  static List<String> _sortedUnique(List<String> values) {
    final List<String> sorted = List<String>.of(values)..sort();
    final List<String> out = <String>[];
    for (final String value in sorted) {
      if (out.isEmpty || out.last != value) {
        out.add(value);
      }
    }
    return List<String>.unmodifiable(out);
  }
}
