import 'dart:async';

import 'package:pluginxx_ui/pluginxx_ui.dart';
import 'package:test/test.dart';

import 'test_client.dart';

class _FakeTransport implements ContentTransport {
  final StreamController<ContentChange> controller =
      StreamController<ContentChange>.broadcast();
  final List<ContentRequest> requests = <ContentRequest>[];

  /// 非空时请求挂起，等测试放行
  Completer<void>? gate;

  @override
  Stream<ContentChange> get changes => controller.stream;

  @override
  Future<void> requestContent(ContentRequest request) async {
    requests.add(request);
    final Completer<void>? g = gate;
    if (null != g) {
      await g.future;
    }
  }

  void emit(ContentChange change) => controller.add(change);
}

class _FakeVariables implements VariableReader {
  final Map<String, Object?> values = <String, Object?>{};
  final Map<String, List<void Function()>> watchers =
      <String, List<void Function()>>{};

  @override
  Object? read(String id, SlotScope? scope) {
    if (id.startsWith('scope:')) {
      return scope?.read(id);
    }
    return values[id];
  }

  @override
  void watch(String id, void Function() onChange) {
    watchers.putIfAbsent(id, () => <void Function()>[]).add(onChange);
  }

  @override
  void unwatch(String id, void Function() onChange) {
    watchers[id]?.remove(onChange);
  }

  void set(String id, Object? value) {
    values[id] = value;
    for (final void Function() callback in List<void Function()>.of(
      watchers[id] ?? const <void Function()>[],
    )) {
      callback();
    }
  }
}

/// 内容结果里的 JSON：一份最简单的界面
Map<String, Object?> _doc(String text) => <String, Object?>{
  'blocks': <Object?>[
    <String, Object?>{'kind': 'Text', 'text': text},
  ],
};

