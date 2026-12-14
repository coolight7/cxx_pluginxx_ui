// 内容运行时夹具：与 C++ 的 tests/test_runtime.cpp 跑同一份
// `fixtures/content-runtime-basic.json`，断言请求次数、缓存内容、槽位上画哪几份。
//
// 结果的下发方式两端不同：C++ 调 `applyChange(result)`；Dart 侧是传输层把结果推进
// `changes` 流、再结束 `requestContent` 返回的 Future（`ContentHub` 用后者判定串行）。
// 运行器把这两步都做掉，夹具本身不关心。
import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:pluginxx_ui/pluginxx_ui.dart';
import 'package:test/test.dart';

/// 取值与订阅的替身：值存在表里，订阅回调按 id 记住
class _Variables implements VariableReader {
  final Map<String, Object?> values = <String, Object?>{};
  final Map<String, List<void Function()>> callbacks =
      <String, List<void Function()>>{};

  @override
  Object? read(String id, SlotScope? scope) => values[id];

  @override
  void watch(String id, void Function() onChange) {
    callbacks.putIfAbsent(id, () => <void Function()>[]).add(onChange);
  }

  @override
  void unwatch(String id, void Function() onChange) {
    callbacks[id]?.remove(onChange);
  }

  /// 现在还在订阅的数量
  int watchCountOf(String id) => callbacks[id]?.length ?? 0;

  /// 改值并按订阅关系通知（等价于主程序收到一条广播）
  void change(String id, Object? value) {
    values[id] = value;
    for (final void Function() callback in List<void Function()>.of(
      callbacks[id] ?? const <void Function()>[],
    )) {
      callback();
    }
  }
}

/// 传输层替身：记下每次请求，结果由夹具里的 `result` 步骤推进来
class _Transport implements ContentTransport {
  final StreamController<ContentChange> _changes =
      StreamController<ContentChange>.broadcast();
  final List<ContentRequest> requests = <ContentRequest>[];
  final Map<String, Completer<void>> pending = <String, Completer<void>>{};

  @override
  Stream<ContentChange> get changes => _changes.stream;

  @override
  Future<void> requestContent(ContentRequest request) {
    requests.add(request);
    final Completer<void> completer = Completer<void>();
    pending[request.itemId] = completer;
    return completer.future;
  }

  /// 推一条结果，并结束对应请求（`ContentHub` 靠它判断这次请求结束）
  Future<void> deliver(ContentChange change) async {
    _changes.add(change);
    await Future<void>.delayed(Duration.zero);
    String? itemId;
    if (change is ContentResultChange) {
      itemId = change.itemId;
    }
    final Completer<void>? completer = pending.remove(itemId);
    if (null != completer && !completer.isCompleted) {
      completer.complete();
    }
    await Future<void>.delayed(Duration.zero);
  }

  Future<void> close() => _changes.close();
}

Map<String, Object?> _asMap(Object? value) => (value as Map).cast<String, Object?>();

/// 数解析次数的渲染管线（记忆化用例）：其余行为交给默认管线
class _CountingPipeline implements ContentPipeline {
  final ContentPipeline _inner = const DefaultContentPipeline();
  int calls = 0;

  @override
  UiDocument? render({
    required Object? json,
    required Map<String, Object?> values,
    required SlotScope scope,
    required List<String> missing,
  }) {
    calls++;
    return _inner.render(json: json, values: values, scope: scope, missing: missing);
  }
}

/// 夹具里的第一块文本（与 C++ 运行器同一个取法）
String _firstTextOf(Object? json) {
  if (json is! Map) {
    return '';
  }
  final Object? blocks = json['blocks'];
  if (blocks is! List || blocks.isEmpty) {
    return '';
  }
  final Object? first = blocks.first;
  if (first is! Map) {
    return '';
  }
  final Object? text = first['text'];
  return text is String ? text : '';
}

