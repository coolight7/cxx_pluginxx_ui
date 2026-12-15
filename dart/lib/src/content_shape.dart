// 插件内容载荷的形状归一与判定（Dart 绑定）
//
// 生成函数交回的界面内容有几种常见写法，`parseDocument` 只认 `{title, subtitle, blocks}`
// 与裸块数组，所以解析前先用 [normalizeContentPayload] 把形状统一，用 [isContentDocument]
// 判断形状认不认得出来。
//
// 认得的形状：
// - 生成函数的返回形态 `{json: …, data: …}`（`json` 是下面几种之一，`data` 是插件自己的
//   附加数据）；
// - 单块对象 `{kind: …, …}`（背景、插入块、插件页面最常见的写法）；
// - 块数组 `[ … ]`；
// - 完整文档 `{title?, subtitle?, blocks: [...]}`（`items` 也认）。
//
// **空块树是合法内容**（`{blocks: []}`）：插件用它表示“接管了这个位置，但什么都不画”。
// 所以“解析得出来”和“有没有块”是两件事：前者看 [isContentDocument]，后者看
// `UiDocument.blocks`。

/// 拆掉生成函数的 `{json: …, data: …}` 包装（没有包装时原样返回）
Object? unwrapContentPayload(Object? payload) {
  final Object? value = payload;
  if (value is Map && value["kind"] is! String) {
    final Object? blocks = value["blocks"] ?? value["items"];
    if (blocks is! List) {
      final Object? inner = value["json"];
      if (inner is Map || inner is List) {
        return inner;
      }
    }
  }
  return value;
}

/// 把插件给的内容统一成描述层认识的形状
///
/// `{json: …}` 包装会先拆掉（`data` 由调用方单独保存，解析用不到）。
/// 无法识别的形状原样返回：交给 `parseDocument` 得到空文档，由调用方决定回退。
Object? normalizeContentPayload(Object? payload) {
  final Object? value = unwrapContentPayload(payload);
  if (value is Map) {
    final Object? blocks = value["blocks"] ?? value["items"];
    if (blocks is List) {
      return value;
    }
    if (value["kind"] is String) {
      return <String, Object?>{
        "blocks": <Object?>[value],
      };
    }
  }
  return value;
}

/// 这个载荷是不是一份界面描述（含“认得出来但一个块都没有”的情况）
///
/// 返回假表示形状不认识：调用方应当当成本次生成失败（保留上一份内容 / 回退内置界面），
/// 而不是画一块空白。
bool isContentDocument(Object? payload) {
  final Object? value = payload;
  if (value is List) {
    return true;
  }
  if (value is! Map) {
    return false;
  }
  final Object? blocks = value["blocks"] ?? value["items"];
  if (blocks is List) {
    return true;
  }
  if (value["kind"] is String) {
    return true;
  }
  final Object? inner = value["json"];
  return null != inner &&
      false == identical(inner, value) &&
      isContentDocument(inner);
}
