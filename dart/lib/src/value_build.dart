// 值位置的四个快捷构造（与 C++ 的 `pluginxx::ui::build` 同名）
//
// 手写 `{"var": …}` / `{"$bind": …}` 容易写错键名，而且四种写法在文档里只差一层形状；
// 这四个函数生成的就是解析器认识的那几种。名字带 `value` 前缀，与 kit 里同名的
// 组件构建器（`varValue` / `textVar`）区分开。
library;

/// `{"var": id}`；[fallback] 不是 null 时带 `default`（取不到值就用它）
Map<String, Object?> valueVar(String id, {Object? fallback}) {
  final Map<String, Object?> out = <String, Object?>{'var': id};
  if (fallback != null) {
    out['default'] = fallback;
  }
  return out;
}

/// 字符串插值（`"第 {song.index} 首"`）：只有一个字符串，与写字面量一样
String valueText(String text) => text;

/// `{"$bind": …}`；[fallback] 不是 null 或 [follow] 为 false 时用对象形态
Map<String, Object?> valueBind(
  String expr, {
  Object? fallback,
  bool follow = true,
}) {
  if (fallback == null && follow) {
    return <String, Object?>{r'$bind': expr};
  }
  final Map<String, Object?> spec = <String, Object?>{'expr': expr};
  if (fallback != null) {
    spec['default'] = fallback;
  }
  if (!follow) {
    spec['follow'] = false;
  }
  return <String, Object?>{r'$bind': spec};
}

/// `{"kind": …}` 每帧值节点：`params` 的成员平铺在同一对象里
Map<String, Object?> valueNode(
  String kind, [
  Map<String, Object?> params = const <String, Object?>{},
]) {
  return <String, Object?>{...params, 'kind': kind};
}