void main() {
  setUpAll(installDemoClient);
  group('内容运行时', () {
    late SlotCatalogue slots;
    late _FakeTransport transport;
    late _FakeVariables variables;
    late ContentHub hub;

    setUp(() {
      slots = SlotCatalogue(
        specs: <SlotSpec>[
          const SlotSpec(id: 'slot.insert', kind: SlotKind.insert),
          const SlotSpec(id: 'slot.replace', kind: SlotKind.replace),
          const SlotSpec(id: 'slot.select', kind: SlotKind.selectable),
        ],
      );
      transport = _FakeTransport();
      variables = _FakeVariables();
      hub = ContentHub(
        slots: slots,
        variables: variables,
        transport: transport,
        log: (String message) {},
      );
    });

    tearDown(() {
      hub.dispose();
      transport.controller.close();
    });

    test('激活即请求一次，结果进缓存，多份按 order 排', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row2',
            plugin: 'a',
            id: 'row2',
            order: 20,
            seq: 2,
          ),
        ),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row1',
            plugin: 'a',
            id: 'row1',
            order: 10,
            seq: 1,
          ),
        ),
      );
      final SlotScope scope = hub.activate('slot.insert');
      await Future<void>.delayed(Duration.zero);
      expect(transport.requests.length, 2);
      expect(
        <String>[for (final ContentRequest r in transport.requests) r.itemId],
        containsAll(<String>['plugin.a.row1', 'plugin.a.row2']),
      );

      transport.emit(
        const ContentResultChange(
          slot: 'slot.insert',
          itemId: 'plugin.a.row2',
          rev: 1,
          json: <String, Object?>{
            'blocks': <Object?>[
              <String, Object?>{'kind': 'Text', 'text': '第二行'},
            ],
          },
        ),
      );
      transport.emit(
        const ContentResultChange(
          slot: 'slot.insert',
          itemId: 'plugin.a.row1',
          rev: 1,
          json: <String, Object?>{
            'blocks': <Object?>[
              <String, Object?>{'kind': 'Text', 'text': '第一行'},
            ],
          },
        ),
      );
      await Future<void>.delayed(Duration.zero);

      final List<ContentEntry> entries = hub.contentsOf('slot.insert');
      expect(<String>[for (final ContentEntry e in entries) e.id], <String>['row1', 'row2']);
      final UiDocument? document = hub.renderDocument(entries.first, scope);
      expect(document, isNotNull);
      expect(document!.blocks.first.text.fallback, '第一行');
      scope.dispose();
    });

    test('执行期间变量变了几次，只补一次最新 context', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row',
            plugin: 'a',
            id: 'row',
            inputs: <String>['demo.song.name'],
          ),
        ),
      );
      variables.set('demo.song.name', '第一首');
      final Completer<void> gate = Completer<void>();
      transport.gate = gate;
      final SlotScope scope = hub.activate('slot.insert');
      await Future<void>.delayed(Duration.zero);
      expect(transport.requests.length, 1);
      expect(transport.requests.first.context['demo.song.name'], '第一首');

      // 在途期间变三次
      variables.set('demo.song.name', '第二首');
      variables.set('demo.song.name', '第三首');
      variables.set('demo.song.name', '第四首');
      await Future<void>.delayed(Duration.zero);
      expect(transport.requests.length, 1, reason: '在途时不再发新请求');

      // 放行：执行完立刻补一次，用最新那份
      transport.gate = null;
      gate.complete();
      await Future<void>.delayed(Duration.zero);
      await Future<void>.delayed(Duration.zero);
      expect(transport.requests.length, 2);
      expect(transport.requests.last.context['demo.song.name'], '第四首');
      scope.dispose();
    });

    test('失败保留上一次有效内容，成功后清掉原因', () async {
      const ContentRegistration reg = ContentRegistration(
        slot: 'slot.insert',
        itemId: 'plugin.a.row',
        plugin: 'a',
        id: 'row',
      );
      transport.emit(const ContentRegistered(reg));
      final SlotScope scope = hub.activate('slot.insert');
      await Future<void>.delayed(Duration.zero);
      transport.emit(
        ContentResultChange(slot: 'slot.insert', itemId: reg.itemId, rev: 1, json: _doc('好的')),
      );
      await Future<void>.delayed(Duration.zero);
      transport.emit(
        const ContentResultChange(
          slot: 'slot.insert',
          itemId: 'plugin.a.row',
          rev: 2,
          error: '生成函数抛异常',
        ),
      );
      await Future<void>.delayed(Duration.zero);
      ContentEntry entry = hub.contentsOf('slot.insert').single;
      expect(entry.hasContent, isTrue);
      expect(entry.lastError, '生成函数抛异常');
      expect(entry.rev, 1);

      transport.emit(
        ContentResultChange(slot: 'slot.insert', itemId: reg.itemId, rev: 3, json: _doc('又好了')),
      );
      await Future<void>.delayed(Duration.zero);
      entry = hub.contentsOf('slot.insert').single;
      expect(entry.lastError, isNull);
      expect(entry.rev, 3);
      scope.dispose();
    });

    test('过期的 rev 丢掉', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row',
            plugin: 'a',
            id: 'row',
          ),
        ),
      );
      final SlotScope scope = hub.activate('slot.insert');
      await Future<void>.delayed(Duration.zero);
      transport.emit(
        const ContentResultChange(
          slot: 'slot.insert',
          itemId: 'plugin.a.row',
          rev: 5,
          json: <String, Object?>{'blocks': <Object?>[]},
        ),
      );
      transport.emit(
        const ContentResultChange(
          slot: 'slot.insert',
          itemId: 'plugin.a.row',
          rev: 4,
          json: <String, Object?>{'blocks': <Object?>[]},
        ),
      );
      await Future<void>.delayed(Duration.zero);
      expect(hub.contentsOf('slot.insert').single.rev, 5);
      scope.dispose();
    });

    test('按 id 要求刷新只影响指定那一条', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row1',
            plugin: 'a',
            id: 'row1',
          ),
        ),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row2',
            plugin: 'a',
            id: 'row2',
          ),
        ),
      );
      final SlotScope scope = hub.activate('slot.insert');
      await Future<void>.delayed(Duration.zero);
      expect(transport.requests.length, 2);
      hub.requestUpdate('slot.insert', <String>['plugin.a.row2'], 'a');
      await Future<void>.delayed(Duration.zero);
      expect(transport.requests.length, 3);
      expect(transport.requests.last.id, 'row2');
      scope.dispose();
    });

    test('replace 只请求生效那份（order 最小）', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.replace',
            itemId: 'plugin.a.late',
            plugin: 'a',
            id: 'late',
            order: 20,
          ),
        ),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.replace',
            itemId: 'plugin.a.first',
            plugin: 'a',
            id: 'first',
            order: 10,
          ),
        ),
      );
      // 注册事件是异步投递的：等它们进注册表再激活
      await Future<void>.delayed(Duration.zero);
      final SlotScope scope = hub.activate('slot.replace');
      await Future<void>.delayed(Duration.zero);
      expect(<String>[for (final ContentRequest r in transport.requests) r.id], <String>['first']);
      expect(hub.contentsOf('slot.replace').length, 1);
      scope.dispose();
    });

    test('selectable 只渲染选中那份', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.select',
            itemId: 'plugin.a.s1',
            plugin: 'a',
            id: 's1',
          ),
        ),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.select',
            itemId: 'plugin.a.s2',
            plugin: 'a',
            id: 's2',
          ),
        ),
      );
      final SlotScope scope = hub.activate('slot.select');
      await Future<void>.delayed(Duration.zero);
      expect(hub.contentsOf('slot.select'), isEmpty, reason: '还没选');

      hub.setSelected('slot.select', 'plugin.a.s2');
      await Future<void>.delayed(Duration.zero);
      expect(<String>[for (final ContentEntry e in hub.contentsOf('slot.select')) e.id], <String>['s2']);
      expect(<String>[for (final ContentRequest r in transport.requests) r.id], <String>['s2']);
      scope.dispose();
    });

    test('嵌套：深度上限与循环都返回不可用的作用域', () {
      const SlotSpec pluginSlot = SlotSpec(
        id: 'plugin.a.ui.nested',
        kind: SlotKind.insert,
        owner: 'a',
      );
      slots.put(pluginSlot);
      final SlotScope root = hub.activate('slot.insert');
      final SlotScope child = hub.activate('plugin.a.ui.nested', parent: root);
      expect(child.valid, isTrue);
      final SlotScope again = hub.activate('plugin.a.ui.nested', parent: child);
      expect(again.valid, isFalse, reason: '祖先链里已经有了');
      // 深度：root(1) → nested(2) → l2(3) → l3(4) → l4(5) 不合法
      SlotScope deep = child;
      slots.put(
        const SlotSpec(id: 'plugin.a.ui.l2', kind: SlotKind.insert, owner: 'a'),
      );
      slots.put(
        const SlotSpec(id: 'plugin.a.ui.l3', kind: SlotKind.insert, owner: 'a'),
      );
      slots.put(
        const SlotSpec(id: 'plugin.a.ui.l4', kind: SlotKind.insert, owner: 'a'),
      );
      for (int i = 2; i <= 3; i++) {
        deep = hub.activate('plugin.a.ui.l$i', parent: deep);
        expect(deep.valid, isTrue, reason: '第 $i 层（深度 ${deep.depth}）');
      }
      final SlotScope tooDeep = hub.activate('plugin.a.ui.l4', parent: deep);
      expect(tooDeep.valid, isFalse);
      expect(tooDeep.depth, 5);
      root.dispose();
      child.dispose();
    });

    test('作用域变量通过作用域链读，嵌套也能读到外层的', () async {
      slots.put(
        const SlotSpec(
          id: 'plugin.a.ui.inner',
          kind: SlotKind.insert,
          owner: 'a',
        ),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row',
            plugin: 'a',
            id: 'row',
            inputs: <String>['scope:demo.songlist.name', 'scope:demo.slot.args'],
          ),
        ),
      );
      final SlotScope root = hub.activate(
        'slot.insert',
        values: <String, Object?>{'scope:demo.songlist.name': '我的歌单'},
      );
      final SlotScope inner = hub.activate(
        'plugin.a.ui.inner',
        parent: root,
        args: <String, Object?>{'rowId': 'abc'},
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'plugin.a.ui.inner',
            itemId: 'plugin.b.extra',
            plugin: 'b',
            id: 'extra',
            inputs: <String>['scope:demo.songlist.name', 'scope:demo.slot.args'],
          ),
        ),
      );
      await Future<void>.delayed(Duration.zero);
      final ContentRequest request = transport.requests.last;
      expect(request.itemId, 'plugin.b.extra');
      expect(request.context['scope:demo.songlist.name'], '我的歌单');
      expect(
        request.context['scope:demo.slot.args'],
        <String, Object?>{'rowId': 'abc'},
      );
      root.dispose();
      inner.dispose();
    });

    test('变量变化：重渲染用新值，并且再请求一次结构', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row',
            plugin: 'a',
            id: 'row',
            inputs: <String>['demo.song.name'],
          ),
        ),
      );
      variables.set('demo.song.name', '第一首');
      final SlotScope scope = hub.activate('slot.insert');
      await Future<void>.delayed(Duration.zero);
      transport.emit(
        const ContentResultChange(
          slot: 'slot.insert',
          itemId: 'plugin.a.row',
          rev: 1,
          json: <String, Object?>{
            'blocks': <Object?>[
              <String, Object?>{
                'kind': 'Text',
                'text': '{demo.song.name}',
              },
            ],
          },
        ),
      );
      await Future<void>.delayed(Duration.zero);
      ContentEntry entry = hub.contentsOf('slot.insert').single;
      expect(hub.renderDocument(entry, scope)!.blocks.first.text.fallback, '第一首');

      variables.set('demo.song.name', '第二首');
      await Future<void>.delayed(Duration.zero);
      entry = hub.contentsOf('slot.insert').single;
      expect(entry.rev, 1, reason: '变量变化不改 rev');
      expect(hub.renderDocument(entry, scope)!.blocks.first.text.fallback, '第二首');
      expect(transport.requests.length, 2, reason: '同时请求了一次新的结构');
      expect(transport.requests.last.context['demo.song.name'], '第二首');
      scope.dispose();
    });

    test('默认管线按文档的广播表求值表达式与变量', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row',
            plugin: 'a',
            id: 'row',
            inputs: <String>['demo.song.name'],
          ),
        ),
      );
      variables.set('demo.song.name', '夜曲');
      final SlotScope scope = hub.activate('slot.insert');
      await Future<void>.delayed(Duration.zero);
      transport.emit(
        const ContentResultChange(
          slot: 'slot.insert',
          itemId: 'plugin.a.row',
          rev: 1,
          json: <String, Object?>{
            'broadcasts': <String, Object?>{'title': 'demo.song.name'},
            'blocks': <Object?>[
              <String, Object?>{
                'kind': 'Text',
                'text': <String, Object?>{r'$bind': 'title'},
              },
              <String, Object?>{
                'kind': 'Text',
                'text': <String, Object?>{'var': 'demo.song.name'},
              },
            ],
          },
        ),
      );
      await Future<void>.delayed(Duration.zero);
      final ContentEntry entry = hub.contentsOf('slot.insert').single;
      final UiDocument doc = hub.renderDocument(entry, scope)!;
      expect(doc.blocks.length, 2);
      expect(doc.blocks[0].text.fallback, '夜曲');
      expect(doc.blocks[1].text.fallback, '夜曲');
      scope.dispose();
    });

    test('refsOf 取回最近结果的引用集', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row',
            plugin: 'a',
            id: 'row',
          ),
        ),
      );
      final SlotScope scope = hub.activate('slot.insert');
      await Future<void>.delayed(Duration.zero);
      expect(hub.refsOf('plugin.a.row'), isNull, reason: '还没结果时没有引用集');
      transport.emit(
        const ContentResultChange(
          slot: 'slot.insert',
          itemId: 'plugin.a.row',
          rev: 1,
          json: <String, Object?>{
            'broadcasts': <String, Object?>{'title': 'demo.song.name'},
            'blocks': <Object?>[
              <String, Object?>{
                'kind': 'Text',
                'text': <String, Object?>{r'$bind': 'title'},
              },
            ],
          },
        ),
      );
      await Future<void>.delayed(Duration.zero);
      final ValueRefs? refs = hub.refsOf('plugin.a.row');
      expect(refs, isNotNull);
      expect(refs!.all, <String>['demo.song.name']);
      expect(refs.live, <String>['demo.song.name']);
      expect(hub.refsOf('plugin.a.none'), isNull, reason: '不存在的名字没有引用集');
      transport.emit(
        const ContentUnregistered(slot: 'slot.insert', itemId: 'plugin.a.row'),
      );
      await Future<void>.delayed(Duration.zero);
      expect(hub.refsOf('plugin.a.row'), isNull, reason: '注销后没有引用集');
      scope.dispose();
    });

    test('注销一条内容不影响同槽位的其它内容', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row1',
            plugin: 'a',
            id: 'row1',
          ),
        ),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row2',
            plugin: 'a',
            id: 'row2',
          ),
        ),
      );
      final SlotScope scope = hub.activate('slot.insert');
      await Future<void>.delayed(Duration.zero);
      transport.emit(
        const ContentResultChange(
          slot: 'slot.insert',
          itemId: 'plugin.a.row1',
          rev: 1,
          json: <String, Object?>{'blocks': <Object?>[]},
        ),
      );
      await Future<void>.delayed(Duration.zero);
      transport.emit(
        const ContentUnregistered(slot: 'slot.insert', itemId: 'plugin.a.row1'),
      );
      await Future<void>.delayed(Duration.zero);
      final List<ContentEntry> entries = hub.contentsOf('slot.insert');
      expect(entries.length, 1);
      expect(entries.single.id, 'row2');
      scope.dispose();
    });

    test('插件卸载清掉它的内容与槽位', () async {
      transport.emit(
        const SlotDeclared(
          SlotSpec(id: 'plugin.a.ui.nested', kind: SlotKind.insert, owner: 'a'),
        ),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row',
            plugin: 'a',
            id: 'row',
          ),
        ),
      );
      final SlotScope scope = hub.activate('slot.insert');
      await Future<void>.delayed(Duration.zero);
      transport.emit(const PluginDetached('a'));
      await Future<void>.delayed(Duration.zero);
      expect(hub.contentsOf('slot.insert'), isEmpty);
      expect(slots.contains('plugin.a.ui.nested'), isFalse);
      scope.dispose();
    });

    test('取消激活保留缓存，重新激活复用', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row',
            plugin: 'a',
            id: 'row',
          ),
        ),
      );
      final SlotScope first = hub.activate('slot.insert');
      await Future<void>.delayed(Duration.zero);
      transport.emit(
        const ContentResultChange(
          slot: 'slot.insert',
          itemId: 'plugin.a.row',
          rev: 1,
          json: <String, Object?>{'blocks': <Object?>[]},
        ),
      );
      await Future<void>.delayed(Duration.zero);
      first.dispose();
      expect(hub.isActive('slot.insert'), isFalse);
      expect(hub.contentsOf('slot.insert').single.hasContent, isTrue);
      final SlotScope second = hub.activate('slot.insert');
      await Future<void>.delayed(Duration.zero);
      expect(transport.requests.length, 2, reason: '激活总是请求一次');
      second.dispose();
    });

    test('可选样式：未选中的内容也能按 id 查到，选中值写全名或短 id 都认', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.select',
            itemId: 'plugin.a.same',
            plugin: 'a',
            id: 'same',
            seq: 1,
          ),
        ),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.select',
            itemId: 'plugin.b.same',
            plugin: 'b',
            id: 'same',
            seq: 2,
          ),
        ),
      );
      await Future<void>.delayed(Duration.zero);
      // 两个插件用了同一个短 id：只能按全名查
      expect(hub.entryOf('slot.select', 'plugin.a.same')?.plugin, 'a');
      expect(hub.entryOf('slot.select', 'plugin.b.same')?.plugin, 'b');
      expect(hub.entryOf('slot.select', 'same'), isNull, reason: '不再接受短 id');
      hub.setSelected('slot.select', 'plugin.b.same');
      expect(
        <String>[
          for (final ContentEntry entry in hub.contentsOf('slot.select'))
            entry.itemId,
        ],
        <String>['plugin.b.same'],
      );
      // 短 id 不再当作选中值：分不清是哪个插件的
      hub.setSelected('slot.select', 'same');
      expect(hub.contentsOf('slot.select'), isEmpty);
    });

    test('页面背景适用的路由写在注册里，不用客户端另外告诉', () async {
      slots.put(
        const SlotSpec(id: 'slot.bg', kind: SlotKind.pageBackground),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.bg',
            itemId: 'plugin.a.all',
            plugin: 'a',
            id: 'all',
            seq: 1,
          ),
        ),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.bg',
            itemId: 'plugin.a.songs',
            plugin: 'a',
            id: 'songs',
            routes: <String>['/songs'],
            seq: 2,
          ),
        ),
      );
      hub.setRoute('slot.bg', '/songs');
      final SlotScope scope = hub.activate('slot.bg');
      await Future<void>.delayed(Duration.zero);
      expect(hub.contentsOf('slot.bg').single.id, 'songs');
      hub.setRoute('slot.bg', '/setting');
      expect(hub.contentsOf('slot.bg').single.id, 'all');
      // 重新注册时不再写路由 = 回到"所有页面"
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.bg',
            itemId: 'plugin.a.songs',
            plugin: 'a',
            id: 'songs',
            seq: 2,
          ),
        ),
      );
      await Future<void>.delayed(Duration.zero);
      expect(hub.contentsOf('slot.bg').single.id, 'songs');
      scope.dispose();
    });

    test('页面背景按路由取舍：写了路由的优先，同一优先级最新注册的生效', () async {
      slots.put(
        const SlotSpec(id: 'slot.bg', kind: SlotKind.pageBackground),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.bg',
            itemId: 'plugin.a.all',
            plugin: 'a',
            id: 'all',
            seq: 1,
          ),
        ),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.bg',
            itemId: 'plugin.a.songs',
            plugin: 'a',
            id: 'songs',
            routes: <String>['/songs'],
            seq: 2,
          ),
        ),
      );
      await Future<void>.delayed(Duration.zero);
      hub.setRoute('slot.bg', '/songs');
      final SlotScope scope = hub.activate('slot.bg');
      await Future<void>.delayed(Duration.zero);
      expect(hub.contentsOf('slot.bg').single.id, 'songs');
      hub.setRoute('slot.bg', '/setting');
      expect(hub.contentsOf('slot.bg').single.id, 'all');
      scope.dispose();
    });

    test('只关心指定内容：只请求那一份，其它那份的变量不订阅', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row1',
            plugin: 'a',
            id: 'row1',
            inputs: <String>['demo.player.title'],
            seq: 1,
          ),
        ),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row2',
            plugin: 'a',
            id: 'row2',
            inputs: <String>['demo.player.artist'],
            seq: 2,
          ),
        ),
      );
      final SlotScope scope = hub.activate(
        'slot.insert',
        ids: <String>['plugin.a.row2'],
      );
      await Future<void>.delayed(Duration.zero);
      expect(
        <String>[for (final ContentRequest r in transport.requests) r.itemId],
        <String>['plugin.a.row2'],
      );
      expect(
        hub.registrationsOf('slot.insert').length,
        2,
        reason: '注册表照样有两份，只是没请求另一份',
      );
      expect(scope.onlyIds, <String>{'plugin.a.row2'});

      final int before = transport.requests.length;
      variables.set('demo.player.title', '别的歌');
      await Future<void>.delayed(Duration.zero);
      expect(transport.requests.length, before, reason: '没要的那一份的变量不订阅');

      variables.set('demo.player.artist', '新歌手');
      await Future<void>.delayed(Duration.zero);
      expect(
        <String>[
          for (final ContentRequest r in transport.requests.skip(before))
            r.itemId,
        ],
        <String>['plugin.a.row2'],
      );
      scope.dispose();
    });

    test('同名短 id：只能按全名分别寻址', () async {
      // 两个插件在同一个槽位上都叫 `card`（页面 / 浮层就是这样）：
      // 只写短 id 分不清是哪一份，所以内容寻址一律用全名。
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.card',
            plugin: 'a',
            id: 'card',
            seq: 1,
          ),
        ),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.b.card',
            plugin: 'b',
            id: 'card',
            seq: 2,
          ),
        ),
      );
      await Future<void>.delayed(Duration.zero);
      for (final String plugin in <String>['a', 'b']) {
        transport.emit(
          ContentResultChange(
            slot: 'slot.insert',
            itemId: 'plugin.$plugin.card',
            rev: 1,
            json: _doc('插件 $plugin'),
          ),
        );
        await Future<void>.delayed(Duration.zero);
      }

      expect(hub.entryOf('slot.insert', 'plugin.b.card')?.plugin, 'b');
      expect(hub.entryOf('slot.insert', 'card'), isNull, reason: '短 id 不再接受');

      final int before = transport.requests.length;
      final SlotScope scope = hub.activate(
        'slot.insert',
        ids: <String>['plugin.b.card'],
      );
      await Future<void>.delayed(Duration.zero);
      expect(
        <String>[
          for (final ContentRequest request in transport.requests.skip(before))
            request.itemId,
        ],
        <String>['plugin.b.card'],
        reason: '写全名时不要连带请求另一个插件的同名内容',
      );
      expect(hub.contentsOf('slot.insert').length, 2);
      scope.dispose();
    });

    test('可选样式的选中值写全名才能请求到', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.select',
            itemId: 'plugin.a.style1',
            plugin: 'a',
            id: 'style1',
            seq: 1,
          ),
        ),
      );
      final SlotScope scope = hub.activate('slot.select');
      await Future<void>.delayed(Duration.zero);
      expect(transport.requests, isEmpty, reason: '没有选中时 selectable 不请求');

      hub.setSelected('slot.select', 'plugin.a.style1');
      await Future<void>.delayed(Duration.zero);
      expect(
        <String>[for (final ContentRequest r in transport.requests) r.itemId],
        <String>['plugin.a.style1'],
        reason: '样式选择存的是全名（`plugin.<插件 id>.<短 id>`），要能对上',
      );
      scope.dispose();
    });

    test('同一个槽位先后两个挂载点各要一份：两份都会被请求', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row1',
            plugin: 'a',
            id: 'row1',
            seq: 1,
          ),
        ),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row2',
            plugin: 'a',
            id: 'row2',
            seq: 2,
          ),
        ),
      );
      final SlotScope first = hub.activate(
        'slot.insert',
        ids: <String>['plugin.a.row1'],
      );
      await Future<void>.delayed(Duration.zero);
      final SlotScope second = hub.activate(
        'slot.insert',
        ids: <String>['plugin.a.row2'],
      );
      await Future<void>.delayed(Duration.zero);
      expect(
        <String>[for (final ContentRequest r in transport.requests) r.itemId],
        containsAll(<String>['plugin.a.row1', 'plugin.a.row2']),
      );
      first.dispose();
      second.dispose();
    });

    test('退订只退自己订阅过的变量，别的槽位还在用的照旧收到通知', () async {
      slots.put(const SlotSpec(id: 'slot.other', kind: SlotKind.insert));
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row',
            plugin: 'a',
            id: 'row',
            inputs: <String>['demo.player.title'],
          ),
        ),
      );
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.other',
            itemId: 'plugin.a.other',
            plugin: 'a',
            id: 'other',
            inputs: <String>['demo.player.title'],
          ),
        ),
      );
      final SlotScope first = hub.activate('slot.insert');
      final SlotScope second = hub.activate('slot.other');
      await Future<void>.delayed(Duration.zero);

      first.dispose();
      final int before = transport.requests.length;
      variables.set('demo.player.title', '第一首');
      await Future<void>.delayed(Duration.zero);
      expect(
        <String>[
          for (final ContentRequest r in transport.requests.skip(before))
            r.itemId,
        ],
        <String>['plugin.a.other'],
        reason: '同一个变量别的槽位还在用，退订不能把它撤掉',
      );

      second.dispose();
      final int after = transport.requests.length;
      variables.set('demo.player.title', '第二首');
      await Future<void>.delayed(Duration.zero);
      expect(transport.requests.length, after, reason: '都取消激活了，不再订阅变量');
    });

    test('entryOf / registrationOf 按 id 取，title 与 subtitle 原样保留', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row',
            plugin: 'a',
            id: 'row',
            title: '歌曲信息',
            subtitle: '在歌曲操作里加一行',
          ),
        ),
      );
      await Future<void>.delayed(Duration.zero);
      expect(hub.registrationOf('slot.insert', 'plugin.a.row')?.title, '歌曲信息');
      expect(
        hub.registrationOf('slot.insert', 'plugin.a.row')?.subtitle,
        '在歌曲操作里加一行',
      );
      expect(
        hub.registrationOf('slot.insert', 'plugin.a.row')?.depict,
        '在歌曲操作里加一行',
        reason: '旧名读到的仍是同一份',
      );
      expect(hub.registrationOf('slot.insert', 'nope'), isNull);
      expect(hub.entryOf('slot.insert', 'plugin.a.row')?.itemId, 'plugin.a.row');
      expect(hub.entryOf('slot.insert', 'row'), isNull, reason: '短 id 不再接受');
      expect(hub.entryOf('slot.insert', 'nope'), isNull);
    });

    test('作用域变了重新渲染，同一个作用域复用文档', () async {
      transport.emit(
        const ContentRegistered(
          ContentRegistration(
            slot: 'slot.insert',
            itemId: 'plugin.a.row',
            plugin: 'a',
            id: 'row',
          ),
        ),
      );
      final SlotScope root = hub.activate(
        'slot.insert',
        args: <String, Object?>{'tool': 'a'},
      );
      await Future<void>.delayed(Duration.zero);
      transport.emit(
        ContentResultChange(
          slot: 'slot.insert',
          itemId: 'plugin.a.row',
          rev: 1,
          json: _doc('A'),
        ),
      );
      await Future<void>.delayed(Duration.zero);
      final ContentEntry entry = hub.contentsOf('slot.insert').single;
      final UiDocument? first = hub.renderDocument(entry, root);
      final UiDocument? again = hub.renderDocument(entry, root);
      expect(identical(first, again), isTrue, reason: '同一个作用域复用文档');

      final SlotScope other = hub.activate(
        'slot.insert',
        args: <String, Object?>{'tool': 'b'},
      );
      await Future<void>.delayed(Duration.zero);
      final UiDocument? second = hub.renderDocument(entry, other);
      expect(identical(first, second), isFalse, reason: '作用域变了要重新渲染');

      other.dispose();
      root.dispose();
    });
  });
}

