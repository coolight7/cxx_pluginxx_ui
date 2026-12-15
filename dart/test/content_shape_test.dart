import 'dart:async';

import 'package:pluginxx_ui/pluginxx_ui.dart';
import 'package:test/test.dart';

import 'test_client.dart';

class _NullTransport implements ContentTransport {
  final StreamController<ContentChange> _changes =
      StreamController<ContentChange>.broadcast();

  @override
  Stream<ContentChange> get changes => _changes.stream;

  @override
  Future<void> requestContent(ContentRequest request) async {}
}

class _NoVariables implements VariableReader {
  @override
  Object? read(String id, SlotScope? scope) => null;

  @override
  void watch(String id, void Function() onChange) {}

  @override
  void unwatch(String id, void Function() onChange) {}
}

void main() {
  setUpAll(installDemoClient);

  group('内容载荷形状', () {
    test('单块对象归一成 blocks 文档', () {
      final Map<String, Object?> block = <String, Object?>{
        'kind': 'Text',
        'text': 'A',
      };
      expect(
        normalizeContentPayload(block),
        <String, Object?>{'blocks': <Object?>[block]},
      );
      expect(isContentDocument(block), isTrue);
    });

    test('{json, data} 包装先拆掉再归一', () {
      final Map<String, Object?> payload = <String, Object?>{
        'json': <String, Object?>{'kind': 'Divider'},
        'data': <String, Object?>{'keepSpace': true},
      };
      expect(unwrapContentPayload(payload), <String, Object?>{'kind': 'Divider'});
      expect(
        normalizeContentPayload(payload),
        <String, Object?>{
          'blocks': <Object?>[
            <String, Object?>{'kind': 'Divider'},
          ],
        },
      );
      expect(isContentDocument(payload), isTrue);
    });

    test('数组与完整文档原样返回，认不出的形状不算文档', () {
      final List<Object?> blocks = <Object?>[
        <String, Object?>{'kind': 'Text', 'text': 'A'},
      ];
      expect(identical(normalizeContentPayload(blocks), blocks), isTrue);
      final Map<String, Object?> doc = <String, Object?>{
        'title': '标题',
        'blocks': blocks,
      };
      expect(identical(normalizeContentPayload(doc), doc), isTrue);
      expect(isContentDocument(doc), isTrue);
      expect(isContentDocument(<String, Object?>{'blocks': <Object?>[]}), isTrue);
      expect(isContentDocument(<String, Object?>{'x': 1}), isFalse);
      expect(isContentDocument('text'), isFalse);
      expect(isContentDocument(null), isFalse);
    });
  });

  group('DefaultContentPipeline 的形状选项', () {
    late ContentHub hub;
    late SlotScope scope;

    setUp(() {
      hub = ContentHub(
        slots: SlotCatalogue(
          specs: const <SlotSpec>[SlotSpec(id: 'slot.a', kind: SlotKind.insert)],
        ),
        variables: _NoVariables(),
        transport: _NullTransport(),
      );
      scope = hub.activate('slot.a');
    });

    tearDown(() {
      scope.dispose();
      hub.dispose();
    });

    test('requireDocument：形状认不出算失败，空块树仍算成功', () {
      const DefaultContentPipeline strict = DefaultContentPipeline(
        requireDocument: true,
      );
      final List<String> missing = <String>[];
      expect(
        strict.render(
          json: <String, Object?>{'x': 1},
          values: <String, Object?>{},
          scope: scope,
          missing: missing,
        ),
        isNull,
        reason: '认不出的形状算本次生成失败',
      );
      expect(
        strict.render(
          json: 'text',
          values: <String, Object?>{},
          scope: scope,
          missing: missing,
        ),
        isNull,
      );
      // 单块对象算认得的形状（但不经 normalize 解析不出块，见下一个用例）
      expect(
        strict.render(
          json: <String, Object?>{'kind': 'Text', 'text': 'A'},
          values: <String, Object?>{},
          scope: scope,
          missing: missing,
        ),
        isNotNull,
      );
      final UiDocument? empty = strict.render(
        json: <String, Object?>{'blocks': <Object?>[]},
        values: <String, Object?>{},
        scope: scope,
        missing: missing,
      );
      expect(empty, isNotNull);
      expect(empty!.blocks, isEmpty);
    });

    test('normalize：形状归一之后再解析', () {
      const DefaultContentPipeline shaped = DefaultContentPipeline(
        requireDocument: true,
        normalize: normalizeContentPayload,
      );
      final UiDocument? doc = shaped.render(
        json: <String, Object?>{'kind': 'Text', 'text': 'A'},
        values: <String, Object?>{},
        scope: scope,
        missing: <String>[],
      );
      expect(doc, isNotNull);
      expect(doc!.blocks.length, 1);
      expect(doc.blocks.first.kind, 'Text');
    });

    test('parseProblems 收到求值失败原因', () {
      final List<String> problems = <String>[];
      final DefaultContentPipeline pipeline = DefaultContentPipeline(
        parseProblems: problems.addAll,
      );
      pipeline.render(
        json: <String, Object?>{'blocks': <Object?>[]},
        values: <String, Object?>{},
        scope: scope,
        missing: <String>[],
      );
      expect(problems, isEmpty, reason: '空块树没有告警');
    });
  });

  group('ContentRegistration.sameAs', () {
    const ContentRegistration base = ContentRegistration(
      slot: 'slot.a',
      itemId: 'plugin.a.card',
      plugin: 'a',
      id: 'card',
      title: '卡片',
      subtitle: '一句话',
      routes: <String>['/songs'],
      inputs: <String>['demo.player.title'],
      watched: <String>['demo.theme'],
      order: 10,
      minIntervalMs: 100,
      seq: 2,
    );

    test('字段完全一样算同一条', () {
      expect(
        base.sameAs(
          const ContentRegistration(
            slot: 'slot.a',
            itemId: 'plugin.a.card',
            plugin: 'a',
            id: 'card',
            title: '卡片',
            subtitle: '一句话',
            routes: <String>['/songs'],
            inputs: <String>['demo.player.title'],
            watched: <String>['demo.theme'],
            order: 10,
            minIntervalMs: 100,
            seq: 2,
          ),
        ),
        isTrue,
      );
    });

    test('任一字段不同就不算同一条', () {
      expect(
        base.sameAs(
          const ContentRegistration(
            slot: 'slot.a',
            itemId: 'plugin.a.card',
            plugin: 'a',
            id: 'card',
            title: '卡片',
            subtitle: '一句话',
            routes: <String>['/songs'],
            inputs: <String>['demo.player.title'],
            watched: <String>['demo.theme'],
            order: 20,
            minIntervalMs: 100,
            seq: 2,
          ),
        ),
        isFalse,
      );
      expect(
        base.sameAs(
          const ContentRegistration(
            slot: 'slot.a',
            itemId: 'plugin.a.card',
            plugin: 'a',
            id: 'card',
            title: '卡片',
            subtitle: '一句话',
            routes: <String>['/songs'],
            inputs: <String>['demo.player.title', 'demo.song.name'],
            watched: <String>['demo.theme'],
            order: 10,
            minIntervalMs: 100,
            seq: 2,
          ),
        ),
        isFalse,
      );
    });
  });
}
