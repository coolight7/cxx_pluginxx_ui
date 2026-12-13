// 生成每帧值的对照夹具：用 Dart 实现算一串值，C++ 测试读同一份文件比对
import 'dart:convert';
import 'dart:io';

import 'package:pluginxx_ui/pluginxx_ui.dart';

class StubResolver extends UiValueSourceResolver {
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

List<double> vecOf(UiValue v) => <double>[
  v.asVec4()[0],
  v.asVec4()[1],
  v.asVec4()[2],
  v.asVec4()[3],
];

Map<String, Object?> build(String name, Object? node, List<List<double>> times) {
  final UiValueParseResult parsed = parseUiArgsTable(<String, Object?>{'v': node});
  final UiValueNode? root = parsed.table.items['v'];
  if (null == root) {
    throw StateError('$name: ${parsed.problems.join("; ")}');
  }
  final List<Object?> samples = <Object?>[];
  for (final List<double> t in times) {
    final UiValueCtx ctx = UiValueCtx(
      timeSec: t[0],
      dtSec: t[1],
      night: false,
      paletteValid: true,
      spectrumAvailable: true,
      sources: StubResolver(),
    );
    samples.add(<String, Object?>{
      'timeSec': t[0],
      'dtSec': t[1],
      'expect': <double>[for (final double v in vecOf(root.eval(ctx))) double.parse(v.toStringAsFixed(6))],
    });
  }
  return <String, Object?>{'node': node, 'samples': samples};
}

void write(String dir, String name, Map<String, Object?> fixture) {
  final File file = File('$dir/value-nodes/$name.json');
  file.parent.createSync(recursive: true);
  file.writeAsStringSync('${const JsonEncoder.withIndent('  ').convert(fixture)}\n');
  stdout.writeln('写入 ${file.path}');
}

void main(List<String> args) {
  final String dir = args.first;
  write(dir, 'tween', build('tween', <String, Object?>{
    'kind': 'tween',
    'from': <double>[0, 0, 0, 0],
    'to': <double>[1, 1, 1, 1],
    'durationMs': 1000,
    'ease': 'inOutQuad',
  }, <List<double>>[
    <double>[0, 0],
    <double>[0.25, 0.25],
    <double>[0.5, 0.25],
    <double>[1.0, 0.5],
    <double>[2.0, 1.0],
  ]));
  write(dir, 'lfo', build('lfo', <String, Object?>{
    'kind': 'lfo',
    'shape': 'sine',
    'periodMs': 2000,
    'from': <double>[0, 0, 0, 0],
    'to': <double>[1, 1, 1, 1],
  }, <List<double>>[
    <double>[0, 0],
    <double>[0.5, 0.25],
    <double>[1.0, 0.25],
    <double>[1.5, 0.5],
  ]));
  write(dir, 'smooth', build('smooth', <String, Object?>{
    'kind': 'smooth',
    'attackMs': 200,
    'releaseMs': 400,
    'of': <String, Object?>{'kind': 'source', 'name': 'demo.level'},
  }, <List<double>>[
    <double>[0, 0],
    <double>[0.1, 0.1],
    <double>[0.2, 0.1],
    <double>[0.3, 0.1],
  ]));
}