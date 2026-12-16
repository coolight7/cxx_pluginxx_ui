// 内容来源：渲染层读内容、激活槽位的唯一入口
//
// 渲染层（插入 / 替换 / 嵌套槽位、页面、浮层、样式候选）只认这里的接口与模型，
// 不认识内容运行时怎么实现：主程序的内容运行时（C++ `ContentRuntime`）推来求值后的条目，
// 渲染层只解析与适配（实现由用到它的主程序提供）。
//
// 渲染路径只读缓存，永不同步等插件：`documentOf` 把一条内容变成可渲染文档（规范化 → 解析 →
// 适配），绑定求值、订阅与串行请求都在内容来源里面做。

import 'model.dart' show UiDocument;

// ==================== 模型 ====================

/// 一条内容候选（插件注册的那一半：还没生成也能列出来）
///
/// 可选样式槽位的候选列表、设置页、自省都读它：展示名与路由在注册时就给，
/// 不能等到内容生成。
class PluginUiContentCandidate {
  const PluginUiContentCandidate({
    required this.itemId,
    required this.plugin,
    required this.slot,
    required this.id,
    this.title = '',
    this.subtitle = '',
    this.routes = const <String>[],
    this.order = 0,
    this.seq = 0,
    this.rev = 0,
    this.error = '',
    this.minIntervalMs = 0,
    this.inputs = const <String>[],
  });

  /// 内容全名 `plugin.<插件 id>.<短 id>`
  final String itemId;

  /// 属主插件 id
  final String plugin;

  /// 槽位 id
  final String slot;

  /// 插件自己起的短 id
  final String id;

  /// 展示名（空 = 用短 id）
  final String title;

  /// 一句话说明
  final String subtitle;

  /// 适用的页面路由（空 = 所有普通页面；只有 `pageBackground` 用）
  final List<String> routes;

  /// 排序权重（小者靠前）
  final int order;

  /// 注册顺序（同 `order` 时按它排）
  final int seq;

  /// 结果版本（还没生成过 = 0）
  final int rev;

  /// 最近一次生成失败的原因（空 = 没有失败）
  final String error;

  /// 插件要求的最短刷新间隔（毫秒；0 = 不按时间节流）
  final int minIntervalMs;

  /// 生成时要读的值 id
  final List<String> inputs;

  @override
  String toString() => 'PluginUiContentCandidate($itemId, order=$order)';
}

/// 一条内容（主程序给的条目：注册信息 + 最近一次求值结果）
///
/// 字段只增不改：读者忽略不认识的键；`json` 永远是求值后的界面描述（不要求渲染层再取值）。
class PluginUiContentItem {
  const PluginUiContentItem({
    required this.itemId,
    required this.plugin,
    required this.slot,
    required this.id,
    this.title = '',
    this.subtitle = '',
    this.order = 0,
    this.seq = 0,
    this.rev = 0,
    this.documentVersion = 0,
    this.json,
    this.data,
    this.error = '',
    this.hasContent = false,
    this.hasAnimation = false,
  });

  /// 内容全名 `plugin.<插件 id>.<短 id>`
  final String itemId;

  /// 属主插件 id
  final String plugin;

  /// 槽位 id
  final String slot;

  /// 插件自己起的短 id
  final String id;

  /// 展示名（空 = 用短 id）
  final String title;

  /// 一句话说明
  final String subtitle;

  /// 排序权重（小者靠前）
  final int order;

  /// 注册顺序
  final int seq;

  /// 结果版本：每次成功结果 +1（失败不增）
  final int rev;

  /// 文档版本：每换一份求值后的文档 +1，版本不复用
  final int documentVersion;

  /// 求值后的界面描述（解析后的 JSON；没有内容时 null）
  final Object? json;

  /// 同一次结果的附带数据
  final Object? data;

  /// 最近一次生成失败的原因（空 = 没有失败）；失败时 [json] 还是上一次成功那份
  final String error;

  /// 有没有可用内容（有求值后的界面描述）
  final bool hasContent;

  /// 有没有随时间变化的内容（渲染器据此决定要不要按帧重画）
  final bool hasAnimation;

  bool get hasError => error.isNotEmpty;

  @override
  String toString() =>
      'PluginUiContentItem($itemId, rev=$rev, documentVersion=$documentVersion)';
}

/// 一次槽位激活的句柄
///
/// 挂载点在 `initState` 里 `activate` 得到它，`dispose` 时结束这次激活（重复调用安全）。
abstract class PluginUiSlotHandle {
  /// 槽位 id
  String get slot;

