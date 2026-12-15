// 内容运行时：槽位的激活、依赖订阅、串行刷新、缓存与渲染前的绑定
//
// 一条内容 = 插件为某个槽位生成的一份界面 JSON（`{json, data}`）。渲染路径**只读缓存**，
// 永不同步调用、也不同步等待插件：
//
// ```
// 插件注册内容(槽位, 内容 id, inputs, order)
//   → 客户端把注册表交给 ContentHub（applyChange）
// 槽位被挂载 → activate()：订阅 inputs → 请求一次内容（带 context）
//   → 客户端把它变成插件框架的调用，结果经 changes 回来 → 写缓存
// 挂载点：读缓存 → 绑定变量 → 解析 → 适配 → 渲染（不碰插件）
//     变量变化：立刻重新绑定（refresh），同时按"串行 + 只保留最新"请求插件重生成
// ```
//
// 库不渲染、不认识 Flutter：渲染器与被渲染的模型之间的分界是 [ContentPipeline]。
import 'dart:async';
import 'dart:convert';
import 'dart:math' as math;

import 'adapt.dart';
import 'bind.dart';
import 'capabilities.dart';
import 'content_shape.dart';
import 'model.dart';
import 'parse.dart';
import 'refs.dart';
import 'slot.dart';

// ==================== 内容模型 ====================

/// 一条内容的注册（插件声明的那一半：槽位、id、要读的值、排序）
class ContentRegistration {
  const ContentRegistration({
    required this.slot,
    required this.itemId,
    required this.plugin,
    required this.id,
    this.title = '',
    this.subtitle = '',
    this.routes = const <String>[],
    this.inputs = const <String>[],
    this.watched = const <String>[],
    this.order = 0,
    this.minIntervalMs = 0,
    this.seq = 0,
  });

  /// 槽位 id
  final String slot;

  /// 内容全名 `plugin.<插件id>.<内容 id>`
  final String itemId;

  /// 属主插件 id
  final String plugin;

  /// 插件自己起的短 id（同一个插件在同一个槽位上可以有多份）
  final String id;

  /// 展示名（可选样式槽位的候选列表用；空 = 用内容 id）
  ///
  /// 声明时就给，不能等生成：用户要在**选中之前**就看到名字。
  final String title;

  /// 一句话说明（可选样式槽位的副标题）
  final String subtitle;

  /// 旧名，等同 [subtitle]
  String get depict => subtitle;

  /// 适用的页面路由（只有 `pageBackground` 槽位用；空 = 所有普通页面）
  ///
  /// 要在注册时给：客户端要先按路由挑出「这一页用哪一份」，那时内容还没生成。
  final List<String> routes;

  /// 生成时要读的值 id（只有这些被订阅、也只有这些进 `context`）
  final List<String> inputs;

  /// 主程序显式声明的“只重画”订阅 id（不进请求的 `context`）
  ///
  /// 结果 JSON 里引用到的值（`{"var": …}`、`$bind`、文本插值）运行时自己会收集，
  /// 一般不用填这里。
  final List<String> watched;

  /// 旧名，等同 [inputs]
  List<String> get deps => inputs;

  ContentRegistration copyWith({List<String>? watched}) {
    return ContentRegistration(
      slot: slot,
      itemId: itemId,
      plugin: plugin,
      id: id,
      title: title,
      subtitle: subtitle,
      routes: routes,
      inputs: inputs,
      watched: watched ?? this.watched,
      order: order,
      minIntervalMs: minIntervalMs,
      seq: seq,
    );
  }

  /// 排序权重（小者靠前）
  final int order;

  /// 插件要求的最短刷新间隔（毫秒；0 = 不按时间节流）
  final int minIntervalMs;

  /// 注册顺序（同 `order` 时按它排）
  final int seq;

  /// 两份注册是不是同一条且内容完全一样（批量替换注册表时做差分用）
  ///
  /// 字段逐项比较；顺序敏感的列表（`routes` / `inputs` / `watched`）按位置比。
  bool sameAs(ContentRegistration other) =>
      slot == other.slot &&
      itemId == other.itemId &&
      plugin == other.plugin &&
      id == other.id &&
      title == other.title &&
      subtitle == other.subtitle &&
      order == other.order &&
      minIntervalMs == other.minIntervalMs &&
      seq == other.seq &&
      _sameStringList(routes, other.routes) &&
      _sameStringList(inputs, other.inputs) &&
      _sameStringList(watched, other.watched);

  @override
  String toString() =>
      'ContentRegistration($slot, $itemId, order=$order${title.isEmpty ? '' : ', $title'})';
}

/// 两个字符串列表是不是逐项相同
bool _sameStringList(List<String> a, List<String> b) {
  if (identical(a, b)) {
    return true;
  }
  if (a.length != b.length) {
    return false;
  }
  for (int i = 0; i < a.length; i++) {
    if (a[i] != b[i]) {
      return false;
    }
  }
  return true;
}

/// 缓存里的一条内容
class ContentEntry {
  const ContentEntry({
    required this.slot,
    required this.itemId,
    required this.plugin,
    required this.id,
    required this.order,
    required this.rev,
    this.json,
    this.data,
    this.updatedAt,
    this.lastError,
    this.bytes = 0,
    this.seq = 0,
  });

  final String slot;
  final String itemId;
  final String plugin;
  final String id;
  final int order;

  /// 框架给的单调版本（只接受更大的值，过期结果直接丢掉）
  final int rev;

  /// 生成函数给的原始 JSON（绑定前）
  final Object? json;

  /// 生成函数给的附加数据（第一版只保存，留给以后做局部更新）
  final Object? data;

  final DateTime? updatedAt;

  /// 最近一次失败原因（成功后清空）
  final String? lastError;

  /// 原始 JSON 的字节数（自省用）
  final int bytes;

  /// 注册顺序
  final int seq;

  bool get hasContent => null != json;

  ContentEntry copyWith({
    int? rev,
    Object? json,
    Object? data,
    DateTime? updatedAt,
    String? lastError,
    bool clearError = false,
    int? bytes,
    int? order,
    int? seq,
  }) => ContentEntry(
    slot: slot,
    itemId: itemId,
    plugin: plugin,
    id: id,
    order: order ?? this.order,
    rev: rev ?? this.rev,
    json: null == json ? this.json : json,
    data: null == data ? this.data : data,
    updatedAt: updatedAt ?? this.updatedAt,
    lastError: clearError ? null : (lastError ?? this.lastError),
    bytes: bytes ?? this.bytes,
    seq: seq ?? this.seq,
  );

  @override
  String toString() =>
      'ContentEntry($slot, $id, rev=$rev${null == lastError ? '' : ', $lastError'})';
}

// ==================== 传输与变量（客户端实现） ====================

/// 一次内容请求
class ContentRequest {
  const ContentRequest({
    required this.slot,
    required this.itemId,
    required this.plugin,
    required this.id,
    required this.context,
  });

  final String slot;
  final String itemId;
  final String plugin;
  final String id;

  /// 声明的依赖变量 → 当前值
  final Map<String, Object?> context;

  @override
  String toString() => 'ContentRequest($itemId)';
}

/// 内容变化（客户端把插件框架的事件翻译成这些）
sealed class ContentChange {
  const ContentChange();
}

/// 插件注册（或重新注册）了一条内容
class ContentRegistered extends ContentChange {
  const ContentRegistered(this.registration);

  final ContentRegistration registration;
}

