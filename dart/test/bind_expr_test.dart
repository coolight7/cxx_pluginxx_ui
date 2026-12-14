// 绑定表达式与 `$bind` 求值：
// - 表达式用例来自 `fixtures/bind-expr.json`（C++ 的 tests/test_expr.cpp 跑同一份）
// - `applyBinds` 的用例在这里就地写（纯 JSON 变换，与解析无关）
import 'dart:convert';
import 'dart:io';

import 'package:pluginxx_ui/pluginxx_ui.dart';
import 'package:test/test.dart';

/// 期望值与算出值的深度比较（数字按数值比，忽略 3 与 3.0 的差别）
void expectSameValue(UiExprValue actual, UiExprValue expected, String reason) {
  expect(actual.kind, expected.kind, reason: '$reason（形态不同）');
  switch (expected.kind) {
    case UiExprKind.nullValue:
      return;
    case UiExprKind.boolean:
      expect(actual.asBool, expected.asBool, reason: '$reason（布尔值不同）');
    case UiExprKind.number:
      expect(actual.asNumber, expected.asNumber, reason: '$reason（数字不同）');
    case UiExprKind.string:
      expect(actual.asString, expected.asString, reason: '$reason（文本不同）');
    case UiExprKind.array:
      expect(
        actual.items.length,
        expected.items.length,
        reason: '$reason（数组长度不同）',
      );
      for (int i = 0; i < expected.items.length; ++i) {
        expectSameValue(actual.items[i], expected.items[i], '$reason[$i]');
      }
    case UiExprKind.object:
      expect(
        actual.members.length,
        expected.members.length,
        reason: '$reason（成员数不同）',
      );
      for (final String key in expected.members.keys) {
        expectSameValue(
          actual.at(key),
          expected.members[key]!,
          '$reason.$key',
        );
      }
  }
}

