// 客户端专属块：解析 / 回写 / 适配 / 纯文本 / 外来块
//
// 库不知道这些块的字段含义：字段表来自客户端的定义，解析与回写由库按表完成。
// 这里用一个 `demo` 客户端把机制本身测一遍（真实客户端在各自仓库里测自己的定义）。
import 'package:pluginxx_ui/pluginxx_ui.dart';
import 'package:test/test.dart';

ClientDefinition _installDemo() {
  final ClientDefinition definition = ClientDefinition(
    host: 'demo',
    blocks: const <ClientBlockMeta>[
      ClientBlockMeta(
        kind: 'demo.Panel',
        client: 'demo',
        rule: AdaptRule.plainTextMono,
        fields: <ClientFieldMeta>[
          ClientFieldMeta(name: 'title', type: 'text'),
          ClientFieldMeta(name: 'body', type: 'items'),
          ClientFieldMeta(name: 'wide', type: 'bool', def: 'false'),
          ClientFieldMeta(name: 'color', type: 'color', def: 'normal'),
          ClientFieldMeta(name: 'label', type: 'string'),
          ClientFieldMeta(name: 'padding', type: 'edges'),
          ClientFieldMeta(name: 'items', type: 'listItems'),
        ],
        plainText: ClientPlainTextKind.blocks,
        plainTextField: 'body',
      ),
      ClientBlockMeta(
        kind: 'demo.Split',
        client: 'demo',
        rule: AdaptRule.flatten,
        flattenFrom: 'wide',
        fields: <ClientFieldMeta>[
          ClientFieldMeta(name: 'wide', type: 'items'),
          ClientFieldMeta(name: 'narrow', type: 'items'),
        ],
      ),
    ],
    enums: <String, List<String>>{
      'color': <String>['role'],
    },
  );
  installClientDefinition(definition);
  return definition;
}