/// 插件注销了一条内容
class ContentUnregistered extends ContentChange {
  const ContentUnregistered({required this.slot, required this.itemId});

  final String slot;
  final String itemId;
}

/// 一次生成的结果（成功或失败）
class ContentResultChange extends ContentChange {
  const ContentResultChange({
    required this.slot,
    required this.itemId,
    required this.rev,
    this.json,
    this.data,
    this.error,
  });

  final String slot;
  final String itemId;
  final int rev;
  final Object? json;
  final Object? data;
  final String? error;
}

/// 插件声明了一个槽位
class SlotDeclared extends ContentChange {
  const SlotDeclared(this.spec);

  final SlotSpec spec;
}

/// 插件撤销了一个槽位（引用它的 `UISlot` 画 fallback）
class SlotRevoked extends ContentChange {
  const SlotRevoked(this.slot);

  final String slot;
}

/// 某个插件的内容与槽位全部失效（停用 / 卸载 / 关闭总开关）
class PluginDetached extends ContentChange {
  const PluginDetached(this.plugin);

  final String plugin;
}

/// 全部失效
class AllDetached extends ContentChange {
  const AllDetached();
}

/// 内容传输：客户端接插件框架
abstract interface class ContentTransport {
  /// 内容结果 / 注册变化 / 槽位变化
  Stream<ContentChange> get changes;

  /// 让插件生成一份内容（结果经 [changes] 回来）
  ///
  /// 返回的 Future 只表示"这次请求结束了"（成功、失败都算），`ContentHub` 用它来判定
  /// 串行刷新（同一份内容最多一个在途请求）。
  Future<void> requestContent(ContentRequest request);
}

/// 变量读取：客户端提供取值与变化通知
///
/// 作用域变量（`scope:*`）由 [SlotScope] 自己给（读 [SlotScope.read]，它会沿作用域链找），
/// 客户端只要把全局变量（`<客户端>.*`）与插件广播（`plugin.*`）接上即可。
abstract interface class VariableReader {
  Object? read(String id, SlotScope? scope);

  /// 订阅一个变量的变化（同一变量多次订阅要能正确计数）
  void watch(String id, void Function() onChange);

  void unwatch(String id, void Function() onChange);
}

/// 原始 JSON → 可渲染文档（客户端可替换：加自己的包装解析、统计等）
abstract interface class ContentPipeline {
  UiDocument? render({
    required Object? json,
    required Map<String, Object?> values,
    required SlotScope scope,
    required List<String> missing,
  });
}

/// 默认的渲染管线：换值位置（`$bind` 表达式 + 变量绑定）→ 解析 → 适配
///
/// 名字解析用文档顶层的 `broadcasts` 表（旧键 `vars` 也读）：`{"$bind": "短名"}` 里的
/// 短名按它换成广播 id 再从 `values` 取值（与 C++ 的 `DefaultContentPipeline` 同一套规则）。
///
/// 客户端可以在解析前加一步形状归一（[normalize]），并要求形状认不出来时算失败
/// （[requireDocument]）：这两种都是客户端自己的约定，默认不做。
class DefaultContentPipeline implements ContentPipeline {
  const DefaultContentPipeline({
    this.capabilities,
    this.parseProblems,
    this.normalize,
    this.requireDocument = false,
  });

  /// 客户端能力（不传就不做适配，返回解析后的模型）
  final PluginCapabilities? capabilities;

  /// 解析提示的出口（客户端可以接到日志）
  final void Function(List<String> warnings)? parseProblems;

  /// 解析前把内容统一成客户端认得的形状（例如 [normalizeContentPayload]）
  final Object? Function(Object? json)? normalize;

  /// 为真时形状认不出来（[isContentDocument] 为假）算本次生成失败，返回 null
  final bool requireDocument;

  @override
  UiDocument? render({
    required Object? json,
    required Map<String, Object?> values,
    required SlotScope scope,
    required List<String> missing,
  }) {
    if (null == json) {
      return null;
    }
    // 求值与去表（`broadcasts` / `vars` 用完就不留在文档里）走库里的文档求值：
    // 没有值位置时原文原样交出（字段顺序与未知字段不变）
    final ApplyValuesResult result = applyDocumentValues(
      json,
      values,
      broadcasts: broadcastTableOfJson(json),
    );
    missing.addAll(result.missing);
    if (result.hasProblems) {
      parseProblems?.call(<String>[...result.problems]);
    }
    Object? value = result.value;
    final Object? Function(Object?)? shape = normalize;
    if (null != shape) {
      value = shape(value);
    }
    if (requireDocument && false == isContentDocument(value)) {
      return null;
    }
    final ParseReport report = ParseReport();
    final UiDocument doc = parseDocument(value, report: report);
    if (report.warnings.isNotEmpty) {
      parseProblems?.call(<String>[...report.warnings]);
    }
    final PluginCapabilities? caps = capabilities;
    if (null == caps) {
      return doc;
    }
    return adaptDocument(doc, caps);
  }
}

// ==================== 作用域 ====================

/// 槽位作用域：一次激活的句柄
///
/// - [args]：外层内容通过 `UISlot.args` 传进来的上下文（`scope:<客户端>.slot.args`）；
/// - [values]：客户端在这个槽位上填的作用域变量（例如歌单页的歌单信息）；
/// - [parent]：嵌套时的外层作用域（作用域变量按链继承）；
/// - [depth]：嵌套深度（应用预留的槽位是 1）；
/// - [ancestors]：祖先槽位链（防止循环）；
/// - [onlyIds]：只关心这几个内容 id（**全名**；空 = 槽位上的全部）——页面 / 浮层这类"一个槽位上挂很多份、
///   每次只用一份"的位置靠它避免把不相干的内容也拉一遍。
class SlotScope {
  SlotScope._({
    required this.slot,
    required this.args,
    required this.values,
    required this.parent,
    required this.depth,
    required this.ancestors,
    this.onlyIds = const <String>{},
    ContentHub? hub,
    bool valid = true,
  }) : _hub = hub,
       _valid = valid;

  final String slot;
  final Map<String, Object?> args;
  final Map<String, Object?> values;
  final SlotScope? parent;
  final int depth;
  final Set<String> ancestors;

  /// 只关心这几个内容 id（**全名** `plugin.<插件 id>.<短 id>`）
  final Set<String> onlyIds;

  final ContentHub? _hub;
  final bool _valid;

  /// 这个作用域能不能用（深度超限 / 循环时是 false：调用方画 fallback）
  bool get valid => _valid;

  bool get isNested => null != parent;

  /// 读一个作用域变量（沿作用域链往上找）
  Object? read(String id) {
    if (id == scopeSlotArgs) {
      return args;
    }
    for (SlotScope? scope = this; null != scope; scope = scope.parent) {
      if (scope.values.containsKey(id)) {
        return scope.values[id];
      }
    }
    return null;
  }

  /// `scope:<客户端命名空间>.slot.args`：外层内容传给这个嵌套槽位的上下文
  ///
  /// 命名空间由 `installClientDefinition` 给出（例如客户端是 `demo` 就是 `scope:demo.slot.args`，
  /// 这个字符串是插件可见的约定，不随本次拆分变化）。
  static String get scopeSlotArgs =>
      'scope:${uiHostNamespace.isEmpty ? 'host' : uiHostNamespace}.slot.args';

  bool _disposed = false;

  /// 结束这次激活（挂载点 dispose 时调用；重复调用安全）
  void dispose() {
    if (_disposed) {
      return;
    }
    _disposed = true;
    _hub?._deactivate(this);
  }

