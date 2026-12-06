// 本文件由 tools/gen_ui.dart 生成，请勿手工修改。
// 定义来源：schema/ui.def.json / schema/kit.def.json
// 组件表、枚举取值、默认值与解析上限（Dart 绑定）。

import '../model.dart';

/// 定义文件结构版本
const int kSchemaVersion = 2;

/// 组件词汇版本（新增 kind / 字段 / 枚举值时递增，只增不改）
const int kUiApiVersion = 6;

/// 默认留白（u）：Gap.size 的缺省值与基础 kit 的默认行距
const double kDefaultGap = 12;

/// 终端"每个字符格相当于多少 u"的默认值（横向）
const double kDefaultCellWidth = 8;

/// 终端"每个字符格相当于多少 u"的默认值（纵向）
const double kDefaultCellHeight = 20;

/// 组件表（组件名 / 级别 / 归属客户端 / 适配规则）
const List<BlockMeta> kBlockTable = <BlockMeta>[
  BlockMeta('Text', BlockLevel.core, '', AdaptRule.terminal),
  BlockMeta('Divider', BlockLevel.core, '', AdaptRule.plainTextMono),
  BlockMeta('Gap', BlockLevel.core, '', AdaptRule.plainTextMono),
  BlockMeta('Button', BlockLevel.core, '', AdaptRule.plainTextMono),
  BlockMeta('Block', BlockLevel.core, '', AdaptRule.flatten),
  BlockMeta('Row', BlockLevel.core, '', AdaptRule.flatten),
  BlockMeta('Column', BlockLevel.core, '', AdaptRule.flatten),
  BlockMeta('Expanded', BlockLevel.core, '', AdaptRule.flatten),
  BlockMeta('Spacer', BlockLevel.core, '', AdaptRule.skip),
  BlockMeta('SizedBox', BlockLevel.core, '', AdaptRule.flatten),
  BlockMeta('Padding', BlockLevel.core, '', AdaptRule.flatten),
  BlockMeta('Align', BlockLevel.core, '', AdaptRule.flatten),
  BlockMeta('Collapse', BlockLevel.core, '', AdaptRule.flatten),
  BlockMeta('Spinner', BlockLevel.optional, '', AdaptRule.skip),
  BlockMeta('ThemeScope', BlockLevel.optional, '', AdaptRule.flatten),
  BlockMeta('GestureDetector', BlockLevel.optional, '', AdaptRule.flatten),
  BlockMeta('GestureListener', BlockLevel.optional, '', AdaptRule.flatten),
  BlockMeta('MouseRegion', BlockLevel.optional, '', AdaptRule.flatten),
  BlockMeta('KV', BlockLevel.core, '', AdaptRule.plainTextMono),
  BlockMeta('Table', BlockLevel.core, '', AdaptRule.plainTextMono),
  BlockMeta('Tree', BlockLevel.core, '', AdaptRule.plainTextMono),
  BlockMeta('Progress', BlockLevel.core, '', AdaptRule.plainTextMono),
  BlockMeta('Badge', BlockLevel.core, '', AdaptRule.plainTextMono),
  BlockMeta('Control', BlockLevel.core, '', AdaptRule.plainTextMono),
  BlockMeta('Markdown', BlockLevel.core, '', AdaptRule.plainTextMono),
  BlockMeta('Icon', BlockLevel.optional, '', AdaptRule.glyphText),
  BlockMeta('Stack', BlockLevel.optional, '', AdaptRule.lastChild),
  BlockMeta('Image', BlockLevel.optional, '', AdaptRule.altText),
  BlockMeta('Diff', BlockLevel.optional, '', AdaptRule.plainTextMono),
  BlockMeta('Sparkline', BlockLevel.optional, '', AdaptRule.plainTextMono),
  BlockMeta('Diagram', BlockLevel.optional, '', AdaptRule.plainTextMono),
  BlockMeta('ListViewBase', BlockLevel.optional, '', AdaptRule.plainTextMono),
  BlockMeta('ListView', BlockLevel.optional, '', AdaptRule.plainTextMono),
  BlockMeta('musicxx.DirListView', BlockLevel.client, 'musicxx',
      AdaptRule.plainTextMono),
  BlockMeta('musicxx.SongListView', BlockLevel.client, 'musicxx',
      AdaptRule.plainTextMono),
  BlockMeta(
      'musicxx.AdaptLayout', BlockLevel.client, 'musicxx', AdaptRule.flatten),
  BlockMeta('musicxx.Shader', BlockLevel.client, 'musicxx', AdaptRule.skip),
  BlockMeta('musicxx.AnimatedBuilder', BlockLevel.client, 'musicxx',
      AdaptRule.flatten),
  BlockMeta('musicxx.SizeTransition', BlockLevel.client, 'musicxx',
      AdaptRule.flatten),
  BlockMeta('musicxx.FadeTransition', BlockLevel.client, 'musicxx',
      AdaptRule.flatten),
  BlockMeta('musicxx.SlideTransition', BlockLevel.client, 'musicxx',
      AdaptRule.flatten),
  BlockMeta('musicxx.ScaleTransition', BlockLevel.client, 'musicxx',
      AdaptRule.flatten),
  BlockMeta('musicxx.RotationTransition', BlockLevel.client, 'musicxx',
      AdaptRule.flatten),
  BlockMeta('UISlot', BlockLevel.optional, '', AdaptRule.skip),
];

