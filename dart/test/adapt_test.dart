// 降级适配（Dart 绑定）
import 'dart:convert';
import 'dart:io';

import 'package:pluginxx_ui/pluginxx_ui.dart';
import 'package:test/test.dart';

String get fixturesDir {
  for (final String candidate in <String>['../fixtures', 'fixtures']) {
    if (Directory(candidate).existsSync()) {
      return candidate;
    }
  }
  return '../fixtures';
}

List<ItemData> parseFixture(String name) =>
    parseBlocks(jsonDecode(File('$fixturesDir/$name').readAsStringSync()));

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

/// 降级成文本的那一块的 fallback 文本（不是 Text 时为空串）
String textOf(ItemData item) => item is TextItem ? item.text.fallback : '';

void collectKinds(List<ItemData> items, List<String> out) {
  for (final ItemData item in items) {
    out.add(item.kind);
    collectKinds(item.children, out);
  }
}

void main() {
  test('完整能力下适配不改结构', () {
    final List<ItemData> items = parseFixture('core.json');
    final List<ItemData> out = adaptBlocks(items, PluginCapabilities.full());
    expect(out.length, items.length);
    final List<String> kinds = <String>[];
    collectKinds(out, kinds);
    for (final String kind in kinds) {
      expect(canonicalKind(kind), kind);
    }
  });

  test('自定义内容与客户端块里的子块也会降级', () {
    // 客户端块的容器字段里装的也是块：不支持的组件在那里同样要按规则降级
    installClientDefinition(
      ClientDefinition(
        host: 'demo',
        blocks: const <ClientBlockMeta>[
          ClientBlockMeta(
            kind: 'demo.Panel',
            client: 'demo',
            rule: AdaptRule.plainTextMono,
            fields: <ClientFieldMeta>[
              ClientFieldMeta(name: 'body', type: 'items'),
            ],
          ),
        ],
      ),
    );
    addTearDown(clearClientDefinition);
    final List<ItemData> items = parseBlocks(<Object?>[
      <String, Object?>{
        'kind': 'ListViewBase',
        'items': <Object?>[
          <String, Object?>{
            'custom': <Object?>[
              <String, Object?>
                  {'kind': 'Sparkline', 'data': <Object?>[1, 2, 3], 'fallback': '小图'},
            ],
          },
        ],
      },
      <String, Object?>{
        'kind': 'demo.Panel',
        'body': <Object?>[
          <String, Object?>
              {'kind': 'Sparkline', 'data': <Object?>[1], 'fallback': '条形'},
        ],
      },
    ]);
    final PluginCapabilities caps = capsWithout(<String>['Sparkline']);
    caps.blocks.add('demo.Panel');
    final List<ItemData> out = adaptBlocks(items, caps);

    // 列表项 custom 里的 Sparkline 变成文本（不支持的组件不能在那里静默消失）
    final ListViewBaseItem list = out.first as ListViewBaseItem;
    final ItemData custom = list.items.single.custom.single;
    expect(custom.kind, 'Text');
    expect((custom as TextItem).text.resolve(), '小图');

    // 客户端块容器里的子块同样过适配
    final ClientItem panel = out.last as ClientItem;
    expect(panel.clientBlocks('body').single.kind, 'Text');
  });

  test('最小能力全部收敛到文本', () {
    final List<ItemData> items = parseFixture('core.json');
    final AdaptReport report = AdaptReport();
    final List<ItemData> out = adaptBlocks(items, PluginCapabilities.minimal(), report: report);
    expect(out, isNotEmpty);
    for (final ItemData item in out) {
      expect(item.kind, 'Text');
      expect(item.children, isEmpty);
    }
  });

  test('终端能力下降级为文本', () {
    final PluginCapabilities caps =
        capsWithout(<String>['Image', 'Stack', 'Icon', 'Sparkline']);
    final List<ItemData> out = adaptBlocks(parseFixture('gui_heavy.json'), caps);
    final List<String> kinds = <String>[];
    collectKinds(out, kinds);
    for (final String kind in kinds) {
      expect(caps.supportsBlock(kind), isTrue, reason: '只产出客户端支持的组件：$kind');
    }
    final List<ItemData> queue = <ItemData>[...out];
    bool hasAlt = false;
    while (queue.isNotEmpty) {
      final ItemData item = queue.removeLast();
      if (textOf(item) == '封面') {
        hasAlt = true;
      }
      queue.addAll(item.children);
    }
    expect(hasAlt, isTrue, reason: 'Image 退成 alt 文本');
  });

  test('容器不支持时展开子块', () {
    final PluginCapabilities caps = capsWithout(<String>['Block', 'Padding', 'Align', 'Collapse']);
    final List<ItemData> items = parseBlocks(<Object?>[
      <String, Object?>{
        'kind': 'Block',
        'title': '卡片',
        'child': <String, Object?>{'kind': 'Text', 'text': '内容'},
      },
    ]);
    final List<ItemData> out = adaptBlocks(items, caps);
    expect(out.length, 2);
    expect(out[0].kind, 'Text');
    expect(textOf(out[0]), '卡片');
    expect(textOf(out[1]), '内容');
  });

  test('单块容器给两块时只画第一块', () {
    final ParseReport report = ParseReport();
    final ItemData item = parseBlock(<String, Object?>{
      'kind': 'Block',
      'child': <Object?>[
        <String, Object?>{'kind': 'Text', 'text': '第一块'},
        <String, Object?>{'kind': 'Text', 'text': '第二块'},
      ],
    }, report: report);
    expect(item.children.length, 1);
    expect(textOf(item.children.first), '第一块');
    expect(report.warnings.any((String w) => w.contains('只画第一块')), isTrue);
  });

  test('不支持的可选块退成纯文本', () {
    final PluginCapabilities caps = capsWithout(<String>['Sparkline', 'Markdown']);
    final List<ItemData> items = parseBlocks(<Object?>[
      <String, Object?>{'kind': 'Sparkline', 'data': <double>[1, 2, 3], 'showLast': true},
      <String, Object?>{'kind': 'Markdown', 'text': '# 标题'},
    ]);
    final List<ItemData> out = adaptBlocks(items, caps);
    expect(out.length, 2);
    for (final ItemData item in out) {
      expect(item.kind, 'Text');
      expect(textOf(item), isNotEmpty);
    }
  });

  test('未知组件用兜底文本', () {
    final List<ItemData> items = parseBlocks(<Object?>[
      <String, Object?>{'kind': 'Whatever', 'fallback': '兜底文本'},
    ]);
    final List<ItemData> out = adaptBlocks(items, PluginCapabilities.full());
    expect(out.length, 1);
    expect(out[0].kind, 'Text');
    final TextItem text = out[0] as TextItem;
    expect(text.text.fallback, '兜底文本');
    expect(text.color, 'hint');
  });

  test('控件形态不支持时退成只读文本', () {
    final PluginCapabilities caps = PluginCapabilities.full()..controls = <String>['checkbox'];
    final List<ItemData> items = parseBlocks(<Object?>[
      <String, Object?>{
        'kind': 'Control',
        'control': 'select',
        'id': 'theme',
        'label': '主题',
        'value': 'dark',
        'options': <Object?>[
          <String, Object?>{'value': 'dark', 'label': '深色'},
        ],
      },
    ]);
    final AdaptReport report = AdaptReport();
    final List<ItemData> out = adaptBlocks(items, caps, report: report);
    expect(out.length, 1);
    expect(out[0].kind, 'Text');
    expect(textOf(out[0]), '主题: 深色');
    expect(report.notes, isNotEmpty);
  });

  test('percent 与 aspect 不被支持时退回内容尺寸', () {
    final PluginCapabilities caps = PluginCapabilities.full()
      ..percent = false
      ..aspect = false;
    final List<ItemData> items = parseBlocks(<Object?>[
      <String, Object?>{
        'kind': 'SizedBox',
        'width': <String, Object?>{'percent': 50},
        'height': 40,
        'aspect': 1.5,
      },
    ]);
    final List<ItemData> out = adaptBlocks(items, caps);
    expect(out.length, 1);
    final SizedBoxItem box = out[0] as SizedBoxItem;
    expect(box.width.isAuto, isTrue);
    expect(box.height.isValue, isTrue);
    expect(box.aspect, 0);
  });

  test('不支持手势 / 指针 / 鼠标块时只展开内容', () {
    final PluginCapabilities caps = capsWithout(<String>[
      'GestureDetector',
      'GestureListener',
      'MouseRegion',
    ]);
    final List<ItemData> items = parseBlocks(<Object?>[
      <String, Object?>{
        'kind': 'GestureDetector',
        'onTap': 'open',
        'child': <String, Object?>{'kind': 'Text', 'text': '点我'},
      },
      <String, Object?>{
        'kind': 'GestureListener',
        'onPointerDown': 'down',
        'child': <String, Object?>{'kind': 'Text', 'text': '拖'},
      },
      <String, Object?>{
        'kind': 'MouseRegion',
        'cursor': 'click',
        'onHover': 'hover',
        'child': <String, Object?>{'kind': 'Text', 'text': '悬停'},
      },
    ]);
    final List<ItemData> out = adaptBlocks(items, caps);
    expect(out.length, 3);
    expect(out.every((ItemData item) => item.kind == 'Text'), isTrue);
    expect(textOf(out[0]), '点我');
    expect(textOf(out[1]), '拖');
    expect(textOf(out[2]), '悬停');

    // 声明支持时原样保留（回调与光标都不丢）
    final List<ItemData> full = adaptBlocks(items, PluginCapabilities.full());
    expect(full.length, 3);
    expect(full[0].kind, 'GestureDetector');
    expect((full[0] as GestureDetectorItem).onTap?.name, 'open');
    expect((full[2] as MouseRegionItem).cursor, 'click');
  });

  test('适配规则表与定义一致', () {
    expect(adaptRuleOf('Stack'), AdaptRule.lastChild);
    expect(adaptRuleOf('Image'), AdaptRule.altText);
    expect(adaptRuleOf('Block'), AdaptRule.flatten);
    expect(adaptRuleOf('ThemeScope'), AdaptRule.flatten);
    expect(adaptRuleOf('ValueScope'), AdaptRule.flatten);
    expect(adaptRuleOf('Text'), AdaptRule.terminal);
    expect(kAdaptRules.length, kBlockTable.length);
  });

  test('不支持 ThemeScope 时只展开内容（样式不生效）', () {
    final PluginCapabilities caps = capsWithout(<String>['ThemeScope']);
    final List<ItemData> items = parseBlocks(<Object?>[
      <String, Object?>{
        'kind': 'ThemeScope',
        'data': <String, Object?>{
          'text': <String, Object?>{'main': '#ffffffff'},
        },
        'child': <String, Object?>{'kind': 'Text', 'text': '还在'},
      },
    ]);
    final List<ItemData> out = adaptBlocks(items, caps);
    expect(out.length, 1);
    expect(out[0].kind, 'Text');
    expect(textOf(out[0]), '还在');
  });

  test('不支持 ValueScope 时只展开内容（值不生效）', () {
    final PluginCapabilities caps = capsWithout(<String>['ValueScope']);
    final List<ItemData> items = parseBlocks(<Object?>[
      <String, Object?>{
        'kind': 'ValueScope',
        'id': 'panel',
        'values': <Object?>[
          <String, Object?>{'id': 'count', 'value': 0},
        ],
        'child': <String, Object?>{'kind': 'Text', 'text': '值作用域'},
      },
    ]);
    final List<ItemData> out = adaptBlocks(items, caps);
    expect(out.length, 1);
    expect(out[0].kind, 'Text');
    expect(textOf(out[0]), '值作用域');
  });
}