  @override
  String toString() => 'SlotScope($slot, depth=$depth${_valid ? '' : ', invalid'})';
}

// ==================== 运行时 ====================

/// 内容运行时：缓存、激活、依赖订阅、串行刷新、排序与记忆化
///
/// 线程模型：全部在 Dart 侧单线程里跑；同一个槽位的两个挂载点共享同一份缓存。
class ContentHub {
  ContentHub({
    required this.slots,
    required this.variables,
    required this.transport,
    ContentPipeline? pipeline,
    this.maxNesting = 4,
    this.autoPump = true,
    int Function()? now,
    void Function(String message)? log,
  }) : pipeline = pipeline ?? const DefaultContentPipeline(),
       _now = now ?? _defaultNow,
       _log = log {
    _subscription = transport.changes.listen(applyChange);
    slots.addListener(_onSlotsChanged);
  }

  /// 到点自动 `pump`（用 `Timer`）；测试与夹具传 `false`，手动推进时钟后调 [pump]
  final bool autoPump;

  /// 单调毫秒时钟（测试可换成假时钟）
  final int Function() _now;

  static final Stopwatch _clock = Stopwatch()..start();

  static int _defaultNow() => _clock.elapsedMilliseconds;

  Timer? _dueTimer;

  final SlotCatalogue slots;
  final VariableReader variables;
  final ContentTransport transport;
  final ContentPipeline pipeline;

  /// 嵌套深度上限（应用预留的槽位算第 1 层）
  final int maxNesting;

  final void Function(String message)? _log;

  /// 槽位 → (内容全名 → 注册)
  final Map<String, Map<String, ContentRegistration>> _registry =
      <String, Map<String, ContentRegistration>>{};

  /// 槽位 → (内容全名 → 缓存)
  final Map<String, Map<String, ContentEntry>> _cache =
      <String, Map<String, ContentEntry>>{};

  /// 内容全名 → 在途请求状态
  final Map<String, _InFlight> _inflight = <String, _InFlight>{};

  /// 槽位 → 当前激活的作用域（后挂载的排在后面；请求用最后一个）
  final Map<String, List<SlotScope>> _active = <String, List<SlotScope>>{};

  /// 槽位 → 变化监听
  final Map<String, List<void Function()>> _slotListeners =
      <String, List<void Function()>>{};

  /// 变量 → 订阅者计数（多个内容依赖同一变量时只订阅一次）
  final Map<String, int> _watchCount = <String, int>{};

  /// 槽位 → 实际订阅过的变量（取消激活时照着退订，见 [_unsubscribeSlot]）
  final Map<String, List<String>> _slotWatchedDeps = <String, List<String>>{};
  final Map<String, void Function()> _watchCallbacks =
      <String, void Function()>{};

  /// 内容全名 → 最近一次结果里引用到的值（结果写进缓存后自动算，注销 / 卸载时清掉）
  final Map<String, ValueRefs> _refs = <String, ValueRefs>{};

  /// 渲染记忆化：(内容全名) → 上一份文档与它的指纹
  final Map<String, _RenderedDocument> _rendered = <String, _RenderedDocument>{};

  /// 上一次渲染后“引用到的值变了”的内容全名（值变化时标上，重新渲染后去掉）
  final Set<String> _dirty = <String>{};

  /// `selectable` 槽位当前选中的内容 id（客户端在用户换样式时设置）
  final Map<String, String?> _selected = <String, String?>{};

  /// `pageBackground` 槽位当前所在路由（客户端在页面切换时设置）
  final Map<String, String> _routeOf = <String, String>{};

  /// 插件声明的槽位属主（撤销时用）
  final Map<String, String> _slotOwner = <String, String>{};

  StreamSubscription<ContentChange>? _subscription;
  bool _disposed = false;

  /// 全部内容的结果条数（自省 / 测试用）
  int get cachedEntryCount =>
      _cache.values.fold<int>(0, (int sum, Map<String, ContentEntry> m) => sum + m.length);

  /// 最近一次请求的字节数与耗时统计（自省用）
  final Map<String, int> requestCount = <String, int>{};

  // ---------- 查询 ----------

  /// 某个内容的条目（`page` / `overlay` / 可选样式这类"一个槽位挂很多份、每次只用一份"的位置用它）
  ///
  /// [id] 必须是**全名** `plugin.<插件 id>.<短 id>`：同一个槽位上不同插件可以用同一个短 id
  /// （页面都叫 `card` 这类），只有全名能唯一指向一份内容，所以这里不再接受短 id。
  /// 直接查注册表与缓存，**不看槽位形态的过滤**：可选样式槽位也能查到没选中的那一份
  /// （候选列表要报它的状态），页面背景槽位能查到不是当前路由的那几份。
  /// 注册了但还没生成时返回 `hasContent == false` 的条目；没注册时返回 null。
  ContentEntry? entryOf(String slot, String id) {
    final ContentEntry? cached = _cache[slot]?[id];
    if (null != cached) {
      return cached;
    }
    final ContentRegistration? reg = _resolveRegistration(slot, id);
    if (null == reg) {
      return null;
    }
    return ContentEntry(
      slot: slot,
      itemId: reg.itemId,
      plugin: reg.plugin,
      id: reg.id,
      order: reg.order,
      rev: 0,
      seq: reg.seq,
    );
  }

  /// 注册表里找一条（[id] 必须是全名）
  ContentRegistration? _resolveRegistration(String slot, String id) {
    return _registry[slot]?[id];
  }

  /// 某个内容的注册（[id] 必须是全名）
  ContentRegistration? registrationOf(String slot, String id) =>
      _resolveRegistration(slot, id);

  /// 一条内容最近一次结果引用到的值（[itemId] 必须是全名）
  ///
  /// 结果写进缓存后自动算；还没结果 / 已注销 / 插件已卸载时返回 null。
  /// 与 C++ 侧的 `ContentRuntime::refsOf` 同名同义。
  ValueRefs? refsOf(String itemId) => _refs[itemId];

  /// 某个槽位上的内容（按 order 与注册顺序排好）
  ///
  /// `insert` 返回全部；`replace` 只返回生效的那一份（`order` 最小）；`selectable` 只返回
  /// 选中的那一份；`pageBackground` 返回当前路由命中的那一份。没有缓存的内容也会占位
  /// （`hasContent` 为 false），挂载点据此决定画不画内置界面。
  List<ContentEntry> contentsOf(String slot) {
    final Map<String, ContentEntry>? cached = _cache[slot];
    final Map<String, ContentRegistration>? registered = _registry[slot];
    final List<ContentEntry> list = <ContentEntry>[];
    if (null != registered) {
      for (final ContentRegistration reg in registered.values) {
        final ContentEntry? entry = cached?[reg.itemId];
        if (null != entry) {
          list.add(entry);
        } else {
          list.add(
            ContentEntry(
              slot: slot,
              itemId: reg.itemId,
              plugin: reg.plugin,
              id: reg.id,
              order: reg.order,
              rev: 0,
              seq: reg.seq,
            ),
          );
        }
      }
    }
    list.sort((ContentEntry a, ContentEntry b) {
      if (a.order != b.order) {
        return a.order.compareTo(b.order);
      }
      return a.seq.compareTo(b.seq);
    });
    final SlotSpec? spec = slots[slot];
    switch (spec?.kind) {
      case SlotKind.replace:
        return list.isEmpty ? list : <ContentEntry>[list.first];
      case SlotKind.selectable:
        final String? selected = _selected[slot];
        if (null == selected) {
          return const <ContentEntry>[];
        }
        // 选中值就是内容全名（不同插件可以用同一个短 id，全名才是唯一的）
        return <ContentEntry>[
          for (final ContentEntry entry in list)
            if (entry.itemId == selected) entry,
        ];
      case SlotKind.pageBackground:
        final String route = _routeOf[slot] ?? '';
        return <ContentEntry>[
          if (_backgroundFor(list, route) case final ContentEntry entry)
            entry,
        ];
      case SlotKind.item:
      case SlotKind.insert:
      case SlotKind.page:
      case SlotKind.overlay:
      case null:
        return list;
    }
  }

