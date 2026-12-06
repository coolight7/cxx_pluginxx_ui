// 本文件由 tools/gen_ui.dart 生成，请勿手工修改。
// 定义来源：schema/ui.def.json / schema/kit.def.json
#pragma once

// 组件表（kind / 级别 / 归属客户端 / 适配规则）、枚举取值、默认值与解析上限。

#include <pluginxx/ui/item.h>

#include <cstddef>
#include <string_view>

namespace pluginxx {
namespace ui {
namespace gen {

/// 定义文件结构版本（字段/组件结构变化时递增）
inline constexpr int kSchemaVersion = 2;
/// 组件词汇版本（新增 kind / 字段 / 枚举值时递增，只增不改）
inline constexpr int kUiApiVersion = 6;

/// 默认留白（u）：Gap.size 的缺省值与基础 kit 的默认行距
inline constexpr double kDefaultGap = 12;
/// 终端"每个字符格相当于多少 u"的默认值（横向）
inline constexpr double kDefaultCellWidth = 8;
/// 终端"每个字符格相当于多少 u"的默认值（纵向）
inline constexpr double kDefaultCellHeight = 20;

/// 组件表（顺序与定义文件一致）
inline constexpr BlockMeta kBlockTable[] = {
    {"Text", BlockLevel::Core, "", AdaptRule::Terminal, "一段文字"},
    {"Divider", BlockLevel::Core, "", AdaptRule::PlainTextMono,
     "分隔线（样式由客户端主题决定）"},
    {"Gap", BlockLevel::Core, "", AdaptRule::PlainTextMono,
     "竖直留白（缺省取 defaults.gap）"},
    {"Button", BlockLevel::Core, "", AdaptRule::PlainTextMono,
     "按钮（自己处理点击）：variant 定样式与宽度，highlight 定选中态，size "
     "定高度；不写 label 就是纯图标按钮（图标与文字都没有时用 glyph "
     "当文字），color 定内容色（会盖住选中 / 禁用态）"},
    {"Block", BlockLevel::Core, "", AdaptRule::Flatten, "卡片/内容块"},
    {"Row", BlockLevel::Core, "", AdaptRule::Flatten, "横向排列"},
    {"Column", BlockLevel::Core, "", AdaptRule::Flatten, "纵向排列"},
    {"Expanded", BlockLevel::Core, "", AdaptRule::Flatten, "按比例分剩余空间"},
    {"Spacer", BlockLevel::Core, "", AdaptRule::Skip, "纯占位（撑开）"},
    {"SizedBox", BlockLevel::Core, "", AdaptRule::Flatten, "固定尺寸/占位"},
    {"Padding", BlockLevel::Core, "", AdaptRule::Flatten, "内边距"},
    {"Align", BlockLevel::Core, "", AdaptRule::Flatten,
     "对齐（终端垂直分量尽力而为）"},
    {"Collapse", BlockLevel::Core, "", AdaptRule::Flatten,
     "折叠分组（展开状态由客户端按 id 维护）；loading "
     "为真时前导标记换成加载动画，仍可点击展开/折叠"},
    {"Spinner", BlockLevel::Optional, "", AdaptRule::Skip,
     "加载动画的一帧：帧由客户端动画时钟推进，不支持的客户端不画（不占位）"},
    {"ThemeScope", BlockLevel::Optional, "", AdaptRule::Flatten,
     "子树样式作用域：包住一块内容，子树按 data 里声明的配色取色；data "
     "的含义由客户端定义（客户端不支持时展开 "
     "child，样式不生效，内容照常显示）"},
    {"GestureDetector", BlockLevel::Optional, "", AdaptRule::Flatten,
     "手势容器（对应 "
     "GestureDetector）：单击、双击、长按、右键、中键、拖动（垂直 / 水平 / "
     "平移）、缩放、压感各自可接动作，另带按下、抬起、移动、取消这些过程回调；"
     "没写任何回调时只是个透明容器。行为默认 opaque（整块接收，与 Flutter 的 "
     "deferToChild "
     "不同：透明子块也能点到）；同时写单击与双击时，单击要等双击判定超时（约 "
     "300 毫秒）。缩放、平移、单向拖动三组不能同时生效（与 Flutter "
     "相同），同时写了按「缩放 > 平移 > "
     "单向拖动」只接一组，其余忽略并记一条警告。回调动作会带上指针位置（参数里"
     "的 pointer 对象）"},
    {"GestureListener", BlockLevel::Optional, "", AdaptRule::Flatten,
     "原始指针事件容器（对应 Listener）：按下 / 移动 / 抬起 / 取消 / 悬停 / "
     "滚轮 / "
     "触控板平移缩放各自可接一个动作；没有回调时不拦截任何事件。动作参数带 "
     "pointer "
     "对象（本地坐标、设备类型、按键位，移动类回调还有位移、滚轮还有滚动量）；"
     "移动类回调触发很密，插件自己节流"},
    {"MouseRegion", BlockLevel::Optional, "", AdaptRule::Flatten,
     "鼠标区域（对应 MouseRegion）：进入 / 离开 / 悬停各自可接一个动作，cursor "
     "定鼠标指针形状（默认 defer = 交给外层）；opaque "
     "为真（默认）时拦截子块下方的悬停事件。悬停只在桌面端有效，触屏不会触发"},
    {"KV", BlockLevel::Core, "", AdaptRule::PlainTextMono, "键值两列"},
    {"Table", BlockLevel::Core, "", AdaptRule::PlainTextMono,
     "表格（未指定宽度的列按内容比例分剩余空间）"},
    {"Tree", BlockLevel::Core, "", AdaptRule::PlainTextMono, "层级列表"},
    {"Progress", BlockLevel::Core, "", AdaptRule::PlainTextMono, "进度/计量"},
    {"Badge", BlockLevel::Core, "", AdaptRule::PlainTextMono, "状态小标签"},
    {"Control", BlockLevel::Core, "", AdaptRule::PlainTextMono,
     "交互控件（值变化即派发）"},
    {"Markdown", BlockLevel::Core, "", AdaptRule::PlainTextMono,
     "markdown 源码"},
    {"Icon", BlockLevel::Optional, "", AdaptRule::GlyphText,
     "图标：GUI 用 name，终端用 glyph（都没有就跳过）"},
    {"Stack", BlockLevel::Optional, "", AdaptRule::LastChild,
     "叠放（终端适配为取最后一个子节点）"},
    {"Image", BlockLevel::Optional, "", AdaptRule::AltText,
     "图片：source 不做限制（惯例 cover/file/asset/url），取不到用 alt "
     "替代；支持圆角、模糊与不透明度"},
    {"Diff", BlockLevel::Optional, "", AdaptRule::PlainTextMono,
     "差异对比（未实现时适配为等宽文本）"},
    {"Sparkline", BlockLevel::Optional, "", AdaptRule::PlainTextMono,
     "迷你趋势图（未实现时适配为末值文本）"},
    {"Diagram", BlockLevel::Optional, "", AdaptRule::PlainTextMono,
     "状态图（未实现时适配为等宽文本）"},
    {"ListViewBase", BlockLevel::Optional, "", AdaptRule::PlainTextMono,
     "按应用的列表组件显示多条数据（只显示，没有工具条与编辑）。列表项除了 "
     "title/subtitle/trailing/image/icon/color/selected/action，还可写 "
     "custom（任意块，写了就整项内容由它画，行内自动插入的编辑/多选/"
     "拖拽按钮不受影响）、path（路径/身份）、isDir（目录项）与 "
     "data（附加数据，任意 JSON：本库只当原文携带，由客户端自己解释）"},
    {"ListView", BlockLevel::Optional, "", AdaptRule::PlainTextMono,
     "带工具条的列表（编辑 / 多选 / 加删 / 定位 / 菜单 / 下拉刷新 / "
     "加载更多）。列表项除 "
     "title/subtitle/trailing/image/icon/color/selected/action 外还可写 "
     "custom（任意块，整项内容由它画；行内自动插入的编辑/多选/"
     "拖拽按钮保留）、path、isDir、data"},
    {"musicxx.DirListView", BlockLevel::Client, "Musicxx",
     AdaptRule::PlainTextMono,
     "目录/文件列表（对应客户端内置的 "
     "DirList）：一层目录的条目，顶部路径栏（可带“上一级”动作）；写了 multi "
     "才在行尾出勾选框（勾选态取条目的 selected，变化派发 selectAction）；给了 "
     "refreshAction / loadMoreAction "
     "就能在列表内下拉刷新、滑到底加载更多；条目带 "
     "data（附加数据）时由本客户端自己解释（musicxx：data.song = "
     "这一项是一首歌，画成歌曲样式；其他客户端按普通列表降级）；进入目录与选中"
     "态都由插件维护"},
    {"musicxx.SongListView", BlockLevel::Client, "Musicxx",
     AdaptRule::PlainTextMono,
     "歌曲结果列表（对应客户端内置的歌曲列表）：条目只需要 data.song（type / "
     "src / artist / name / fileName / size / durationMs / cover，与 "
     "musicxx.DirListView "
     "的歌曲项同一套写法）；行样式、点行播放（整份结果当作播放队列）、内置歌曲"
     "菜单、空列表提示都由客户端画；loading "
     "为真表示结果还在取：客户端只画列表的加载占位（闪光占位），不看 items "
     "也不看 emptyText，取到以后去掉这个标记再给 items；itemMenu "
     "的项排在内置菜单之后，点了派发给插件（参数带 listId / index / "
     "itemId）；进播放页跟随客户端设置，其它客户端退成文本列表"},
    {"musicxx.AdaptLayout", BlockLevel::Client, "Musicxx", AdaptRule::Flatten,
     "按窗口宽高比切换两套内容（对应客户端内置的 XXAdaptiveLayout）：宽高比 < "
     "1 用 columnBody，否则用 rowBody；给了第二套就按比例分两栏（其他客户端用 "
     "rowBody）"},
    {"musicxx.Shader", BlockLevel::Client, "Musicxx", AdaptRule::Skip,
     "插件着色器（字段集照搬 shader bundle 文档；其他客户端跳过）"},
    {"musicxx.AnimatedBuilder", BlockLevel::Client, "Musicxx",
     AdaptRule::Flatten,
     "动画作用域：声明若干通道（each "
     "是一条值表达式），子树每帧重建（其他客户端展开子节点）"},
    {"musicxx.SizeTransition", BlockLevel::Client, "Musicxx",
     AdaptRule::Flatten,
     "尺寸过渡：按 value（0~1）把子节点从 0 撑开 / "
     "收拢（其他客户端展开子节点）"},
    {"musicxx.FadeTransition", BlockLevel::Client, "Musicxx",
     AdaptRule::Flatten,
     "透明度过渡：按 value（0~1）淡入淡出（其他客户端展开子节点）"},
    {"musicxx.SlideTransition", BlockLevel::Client, "Musicxx",
     AdaptRule::Flatten,
     "位移动画：按 value（0~1）从 from 移到 to（单位 = "
     "自身尺寸的倍数；其他客户端展开子节点）"},
    {"musicxx.ScaleTransition", BlockLevel::Client, "Musicxx",
     AdaptRule::Flatten,
     "缩放动画：按 value（0~1）从 from 缩放到 to（其他客户端展开子节点）"},
    {"musicxx.RotationTransition", BlockLevel::Client, "Musicxx",
     AdaptRule::Flatten,
     "旋转动画：按 value（0~1）从 from 转到 to（单位 = "
     "圈数；其他客户端展开子节点）"},
    {"UISlot", BlockLevel::Optional, "", AdaptRule::Skip,
     "在那位置渲染另一个插槽的内容：可以是应用预留的插槽，也可以是插件自己声明"
     "（musicxx.ui.slot.define）的插槽。作用域变量继续有效，并额外提供 "
     "scope:musicxx.slot.args（块上的 "
     "args）；没有注册内容、内容解析不出来、插槽被撤销或嵌套循环时画 "
     "fallback，没有 fallback 就不占位。只接受 insert / replace "
     "两种插槽，嵌套深度最多 4 层"},
};
inline constexpr std::size_t kBlockCount =
    sizeof(kBlockTable) / sizeof(kBlockTable[0]);

/// 支持的控制形态（第一版）
inline constexpr std::string_view kControlKinds[] = {
    "buttons", "select", "checkbox", "switch", "text", "number", "password",
};

/// 枚举取值表（解析时校验，未知取值退到默认值）
inline constexpr std::string_view kEnumTextType[] = {
    "body",
    "caption",
    "title",
};
inline constexpr std::string_view kEnumColor[] = {
    "normal",  "hint", "accent",   "title", "error",     "warning",
    "success", "tool", "thinking", "user",  "assistant", "system",
};
inline constexpr std::string_view kEnumAlignH[] = {
    "start",
    "center",
    "end",
};
inline constexpr std::string_view kEnumAlignHV[] = {
    "start",
    "center",
    "end",
    "stretch",
};
inline constexpr std::string_view kEnumMainAxis[] = {
    "start",
    "center",
    "end",
    "spaceBetween",
};
inline constexpr std::string_view kEnumBlockVariant[] = {
    "card",
    "inset",
    "plain",
};
inline constexpr std::string_view kEnumButtonVariant[] = {
    "normal",
    "full",
    "simple",
};
inline constexpr std::string_view kEnumControlKind[] = {
    "buttons", "select", "checkbox", "switch", "text", "number", "password",
};
inline constexpr std::string_view kEnumListLayout[] = {
    "auto",
    "list",
    "grid",
    "multiList",
};
inline constexpr std::string_view kEnumListVariant[] = {
    "card",
    "plain",
};
inline constexpr std::string_view kEnumActionKind[] = {
    "none",
    "call",
    "route",
};
inline constexpr std::string_view kEnumSparkStyle[] = {
    "block",
    "bar",
};
inline constexpr std::string_view kEnumImageFit[] = {
    "contain", "cover", "fill", "fitWidth", "fitHeight", "none",
};
inline constexpr std::string_view kEnumAxis[] = {
    "vertical",
    "horizontal",
};
inline constexpr std::string_view kEnumEase[] = {
    "linear",     "inQuad", "outQuad", "inOutQuad", "inCubic", "outCubic",
    "inOutCubic", "inSine", "outSine", "inOutSine", "outBack", "outElastic",
};
inline constexpr std::string_view kEnumHitTestBehavior[] = {
    "deferToChild",
    "opaque",
    "translucent",
};
inline constexpr std::string_view kEnumMouseCursor[] = {
    "defer",          "basic",
    "click",          "forbidden",
    "wait",           "progress",
    "contextMenu",    "help",
    "text",           "verticalText",
    "cell",           "precise",
    "move",           "grab",
    "grabbing",       "noDrop",
    "alias",          "copy",
    "disappearing",   "none",
    "zoomIn",         "zoomOut",
    "resizeLeft",     "resizeRight",
    "resizeUp",       "resizeDown",
    "resizeUpLeft",   "resizeUpRight",
    "resizeDownLeft", "resizeDownRight",
    "resizeColumn",   "resizeRow",
    "resizeUpDown",   "resizeLeftRight",
    "allScroll",
};

} // namespace gen
} // namespace ui
} // namespace pluginxx