  /// 这个作用域能不能用（嵌套深度超限 / 循环 / 不能嵌时为 false：调用方画 fallback）
  bool get valid;

  /// 嵌套深度（应用预留的槽位是 1）
  int get depth;

  /// 是不是嵌套在别的槽位里
  bool get isNested;

  /// 结束这次激活（重复调用安全）
  void dispose();

  /// 改这个句柄的作用域两段（没给的保留原值）
  ///
  /// 渲染立刻按新值走；要读作用域值生成的内容由来源按需再请插件生成一次。
  void updateScope({
    Map<String, Object?>? args,
    Map<String, Object?>? values,
  });
}

// ==================== 内容来源接口 ====================

/// 内容来源：渲染层只通过它读内容、激活槽位、设置选中与路由
abstract class PluginUiContentSource {
  /// 某个槽位上的全部注册候选（按 `order` 与注册顺序排好；不生成内容）
  List<PluginUiContentCandidate> candidatesOf(String slot);

  /// 某个槽位当前生效的内容（按槽位形态取舍后的；没生成结果也会占位）
  ///
  /// 顺序按 `order` 与注册顺序：`replace` 只给一份、`selectable` 只给选中的、
  /// `pageBackground` 只给路由命中的、其余给全部。
  List<PluginUiContentItem> contentsOf(String slot);

  /// 某条内容的条目（[itemId] 必须是全名）
  ///
  /// 直接查注册与缓存，**不看槽位形态的过滤**（可选样式的候选列表要读没选中的那份）；
  /// 注册了但还没生成时给 `hasContent == false` 的条目；没注册返回 null。
  PluginUiContentItem? itemOf(String slot, String itemId);

  /// 激活一个槽位（挂载点 `initState` 时调用）
  ///
  /// - [parent] 非空表示这是 `UISlot` 渲染出来的嵌套槽位：作用域按链继承，同时做深度与
  ///   循环检查（不合法时返回 `valid == false` 的句柄，调用方画 fallback）；
  /// - [ids] 只关心这几个内容（全名；空 = 这个槽位全部）；
  /// - [args] / [values] 是这个位置的作用域两段（`scope:` 变量从这里读）。
  ///
  /// 每次激活都会订阅并按当前值请求一次；同一个槽位可以先后有多个挂载点。
  PluginUiSlotHandle activate(
    String slot, {
    PluginUiSlotHandle? parent,
    Map<String, Object?> args = const <String, Object?>{},
    Map<String, Object?> values = const <String, Object?>{},
    List<String> ids = const <String>[],
  });

  /// 取消激活（句柄 `dispose` 时调用；重复调用安全）
  void deactivate(PluginUiSlotHandle handle);

  /// 改一个激活句柄的作用域两段（没给的字段保留原值）
  void updateScope(
    PluginUiSlotHandle handle, {
    Map<String, Object?>? args,
    Map<String, Object?>? values,
  });

  /// 显式刷新一个槽位上的内容（插件调 `slot.update`）：总会发请求
  ///
  /// [ids] 空 = 这个槽位上全部生效内容。
  void requestUpdate(String slot, {List<String> ids = const <String>[]});

  /// 设置可选样式槽位当前选中的内容（全名；空串 / null = 都不选）
  void setSelected(String slot, String? itemId);

  /// 设置页面背景槽位当前所在的路由
  void setRoute(String slot, String route);

  /// 这个槽位是不是正在激活
  bool isActive(String slot);

  /// 监听一个槽位的变化（内容 / 注册 / 选中项变化时回调）
  void addSlotListener(String slot, void Function() listener);

  /// 取消监听
  void removeSlotListener(String slot, void Function() listener);

  /// 把一条内容变成可渲染文档（规范化 → 解析 → 适配）
  ///
  /// 文档按这个挂载点句柄的作用域求值：同一插槽的两个挂载点作用域不同时，同一条内容
  /// 各得自己的一份文档（文档与文档版本都是这个句柄自己的）；[item] 只是插槽级的元数据，
  /// 读不到这个句柄自己的那份时退回它的 `json`。
  ///
  /// 没有内容 / 解析失败 / 形状认不出来时返回 null（调用方画 fallback 或跳过这一份）。
  UiDocument? documentOf(PluginUiContentItem item, PluginUiSlotHandle handle);
}