  /// 页面背景的取舍：写了这个路由的优先于"所有页面"，同一优先级里**最新注册的生效**
  ContentEntry? _backgroundFor(List<ContentEntry> list, String route) {
    ContentEntry? matched;
    ContentEntry? fallback;
    for (final ContentEntry entry in list) {
      final Object? routes = _routesOf(entry.itemId);
      if (routes is List && routes.isNotEmpty) {
        if (routes.contains(route)) {
          matched = entry; // 后面注册的（顺序靠后）覆盖前面的
        }
      } else {
        fallback = entry;
      }
    }
    return matched ?? fallback;
  }

  Object? _routesOf(String itemId) => _routeMap[itemId];

  /// 页面背景项声明的路由
  ///
  /// 注册时从 [ContentRegistration.routes] 带进来；[setBackgroundRoutes] 给测试与
  /// 客户端自己的补充声明用。
  final Map<String, Object?> _routeMap = <String, Object?>{};

  /// 设置一个页面背景内容适用的路由（空 = 所有普通页面）
  void setBackgroundRoutes(String itemId, List<String> routes) {
    _routeMap[itemId] = routes;
  }

  /// 设置某个槽位当前所在的页面路由（页面切换时调用）
  ///
  /// 记忆化是按内容记的（版本 + 值 + 作用域），换路由不改这三样，所以不清：
  /// 与 C++ 的 `ContentRuntime::setRoute` 一致。
  void setRoute(String slot, String route) {
    if (_routeOf[slot] == route) {
      return;
    }
    _routeOf[slot] = route;
    _notifySlot(slot);
  }

  /// 设置可选样式槽位当前选中的内容（**全名** `plugin.<插件 id>.<短 id>`）
  ///
  /// 不同插件可以用同一个短 id，存短 id 会分不清是哪个插件的那一份。
  void setSelected(String slot, String? contentId) {
    if (_selected[slot] == contentId) {
      return;
    }
    _selected[slot] = contentId;
    _invalidateSlotMemo(slot);
    _notifySlot(slot);
    if (_isActive(slot)) {
      _requestSlot(slot, onlyEffective: true);
    }
  }

  /// 某个槽位的缓存与注册（自省用）
  List<ContentRegistration> registrationsOf(String slot) =>
      _registry[slot]?.values.toList(growable: false) ?? const <ContentRegistration>[];

  /// 是否正在激活
  bool _isActive(String slot) => (_active[slot]?.isNotEmpty ?? false);

  bool isActive(String slot) => _isActive(slot);

  // ---------- 激活 ----------

  /// 激活一个槽位（挂载点 `initState` 时调用，返回的句柄 `dispose` 时取消激活）
  ///
  /// [parent] 非空表示这是 `UISlot` 渲染出来的嵌套槽位：作用域按链继承，同时做深度与循环检查
  /// （不合法时返回 `valid == false` 的句柄，调用方画 fallback）。
  ///
  /// [ids] 只关心这几个内容（**全名** `plugin.<插件 id>.<短 id>`；空 = 全部）：页面 / 浮层这类
  /// "一个槽位上挂很多份、每次只用一份"的位置传它，只请求自己要的那一份，变量变化引起的刷新也只限这几份。
  SlotScope activate(
    String slot, {
    SlotScope? parent,
    Map<String, Object?> args = const <String, Object?>{},
    Map<String, Object?> values = const <String, Object?>{},
    Iterable<String> ids = const <String>[],
  }) {
    final SlotSpec? spec = slots[slot];
    if (null == parent && null == spec) {
      _log?.call('激活了未声明的槽位 `$slot`（按 insert 处理）');
    }
    final int depth = null == parent ? 1 : parent.depth + 1;
    final Set<String> ancestors = <String>{
      if (null != parent) ...parent.ancestors,
      if (null != parent) parent.slot,
    };
    bool valid = true;
    if (null != parent) {
      if (!parent.valid || depth > maxNesting) {
        valid = false;
        _log?.call('嵌套槽位 `$slot` 超过深度上限 $maxNesting，画 fallback');
      } else if (ancestors.contains(slot)) {
        valid = false;
        _log?.call('嵌套槽位 `$slot` 出现循环（${ancestors.join(' > ')}），画 fallback');
      } else if (null != spec && !spec.nestable) {
        valid = false;
        _log?.call('槽位 `$slot` 是 ${spec.kind.name}，不能嵌在界面里，画 fallback');
      }
    }
    final SlotScope scope = SlotScope._(
      slot: slot,
      args: args,
      values: values,
      parent: parent,
      depth: depth,
      ancestors: ancestors,
      onlyIds: <String>{for (final String id in ids) if (id.isNotEmpty) id},
      hub: this,
      valid: valid,
    );
    if (!valid) {
      return scope;
    }
    final List<SlotScope> list = _active.putIfAbsent(slot, () => <SlotScope>[]);
    list.add(scope);
    // 每次激活都订阅并请求一次：同一个槽位上可能先后开着两个只看自己那份的挂载点
    // （例如页面叠页面），第二个的那一份不会因为第一个已经激活过就漏掉
    _syncSlotWatches(slot);
    _requestSlot(
      slot,
      ids: scope.onlyIds.isEmpty ? null : scope.onlyIds.toList(),
      force: true,
    );
    return scope;
  }

  void _deactivate(SlotScope scope) {
    final List<SlotScope>? list = _active[scope.slot];
    if (null == list) {
      return;
    }
    list.remove(scope);
    if (list.isEmpty) {
      _active.remove(scope.slot);
      _unsubscribeSlot(scope.slot);
      // 取消激活保留缓存
    }
  }

  // ---------- 依赖订阅 ----------

  /// 现在激活着的挂载点想要哪些内容 id（空 = 该槽位的全部）
  ///
  /// 多个挂载点同时开着且各自只看几份时取并集；只要有一个"全都要"的，就是全部。
  Set<String> _onlyIdsOf(String slot) {
    final List<SlotScope>? list = _active[slot];
    if (null == list || list.isEmpty) {
      return const <String>{};
    }
    final Set<String> out = <String>{};
    for (final SlotScope scope in list) {
      if (scope.onlyIds.isEmpty) {
        return const <String>{};
      }
      out.addAll(scope.onlyIds);
    }
    return out;
  }