/// 全部组件的名字（顺序与定义文件一致）
const List<String> kBlockNames = <String>[
  'Text',
  'Divider',
  'Gap',
  'Button',
  'Block',
  'Row',
  'Column',
  'Expanded',
  'Spacer',
  'SizedBox',
  'Padding',
  'Align',
  'Collapse',
  'Spinner',
  'ThemeScope',
  'GestureDetector',
  'GestureListener',
  'MouseRegion',
  'KV',
  'Table',
  'Tree',
  'Progress',
  'Badge',
  'Control',
  'Markdown',
  'Icon',
  'Stack',
  'Image',
  'Diff',
  'Sparkline',
  'Diagram',
  'ListViewBase',
  'ListView',
  'musicxx.DirListView',
  'musicxx.SongListView',
  'musicxx.AdaptLayout',
  'musicxx.Shader',
  'musicxx.AnimatedBuilder',
  'musicxx.SizeTransition',
  'musicxx.FadeTransition',
  'musicxx.SlideTransition',
  'musicxx.ScaleTransition',
  'musicxx.RotationTransition',
  'UISlot',
];

/// 支持的控制形态（第一版）
const List<String> kControlKinds = <String>[
  'buttons',
  'select',
  'checkbox',
  'switch',
  'text',
  'number',
  'password',
];

/// 枚举 textType 的取值
const List<String> kEnumTextType = <String>[
  'body',
  'caption',
  'title',
];

/// 枚举 color 的取值
const List<String> kEnumColor = <String>[
  'normal',
  'hint',
  'accent',
  'title',
  'error',
  'warning',
  'success',
  'tool',
  'thinking',
  'user',
  'assistant',
  'system',
];

/// 枚举 alignH 的取值
const List<String> kEnumAlignH = <String>[
  'start',
  'center',
  'end',
];

/// 枚举 alignHV 的取值
const List<String> kEnumAlignHV = <String>[
  'start',
  'center',
  'end',
  'stretch',
];

/// 枚举 mainAxis 的取值
const List<String> kEnumMainAxis = <String>[
  'start',
  'center',
  'end',
  'spaceBetween',
];

/// 枚举 blockVariant 的取值
const List<String> kEnumBlockVariant = <String>[
  'card',
  'inset',
  'plain',
];

/// 枚举 buttonVariant 的取值
const List<String> kEnumButtonVariant = <String>[
  'normal',
  'full',
  'simple',
];

/// 枚举 controlKind 的取值
const List<String> kEnumControlKind = <String>[
  'buttons',
  'select',
  'checkbox',
  'switch',
  'text',
  'number',
  'password',
];

/// 枚举 listLayout 的取值
const List<String> kEnumListLayout = <String>[
  'auto',
  'list',
  'grid',
  'multiList',
];

/// 枚举 listVariant 的取值
const List<String> kEnumListVariant = <String>[
  'card',
  'plain',
];

/// 枚举 actionKind 的取值
const List<String> kEnumActionKind = <String>[
  'none',
  'call',
  'route',
];

/// 枚举 sparkStyle 的取值
const List<String> kEnumSparkStyle = <String>[
  'block',
  'bar',
];

/// 枚举 imageFit 的取值
const List<String> kEnumImageFit = <String>[
  'contain',
  'cover',
  'fill',
  'fitWidth',
  'fitHeight',
  'none',
];

/// 枚举 axis 的取值
const List<String> kEnumAxis = <String>[
  'vertical',
  'horizontal',
];

/// 枚举 ease 的取值
const List<String> kEnumEase = <String>[
  'linear',
  'inQuad',
  'outQuad',
  'inOutQuad',
  'inCubic',
  'outCubic',
  'inOutCubic',
  'inSine',
  'outSine',
  'inOutSine',
  'outBack',
  'outElastic',
];

/// 枚举 hitTestBehavior 的取值
const List<String> kEnumHitTestBehavior = <String>[
  'deferToChild',
  'opaque',
  'translucent',
];

/// 枚举 mouseCursor 的取值
const List<String> kEnumMouseCursor = <String>[
  'defer',
  'basic',
  'click',
  'forbidden',
  'wait',
  'progress',
  'contextMenu',
  'help',
  'text',
  'verticalText',
  'cell',
  'precise',
  'move',
  'grab',
  'grabbing',
  'noDrop',
  'alias',
  'copy',
  'disappearing',
  'none',
  'zoomIn',
  'zoomOut',
  'resizeLeft',
  'resizeRight',
  'resizeUp',
  'resizeDown',
  'resizeUpLeft',
  'resizeUpRight',
  'resizeDownLeft',
  'resizeDownRight',
  'resizeColumn',
  'resizeRow',
  'resizeUpDown',
  'resizeLeftRight',
  'allScroll',
];

/// 枚举名 → 取值列表
const Map<String, List<String>> kEnums = <String, List<String>>{
  'textType': kEnumTextType,
  'color': kEnumColor,
  'alignH': kEnumAlignH,
  'alignHV': kEnumAlignHV,
  'mainAxis': kEnumMainAxis,
  'blockVariant': kEnumBlockVariant,
  'buttonVariant': kEnumButtonVariant,
  'controlKind': kEnumControlKind,
  'listLayout': kEnumListLayout,
  'listVariant': kEnumListVariant,
  'actionKind': kEnumActionKind,
  'sparkStyle': kEnumSparkStyle,
  'imageFit': kEnumImageFit,
  'axis': kEnumAxis,
  'ease': kEnumEase,
  'hitTestBehavior': kEnumHitTestBehavior,
  'mouseCursor': kEnumMouseCursor,
};