void main() {
  final File fixture = File('../fixtures/bind-expr.json');
  final Map<String, Object?> json =
      (jsonDecode(fixture.readAsStringSync()) as Map).cast<String, Object?>();
  final List<Object?> cases = json['cases']! as List<Object?>;

  group('表达式', () {
    for (final Object? raw in cases) {
      final Map<String, Object?> item = (raw as Map).cast<String, Object?>();
      final String name = item['name']! as String;
      final String expr = item['expr']! as String;
      final bool wantsError = item['error'] == true;
      final Map<String, Object?> vars =
          (item['vars'] as Map?)?.cast<String, Object?>() ??
          const <String, Object?>{};
      test(name, () {
        String? error;
        final UiExpr parsed = UiExpr.parse(expr, onError: (String text) {
          error = text;
        });
        if (wantsError) {
          expect(parsed.valid, isFalse, reason: '这条应该解析失败');
          expect(error, isNotNull, reason: '解析失败时要给原因');
          expect(parsed.eval(vars).isNull, isTrue, reason: '解析失败求值为空');
          return;
        }
        expect(parsed.valid, isTrue, reason: '$name 解析失败：$error');
        expectSameValue(
          parsed.eval(vars),
          UiExprValue.fromJson(item['value']),
          name,
        );
      });
    }
  });

  group('表达式引用', () {
    test('顶层名字排序去重', () {
      final UiExpr expr = UiExpr.parse('b + a + b.c + len(d)');
      expect(expr.valid, isTrue);
      expect(expr.rootNames, <String>['a', 'b', 'd']);
    });

    test('空的表达式算语法错', () {
      expect(UiExpr.parse('').valid, isFalse);
      expect(UiExpr.parse('   ').valid, isFalse);
    });
  });

  group('applyBinds', () {
    test('最简写法：求值写回', () {
      final ApplyBindsResult result = applyBinds(
        <String, Object?>{
          'kind': 'Text',
          'text': <String, Object?>{r'$bind': 'count + 1'},
        },
        <String, Object?>{'count': 2},
      );
      expect(
        result.value,
        <String, Object?>{'kind': 'Text', 'text': 3},
      );
      expect(result.refs, <String>['count']);
      expect(result.missing, isEmpty);
      expect(result.problems, isEmpty);
    });

    test('取不到值用 default', () {
      final ApplyBindsResult result = applyBinds(
        <String, Object?>{
          r'$bind': <String, Object?>{'expr': 'nope.x', 'default': '—'},
        },
        const <String, Object?>{},
      );
      expect(result.value, '—');
      expect(result.missing, <String>['nope']);
    });

    test('旧键 fallback 仍能读', () {
      final ApplyBindsResult result = applyBinds(
        <String, Object?>{
          r'$bind': <String, Object?>{'expr': 'nope', 'fallback': 0},
        },
        const <String, Object?>{},
      );
      expect(result.value, 0);
    });

    test('表达式有错时用 default 并记一条问题', () {
      final ApplyBindsResult result = applyBinds(
        <String, Object?>{
          r'$bind': <String, Object?>{'expr': '1 +', 'default': false},
        },
        const <String, Object?>{},
      );
      expect(result.value, false);
      expect(result.problems.length, 1);
    });

    test('客户端不支持时只铺 default', () {
      final ApplyBindsResult result = applyBinds(
        <String, Object?>{
          r'$bind': <String, Object?>{'expr': 'count', 'default': 0},
        },
        <String, Object?>{'count': 9},
        enabled: false,
      );
      expect(result.value, 0);
      expect(result.refs, isEmpty);
    });

    test('列表里的每一项都求值', () {
      final ApplyBindsResult result = applyBinds(
        <Object?>[
          <String, Object?>{'text': <String, Object?>{r'$bind': 'a'}},
          <String, Object?>{r'$bind': 'a * 2'},
        ],
        <String, Object?>{'a': 4},
      );
      expect(result.value, <Object?>[
        <String, Object?>{'text': 4},
        8,
      ]);
    });

    test('每帧值的节点原样保留', () {
      final Map<String, Object?> node = <String, Object?>{
        'kind': 'lfo',
        'periodMs': 1000,
      };
      final ApplyBindsResult result = applyBinds(
        <String, Object?>{'width': node},
        const <String, Object?>{},
      );
      expect(result.value, <String, Object?>{'width': node});
    });

    test('follow: false 也进引用表（只是不触发重算）', () {
      final ApplyBindsResult result = applyBinds(
        <String, Object?>{
          r'$bind': <String, Object?>{'expr': 'a + b', 'follow': false},
        },
        <String, Object?>{'a': 1, 'b': 2},
      );
      expect(result.value, 3);
      expect(result.refs, <String>['a', 'b']);
    });

    test('认不出的写法记一条问题', () {
      final ApplyBindsResult result = applyBinds(
        <String, Object?>{r'$bind': 42},
        const <String, Object?>{},
      );
      expect(result.value, isNull);
      expect(result.problems.length, 1);
    });

    test('带点的变量 id 按点铺成嵌套对象', () {
      final ApplyBindsResult result = applyBinds(
        <String, Object?>{
          'text': <String, Object?>{r'$bind': 'musicxx.song.name'},
        },
        <String, Object?>{'musicxx.song.name': '夜曲'},
      );
      expect(result.value, <String, Object?>{'text': '夜曲'});
      expect(result.missing, isEmpty);
    });

    test('同一前缀的对象与更长的 id 合并', () {
      final ApplyBindsResult result = applyBinds(
        <String, Object?>{r'$bind': 'a.x + a.y'},
        <String, Object?>{
          'a': <String, Object?>{'x': 1},
          'a.y': 2,
        },
      );
      expect(result.value, 3);
    });
    test('给了广播表时短名按表换成广播 id', () {
      final ApplyBindsResult result = applyBinds(
        <String, Object?>{
          r'$bind': 'vol * 2',
        },
        <String, Object?>{'plugin.demo.vol': 5},
        broadcasts: <String, String>{'vol': 'plugin.demo.vol'},
      );
      expect(result.value, 10);
      expect(result.refs, <String>['plugin.demo.vol']);
      expect(result.missing, isEmpty);
    });

    test('短名取不到值时缺的名字记在广播 id 上', () {
      final ApplyBindsResult result = applyBinds(
        <String, Object?>{r'$bind': 'vol'},
        const <String, Object?>{},
        broadcasts: <String, String>{'vol': 'plugin.demo.vol'},
      );
      expect(result.value, isNull);
      expect(result.missing, <String>['plugin.demo.vol']);
      expect(result.refs, <String>['plugin.demo.vol']);
    });

    test(r'先求 $bind 再绑 var：default 里可以写 var', () {
      final ApplyBindsResult bound = applyBinds(
        <String, Object?>{
          'text': <String, Object?>{
            r'$bind': <String, Object?>{
              'expr': 'nope',
              'default': <String, Object?>{'var': 'title'},
            },
          },
        },
        const <String, Object?>{},
      );
      final BindResult result = bindVariables(bound.value, <String, Object?>{
        'title': '夜曲',
      });
      expect(result.value, <String, Object?>{'text': '夜曲'});
      expect(result.missing, isEmpty);
    });
  });

  group('hasValuePositions', () {
    test('没有值位置', () {
      expect(
        hasValuePositions(<String, Object?>{
          'blocks': <Object?>[
            <String, Object?>{'kind': 'Text', 'text': 'ok'},
          ],
        }),
        isFalse,
      );
    });

    test(r'$bind / var / 值 id 插值算有，普通占位不算', () {
      expect(hasValuePositions(<String, Object?>{'a': <String, Object?>{r'$bind': '1'}}), isTrue);
      expect(
        hasValuePositions(<String, Object?>{
          'a': <String, Object?>{'var': 'plugin.demo.x'},
        }),
        isTrue,
      );
      expect(hasValuePositions(<String, Object?>{'a': '共 {plugin.demo.n} 首'}), isTrue);
      expect(hasValuePositions(<String, Object?>{'a': '共 {n} 首'}), isFalse);
    });
  });

  group('applyValues', () {
    test(r'先 $bind 再 var，合并 missing 与 refs', () {
      final ApplyValuesResult result = applyValues(
        <String, Object?>{
          'broadcasts': <String, Object?>{'state': 'plugin.demo.state'},
          'note': <String, Object?>{r'$bind': 'state'},
          'name': <String, Object?>{'var': 'plugin.demo.name'},
          'text': '第 {plugin.demo.index} 首',
        },
        <String, Object?>{
          'plugin.demo.state': 'playing',
          'plugin.demo.name': '夜曲',
        },
        broadcasts: <String, String>{'state': 'plugin.demo.state'},
      );
      expect(result.value, <String, Object?>{
        'broadcasts': <String, Object?>{'state': 'plugin.demo.state'},
        'note': 'playing',
        'name': '夜曲',
        'text': '第  首',
      });
      expect(result.refs, <String>['plugin.demo.state']);
      expect(result.missing, <String>['plugin.demo.index']);
      expect(result.problems, isEmpty);
    });

    test('表达式语法错时用 default 并记一条问题', () {
      final ApplyValuesResult result = applyValues(
        <String, Object?>{
          'n': <String, Object?>{
            r'$bind': <String, Object?>{'expr': '1 +', 'default': 0},
          },
        },
        const <String, Object?>{},
      );
      expect(result.value, <String, Object?>{'n': 0});
      expect(result.problems.length, 1);
    });
  });

  group('applyDocumentValues', () {
    test('没有值位置时原样返回（广播表留着）', () {
      final Object? raw = <String, Object?>{
        'broadcasts': <String, Object?>{'vol': 'plugin.demo.vol'},
        'blocks': <Object?>[
          <String, Object?>{'kind': 'Text', 'text': '5'},
        ],
      };
      final ApplyValuesResult result = applyDocumentValues(
        raw,
        const <String, Object?>{},
      );
      expect(identical(result.value, raw), isTrue);
      expect(result.missing, isEmpty);
      expect(result.refs, isEmpty);
    });

    test('有值位置时求值并去掉顶层的 broadcasts 与 vars', () {
      final ApplyValuesResult result = applyDocumentValues(
        <String, Object?>{
          'broadcasts': <String, Object?>{'vol': 'plugin.demo.vol'},
          'vars': <String, Object?>{'old': 'plugin.demo.vol'},
          'blocks': <Object?>[
            <String, Object?>{
              'kind': 'Text',
              'text': <String, Object?>{'var': 'plugin.demo.vol'},
            },
            <String, Object?>{
              'kind': 'Text',
              'text': <String, Object?>{r'$bind': 'vol'},
            },
          ],
        },
        <String, Object?>{'plugin.demo.vol': 5},
        broadcasts: <String, String>{'vol': 'plugin.demo.vol'},
      );
      expect(result.value, <String, Object?>{
        'blocks': <Object?>[
          <String, Object?>{
            'kind': 'Text',
            'text': 5,
          },
          <String, Object?>{
            'kind': 'Text',
            'text': 5,
          },
        ],
      });
      expect(result.refs, <String>['plugin.demo.vol']);
      expect(result.missing, isEmpty);
    });

    test('块数组仍是数组，不求值以外的形态', () {
      final ApplyValuesResult result = applyDocumentValues(
        <Object?>[
          <String, Object?>{
            'kind': 'Text',
            'text': <String, Object?>{'var': 'plugin.demo.vol'},
          },
        ],
        <String, Object?>{'plugin.demo.vol': 5},
      );
      expect(result.value, <Object?>[
        <String, Object?>{
          'kind': 'Text',
          'text': 5,
        },
      ]);
    });
  });
}
