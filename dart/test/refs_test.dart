// 自动收集一份界面引用到的值：与 C++ 侧 collectValueRefs 同一套规则
import 'package:pluginxx_ui/pluginxx_ui.dart';
import 'package:test/test.dart';

import 'test_client.dart';

void main() {
  setUpAll(installDemoClient);

  group('广播表', () {
    test('顶层 broadcasts 的字符串对', () {
      final Map<String, String> table = broadcastTableOfJson(<String, Object?>{
        'broadcasts': <String, Object?>{'theme': 'plugin.a.theme', 'bad': 3, 'empty': ''},
        'blocks': <Object?>[],
      });
      expect(table, <String, String>{'theme': 'plugin.a.theme'});
    });

    test('旧键 vars 也认', () {
      expect(
        broadcastTableOfJson(<String, Object?>{
          'vars': <String, Object?>{'theme': 'plugin.a.theme'},
        }),
        <String, String>{'theme': 'plugin.a.theme'},
      );
    });

    test('不是对象给空表', () {
      expect(broadcastTableOfJson('nope'), isEmpty);
      expect(broadcastTableOfJson(null), isEmpty);
    });
  });

  group('引用收集', () {
    test('var 与插值都算 live', () {
      final ValueRefs refs = collectValueRefs(<String, Object?>{
        'name': <String, Object?>{'var': 'plugin.a.title'},
        'text': '第 {plugin.a.index} 首',
      });
      expect(refs.all, <String>['plugin.a.index', 'plugin.a.title']);
      expect(refs.live, <String>['plugin.a.index', 'plugin.a.title']);
    });

    test(r'$bind 的短名按广播表换成 id', () {
      final Object? json = <String, Object?>{
        'broadcasts': <String, Object?>{'theme': 'plugin.a.theme'},
        'note': <String, Object?>{r'$bind': 'theme'},
      };
      final ValueRefs refs = collectValueRefs(json, broadcastTableOfJson(json));
      expect(refs.all, <String>['plugin.a.theme']);
      expect(refs.live, <String>['plugin.a.theme']);
    });

    test(r'$bind 的 follow: false 只取值不触发重画', () {
      final Object? json = <String, Object?>{
        'broadcasts': <String, Object?>{'theme': 'plugin.a.theme'},
        'skin': <String, Object?>{
          r'$bind': <String, Object?>{'expr': 'theme', 'follow': false},
        },
      };
      final ValueRefs refs = collectValueRefs(json, broadcastTableOfJson(json));
      expect(refs.all, <String>['plugin.a.theme']);
      expect(refs.live, isEmpty);
    });

    test('每帧节点的 name 与 source 只进 all', () {
      final ValueRefs refs = collectValueRefs(<String, Object?>{
        'volume': <String, Object?>{
          'kind': 'smooth',
          'source': 'plugin.a.volume',
          'name': 'plugin.a.other',
          'of': 0,
        },
      });
      expect(refs.all, <String>['plugin.a.other', 'plugin.a.volume']);
      expect(refs.live, isEmpty);
    });

    test('作用域值、认不出的名字、local / payload 不算引用', () {
      final ValueRefs refs = collectValueRefs(<String, Object?>{
        'broadcasts': <String, Object?>{},
        'a': <String, Object?>{r'$bind': 'local'},
        'b': <String, Object?>{r'$bind': 'payload'},
        'c': <String, Object?>{r'$bind': 'args.title'},
        'd': <String, Object?>{'var': 'scope:demo.song.name'},
        'e': '第 {song.index} 首',
        'f': <String, Object?>{'var': 'plugin.a.value', 'default': '默认'},
      });
      expect(refs.all, <String>['plugin.a.value']);
      expect(refs.live, <String>['plugin.a.value']);
    });

    test('转义的花括号不当插值', () {
      final ValueRefs refs = collectValueRefs(<String, Object?>{
        'text': r'\{plugin.a.value} 与 {plugin.a.real}',
      });
      expect(refs.all, <String>['plugin.a.real']);
    });

    test('没有引用时给空', () {
      final ValueRefs refs = collectValueRefs(<String, Object?>{
        'blocks': <Object?>[
          <String, Object?>{'kind': 'Text', 'text': 'ok'},
        ],
      });
      expect(refs.isEmpty, isTrue);
    });
  });
}