  /// 按当前注册与结果引用重算这个位置要订阅的 id，与已订阅的求差集
  ///
  /// 要订阅的 id = 每份内容的 `inputs` + 主程序声明的 `watched` + 结果里引用到的值
  /// （`scope:` 不算）。注册 / 注销 / 换 watched / 新结果 / 插件卸载都会改这张集合，
  /// 全部重算一遍再求差集。只对激活中的位置生效。
  void _syncSlotWatches(String slot) {
    if (!_isActive(slot)) {
      return;
    }
    final Set<String> desired = <String>{};
    final Map<String, ContentRegistration>? registered = _registry[slot];
    if (null != registered) {
      // 只看其中几份的挂载点（页面 / 浮层）不管不相干的那几份
      final Set<String> only = _onlyIdsOf(slot);
      for (final ContentRegistration reg in registered.values) {
        if (only.isNotEmpty && !only.contains(reg.itemId)) {
          continue;
        }
        for (final String id in <String>[
          ...reg.inputs,
          ...reg.watched,
          ...?_refs[reg.itemId]?.all,
        ]) {
          if (id.isNotEmpty && !id.startsWith('scope:')) {
            desired.add(id);
          }
        }
      }
    }
    final List<String> watched = _slotWatchedDeps.putIfAbsent(slot, () => <String>[]);
    for (final String id in List<String>.of(watched)) {
      if (desired.contains(id)) {
        continue;
      }
      _unwatchVariable(id, slot);
      watched.remove(id);
    }
    for (final String id in desired) {
      if (watched.contains(id)) {
        continue;
      }
      _watchVariable(id, slot);
      watched.add(id);
    }
    if (watched.isEmpty) {
      _slotWatchedDeps.remove(slot);
    }
  }

  void _unsubscribeSlot(String slot) {
    final List<String> watched = _slotWatchedDeps.remove(slot) ?? const <String>[];
    for (final String dep in watched) {
      _unwatchVariable(dep, slot);
    }
  }

  void _watchVariable(String id, String slot) {
    final int count = (_watchCount[id] ?? 0) + 1;
    _watchCount[id] = count;
    if (count > 1) {
      return;
    }
    void onChange() => _onVariableChanged(id);
    _watchCallbacks[id] = onChange;
    variables.watch(id, onChange);
  }

  void _unwatchVariable(String id, String slot) {
    final int count = (_watchCount[id] ?? 0) - 1;
    if (count > 0) {
      _watchCount[id] = count;
      return;
    }
    if (count < 0) {
      // 已经退过（插件卸载时按插件统一退订），这里什么都不用做
      _watchCount.remove(id);
      return;
    }
    _watchCount.remove(id);
    final void Function()? callback = _watchCallbacks.remove(id);
    if (null != callback) {
      variables.unwatch(id, callback);
    }
  }

  void _onVariableChanged(String id) {
    for (final String slot in _active.keys.toList()) {
      final bool isInput = _inputsOf(slot).contains(id);
      // 只要文档里引用到（live）就通知重画；只有生成要读（input）才重新请求
      final bool isLive = isInput || _liveOf(slot).contains(id);
      if (!isLive) {
        continue;
      }
      // 1) 先让绑定立刻拿到新值（用户马上看到数值 / 文案变了）
      _notifySlot(slot);
      if (!isInput) {
        // 只重画：生成函数不读这个值，不用再问插件要新结构
        continue;
      }
      // 2) 再让插件有机会改结构（串行 + 只保留最新）
      _requestSlot(slot);
    }
    // 引用到它的内容都标脏（含 follow: false 等只取值不触发重画的引用）：下次渲染重读值
    for (final Map<String, ContentRegistration> map in _registry.values) {
      for (final ContentRegistration reg in map.values) {
        if (_referencesId(reg, id)) {
          _dirty.add(reg.itemId);
        }
      }
    }
  }

  /// 这条内容引用到这个变量吗（生成要读的 + 声明的只重画 + 结果里引用到的）
  bool _referencesId(ContentRegistration reg, String id) {
    if (reg.inputs.contains(id) || reg.watched.contains(id)) {
      return true;
    }
    final ValueRefs? refs = _refs[reg.itemId];
    return null != refs && refs.all.contains(id);
  }

  Set<String> _inputsOf(String slot) {
    final Set<String> out = <String>{};
    final Map<String, ContentRegistration>? registered = _registry[slot];
    if (null == registered) {
      return out;
    }
    final Set<String> only = _onlyIdsOf(slot);
    for (final ContentRegistration reg in registered.values) {
      if (only.isNotEmpty && !only.contains(reg.itemId)) {
        continue;
      }
      out.addAll(reg.inputs);
    }
    return out;
  }

  /// 某个位置“值变了要重画”的 id（主程序声明的 `watched` + 结果里 `follow` 的引用）
  Set<String> _liveOf(String slot) {
    final Set<String> out = <String>{};
    final Map<String, ContentRegistration>? registered = _registry[slot];
    if (null == registered) {
      return out;
    }
    final Set<String> only = _onlyIdsOf(slot);
    for (final ContentRegistration reg in registered.values) {
      if (only.isNotEmpty && !only.contains(reg.itemId)) {
        continue;
      }
      out.addAll(reg.watched);
      out.addAll(_refs[reg.itemId]?.live ?? const <String>[]);
    }
    return out;
  }

  /// 更新一条内容的“只重画”订阅 id（不触发重新生成）
  ///
  /// 结果里引用到的值运行时自己会订阅，只有“没出现在结果里、但又希望值变了只重画”
  /// 的 id 才需要走这里。已激活的位置会按差集订阅 / 退订；返回 false 表示这条内容没注册。
  bool setWatchedInputs(String slot, String itemId, List<String> ids) {
    final ContentRegistration? reg = _registry[slot]?[itemId];
    if (null == reg) {
      return false;
    }
    if (_sameIds(reg.watched, ids)) {
      return true;
    }
    _registry[slot]![itemId] = reg.copyWith(watched: List<String>.of(ids));
    // 值表多了一部分：这份内容的记忆化作废，下次渲染重算
    _dirty.add(itemId);
    _syncSlotWatches(slot);
    return true;
  }

  static bool _sameIds(List<String> a, List<String> b) {
    if (a.length != b.length) {
      return false;
    }
    for (int i = 0; i < a.length; i++) {
      if (a[i] != b[i]) {
        return false;
      }
    }
    return true;
  }

  // ---------- 请求 ----------

  /// 显式要求刷新（插件调 `<客户端>.ui.slot.update`，或客户端自己要重取）
  ///
  /// [ids] 是**内容全名**（`plugin.<插件 id>.<短 id>`）：不传 = 这个槽位上本插件的全部内容。
  /// 显式的刷新**总会发**（即使 context 与上一次相同），不受"同一份 context 不重复请求"限制；
  /// 但仍受注册里的 `minIntervalMs` 限制，没到点只记待发，等 [pump]。
  void requestUpdate(String slot, [List<String>? ids, String? plugin]) {
    _requestSlot(slot, ids: ids, plugin: plugin, force: true);
  }

  /// 把到期的待发请求发出去（`autoPump` 为真时由内部 `Timer` 调；测试可手动调）
  void pump() {
    if (_disposed) {
      return;
    }
    final int now = _now();
    final List<String> due = <String>[
      for (final MapEntry<String, _InFlight> entry in _inflight.entries)
        if (!entry.value.running &&
            null != entry.value.dueAt &&
            now >= entry.value.dueAt!)
          entry.key,
    ];
    for (final String itemId in due) {
      final _InFlight? state = _inflight[itemId];
      if (null == state) {
        continue;
      }
      state.dueAt = null;
      if (null == state.pending) {
        continue;
      }
      final ContentRegistration? reg = _registrationOfItem(itemId);
      if (null == reg) {
        state.pending = null;
        state.pendingForce = false;
        continue;
      }
      _requestOne(reg, force: state.pendingForce);
    }
    _scheduleDue();
  }

