// 值位置的四个快捷构造：生成的形状要能被解析器直接认出来
import 'package:pluginxx_ui/pluginxx_ui.dart';
import 'package:test/test.dart';

import 'test_client.dart';

void main() {
  setUpAll(installDemoClient);
  group('值位置快捷构造', () {
    test('valueVar 带与不带 default', () {
      expect(valueVar('demo.song.name'), <String, Object?>{
        'var': 'demo.song.name',
      });
      expect(valueVar('demo.song.name', fallback: '未知'), <String, Object?>{
        'var': 'demo.song.name',
        'default': '未知',
      });
    });

    test('valueText 就是插值字符串', () {
      expect(valueText('第 {demo.song.index} 首'), '第 {demo.song.index} 首');
    });

    test('valueBind 的字符串形态与对象形态', () {
      expect(valueBind('vol.value'), <String, Object?>{
        r'$bind': 'vol.value',
      });
      expect(valueBind('vol.value', fallback: 0), <String, Object?>{
        r'$bind': <String, Object?>{'expr': 'vol.value', 'default': 0},
      });
      expect(valueBind('vol.value', follow: false), <String, Object?>{
        r'$bind': <String, Object?>{'expr': 'vol.value', 'follow': false},
      });
    });

    test('valueNode 把参数平铺并写 kind', () {
      expect(valueNode('smooth', <String, Object?>{'of': 0.5, 'speed': 8}),
          <String, Object?>{'of': 0.5, 'speed': 8, 'kind': 'smooth'});
    });

    test('生成的绑定能被 bindVariables 求值', () {
      final BindResult result = bindVariables(<String, Object?>{
        'name': valueVar('demo.song.name', fallback: '未知'),
        'text': valueText('第 {demo.song.index} 首'),
      }, <String, Object?>{
        'demo.song.index': 3,
      });
      expect(result.value, <String, Object?>{
        'name': '未知',
        'text': '第 3 首',
      });
    });
  });
}