void main() {
  late ClientDefinition demo;

  setUp(() => demo = _installDemo());
  tearDown(clearClientDefinition);

  test('解析：字段按表进通用容器，类型对得上', () {
    final ClientItem item = parseBlock(<String, Object?>{
      'kind': 'demo.Panel',
      'title': '面板',
      'wide': true,
      'color': 'role',
      'label': 'x',
      'padding': <String, Object?>{'horizontal': 8},
      'body': <Object?>[
        <String, Object?>{'kind': 'Text', 'text': '内容'},
      ],
      'items': <Object?>[
        <String, Object?>{'id': 'a', 'title': '第一项'},
      ],
    }) as ClientItem;
    expect(item.known, isTrue);
    expect(item.kind, 'demo.Panel');
    expect(item.clientText('title').fallback, '面板');
    expect(item.clientBool('wide'), isTrue);
    // 追加的枚举取值也算合法取值
    expect(item.clientString('color'), 'role');
    expect(item.clientEdges('padding')?.left, 8);
    expect((item.clientBlocks('body').single as TextItem).text.fallback, '内容');
    expect(item.clientListItems('items').single.title.fallback, '第一项');
  });

  test('回写：按字段表还原，缺省值不输出', () {
    final ItemData item = parseBlock(<String, Object?>{
      'kind': 'demo.Panel',
      'title': '面板',
      'wide': true,
      'body': <Object?>[
        <String, Object?>{'kind': 'Text', 'text': '内容'},
      ],
    });
    final Map<String, Object?> out = dumpItem(item);
    expect(out['kind'], 'demo.Panel');
    expect(out['title'], '面板');
    expect(out['wide'], isTrue);
    // 缺省值（color=normal）不写回去
    expect(out.containsKey('color'), isFalse);
    expect((out['body']! as List<Object?>).length, 1);
  });

  test('适配：能力段支持时保留，容器里的子块照样递归降级', () {
    final ClientItem item = parseBlock(<String, Object?>{
      'kind': 'demo.Panel',
      'body': <Object?>[
        // Sparkline 不在能力段里 → 按规则降成文本
        <String, Object?>{'kind': 'Sparkline', 'data': <num>[1, 2, 3]},
      ],
    }) as ClientItem;
    final List<ItemData> adapted = adaptBlocks(
      <ItemData>[item],
      PluginCapabilities(blocks: <String>['Text', 'demo.Panel']),
    );
    expect(adapted.single.kind, 'demo.Panel');
    expect((adapted.single as ClientItem).clientBlocks('body').single.kind, 'Text');
  });

  test('适配：不支持时按定义里的规则降级，flattenFrom 指定展开哪个字段', () {
    final ItemData item = parseBlock(<String, Object?>{
      'kind': 'demo.Split',
      'wide': <Object?>[
        <String, Object?>{'kind': 'Text', 'text': '横屏'},
      ],
      'narrow': <Object?>[
        <String, Object?>{'kind': 'Text', 'text': '竖屏'},
      ],
    });
    final List<ItemData> adapted = adaptBlocks(
      <ItemData>[item],
      PluginCapabilities(blocks: <String>['Text']),
    );
    expect(adapted.single.kind, 'Text');
    expect((adapted.single as TextItem).text.fallback, '横屏');
  });

  test('外来块：别的客户端的块整块忽略，不走 fallback', () {
    final ItemData item = parseBlock(<String, Object?>{
      'kind': 'other.Panel',
      'fallback': '别的客户端的内容',
      'body': <Object?>[
        <String, Object?>{'kind': 'Text', 'text': '不该画出来'},
      ],
    });
    expect(item.known, isFalse);
    expect(item.foreign, isTrue);
    final AdaptReport report = AdaptReport();
    final List<ItemData> adapted = adaptBlocks(
      <ItemData>[item],
      PluginCapabilities(blocks: <String>['Text']),
      report: report,
    );
    expect(adapted, isEmpty);
    expect(report.notes.join(), contains('other.Panel'));
  });

  test('本命名空间里的未知块仍按未识别组件处理（用 fallback）', () {
    final ItemData item = parseBlock(<String, Object?>{
      'kind': 'demo.Newer',
      'fallback': '新版本才有的块',
    });
    expect(item.known, isFalse);
    expect(item.foreign, isFalse);
    final List<ItemData> adapted = adaptBlocks(
      <ItemData>[item],
      PluginCapabilities(blocks: <String>['Text']),
    );
    expect((adapted.single as TextItem).text.fallback, '新版本才有的块');
  });

  test('纯文本：按定义里的配方取（blocks 配方读指定字段）', () {
    final ItemData item = parseBlock(<String, Object?>{
      'kind': 'demo.Panel',
      'body': <Object?>[
        <String, Object?>{'kind': 'Text', 'text': '第一行'},
        <String, Object?>{'kind': 'Text', 'text': '第二行'},
      ],
    });
    expect(plainTextItem(item), '第一行\n第二行');
  });

  test('追加的语义色：基础组件的 color 字段也认', () {
    // 基础表里没有 role，它来自 demo 定义里的追加取值
    expect(
        (parseBlock(<String, Object?>{'kind': 'Text', 'text': '角色色', 'color': 'role'})
                as TextItem)
            .color,
        'role');
    // 写法大小写按定义里的归一
    expect(
        (parseBlock(<String, Object?>{'kind': 'Text', 'text': '大写', 'color': 'ROLE'})
                as TextItem)
            .color,
        'role');
    // 没追加的取值还是退回默认（Text 的默认色是 normal）
    expect(
        (parseBlock(<String, Object?>{'kind': 'Text', 'text': '未知', 'color': 'nope'})
                as TextItem)
            .color,
        'normal');
  });

  test('能力段：全部支持只算库里的通用块', () {
    final PluginCapabilities full = PluginCapabilities.full();
    expect(full.supportsBlock('Text'), isTrue);
    expect(full.supportsBlock('demo.Panel'), isFalse);
    expect(demo.owns('demo.Panel'), isTrue);
  });
}
