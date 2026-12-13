// 同一份夹具在两端算出同一串值（C++ 侧是 tests/test_value_node.cpp 的同名用例）
//
// 夹具由 `tool/gen_node_fixtures.dart` 生成；改节点语义时两个仓库都要重跑生成器。
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import 'package:pluginxx_ui/pluginxx_ui.dart';
import 'package:test/test.dart';

class _StubResolver extends UiValueSourceResolver {
  @override
  UiValue? resolveValue(String name, UiValueCtx ctx, {required bool convert}) {
    switch (name) {
      case 'demo.level':
        return UiValue.number(0.5);
      case 'demo.text':
        return UiValue.text('abc');
      default:
        return null;
    }
  }
}

void main() {
  for (final String name in <String>['tween', 'lfo', 'smooth']) {
    test('每帧值夹具 $name 与 C++ 同一串值', () {
      final File file = File('../fixtures/value-nodes/$name.json');
      expect(file.existsSync(), isTrue, reason: '夹具文件存在');
      final Map<String, Object?> fixture =
          jsonDecode(file.readAsStringSync()) as Map<String, Object?>;
      final UiValueParseResult parsed = parseUiArgsTable(<String, Object?>{
        'v': fixture['node'],
      });
      expect(parsed.problems, isEmpty, reason: parsed.problems.join('; '));
      final UiValueNode? root = parsed.table.items['v'];
      expect(root, isNotNull);
      final List<Object?> samples = fixture['samples']! as List<Object?>;
      for (final Object? raw in samples) {
        final Map<String, Object?> sample = raw! as Map<String, Object?>;
        final UiValueCtx ctx = UiValueCtx(
          timeSec: (sample['timeSec']! as num).toDouble(),
          dtSec: (sample['dtSec']! as num).toDouble(),
          night: false,
          paletteValid: true,
          spectrumAvailable: true,
          sources: _StubResolver(),
        );
        final Float32List got = root!.eval(ctx).asVec4();
        final List<Object?> expectValues = sample['expect']! as List<Object?>;
        for (int i = 0; i < 4; ++i) {
          expect(
            got[i],
            closeTo((expectValues[i]! as num).toDouble(), 1e-4),
            reason: '$name 的 timeSec=${sample['timeSec']} 第 $i 个分量',
          );
        }
      }
    });
  }
}
