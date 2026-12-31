import 'package:pluginxx_ui/pluginxx_ui.dart';
import 'package:test/test.dart';

import 'test_client.dart';

/// 按渲染层的做法把一份界面描述变成文档：换值 → 归一形状 → 判定 → 解析 → 适配
///
/// 与主程序（`HostPluginUiContentSource.documentOf`）走同一组库函数，只少了日志与缓存。
UiDocument? renderContent(
  Object? json, {
  Map<String, Object?> values = const <String, Object?>{},
  bool requireDocument = true,
}) {
  final ApplyValuesResult applied = applyDocumentValues(
    json,
    values,
    broadcasts: broadcastTableOfJson(json),
  );
  final Object? normalized = normalizeContentPayload(applied.value);
  if (requireDocument && false == isContentDocument(normalized)) {
    return null;
  }
  final UiDocument doc = parseDocument(normalized);
  return adaptDocument(doc, PluginCapabilities.minimal());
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

  group('形状判定与解析', () {
    test('形状认不出算失败，空块树仍算成功', () {
      expect(
        renderContent(<String, Object?>{'x': 1}),
        isNull,
        reason: '认不出的形状算本次生成失败',
      );
      expect(renderContent('text'), isNull);
      // 单块对象算认得的形状：归一之后解析得出一个块
      final UiDocument? single = renderContent(<String, Object?>{
        'kind': 'Text',
        'text': 'A',
      });
      expect(single, isNotNull);
      expect(single!.blocks.length, 1);
      final UiDocument? empty = renderContent(<String, Object?>{
        'blocks': <Object?>[],
      });
      expect(empty, isNotNull);
      expect(empty!.blocks, isEmpty);
    });

    test('{json, data} 包装的界面描述同样解析得出块', () {
      final UiDocument? doc = renderContent(<String, Object?>{
        'json': <String, Object?>{'kind': 'Text', 'text': 'ok'},
        'data': <String, Object?>{'keepSpace': true},
      });
      expect(doc, isNotNull);
      expect(doc!.blocks.single.kind, 'Text');
    });

    test('求值在解析前完成：写入的值换掉 \'{"var": …}\' 与插值', () {
      final UiDocument? doc = renderContent(
        <String, Object?>{
          'blocks': <Object?>[
            <String, Object?>{
              'kind': 'Text',
              'text': <String, Object?>{'var': 'demo.song.name'},
            },
          ],
        },
        values: <String, Object?>{'demo.song.name': '夜曲'},
      );
      expect(doc, isNotNull);
      expect((doc!.blocks.single as TextItem).text.fallback, '夜曲');
    });

    test('空块树没有解析告警', () {
      final ParseReport report = ParseReport();
      parseDocument(
        <String, Object?>{
          'blocks': <Object?>[],
        },
        report: report,
      );
      expect(report.warnings, isEmpty, reason: '空块树没有告警');
    });
  });
}