void main() {
  final Map<String, Object?> fixture =
      _asMap(jsonDecode(File('../fixtures/content-runtime-basic.json').readAsStringSync()));
  final List<Object?> cases = fixture['cases']! as List<Object?>;

  for (final Object? rawCase in cases) {
    final Map<String, Object?> item = _asMap(rawCase);
    final String name = item['name']! as String;
    test(name, () async {
      final _Variables variables = _Variables();
      if (item['values'] is Map) {
        variables.values.addAll(_asMap(item['values']));
      }
      final _Transport transport = _Transport();
      final Map<String, SlotSpec> specs = <String, SlotSpec>{};
      final Map<String, Object?> slots = _asMap(item['slots'] ?? <String, Object?>{});
      for (final MapEntry<String, Object?> entry in slots.entries) {
        final String kind = '${_asMap(entry.value)['kind'] ?? 'insert'}';
        specs[entry.key] = SlotSpec(id: entry.key, kind: slotKindOf(kind)!);
      }
      int fakeNow = 0;
      final Map<String, String> slotOf = <String, String>{};
      final Map<String, SlotScope> scopes = <String, SlotScope>{};
      final List<String> steps = <String>[];
      final _CountingPipeline pipeline = _CountingPipeline();
      final ContentHub hub = ContentHub(
        slots: SlotCatalogue(specs: specs.values),
        variables: variables,
        transport: transport,
        pipeline: pipeline,
        // 夹具用假时钟手动推进：advance 之后调 pump()
        now: () => fakeNow,
        autoPump: false,
      );
      try {
        for (final Object? rawStep in item['steps']! as List<Object?>) {
          final Map<String, Object?> step = _asMap(rawStep);
          final String op = step['op']! as String;
          steps.add(op);
          switch (op) {
            case 'register':
              final String slot = step['slot']! as String;
              final String plugin = step['plugin']! as String;
              final String id = step['id']! as String;
              final String itemId = 'plugin.$plugin.$id';
              slotOf[itemId] = slot;
              hub.applyChange(
                ContentRegistered(
                  ContentRegistration(
                    slot: slot,
                    itemId: itemId,
                    plugin: plugin,
                    id: id,
                    order: (step['order'] as num?)?.toInt() ?? 0,
                    minIntervalMs: (step['minIntervalMs'] as num?)?.toInt() ?? 0,
                    inputs: <String>[
                      if (step['inputs'] is List)
                        for (final Object? input in step['inputs']! as List<Object?>)
                          '$input',
                    ],
                    watched: <String>[
                      if (step['watched'] is List)
                        for (final Object? id in step['watched']! as List<Object?>)
                          '$id',
                    ],
                  ),
                ),
              );
            case 'activate':
              final String slot = step['slot']! as String;
              final SlotScope scope = hub.activate(
                slot,
                ids: <String>[
                  if (step['ids'] is List)
                    for (final Object? id in step['ids']! as List<Object?>)
                      '$id',
                ],
              );
              scopes[slot] = scope;
              expect(hub.isActive(slot), isTrue, reason: '$name：激活后这个位置应该在激活中');
            case 'result':
              final String itemId = step['itemId']! as String;
              await transport.deliver(
                ContentResultChange(
                  slot: slotOf[itemId]!,
                  itemId: itemId,
                  rev: (step['rev']! as num).toInt(),
                  json: step['json'],
                ),
              );
            case 'fail':
              final String itemId = step['itemId']! as String;
              await transport.deliver(
                ContentResultChange(
                  slot: slotOf[itemId]!,
                  itemId: itemId,
                  rev: 0,
                  error: step['error']! as String,
                ),
              );
            case 'watch':
              final String itemId = step['itemId']! as String;
              expect(
                hub.setWatchedInputs(slotOf[itemId]!, itemId, <String>[
                  if (step['ids'] is List)
                    for (final Object? id in step['ids']! as List<Object?>)
                      '$id',
                ]),
                isTrue,
                reason: '$name：$itemId 应该注册过',
              );
            case 'render':
              for (final MapEntry<String, SlotScope> entry in scopes.entries) {
                for (final ContentEntry view in hub.contentsOf(entry.key)) {
                  hub.renderDocument(view, entry.value);
                }
              }
            case 'unregister':
              final String itemId = step['itemId']! as String;
              await transport.deliver(
                ContentUnregistered(slot: slotOf[itemId]!, itemId: itemId),
              );
            case 'value':
              variables.change(step['id']! as String, step['value']);
              await Future<void>.delayed(Duration.zero);
            case 'deactivate':
              scopes.remove(step['slot']! as String)?.dispose();
            case 'advance':
              fakeNow += (step['ms']! as num).toInt();
              hub.pump();
            case 'expect':
              final Map<String, Object?> requestCount =
                  _asMap(step['requestCount'] ?? <String, Object?>{});
              for (final MapEntry<String, Object?> entry in requestCount.entries) {
                expect(
                  hub.requestCount[entry.key] ?? 0,
                  (entry.value! as num).toInt(),
                  reason: '$name：${entry.key} 的请求次数',
                );
              }
              final Map<String, Object?> activeCount =
                  _asMap(step['activeCount'] ?? <String, Object?>{});
              for (final MapEntry<String, Object?> entry in activeCount.entries) {
                expect(
                  hub.isActive(entry.key),
                  (entry.value! as num).toInt() > 0,
                  reason: '$name：${entry.key} 的激活状态',
                );
              }
              final Map<String, Object?> watchCount =
                  _asMap(step['watchCount'] ?? <String, Object?>{});
              for (final MapEntry<String, Object?> entry in watchCount.entries) {
                expect(
                  variables.watchCountOf(entry.key),
                  (entry.value! as num).toInt(),
                  reason: '$name：${entry.key} 的订阅数',
                );
              }
              if (step.containsKey('renderCalls')) {
                expect(
                  pipeline.calls,
                  (step['renderCalls']! as num).toInt(),
                  reason: '$name：渲染次数',
                );
              }
              final Map<String, Object?> hasContent =
                  _asMap(step['hasContent'] ?? <String, Object?>{});
              for (final MapEntry<String, Object?> entry in hasContent.entries) {
                final ContentEntry? view = hub.entryOf(slotOf[entry.key]!, entry.key);
                expect(view, isNotNull, reason: '$name：${entry.key} 应该注册过');
                expect(
                  view!.hasContent,
                  entry.value == true,
                  reason: '$name：${entry.key} 有没有内容',
                );
              }
              final Map<String, Object?> hasError =
                  _asMap(step['hasError'] ?? <String, Object?>{});
              for (final MapEntry<String, Object?> entry in hasError.entries) {
                final ContentEntry? view = hub.entryOf(slotOf[entry.key]!, entry.key);
                expect(
                  null != view && null != view.lastError,
                  entry.value == true,
                  reason: '$name：${entry.key} 有没有记下失败原因',
                );
              }
              final Map<String, Object?> texts =
                  _asMap(step['texts'] ?? <String, Object?>{});
              for (final MapEntry<String, Object?> entry in texts.entries) {
                final ContentEntry? view = hub.entryOf(slotOf[entry.key]!, entry.key);
                expect(view, isNotNull, reason: '$name：${entry.key} 应该注册过');
                expect(
                  _firstTextOf(view!.json),
                  entry.value,
                  reason: '$name：${entry.key} 的第一块文本',
                );
              }
              final Map<String, Object?> contents =
                  _asMap(step['contents'] ?? <String, Object?>{});
              for (final MapEntry<String, Object?> entry in contents.entries) {
                final List<String> ids = <String>[
                  for (final ContentEntry view in hub.contentsOf(entry.key)) view.itemId,
                ];
                expect(
                  ids,
                  <String>[for (final Object? id in entry.value! as List<Object?>) '$id'],
                  reason: '$name：${entry.key} 上画的内容',
                );
              }
            default:
              fail('$name：认不出的步骤 $op');
          }
        }
      } finally {
        for (final SlotScope scope in scopes.values) {
          scope.dispose();
        }
        hub.dispose();
        await transport.close();
      }
    });
  }
}
