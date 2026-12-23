// kit 展开（Dart 绑定）
import 'package:pluginxx_ui/pluginxx_ui.dart';
import 'package:test/test.dart';

PluginCapabilities capsWithout(List<String> remove) {
  final PluginCapabilities caps = PluginCapabilities.full();
  return PluginCapabilities(
    kind: caps.kind,
    blocks: <String>[
      for (final String name in caps.blocks)
        if (!remove.any((String r) => r.toLowerCase() == name.toLowerCase())) name,
    ],
    controls: caps.controls,
    cell: caps.cell,
    gap: caps.gap,
    percent: caps.percent,
    aspect: caps.aspect,
    limits: caps.limits,
  );
}

void main() {
  test('kit 列表行按参数加载', () {
    final Map<String, Object?> row = listRow(title: '切歌次数', trailing: '3');
    expect(row['kind'], 'Block');
    expect(row['variant'], 'inset');
    final Map<String, Object?> line = (row['child']! as Map).cast<String, Object?>();
    expect(line['kind'], 'Row');
    expect(line['cross'], 'center');
    final List<Object?> lineChildren = line['children']! as List;
    expect(lineChildren.length, 2);
    final Map<String, Object?> left = (lineChildren[0] as Map).cast<String, Object?>();
    expect(left['kind'], 'Expanded');
    final Map<String, Object?> trailing = (lineChildren[1] as Map).cast<String, Object?>();
    expect(trailing['text'], '3');
  });

  test('kit 缺省参数让节点退掉', () {
    final Map<String, Object?> row = listRow(title: '只有标题');
    final Map<String, Object?> line = (row['child']! as Map).cast<String, Object?>();
    final List<Object?> lineChildren = line['children']! as List;
    expect(lineChildren.length, 1, reason: '没有右侧文本');
    final Map<String, Object?> column = (lineChildren[0] as Map).cast<String, Object?>();
    expect(column['kind'], 'Expanded');
    final Map<String, Object?> inner = (column['child']! as Map).cast<String, Object?>();
    expect(inner['kind'], 'Column');
    expect((inner['children']! as List).length, 1, reason: '没有副标题');
  });

  test('kit 列表映射生成等宽按钮', () {
    final Map<String, Object?> row = actionsRow(
      buttons: <Object?>[
        <String, Object?>{'kind': 'Button', 'label': '保存', 'action': 'apply'},
        <String, Object?>{'kind': 'Button', 'label': '取消', 'action': 'cancel'},
      ],
    );
    expect(row['kind'], 'Row');
    final List<Object?> children = row['children']! as List;
    expect(children.length, 2);
    for (final Object? child in children) {
      final Map<String, Object?> expanded = (child! as Map).cast<String, Object?>();
      expect(expanded['kind'], 'Expanded');
      expect(((expanded['child']! as Map))['kind'], 'Button');
    }
  });

  test('kit 按目标选择变体', () {
    final Map<String, Object?> iconNode =
        icon(name: 'play', glyph: '▶', env: PluginCapabilities.full());
    expect(iconNode['kind'], 'Icon');

    final Map<String, Object?> textNode =
        icon(name: 'play', glyph: '▶', env: capsWithout(<String>['Icon']));
    expect(textNode['kind'], 'Text');
    expect(textNode['text'], '▶');

    final Map<String, Object?> neutral = icon(name: 'play', glyph: '▶');
    expect(neutral['kind'], 'Icon');
  });

  test('kit 默认留白交给客户端', () {
    final Map<String, Object?> gapNode = gap();
    expect(gapNode['kind'], 'Gap');
    expect(gapNode.containsKey('size'), isFalse, reason: '缺省不写死尺寸');
    expect(gap(size: 24)['size'], 24);
  });

  test('kit 展开结果可以直接解析', () {
    final Map<String, Object?> row = listRow(title: '标题', subtitle: '副标题');
    final ItemData parsed = parseBlock(row);
    expect(parsed.known, isTrue);
    expect(parsed.kind, 'Block');
    expect(parsed.children.length, 1);
  });

  test('kit 嵌套映射换名后能读到外层项', () {
    final Map<String, Object?> tmpl = <String, Object?>{
      'kind': 'Column',
      'children': <String, Object?>{
        r'$map': 'rows',
        'item': 'row',
        'wrap': <String, Object?>{
          'kind': 'Column',
          'children': <String, Object?>{
            r'$map': 'cells',
            'item': 'cell',
            'wrap': <String, Object?>{'kind': 'Text', 'text': r'${row}-${cell}'},
          },
        },
      },
    };
    final Map<String, Object?> values = <String, Object?>{
      'rows': <Object?>['A', 'B'],
      'cells': <Object?>[1, 2],
    };
    final Map<String, Object?> out =
        (KitRuntime.expandNode(tmpl, values, null) as Map).cast<String, Object?>();
    final List<Object?> rows = out['children']! as List<Object?>;
    expect(rows.length, 2);
    List<Object?> cellsOf(Object? row) =>
        ((row! as Map)['children']! as List<Object?>);
    expect(cellsOf(rows[0]).length, 2);
    expect(((cellsOf(rows[0])[0]! as Map))['text'], 'A-1');
    expect(((cellsOf(rows[0])[1]! as Map))['text'], 'A-2');
    expect(((cellsOf(rows[1])[0]! as Map))['text'], 'B-1');
    expect(((cellsOf(rows[1])[1]! as Map))['text'], 'B-2');
  });

  test('kit 嵌套映射可以逐项遍历外层项', () {
    final Map<String, Object?> tmpl = <String, Object?>{
      'kind': 'Column',
      'children': <String, Object?>{
        r'$map': 'rows',
        'item': 'row',
        'wrap': <String, Object?>{
          'kind': 'Column',
          'children': <String, Object?>{
            r'$map': 'row',
            'item': 'cell',
            'wrap': <String, Object?>{'kind': 'Text', 'text': r'$cell'},
          },
        },
      },
    };
    final Map<String, Object?> values = <String, Object?>{
      'rows': <Object?>[
        <Object?>['a', 'b'],
        <Object?>['c'],
      ],
    };
    final Map<String, Object?> out =
        (KitRuntime.expandNode(tmpl, values, null) as Map).cast<String, Object?>();
    final List<Object?> rows = out['children']! as List<Object?>;
    expect(rows.length, 2);
    final List<Object?> first =
        ((rows[0]! as Map)['children']! as List<Object?>);
    final List<Object?> second =
        ((rows[1]! as Map)['children']! as List<Object?>);
    expect(first.length, 2);
    expect(second.length, 1);
    expect(((first[0]! as Map))['text'], 'a');
    expect(((first[1]! as Map))['text'], 'b');
    expect(((second[0]! as Map))['text'], 'c');
  });

  test('kit 美元开头的非变量名按普通文本保留', () {
    final Map<String, Object?> tmpl = <String, Object?>{
      'kind': 'Column',
      'children': <Object?>[
        <String, Object?>{'kind': 'Text', 'text': r'$100'},
        <String, Object?>{'kind': 'Text', 'text': r'$ 5'},
        <String, Object?>{'kind': 'Text', 'text': r'$left'},
      ],
    };
    final Map<String, Object?> values = <String, Object?>{'left': '左'};
    final Map<String, Object?> out =
        (KitRuntime.expandNode(tmpl, values, null) as Map).cast<String, Object?>();
    final List<Object?> items = out['children']! as List<Object?>;
    expect(items.length, 3);
    expect(((items[0]! as Map))['text'], r'$100');
    expect(((items[1]! as Map))['text'], r'$ 5');
    expect(((items[2]! as Map))['text'], '左');
  });

  test('kit 按格换算', () {
    expect(cols(2), 16);
    expect(rows(3), 60);
    final PluginCapabilities caps = PluginCapabilities.full();
    final PluginCapabilities custom = PluginCapabilities(
      kind: caps.kind,
      blocks: caps.blocks,
      controls: caps.controls,
      cell: const CellSize(width: 10, height: 24),
    );
    expect(cols(2, env: custom), 20);
    expect(rows(2, env: custom), 48);
  });
}
