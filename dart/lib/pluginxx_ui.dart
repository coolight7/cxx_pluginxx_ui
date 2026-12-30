/// `pluginxx_ui`：插件界面描述层（与渲染器无关）的 Dart 绑定
///
/// 与 C++ 绑定（`cxx_pluginxx_ui`）一一对应，两端共享 `schema/` 定义与 `fixtures/`：
/// - [ItemData] / [UiDocument]：规范模型（按 kind 拆成子类：`TextItem` / `RowItem` / …，
///   公共字段在 [ItemData]，各 kind 自己的字段在它的子类里，见 `src/gen/model.g.dart`；
///   字段都是 `final`，构造函数写全字段，构造后改字段用 `copyWith` 换新对象）
/// - [PluginCapabilities] / [Limits]：客户端能力与上限
/// - [parseDocument] / [parseBlocks] / [parseBlock]：JSON → 模型（校验 + 上限 + 提示）
/// - [normalizeContentPayload] / [unwrapContentPayload] / [isContentDocument]：
///   插件内容载荷的形状归一与判定（单块 / `{json, data}` 包装 / 裸数组 / 文档）
/// - [adaptDocument] / [adaptBlocks] / [adaptItem]：模型 + 能力 → 客户端可渲染的模型
/// - [plainText] / [plainTextItem] / [plainTextDocument]：模型 → 纯文本（日志 / 降级）
/// - [bindVariables] / [bindText] / [bindTextValue]：变量绑定（`{"var": …}` 与 `{…}` 插值）
/// - [applyBinds] / [applyValues] / [applyDocumentValues] / [hasValuePositions] / [UiExpr]：
///   值位置求值（`{"$bind": …}` 表达式在前，变量与插值在后；与 C++ 侧同名同义）
/// - [collectValueRefs] / [broadcastTableOfJson]：一份界面引用到的值（订阅与重画）
/// - [runsAnimation]：一份界面 JSON 里有没有随时间变化的内容（要不要按帧重绘）
/// - [resolveTextValue]：文本取值 → 屏幕上的文本
/// - [resolveSize] / [resolveEdges] / [sizeInCells]：尺寸与边距换算
/// - [valueVar] / [valueText] / [valueBind] / [valueNode]：值位置的快捷构造（JSON 形态，
///   与 kit 里的同名组件构建器 `varValue` / `textVar` 区分）
/// - [UiValue] / [parseUiArgsTable] / [parseUiValueNode]：值表达式（每帧求值）
/// - [SlotChoice] / [SlotSpec] / [SlotKind]：可选样式的候选与槽位模型
/// - [PluginUiContentSource] / [PluginUiContentItem] / [PluginUiContentCandidate] /
///   [PluginUiSlotHandle]：渲染层读内容、激活槽位的接口与模型（实现由用到它的主程序提供）
/// - [KitRuntime]：kit 模板展开（具体 kit 组件见 `gen/kit.g.dart`）
///
/// 用法（客户端渲染层）：
/// ```dart
/// final UiDocument doc = parseDocument(jsonFromPlugin);
/// final UiDocument renderable = adaptDocument(doc, myCapabilities);
/// for (final ItemData block in renderable.blocks) {
///   // 按类型渲染（switch 是穷尽的）：适配后只会出现 myCapabilities 声明支持的组件
/// }
/// ```
library pluginxx_ui;

export 'src/adapt.dart';
export 'src/bind.dart';
export 'src/capabilities.dart';
export 'src/client.dart';
export 'src/content_shape.dart';
export 'src/content_source.dart';
export 'src/expr.dart';
export 'src/gen/adapt_rules.g.dart';
export 'src/gen/blocks.g.dart';
export 'src/gen/kit.g.dart';
export 'src/kit_runtime.dart';
export 'src/model.dart';
export 'src/parse.dart';
export 'src/plain_text.dart';
export 'src/refs.dart';
export 'src/size_runtime.dart';
export 'src/slot.dart';
export 'src/text_runtime.dart';
export 'src/value_build.dart';
export 'src/value_runtime.dart';