  /// 距离下一次待发请求还有多少毫秒（null = 没有待发）
  int? get nextDueInMs {
    final int now = _now();
    int? best;
    for (final _InFlight state in _inflight.values) {
      if (state.running || null == state.dueAt) {
        continue;
      }
      final int left = state.dueAt! - now;
      if (null == best || left < best) {
        best = left;
      }
    }
    return best;
  }

  void _scheduleDue() {
    if (!autoPump || _disposed) {
      return;
    }
    _dueTimer?.cancel();
    _dueTimer = null;
    final int? left = nextDueInMs;
    if (null == left) {
      return;
    }
    _dueTimer = Timer(Duration(milliseconds: left < 0 ? 0 : left), () {
      _dueTimer = null;
      pump();
    });
  }

  ContentRegistration? _registrationOfItem(String itemId) {
    for (final Map<String, ContentRegistration> slot in _registry.values) {
      final ContentRegistration? reg = slot[itemId];
      if (null != reg) {
        return reg;
      }
    }
    return null;
  }

  void _requestSlot(
    String slot, {
    List<String>? ids,
    String? plugin,
    bool onlyEffective = false,
    bool force = false,
  }) {
    final Map<String, ContentRegistration>? registered = _registry[slot];
    if (null == registered) {
      return;
    }
    final List<ContentEntry> effective = onlyEffective
        ? contentsOf(slot)
        : <ContentEntry>[];
    final Set<String> allowed = <String>{
      for (final ContentEntry entry in effective) entry.itemId,
    };
    // 没指定 ids 时按"挂载点想要的那几份"算：页面 / 浮层这类位置只请求自己要的那一份，
    // 变量变化引起的刷新也不会把同槽位的其它页面一并拉回来
    final Set<String> only = null == ids
        ? _onlyIdsOf(slot)
        : <String>{for (final String id in ids) id};
    for (final ContentRegistration reg in registered.values) {
      if (only.isNotEmpty && !only.contains(reg.itemId)) {
        continue;
      }
      if (null != ids && !ids.contains(reg.itemId)) {
        continue;
      }
      if (null != plugin && reg.plugin != plugin) {
        continue;
      }
      if (onlyEffective && allowed.isNotEmpty && !allowed.contains(reg.itemId)) {
        continue;
      }
      if (!_shouldRequest(reg)) {
        continue;
      }
      _requestOne(reg, force: force);
    }
  }

  /// 只请求"会用得上"的内容：`replace` 只请求生效那份、`selectable` 只请求选中那份
  bool _shouldRequest(ContentRegistration reg) {
    final SlotSpec? spec = slots[reg.slot];
    switch (spec?.kind) {
      case SlotKind.selectable:
        final String? selected = _selected[reg.slot];
        return null != selected && selected == reg.itemId;
      case SlotKind.replace:
        final List<ContentEntry> list = contentsOf(reg.slot);
        return list.isNotEmpty && list.first.itemId == reg.itemId;
      case SlotKind.item:
        return false;
      default:
        return true;
    }
  }

  void _requestOne(ContentRegistration reg, {bool force = false}) {
    final Map<String, Object?> context = _contextOf(reg);
    final _InFlight state = _inflight.putIfAbsent(reg.itemId, () => _InFlight());
    if (state.running) {
      // 在途：只记下最新一份 context（覆盖之前待发的值）
      state.pending = context;
      state.pendingForce = force || state.pendingForce;
      return;
    }
    if (!force && _sameContext(state.last, context)) {
      return;
    }
    // 最短间隔：没到点就只记待发，到点由 pump 发
    if (reg.minIntervalMs > 0 &&
        null != state.last &&
        _now() - state.lastSentAt < reg.minIntervalMs) {
      state.pending = context;
      state.pendingForce = force || state.pendingForce;
      state.dueAt = state.lastSentAt + reg.minIntervalMs;
      _scheduleDue();
      return;
    }
    _send(reg, context, state, force: force);
  }

  Future<void> _send(
    ContentRegistration reg,
    Map<String, Object?> context,
    _InFlight state, {
    bool force = false,
  }) async {
    state.running = true;
    state.last = context;
    state.pending = null;
    state.pendingForce = false;
    state.lastSentAt = _now();
    state.dueAt = null;
    requestCount[reg.itemId] = (requestCount[reg.itemId] ?? 0) + 1;
    try {
      await transport.requestContent(
        ContentRequest(
          slot: reg.slot,
          itemId: reg.itemId,
          plugin: reg.plugin,
          id: reg.id,
          context: context,
        ),
      );
    } catch (error) {
      _log?.call('请求内容失败：${reg.itemId}（$error）');
    } finally {
      state.running = false;
    }
    if (_disposed) {
      return;
    }
    final Map<String, Object?>? pending = state.pending;
    final bool pendingForce = state.pendingForce;
    state.pending = null;
    state.pendingForce = false;
    if (null == pending) {
      _scheduleDue();
      return;
    }
    if (!pendingForce && _sameContext(context, pending)) {
      _scheduleDue();
      return;
    }
    final Map<String, ContentRegistration>? registered = _registry[reg.slot];
    final ContentRegistration? current = registered?[reg.itemId];
    if (null == current) {
      _scheduleDue();
      return;
    }
    // 执行期间变了几次都只补一次；间隔没到就由 _requestOne 记待发
    _requestOne(current, force: pendingForce);
    _scheduleDue();
  }

  Map<String, Object?> _contextOf(ContentRegistration reg) {
    final SlotScope? scope = _scopeOf(reg.slot);
    final Map<String, Object?> context = <String, Object?>{};
    for (final String input in reg.inputs) {
      context[input] = variables.read(input, scope);
    }
    return context;
  }

  SlotScope? _scopeOf(String slot) {
    final List<SlotScope>? list = _active[slot];
    return (null == list || list.isEmpty) ? null : list.last;
  }

  static bool _sameContext(Map<String, Object?>? a, Map<String, Object?>? b) {
    if (identical(a, b)) {
      return true;
    }
    if (null == a || null == b) {
      return false;
    }
    return _signatureOf(a) == _signatureOf(b);
  }

  static String _signatureOf(Map<String, Object?> values) {
    final List<String> keys = values.keys.toList()..sort();
    try {
      return jsonEncode(<String, Object?>{
        for (final String key in keys) key: values[key],
      });
    } catch (_) {
      return keys.map((String key) => '$key=${values[key]}').join('|');
    }
  }

  // ---------- 渲染 ----------

