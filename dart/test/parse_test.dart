// 解析 / 往返 / 上限（Dart 绑定）
import 'dart:convert';
import 'dart:io';

import 'package:pluginxx_ui/pluginxx_ui.dart';
import 'package:test/test.dart';

import 'test_client.dart';

String readFixture(String name) => File('$fixturesDir/$name').readAsStringSync();

/// 夹具目录：从测试工作目录（dart/）往上找仓库根的 fixtures/
String get fixturesDir {
  for (final String candidate in <String>['../fixtures', 'fixtures']) {
    if (Directory(candidate).existsSync()) {
      return candidate;
    }
  }
  return '../fixtures';
}

Object? readFixtureJson(String name) => jsonDecode(readFixture(name));

void main() {
  setUpAll(installDemoClient);
  test('样例夹具里的组件全部被识别', () {
    final ParseReport report = ParseReport();
    final UiDocument doc = parseDocument(readFixtureJson('schema_samples.json'), report: report);
    expect(doc.blocks.length, kBlockTable.length);
    for (final ItemData item in doc.blocks) {
      expect(item.known, isTrue, reason: '样例组件被识别：${item.kind}');
    }
  });

  test('组件名忽略大小写', () {
    final TextItem item = parseBlock(<String, Object?>{'kind': 'TEXT', 'text': '大小写'}) as TextItem;
    expect(item.kind, 'Text');
    expect(item.text.fallback, '大小写');
  });

  test('按 kind 拆分的模型：每个块建自己的子类', () {
    expect(parseBlock(<String, Object?>{'kind': 'Text', 'text': 'x'}), isA<TextItem>());
    final ListViewItem list = parseBlock(<String, Object?>{'kind': 'ListView'}) as ListViewItem;
    expect(list.isListKind, isTrue);
    expect(list.kind, 'ListView');
    expect(parseBlock(<String, Object?>{'kind': 'Row'}).kind, 'Row');
    // 未识别与客户端块各有自己的子类，kind 跟着名字走
    final UnknownItem unknown = parseBlock(<String, Object?>{'kind': 'Whatever'}) as UnknownItem;
    expect(unknown.kind, 'Whatever');
    expect(unknown.known, isFalse);
    final ItemData notMap = parseBlock('not-a-map');
    expect(notMap, isA<UnknownItem>());
    expect(notMap.kind, 'Text');
    final ClientItem client = parseBlock(<String, Object?>{'kind': 'demo.Shader'}) as ClientItem;
    expect(client.kind, 'demo.Shader');
    expect(client.known, isTrue);
  });

  test('未知组件保留兜底文本', () {
    final UnknownItem item = parseBlock(<String, Object?>{'kind': 'Whatever', 'fallback': '兜底'}) as UnknownItem;
    expect(item.known, isFalse);
    expect(item.fallback, '兜底');
  });

  test('负尺寸按 0 处理并记提示', () {
    final ParseReport report = ParseReport();
    final SizedBoxItem item = parseBlock(
      <String, Object?>{'kind': 'SizedBox', 'width': -10},
      report: report,
    ) as SizedBoxItem;
    expect(item.width.isValue, isTrue);
    expect(item.width.value, 0);
    expect(report.warnings, isNotEmpty);
  });

  test('尺寸的三种形态', () {
    final GapItem sized = parseBlock(<String, Object?>{'kind': 'Gap', 'size': 12}) as GapItem;
    expect(sized.size.value, 12);
    final GapItem auto = parseBlock(<String, Object?>{'kind': 'Gap', 'size': 'auto'}) as GapItem;
    expect(auto.size.isAuto, isTrue);
    final GapItem percent = parseBlock(<String, Object?>{'kind': 'Gap', 'size': <String, Object?>{'percent': 40}}) as GapItem;
    expect(percent.size.isPercent, isTrue);
    expect(percent.size.value, 40);
    expect((parseBlock(<String, Object?>{'kind': 'Gap'}) as GapItem).size.isAuto, isTrue);
  });

  test('文本取值支持键与命名占位', () {
    final TextItem item = parseBlock(<String, Object?>{
      'kind': 'Text',
      'text': <String, Object?>{
        'key': 'demo.total',
        'fallback': '共 {n} 项',
        'args': <String, Object?>{'n': 3},
      },
    }) as TextItem;
    expect(item.text.key, 'demo.total');
    expect(item.text.resolve(), '共 3 项');
    expect(item.text.resolve(lookup: (String key) => 'total {n}'), 'total 3');
  });

  test('动作的四种形态', () {
    UiAction? actionOf(Object? value) => parseBlock(<String, Object?>{
          'kind': 'Button',
          'label': 'x',
          'action': value,
        }).action;

    final UiAction? shortForm = actionOf('openSettings');
    expect(shortForm?.kind, ActionKind.call);
    expect(shortForm?.name, 'openSettings');

    final UiAction? route = actionOf(<String, Object?>{
      'kind': 'route',
      'route': 'ext://demo/settings',
    });
    expect(route?.kind, ActionKind.route);
    expect(route?.route, 'ext://demo/settings');

    final UiAction? call = actionOf(<String, Object?>{
      'kind': 'call',
      'name': 'demo.player.play',
      'args': <String, Object?>{'x': 1},
      'timeoutMs': 800,
    });
    expect(call?.kind, ActionKind.call);
    expect(call?.name, 'demo.player.play');
    expect(call?.args, <String, Object?>{'x': 1});
    expect(call?.timeoutMs, 800);
    expect(call?.isHostCall, isTrue);
    expect(call?.callsOtherPlugin('demo'), isFalse);
    expect(
      actionOf(<String, Object?>{
        'kind': 'call',
        'name': 'plugin.other.refresh',
      })?.callsOtherPlugin('demo'),
      isTrue,
    );

    expect(actionOf(<String, Object?>{'kind': 'none'}), isNull);
  });

  test('动作解析器可直接用（块字段与客户端扩展点共用）', () {
    expect(parseAction('openSettings')?.kind, ActionKind.call);
    expect(parseAction('openSettings')?.name, 'openSettings');
    expect(
      parseAction(<String, Object?>{'kind': 'ROUTE', 'route': 'ext://demo/card'})?.route,
      'ext://demo/card',
    );
    expect(parseAction(<String, Object?>{'kind': 'none'}), isNull);
    expect(parseAction(<String, Object?>{'kind': 'unknown-kind'}), isNull);
    expect(parseAction(null), isNull);
    expect(parseAction(3), isNull);
  });

  test('解析与序列化往返稳定', () {
    final Object? first = readFixtureJson('core.json');
    final Object firstDump = dumpDocument(parseDocument(first));
    final Object secondDump = dumpDocument(parseDocument(firstDump));
    expect(jsonEncode(secondDump), jsonEncode(firstDump));
  });

  test('不再按数量/层级上限截断（限制已移除）', () {
    final List<Object?> array = <Object?>[
      for (int i = 0; i < 600; i++) <String, Object?>{'kind': 'Text', 'text': 'x'},
    ];
    final ParseReport report = ParseReport();
    final List<ItemData> items = parseBlocks(array, report: report);
    expect(items.length, 600);
    expect(report.truncated, isFalse);

    // 深层嵌套同样完整保留
    Object? deep = <String, Object?>{'kind': 'Text', 'text': '最深处'};
    for (int i = 0; i < 20; i++) {
      deep = <String, Object?>{
        'kind': 'Column',
        'children': <Object?>[deep],
      };
    }
    final ParseReport deepReport = ParseReport();
    final ItemData block = parseBlock(deep, report: deepReport);
    int depth = 0;
    ItemData cursor = block;
    while (cursor.children.isNotEmpty) {
      cursor = cursor.children.first;
      depth++;
    }
    expect(depth, 20);
    expect(deepReport.truncated, isFalse);
  });

  test('能力段往返', () {
    final PluginCapabilities full = fullCapabilities();
    final Map<String, Object?> json = capabilitiesToJson(full);
    expect(json['apiVersion'], full.apiVersion);
    expect(json['kind'], 'gui');
    final PluginCapabilities back = capabilitiesFromJson(json);
    expect(back.blocks.length, full.blocks.length);
    expect(back.supportsBlock('Text'), isTrue);
    expect(back.gap, full.gap);

    final PluginCapabilities minimal = minimalCapabilities();
    final PluginCapabilities minimalBack = capabilitiesFromJson(capabilitiesToJson(minimal));
    expect(minimalBack.blocks.length, 1);
    expect(minimalBack.percent, isFalse);
  });

  test('尺寸字段接受值表达式（带 kind 的对象原样保留）', () {
    // 字面量：数值 / auto / percent 都不变
    expect((parseBlock(<String, Object?>{'kind': 'Gap', 'size': 12}) as GapItem).size.isValue, isTrue);
    expect(
      (parseBlock(<String, Object?>{'kind': 'Gap', 'size': 'auto'}) as GapItem).size.isAuto,
      isTrue,
    );
    final SizedBoxItem percent = parseBlock(<String, Object?>{
      'kind': 'SizedBox',
      'height': <String, Object?>{'percent': 40},
    }) as SizedBoxItem;
    expect(percent.height.isPercent, isTrue);
    expect(percent.height.value, 40);

    // 值表达式：整份 JSON 保留给客户端求值，往返不丢
    final Map<String, Object?> node = <String, Object?>{
      'kind': 'lfo',
      'periodMs': 1600,
      'from': 40,
      'to': 72,
    };
    final SizedBoxItem item = parseBlock(<String, Object?>{
      'kind': 'SizedBox',
      'width': <String, Object?>{'kind': 'const', 'value': 120},
      'height': node,
    }) as SizedBoxItem;
    expect(item.width.isExpr, isTrue);
    expect((item.width.expr! as Map)['kind'], 'const');
    expect(item.height.isExpr, isTrue);
    expect(dumpItem(item)['height'], node, reason: '值表达式往返保持原样');
    expect(dumpItem(item)['width'], <String, Object?>{'kind': 'const', 'value': 120});
  });

  test('文本字段写值表达式 + 公共字段 visible / action', () {
    // 文本字段：值表达式原样保留，求值交给客户端
    final TextItem text = parseBlock(<String, Object?>{
      'kind': 'Text',
      'text': <String, Object?>{
        'kind': 'format',
        'value': <String, Object?>{'kind': 'const', 'value': 42},
        'text': '进度 {0}%',
      },
    }) as TextItem;
    expect(text.text.isExpr, isTrue);
    expect(dumpItem(text)['text'], text.text.expr);

    // 公共字段：每个块都能写 visible（字面量或值表达式）；action 也收进公共字段
    final GapItem visible = parseBlock(<String, Object?>{
      'kind': 'Gap',
      'size': 12,
      'visible': false,
      'action': 'openSettings',
    }) as GapItem;
    expect(visible.visible.flag, isFalse);
    expect(visible.action?.isNotEmpty, isTrue);
    expect(dumpItem(visible)['visible'], false, reason: 'visible 往返不丢');
    expect(dumpItem(visible)['action'], 'openSettings', reason: 'action 是公共字段（块里不再逐个声明）');

    final TextItem dynamicVisible = parseBlock(<String, Object?>{
      'kind': 'Text',
      'text': '条件块',
      'visible': <String, Object?>{'kind': 'const', 'value': 1},
    }) as TextItem;
    expect(dynamicVisible.visible.isExpr, isTrue);
  });
  test('列表块（ListViewBase / ListView）解析与往返', () {
    final ListViewBaseItem base = parseBlock(<String, Object?>{
      'kind': 'ListViewBase',
      'id': 'subs',
      'layout': 'grid',
      'variant': 'plain',
      'emptyText': '还没有订阅',
      'items': <Object?>[
        <String, Object?>{
          'id': 'weekly',
          'title': '每周新歌',
          'subtitle': '每周一更新',
          'trailing': '12 首',
          'image': 'cover',
          'selected': true,
          'action': 'openPlaylist',
        },
        <String, Object?>{'title': '我的收藏', 'color': 'hint'},
      ],
    }) as ListViewBaseItem;
    expect(base.kind, 'ListViewBase');
    expect(base.layout, 'grid');
    expect(base.variant, 'plain');
    expect(base.emptyText.fallback, '还没有订阅');
    expect(base.items.length, 2);
    expect(base.items.first.id, 'weekly');
    expect(base.items.first.title.fallback, '每周新歌');
    expect(base.items.first.subtitle.fallback, '每周一更新');
    expect(base.items.first.trailing.fallback, '12 首');
    expect(base.items.first.image, 'cover');
    expect(base.items.first.selected, isTrue);
    expect(base.items.first.action?.name, 'openPlaylist');
    expect(base.items[1].color, 'hint');
    // 默认值：没写 layout / variant / 工具条字段
    final ListViewItem plain = parseBlock(<String, Object?>{
      'kind': 'ListView',
      'items': <Object?>[],
    }) as ListViewItem;
    expect(plain.layout, 'auto');
    expect(plain.variant, 'card');
    expect(plain.enableCheck, isTrue);
    expect(plain.enableDrop, isTrue);
    expect(plain.showCount, isFalse);
    expect(plain.editAction, isNull);

    final ListViewItem full = parseBlock(<String, Object?>{
      'kind': 'ListView',
      'items': <Object?>[],
      'toolbar': <Object?>[
        <String, Object?>{'kind': 'Text', 'text': '共 12 项'},
      ],
      'menu': <Object?>[
        <String, Object?>{'title': '全部刷新', 'icon': 'resource/svg/refresh.svg', 'action': 'refreshAll'},
      ],
      'itemMenu': <Object?>[
        <String, Object?>{'title': '重命名', 'action': 'rename'},
      ],
      'editAction': 'beginEdit',
      'saveAction': 'saveOrder',
      'removeTipTitle': '确认删除',
      'showCount': true,
    }) as ListViewItem;
    expect(full.toolbar.length, 1);
    expect(full.menu.first.title.fallback, '全部刷新');
    expect(full.menu.first.icon, 'resource/svg/refresh.svg');
    expect(full.itemMenu.first.action?.name, 'rename');
    expect(full.editAction?.name, 'beginEdit');
    expect(full.saveAction?.name, 'saveOrder');
    expect(full.removeTipTitle.fallback, '确认删除');
    expect(full.showCount, isTrue);

    // 往返稳定
    final Map<String, Object?> dumped = dumpItem(full);
    final Object secondDump = dumpItem(parseBlock(dumped));
    expect(jsonEncode(secondDump), jsonEncode(dumped));
    // 列表项的非对象元素只记提示，不使整份描述失效
    final ParseReport report = ParseReport();
    final ListViewBaseItem mixed = parseBlock(<String, Object?>{
      'kind': 'ListViewBase',
      'items': <Object?>['乱写的', 3],
    }, report: report) as ListViewBaseItem;
    expect(mixed.items, isEmpty);
    expect(report.warnings, isNotEmpty);
  });

  test('列表项的 data：附加数据原样携带（库不解释内容），往返稳定', () {
    final ListViewBaseItem view = parseBlock(<String, Object?>{
      'kind': 'ListViewBase',
      'items': <Object?>[
        <String, Object?>{
          'title': '稻香.flac',
          'path': '/Music/稻香.flac',
          'data': <String, Object?>{
            'song': <String, Object?>{
              'type': 'plugin.demo.audio',
              'src': 'a/稻香.flac',
              'artist': '周杰伦',
            },
          },
        },
        // 没有 data 的条目：附加数据是 null，按普通项处理
        <String, Object?>{'title': '说明.txt', 'path': '/Music/说明.txt'},
      ],
    }) as ListViewBaseItem;
    // 库不解析里面的键，客户端自己取（比如按 `data.song` 画歌曲行）
    final Map<String, Object?> data =
        view.items.first.data! as Map<String, Object?>;
    expect((data['song']! as Map<String, Object?>)['src'], 'a/稻香.flac');
    expect(view.items[1].data, isNull);

    final Map<String, Object?> dumped = dumpItem(view);
    expect(jsonEncode(dumpItem(parseBlock(dumped))), jsonEncode(dumped));
  });

  test('按钮的样式类型与选中态是两个字段', () {
    // 不写 variant 就是 normal，highlight 默认否
    final ButtonItem plain = parseBlock(<String, Object?>{
      'kind': 'Button',
      'label': '保存',
    }) as ButtonItem;
    expect(plain.variant, 'normal');
    expect(plain.highlight, isFalse);

    final ButtonItem simple = parseBlock(<String, Object?>{
      'kind': 'Button',
      'label': '收藏',
      'variant': 'simple',
      'highlight': true,
    }) as ButtonItem;
    expect(simple.variant, 'simple');
    expect(simple.highlight, isTrue);

    // 旧配色名不再认识，回落默认样式（不做兼容、不留别名）
    expect(
      (parseBlock(<String, Object?>{
        'kind': 'Button',
        'label': '旧写法',
        'variant': 'ghost',
      }) as ButtonItem).variant,
      'normal',
    );
  });

  test('按钮的高度 size：数值 / 比例都认，缺省是 auto', () {
    // 不写 size = auto（客户端用默认按钮大小）
    final ButtonItem plain = parseBlock(<String, Object?>{
      'kind': 'Button',
      'label': '默认',
    }) as ButtonItem;
    expect(plain.size.isAuto, isTrue);
    expect(
      dumpItem(plain).containsKey('size'),
      isFalse,
      reason: 'auto 不写回 JSON',
    );

    final ButtonItem sized = parseBlock(<String, Object?>{
      'kind': 'Button',
      'label': '播放暂停',
      'size': 256,
    }) as ButtonItem;
    expect(sized.size.isValue, isTrue);
    expect(sized.size.value, 256);
    expect(dumpItem(sized)['size'], 256, reason: '数值往返保持原样');

    final ButtonItem percent = parseBlock(<String, Object?>{
      'kind': 'Button',
      'label': '一半',
      'size': <String, Object?>{'percent': 50},
    }) as ButtonItem;
    expect(percent.size.isPercent, isTrue);
    expect(percent.size.value, 50);
    expect(dumpItem(percent)['size'], <String, Object?>{'percent': 50});
  });

  test('控件形态包含 password', () {
    expect(kControlKinds.contains('password'), isTrue);
    final ControlItem item = parseBlock(<String, Object?>{
      'kind': 'Control',
      'control': 'PASSWORD',
      'id': 'token',
      'value': 'abc',
    }) as ControlItem;
    expect(item.control, 'password');
    expect(item.value, 'abc');
  });

  test('Progress.value 接受值表达式', () {    final Map<String, Object?> node = <String, Object?>{
      'kind': 'source',
      'name': 'plugin.demo.progress',
    };
    final ProgressItem item = parseBlock(<String, Object?>{
      'kind': 'Progress',
      'value': node,
      'total': 100,
    }) as ProgressItem;
    expect(item.value.isExpr, isTrue, reason: '值表达式原样保留');
    expect(item.value.raw, node);
    expect(item.value.number, 0, reason: '表达式没有字面量数值，客户端求值后才有效');
    expect(dumpItem(item)['value'], node);

    // 数字写法不受影响
    final ProgressItem plain = parseBlock(<String, Object?>{
      'kind': 'Progress',
      'value': 72,
    }) as ProgressItem;
    expect(plain.value.isExpr, isFalse);
    expect(plain.value.number, 72);
  });

  test('Spinner 与 Collapse.loading 解析与往返', () {
    // Spinner：在不在转、转速、颜色
    final SpinnerItem spinner = parseBlock(<String, Object?>{
      'kind': 'Spinner',
      'active': false,
      'intervalMs': 120,
      'color': 'hint',
    }) as SpinnerItem;
    expect(spinner.active, isFalse);
    expect(spinner.intervalMs, 120);
    expect(spinner.color, 'hint');
    final Map<String, Object?> dumped = dumpItem(spinner);
    expect(dumped['active'], isFalse);
    expect(dumped['intervalMs'], 120);
    expect(dumped['color'], 'hint');

    // 缺省：在转、用客户端默认帧间隔、颜色取 schema 默认的 hint
    final SpinnerItem plain = parseBlock(<String, Object?>{'kind': 'Spinner'}) as SpinnerItem;
    expect(plain.active, isTrue);
    expect(plain.intervalMs, 0);
    expect(plain.color, 'hint');

    // Collapse.loading：真才回写
    final CollapseItem collapse = parseBlock(<String, Object?>{
      'kind': 'Collapse',
      'id': 'detail',
      'title': '详细信息',
      'loading': true,
      'child': <String, Object?>{'kind': 'Text', 'text': '内容'},
    }) as CollapseItem;
    expect(collapse.loading, isTrue);
    expect(dumpItem(collapse)['loading'], isTrue);
    expect(
      dumpItem(parseBlock(<String, Object?>{'kind': 'Collapse', 'id': 'a'})),
      isNot(contains('loading')),
      reason: '不写 loading 时不输出',
    );
  });

  test('手势与鼠标块：回调动作解析与往返', () {
    final GestureDetectorItem detector = parseBlock(<String, Object?>{
      'kind': 'GestureDetector',
      'behavior': 'translucent',
      'onTap': 'open',
      'onLongPress': <String, Object?>{
        'kind': 'call',
        'name': 'menu',
        'args': <String, Object?>{'why': 'long'},
      },
      'onSecondaryTap': <String, Object?>{
        'kind': 'route',
        'route': 'ext://demo/detail',
      },
      'child': <String, Object?>{'kind': 'Text', 'text': '点我'},
    }) as GestureDetectorItem;
    expect(detector.kind, 'GestureDetector');
    expect(detector.behavior, 'translucent');
    expect(detector.onTap?.name, 'open', reason: '字符串短写等于 call');
    expect(detector.onTap?.kind, ActionKind.call);
    expect(detector.onLongPress?.name, 'menu');
    expect(detector.onLongPress?.args, <String, Object?>{'why': 'long'});
    expect(detector.onSecondaryTap?.kind, ActionKind.route);
    expect(detector.onSecondaryTap?.route, 'ext://demo/detail');
    expect(detector.onTapDown, isNull, reason: '没写的回调是空的');
    expect(detector.children.length, 1, reason: 'child 一块');
    expect(detector.gestureActions.values.whereType<UiAction>().length, 3);
    expect(detector.interactive, isTrue, reason: '有回调就算可交互');

    final Map<String, Object?> dumped = dumpItem(detector);
    expect(dumped['behavior'], 'translucent');
    expect(dumped.containsKey('onTapDown'), isFalse, reason: '空动作不写');
    final GestureDetectorItem again = parseBlock(dumped) as GestureDetectorItem;
    expect(again.behavior, detector.behavior);
    expect(again.onTap?.name, detector.onTap?.name);
    expect(again.onLongPress?.args, detector.onLongPress?.args);
    expect(again.onSecondaryTap?.route, detector.onSecondaryTap?.route);
    expect(again.children.length, 1);

    final GestureListenerItem listener = parseBlock(<String, Object?>{
      'kind': 'GestureListener',
      'onPointerDown': 'down',
      'onPointerSignal': 'wheel',
      'child': <String, Object?>{'kind': 'Text', 'text': '拖'},
    }) as GestureListenerItem;
    expect(listener.behavior, 'opaque', reason: '命中行为缺省 opaque');
    expect(listener.onPointerDown?.name, 'down');
    expect(listener.onPointerSignal?.name, 'wheel');
    expect(listener.onPointerMove, isNull);
    expect(dumpItem(parseBlock(dumpItem(listener))), dumpItem(listener));

    final MouseRegionItem region = parseBlock(<String, Object?>{
      'kind': 'MouseRegion',
      'cursor': 'CLICK',
      'opaque': false,
      'onHover': 'hover',
      'child': <String, Object?>{'kind': 'Text', 'text': '悬停'},
    }) as MouseRegionItem;
    expect(region.cursor, 'click', reason: '枚举取值归一化（忽略大小写）');
    expect(region.opaque, isFalse);
    expect(region.onHover?.name, 'hover');
    expect(dumpItem(region)['cursor'], 'click');
    expect(dumpItem(region)['opaque'], isFalse);
    expect(
      (parseBlock(<String, Object?>{'kind': 'MouseRegion', 'cursor': 'no-such-cursor'})
              as MouseRegionItem)
          .cursor,
      'defer',
      reason: '未知光标取 defer',
    );
  });

  test('手势块：拖动、缩放、中键与压感解析与往返', () {
    final GestureDetectorItem detector = parseBlock(<String, Object?>{
      'kind': 'GestureDetector',
      'onTapMove': 'move',
      'onTertiaryTapUp': 'middle',
      'onSecondaryLongPress': <String, Object?>{
        'kind': 'call',
        'name': 'rightMenu',
      },
      'onTertiaryLongPress': 'midLong',
      'onVerticalDragUpdate': 'vUpdate',
      'onHorizontalDragEnd': 'hEnd',
      'onPanUpdate': 'panUpdate',
      'onPanEnd': 'panEnd',
      'onScaleUpdate': 'zoom',
      'onForcePressPeak': 'peak',
      'child': <String, Object?>{'kind': 'Text', 'text': '拖我'},
    }) as GestureDetectorItem;
    expect(detector.onTapMove?.name, 'move');
    expect(detector.onTertiaryTapUp?.name, 'middle');
    expect(detector.onSecondaryLongPress?.name, 'rightMenu');
    expect(detector.onTertiaryLongPress?.name, 'midLong');
    expect(detector.onVerticalDragUpdate?.name, 'vUpdate');
    expect(detector.onHorizontalDragEnd?.name, 'hEnd');
    expect(detector.onPanUpdate?.name, 'panUpdate');
    expect(detector.onPanEnd?.name, 'panEnd');
    expect(detector.onScaleUpdate?.name, 'zoom');
    expect(detector.onForcePressPeak?.name, 'peak');
    expect(detector.onScaleStart, isNull, reason: '没写的回调是空的');
    expect(
      detector.gestureActions.values.whereType<UiAction>().length,
      10,
      reason: '手势动作表要把新字段也收进来',
    );

    final Map<String, Object?> dumped = dumpItem(detector);
    expect(dumped.containsKey('onScaleStart'), isFalse, reason: '空动作不写');
    final GestureDetectorItem again = parseBlock(dumped) as GestureDetectorItem;
    expect(again.onTertiaryTapUp?.name, detector.onTertiaryTapUp?.name);
    expect(again.onSecondaryLongPress?.name, detector.onSecondaryLongPress?.name);
    expect(again.onPanUpdate?.name, detector.onPanUpdate?.name);
    expect(again.onScaleUpdate?.name, detector.onScaleUpdate?.name);
    expect(again.onForcePressPeak?.name, detector.onForcePressPeak?.name);
    expect(dumpItem(again), dumped, reason: '往返稳定');
  });

  test('ThemeScope：data 原样往返，child 只有一块', () {
    final Map<String, Object?> data = <String, Object?>{
      'text': <String, Object?>{'main': '#ff202124'},
    };
    final ThemeScopeItem item = parseBlock(<String, Object?>{
      'kind': 'ThemeScope',
      'data': data,
      'child': <String, Object?>{'kind': 'Text', 'text': '带样式的子块'},
    }) as ThemeScopeItem;
    expect(item.kind, 'ThemeScope');
    expect(item.data, data, reason: '库不解释 data，原样携带');
    expect(item.children.length, 1);
    expect(item.children.first.kind, 'Text');
    final Map<String, Object?> dumped = dumpItem(item);
    expect(dumped['data'], data);
    expect((dumped['child']! as Map)['kind'], 'Text');
    expect(dumped.containsKey('children'), isFalse, reason: '单块容器写 child');
  });

  test('ValueScope：values 原样往返，child 只有一块', () {
    final List<Object?> values = <Object?>[
      <String, Object?>{'id': 'count', 'value': 0},
      <String, Object?>{'id': 'title', 'value': '值作用域', 'final': true},
    ];
    final ValueScopeItem item = parseBlock(<String, Object?>{
      'kind': 'ValueScope',
      'id': 'panel',
      'values': values,
      'child': <String, Object?>{'kind': 'Text', 'text': '值作用域'},
    }) as ValueScopeItem;
    expect(item.kind, 'ValueScope');
    expect(item.id, 'panel');
    expect(item.values, values, reason: '库不解释 values，原样携带');
    expect(item.children.length, 1);
    expect(item.children.first.kind, 'Text');
    final Map<String, Object?> dumped = dumpItem(item);
    expect(dumped['id'], 'panel');
    expect(dumped['values'], values);
    expect((dumped['child']! as Map)['kind'], 'Text');
    expect(dumped.containsKey('children'), isFalse, reason: '单块容器写 child');
    expect(
      dumpItem(parseBlock(dumped)),
      dumped,
      reason: '往返稳定',
    );
  });

  test('Button：label 可选，glyph 与 color 都能往返', () {
    // 纯图标按钮：不写 label
    final ButtonItem icon = parseBlock(<String, Object?>{
      'kind': 'Button',
      'variant': 'simple',
      'icon': 'play',
      'size': 128,
    }) as ButtonItem;
    expect(icon.label.isEmpty, isTrue);
    expect(icon.color, isEmpty, reason: '不写 color 就是不指定，按主题取色');

    final ButtonItem glyph = parseBlock(<String, Object?>{
      'kind': 'Button',
      'glyph': '▶',
      'color': 'accent',
    }) as ButtonItem;
    expect(glyph.glyph, '▶');
    expect(glyph.color, 'accent');
    final Map<String, Object?> dumped = dumpItem(glyph);
    expect(dumped['glyph'], '▶');
    expect(dumped['color'], 'accent');

    // 语义色忽略大小写；未知取值退回“不指定”
    expect(
      (parseBlock(<String, Object?>{'kind': 'Button', 'color': 'ACCENT'}) as ButtonItem).color,
      'accent',
    );
    expect(
      (parseBlock(<String, Object?>{'kind': 'Button', 'color': '#ff0000'}) as ButtonItem).color,
      isEmpty,
      reason: 'color 只接受语义名，不是色值',
    );
  });
}