  /// 把一条内容变成可渲染的文档（绑定 + 解析 + 适配，按 `(rev, 变量值)` 记忆化）
  ///
  /// 变量变了只重算绑定与适配，**不再请求插件**；没有内容时返回 null（调用方画 fallback）。
  UiDocument? renderDocument(ContentEntry entry, SlotScope scope) {
    final Object? json = entry.json;
    if (!entry.hasContent || null == json) {
      return null;
    }
    final ContentRegistration? reg = _registry[entry.slot]?[entry.itemId];
    final _RenderedDocument? cached = _rendered[entry.itemId];
    // 没脏、版本相同、作用域相同：上一份文档还能用，不重读值也算指纹
    if (null != cached &&
        !_dirty.contains(entry.itemId) &&
        cached.rev == entry.rev &&
        _sameScope(cached, scope)) {
      return cached.document;
    }
    final Map<String, Object?> values = _valuesFor(reg, entry, scope);
    final String fingerprint = '${entry.rev}|${_signatureOf(values)}';
    if (null != cached &&
        cached.rev == entry.rev &&
        cached.fingerprint == fingerprint &&
        _sameScope(cached, scope)) {
      // 值变了但算出来还是这一份（或者只是被标脏了）：沿用旧文档
      _dirty.remove(entry.itemId);
      return cached.document;
    }
    final List<String> missing = <String>[];
    UiDocument? document;
    try {
      document = pipeline.render(
        json: json,
        values: values,
        scope: scope,
        missing: missing,
      );
    } catch (error) {
      _log?.call('内容解析失败：${entry.itemId}（$error）');
      // 失败时把脏标记留着，下次渲染再试
      return cached?.document;
    }
    if (missing.isNotEmpty) {
      _log?.call('内容 ${entry.itemId} 缺变量：${missing.join(', ')}');
    }
    _rendered[entry.itemId] = _RenderedDocument(
      fingerprint,
      document,
      rev: entry.rev,
      scopeArgs: Map<String, Object?>.of(scope.args),
      scopeValues: Map<String, Object?>.of(scope.values),
    );
    _dirty.remove(entry.itemId);
    return document;
  }

  /// 记忆化里存的作用域与这次给的是不是同一份（逐项比较，不序列化）
  static bool _sameScope(_RenderedDocument cached, SlotScope scope) =>
      _sameJson(cached.scopeArgs, scope.args) &&
      _sameJson(cached.scopeValues, scope.values);

  /// 两个 JSON 值深度比较（Map / List 逐项，其余用 ==）
  static bool _sameJson(Object? a, Object? b) {
    if (identical(a, b)) {
      return true;
    }
    if (a is Map && b is Map) {
      if (a.length != b.length) {
        return false;
      }
      for (final MapEntry<Object?, Object?> entry in a.entries) {
        if (!b.containsKey(entry.key) || !_sameJson(entry.value, b[entry.key])) {
          return false;
        }
      }
      return true;
    }
    if (a is List && b is List) {
      if (a.length != b.length) {
        return false;
      }
      for (int i = 0; i < a.length; i++) {
        if (!_sameJson(a[i], b[i])) {
          return false;
        }
      }
      return true;
    }
    return a == b;
  }

  Map<String, Object?> _valuesFor(
    ContentRegistration? reg,
    ContentEntry entry,
    SlotScope scope,
  ) {
    final Map<String, Object?> values = <String, Object?>{};
    if (null == reg) {
      return values;
    }
    // 生成时读的值、只用于重画的值、结果里引用到的值都给出来：
    // 文档里的绑定可能引用任意一个
    for (final String id in <String>[
      ...reg.inputs,
      ...reg.watched,
      ...?_refs[entry.itemId]?.all,
    ]) {
      if (values.containsKey(id)) {
        continue;
      }
      values[id] = variables.read(id, scope);
    }
    return values;
  }

  /// 一条内容当前这套变量值（自省 / 排障用）
  Map<String, Object?> valuesOf(ContentEntry entry, SlotScope? scope) {
    final ContentRegistration? reg = _registry[entry.slot]?[entry.itemId];
    return _valuesFor(reg, entry, scope ?? _scopeOf(entry.slot) ?? _emptyScope);
  }

  late final SlotScope _emptyScope = SlotScope._(
    slot: '',
    args: const <String, Object?>{},
    values: const <String, Object?>{},
    parent: null,
    depth: 0,
    ancestors: const <String>{},
  );

  void _invalidateSlotMemo(String slot) {
    final Set<String> ids = <String>{
      ...?_registry[slot]?.keys,
      ...?_cache[slot]?.keys,
    };
    for (final String id in ids) {
      _rendered.remove(id);
      _dirty.remove(id);
    }
  }

  // ---------- 变化 ----------

  /// 处理一条变化（传输层把插件框架的事件交过来）
  void applyChange(ContentChange change) {
    switch (change) {
      case ContentRegistered(:final ContentRegistration registration):
        _applyRegistered(registration);
      case ContentUnregistered(:final String slot, :final String itemId):
        _registry[slot]?.remove(itemId);
        _cache[slot]?.remove(itemId);
        _rendered.remove(itemId);
        _dirty.remove(itemId);
        _inflight.remove(itemId);
        // 这一份不再生成了：它引用的值不再订阅
        _refs.remove(itemId);
        _syncSlotWatches(slot);
        _notifySlot(slot);
      case ContentResultChange():
        _applyResult(change);
      case SlotDeclared(:final SlotSpec spec):
        slots.put(spec);
        if (spec.owner.isNotEmpty) {
          _slotOwner[spec.id] = spec.owner;
        }
      case SlotRevoked(:final String slot):
        _dropSlotContents(slot);
        slots.remove(slot);
        _slotOwner.remove(slot);
      case PluginDetached(:final String plugin):
        _detachPlugin(plugin);
      case AllDetached():
        _detachAll();
    }
    _scheduleDue();
  }

  void _applyRegistered(ContentRegistration reg) {
    // 页面背景按注册里带的路由挑（注册时就要有：那时内容还没生成）
    if (reg.routes.isNotEmpty) {
      _routeMap[reg.itemId] = reg.routes;
    } else {
      _routeMap.remove(reg.itemId);
    }
    final Map<String, ContentRegistration> map = _registry.putIfAbsent(
      reg.slot,
      () => <String, ContentRegistration>{},
    );
    final ContentRegistration? previous = map[reg.itemId];
    map[reg.itemId] = reg;
    if (null != previous) {
      // 覆盖这一条：缓存保留旧内容，但排序与注册顺序立即改成新的（与 C++ 一致）
      final Map<String, ContentEntry>? slotCache = _cache[reg.slot];
      if (null != slotCache) {
        final ContentEntry? existing = slotCache[reg.itemId];
        if (null == existing) {
          slotCache[reg.itemId] = ContentEntry(
            slot: reg.slot,
            itemId: reg.itemId,
            plugin: reg.plugin,
            id: reg.id,
            order: reg.order,
            rev: 0,
            seq: reg.seq,
          );
        } else if (existing.order != reg.order || existing.seq != reg.seq) {
          slotCache[reg.itemId] = existing.copyWith(
            order: reg.order,
            seq: reg.seq,
          );
        }
      }
      _rendered.remove(reg.itemId);
      _dirty.remove(reg.itemId);
    }
    if (_isActive(reg.slot)) {
      // 重新注册可能改了 inputs / watched：订阅重算一遍
      _syncSlotWatches(reg.slot);
      // 只关心其中几份的挂载点（页面 / 浮层）不订阅、不请求不相干的那几份
      final Set<String> only = _onlyIdsOf(reg.slot);
      if (only.isEmpty || only.contains(reg.itemId)) {
        if (_shouldRequest(reg)) {
          _requestOne(reg, force: true);
        }
      }
    }
    _notifySlot(reg.slot);
  }

  void _applyResult(ContentChange change) {
    final ContentResultChange result = change as ContentResultChange;
    final Map<String, ContentEntry> cached = _cache.putIfAbsent(
      result.slot,
      () => <String, ContentEntry>{},
    );
    final ContentEntry? previous = cached[result.itemId];
    final ContentRegistration? reg = _registry[result.slot]?[result.itemId];
    final String error = result.error ?? '';
    if (error.isNotEmpty) {
      // 失败：保留上一次有效内容，只记原因（同一内容成功后清空）
      final ContentEntry entry = (previous ??
              ContentEntry(
                slot: result.slot,
                itemId: result.itemId,
                plugin: reg?.plugin ?? '',
                id: reg?.id ?? '',
                order: reg?.order ?? 0,
                rev: result.rev,
              ))
          .copyWith(lastError: error);
      cached[result.itemId] = entry;
      _log?.call('生成内容失败：${result.itemId}（$error）');
      _notifySlot(result.slot);
      return;
    }
    if (null != previous && result.rev < previous.rev) {
      // 过期结果：丢掉
      return;
    }
    final ContentEntry entry = ContentEntry(
      slot: result.slot,
      itemId: result.itemId,
      plugin: reg?.plugin ?? '',
      id: reg?.id ?? '',
      order: reg?.order ?? 0,
      rev: result.rev,
      json: result.json,
      data: result.data,
      updatedAt: DateTime.now(),
      bytes: _bytesOf(result.json),
      seq: reg?.seq ?? 0,
    );
    cached[result.itemId] = entry;
    _rendered.remove(result.itemId);
    _dirty.remove(result.itemId);
    // 结果里引用到的值自动进订阅：主程序不必再把只用于重画的值写进 watched
    final ValueRefs next = collectValueRefs(result.json, broadcastTableOfJson(result.json));
    final ValueRefs? before = _refs[result.itemId];
    final bool allChanged = null == before || !_sameIds(before.all, next.all);
    _refs[result.itemId] = next;
    if (allChanged) {
      _syncSlotWatches(result.slot);
    }
    _notifySlot(result.slot);
  }

  static int _bytesOf(Object? json) {
    if (null == json) {
      return 0;
    }
    try {
      return utf8.encode(jsonEncode(json)).length;
    } catch (_) {
      return 0;
    }
  }

  void _dropSlotContents(String slot) {
    for (final String id in <String>{
      ...?_registry[slot]?.keys,
      ...?_cache[slot]?.keys,
    }) {
      _refs.remove(id);
      // 路由记录按内容全名记，跳槽后一并删掉（与 C++ 一致）
      _routeMap.remove(id);
    }
    _registry.remove(slot);
    _cache.remove(slot);
    _rendered.removeWhere((String id, _) => !_registry.values.any(
      (Map<String, ContentRegistration> map) => map.containsKey(id),
    ));
    _dirty.removeWhere((String id) => !_registry.values.any(
      (Map<String, ContentRegistration> map) => map.containsKey(id),
    ));
    _selected.remove(slot);
    _notifySlot(slot);
  }

  void _detachPlugin(String plugin) {
    final List<String> slotIds = <String>[
      for (final MapEntry<String, Map<String, ContentRegistration>> entry in _registry.entries)
        if (entry.value.values.any((ContentRegistration reg) => reg.plugin == plugin))
          entry.key,
    ];
    for (final String slot in slotIds) {
      _registry[slot]?.removeWhere((String _, ContentRegistration reg) => reg.plugin == plugin);
      _cache[slot]?.removeWhere((String _, ContentEntry entry) => entry.plugin == plugin);
      if (_registry[slot]?.isEmpty ?? false) {
        _registry.remove(slot);
        _cache.remove(slot);
      }
      _notifySlot(slot);
    }
    _rendered.removeWhere((String id, _) => id.startsWith('plugin.$plugin.'));
    _dirty.removeWhere((String id) => id.startsWith('plugin.$plugin.'));
    _inflight.removeWhere((String id, _) => id.startsWith('plugin.$plugin.'));
    _refs.removeWhere((String id, _) => id.startsWith('plugin.$plugin.'));
    _routeMap.removeWhere((String id, _) => id.startsWith('plugin.$plugin.'));
    slots.removeOwnedBy(plugin);
    _slotOwner.removeWhere((String _, String owner) => owner == plugin);
    // 这个插件的内容没了：只它们需要的值不再订阅
    for (final String slot in _active.keys.toList()) {
      _syncSlotWatches(slot);
    }
  }

  void _detachAll() {
    final Set<String> slotIds = <String>{..._registry.keys, ..._cache.keys};
    _registry.clear();
    _cache.clear();
    _rendered.clear();
    _dirty.clear();
    _inflight.clear();
    _refs.clear();
    _selected.clear();
    _routeMap.clear();
    for (final MapEntry<String, void Function()> entry in _watchCallbacks.entries) {
      variables.unwatch(entry.key, entry.value);
    }
    _watchCallbacks.clear();
    _watchCount.clear();
    _slotWatchedDeps.clear();
    for (final String slot in slotIds) {
      _notifySlot(slot);
    }
    // 只搚插件声明的槽位：应用预留的（`owner` 为空）属于客户端，不能跟插件一起消失
    for (final SlotSpec spec in slots.pluginDeclared.toList()) {
      slots.remove(spec.id);
    }
    _slotOwner.clear();
  }

  void _onSlotsChanged() {
    // 槽位表变了：引用它的内容重画（UISlot 会画 fallback）
    for (final String slot in _active.keys.toList()) {
      _notifySlot(slot);
    }
  }

  // ---------- 监听 ----------

  void addSlotListener(String slot, void Function() listener) {
    _slotListeners.putIfAbsent(slot, () => <void Function()>[]).add(listener);
  }

  void removeSlotListener(String slot, void Function() listener) {
    _slotListeners[slot]?.remove(listener);
  }

  void _notifySlot(String slot) {
    final List<void Function()>? listeners = _slotListeners[slot];
    if (null == listeners) {
      return;
    }
    for (final void Function() listener in List<void Function()>.of(listeners)) {
      listener();
    }
  }

  /// 释放（客户端关掉插件功能或退出时调用）
  void dispose() {
    _disposed = true;
    _dueTimer?.cancel();
    _dueTimer = null;
    _subscription?.cancel();
    _subscription = null;
    slots.removeListener(_onSlotsChanged);
    for (final MapEntry<String, void Function()> entry in _watchCallbacks.entries) {
      variables.unwatch(entry.key, entry.value);
    }
    _watchCallbacks.clear();
    _watchCount.clear();
    _slotWatchedDeps.clear();
    _registry.clear();
    _cache.clear();
    _rendered.clear();
    _dirty.clear();
    _inflight.clear();
    _refs.clear();
    _active.clear();
    _slotListeners.clear();
  }
}

/// 一条内容的在途请求状态
class _InFlight {
  bool running = false;

  /// 在途请求用的 context
  Map<String, Object?>? last;

  /// 待发的 context（只保留最新一份）
  Map<String, Object?>? pending;

  /// 待发的那一次是不是显式刷新（显式刷新不受"同一份 context 不发"限制）
  bool pendingForce = false;

  /// 上次请求发出的时刻（毫秒）
  int lastSentAt = 0;

  /// 待发的到期时刻（null = 没有待发）
  int? dueAt;
}

/// 渲染记忆化的条目
class _RenderedDocument {
  const _RenderedDocument(
    this.fingerprint,
    this.document, {
    this.rev = 0,
    this.scopeArgs = const <String, Object?> {},
    this.scopeValues = const <String, Object?> {},
  });

  final String fingerprint;
  final UiDocument? document;

  /// 这份文档对应的结果版本
  final int rev;

  /// 渲染时的作用域快照（作用域变了要重算，不只看值与版本）
  final Map<String, Object?> scopeArgs;
  final Map<String, Object?> scopeValues;
}

/// 计算一个槽位里最大的 `order`（自省 / 测试用）
int maxOrderOf(Iterable<ContentEntry> entries) => entries.fold<int>(
  0,
  (int value, ContentEntry entry) => math.max(value, entry.order),
);
