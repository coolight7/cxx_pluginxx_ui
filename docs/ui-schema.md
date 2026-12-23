# 组件描述 schema v6

> 本文件由 `tools/gen_ui.dart` 生成，源是 `schema/ui.def.json`。

一份界面内容 = 可选包装（`title` / `subtitle`）+ 块数组（也可以直接给块数组）：

```jsonc
{
  "title": "我的插件设置",
  "subtitle": { "key": "demo.subtitle", "fallback": "值保存在 config.json" },
  "blocks": [ { "kind": "Text", "text": "一段文字" } ]
}
```

解析规则：kind 忽略大小写；未知 kind 走 `fallback` 或跳过；未知字段忽略；未知枚举值取默认值。

## 尺寸（长度单位 u）

| 形态 | 写法 | 含义 |
|---|---|---|
| 数值（u） | `12`、`8.5` | 逻辑长度：GUI 1u = 1 逻辑像素；终端按 `caps.cell` 换算成列/行 |
| percent | `{ "percent": 50 }` | 占**直接父容器**可分配空间的比例 |
| auto | `"auto"` 或省略 | 由内容决定 |
| 同步计算表达式 | `{ "kind": "lfo", "periodMs": 1600, "from": 40, "to": 72 }` | GUI 侧在构建 / 每帧同步求值（节点表见 `plugin-shader-bundle.md` §7）；终端侧按 auto 忽略 |

相对关系用节点表达：`Expanded{flex}` / `Spacer{flex}` / `Row.main` / `Align`。
数值不允许为负（解析时负数按 0 处理并记一条日志）。

尺寸字段（以及 `Progress.value`）除了字面量还能写**同步计算表达式**（值表达式：一个带 `kind` 的对象）：GUI 用与着色器参数同一套引擎在构建或每一帧同步求值（来源、过渡、动画、组合都在一份声明里，见 `plugin-shader-bundle.md` §7）。求值结果按 u 解释；写 `unit: "percent"` 就是"父容器比例"。

复数字段用 `Edges`：`12` / `{ "horizontal": 20, "vertical": 8 }` / `{ "left": 20, "top": 8 }`。

默认值（生成到三份绑定）：`defaults.gap = 12`、`defaults.cell = { width: 8, height: 20 }`。

## 文本（TextValue）

字符串，或 `{ "key": "i18n.key", "fallback": "缺键时的文本", "args": { "n": 3 } }`。
客户端优先按 `key` 取自己的语言表，取不到用 `fallback`；`args` 用于 `{n}` 这类命名占位替换。

## 值位置：字面量 / 变量 / 插值 / 计算表达式

尺寸、`visible`、`Progress.value`、文本、过渡块的 `value`、`AnimatedBuilder` 的通道、着色器参数这类"值位置"接受**四种写法**；属性上还可以写 `{"$bind": …}`（第五种，异步计算表达式，见下一节）：

```jsonc
12                                       // 1. 字面量
{ "var": "demo.song.name" }            // 2. 变量绑定（渲染前算一次）
"当前歌曲 {demo.song.name}"             // 3. 字符串插值（渲染前算一次）
{ "kind": "smooth", "of": { "kind": "source", "name": "demo.spectrum.level" } }  // 4. 同步计算表达式（构建 / 每帧求值）
```

| 写法 | 什么时候算 | 说明 |
|---|---|---|
| 字面量 | —— | 原值 |
| `{"var": id, "default"?, "unit"?}` | 每次构建前 | 取不到值时用 `default`，没有 `default` 就按"这个键没写"处理；`unit: "percent"` 把数字变成 `{"percent": n}` |
| 字符串里的 `{变量 id}` | 每次构建前 | 转义：`\{` → 字面量 `{`，`\\` → 字面量 `\`；不是变量 id 时按 `TextValue.args` 的同名参数替换（`{n}` 继续可用），都没有就换空串并记一条 `missing` |
| `{"kind": …}`（同步计算表达式） | 构建 / 每帧 | 与着色器参数同一套引擎（节点表见 `docs/value-runtime.md`）；`source` 先按变量表解析，再回落到客户端提供的派生来源 |
| `{"$bind": …}`（异步计算表达式） | 内容刷新时（解析前） | 结果写回属性，随新内容异步推到界面；见下一节 |

**"异步 / 同步"说的是界面拿到结果的时机，不是表达式能做异步操作**：两种都是纯计算，
不能发请求，也没有 Promise 或 `await`。同步计算表达式由客户端渲染层在本次构建或每一帧当场求值；
异步计算表达式由插件框架在内容生成 / 刷新时算好，随新内容推到界面。

手写这几种写法容易写错键名，用 `build::valueVar` / `valueText` / `valueBind` / `valueNode`
（Dart：`valueVar` / `valueText` / `valueBind` / `valueNode`）生成。

模型里的 `TextValue` 带一个 `rawJson`：kit 里传给 `text` 的值对象（`{"var": …}` / `{"kind": …}`）
原样保存并在序列化时写回，主程序求值时再换（`$bind` 由异步计算表达式单独记录）。

变量 id 三种前缀：`<客户端>.*`（客户端状态）、`scope:<客户端>.*`（当前插槽作用域）、`plugin.<插件 id>.*`（插件广播频道，可跨插件）。声明用到的变量（内容的 `inputs`）才会被订阅，也只有它们进 `context`。

### 异步计算表达式（`$bind`，旧称属性表达式）

第五种写法写在**属性上**：`$bind` 求值一次，结果写回该属性（可以是数字 / 文本 / 布尔 /
数组 / 对象）。它与上面四种不重叠：那四种是值位置本身，`$bind` 是“这个属性由表达式算”。
插件框架在内容刷新时求值，结果随新内容异步推到界面；它不支持 Promise / `await`，只能读变量与作用域。

```jsonc
{ "text": { "$bind": "song.name + \" - \" + song.artist" } }
{ "visible": { "$bind": { "expr": "count != 0", "default": false, "follow": false } } }
```

- 表达式只读名字（广播值 + 作用域三段 `args` / `data` / `values`），不访问文件、环境变量或网络；
- 语法与函数见 `include/pluginxx/ui/expr.h`：四则、比较、逻辑、取成员与下标，函数有
  `len` / `lookup` / `coalesce` / `str` / `num` / `contains` / `has`；Dart 侧是同一套（`src/expr.dart`），
  两端跑同一份夹具 `fixtures/bind-expr.json`；
- `default` 是求值失败或取不到值时的字面量（旧键 `fallback` 仍能读）；
- `follow: false` 只表示“这条绑定引用的名字变化时不必因为我重算”，取值不冻结；
- 客户端能力段 `values.bind` 为假时只铺 `default`，不求值。

### 作用域与表达式里的名字

一份界面的作用域（`pluginxx::ui::UiScope`）给表达式三段固定名字，与 `scope:` 前缀一一对应：

| 表达式里的名字 | 对应的 id | 内容 |
|---|---|---|
| `args` | `scope:<客户端>.slot.args` | 主程序给这份界面的参数对象（工具行的调用数据在 `args.tool`） |
| `data` | `scope:<客户端>.data` | 插件自己带的常量数据 |
| `values` | `scope:<客户端>.…` | 主程序按完整 id 填的作用域变量，写成 `values["scope:<客户端>.名字"]` |

`{"var": …}` 与字符串插值除了整 id，也接受带成员路径的写法
（`{"var": "scope:demo.data.song.title"}`、`"当前歌曲 {scope:demo.data.song.title}"`）：
成员逐层取，取不到按缺值处理。

`local` 是旧的保留名（主程序填什么就是什么）。新代码一律用 `scope:`；主程序不再填 `local`
时，表达式里出现 `local` 只会得到 null，并记一条提示。

## 动作

```jsonc
"action": "openSettings"                                  // 短写 = call（回自己）
"action": { "kind": "call", "name": "openSettings" }
"action": { "kind": "call", "name": "plugin.other.refresh", "args": {}, "timeoutMs": 800 }
"action": { "kind": "call", "name": "demo.player.play" }
"action": { "kind": "route", "route": "ext://demo/settings" }
"action": { "kind": "none" }
```

`call` 的能力名按前缀决定交给谁：短名回自己、`plugin.<插件 id>.<名字>` 找那个插件、`<客户端>.*` 找客户端。`timeoutMs` 只收紧这一次的等待（不写 = 由客户端声明与实现者决定）。

动作**不返回界面**：要改画面就重新生成内容（`<客户端>.ui.slot.update` 或 `push`）。

控件只在**值变化时立即派发**自己的动作，客户端把 `{"id":…,"value":…}` 合并进参数
（冲突时以客户端补的为准）；库不提供表单提交层，需要"保存"就自己放一个 `Button`。

## 公共字段

每个块都可以写这两个字段（不必在下面的组件表里逐个列出）：

| 字段 | 类型 | 说明 |
|---|---|---|
| `visible` | `value` | 是否渲染（字面量布尔或同步计算表达式；求值为假时不画这一块） |
| `action` | `action` | 整块可点（写法见「动作」一节） |
`value` 类型 = 字面量（数字 / 布尔 / 字符串 / 数组 / 颜色串 / `{"percent":n}`）**或同步计算表达式**（值表达式：`{"kind": …}` 节点，见 `plugin-shader-bundle.md` §7）；
`visible` 求值为假时这一块**不渲染**（表达式由客户端现算：客户端按自己的刷新节奏求值，就能做显隐动画）。

## 组件全集

级别：**core** = 两个渲染目标都必须实现；**optional** = 允许客户端不实现（按适配规则降级）；
**client** = 客户端专属（`<client>.<Name>` 命名空间）。

| kind | 级别 | 归属 | 字段 | 说明 |
|---|---|---|---|---|
| `Text` | core | — | `text`* `type` `color` `bold` `dim` `mono` `wrap` `maxLines` `align` | 一段文字 |
| `Divider` | core | — | — | 分隔线（样式由客户端主题决定） |
| `Gap` | core | — | `size` | 竖直留白（缺省取 defaults.gap） |
| `Button` | core | — | `label` `variant` `highlight` `icon` `glyph` `color` `size` `disabled` | 按钮（自己处理点击）：variant 定样式与宽度，highlight 定选中态，size 定高度；不写 label 就是纯图标按钮（图标与文字都没有时用 glyph 当文字），color 定内容色（会盖住选中 / 禁用态） |
| `Block` | core | — | `title` `variant` `padding` `margin` `child` | 卡片/内容块 |
| `Row` | core | — | `gap` `main` `cross` `children` | 横向排列 |
| `Column` | core | — | `gap` `main` `cross` `children` | 纵向排列 |
| `Expanded` | core | — | `flex` `child` | 按比例分剩余空间 |
| `Spacer` | core | — | `flex` | 纯占位（撑开） |
| `SizedBox` | core | — | `width` `height` `aspect` `child` | 固定尺寸/占位 |
| `Padding` | core | — | `padding`* `child` | 内边距 |
| `Align` | core | — | `align` `vertical` `child` | 对齐（终端垂直分量尽力而为） |
| `Collapse` | core | — | `id`* `title`* `expanded` `loading` `child` | 折叠分组（展开状态由客户端按 id 维护）；前导标记与 loading 的加载动画由客户端决定，形态可能随版本变化；loading 为真时仍可点击展开/折叠 |
| `Spinner` | optional | — | `active` `intervalMs` `color` | 加载动画的一帧：帧由客户端动画时钟推进，不支持的客户端不画（不占位） |
| `ThemeScope` | optional | — | `data` `child` | 子树样式作用域：包住一块内容，子树按 data 里声明的配色取色；data 的含义由客户端定义（客户端不支持时展开 child，样式不生效，内容照常显示） |
| `GestureDetector` | optional | — | `behavior` `onTapDown` `onTapUp` `onTapCancel` `onTap` `onDoubleTapDown` `onDoubleTapCancel` `onDoubleTap` `onLongPressDown` `onLongPressCancel` `onLongPressStart` `onLongPressMoveUpdate` `onLongPressUp` `onLongPressEnd` `onLongPress` `onSecondaryTapDown` `onSecondaryTapUp` `onSecondaryTapCancel` `onSecondaryTap` `onTapMove` `onTertiaryTapDown` `onTertiaryTapUp` `onTertiaryTapCancel` `onSecondaryLongPressDown` `onSecondaryLongPressCancel` `onSecondaryLongPressStart` `onSecondaryLongPressMoveUpdate` `onSecondaryLongPressUp` `onSecondaryLongPressEnd` `onSecondaryLongPress` `onTertiaryLongPressDown` `onTertiaryLongPressCancel` `onTertiaryLongPressStart` `onTertiaryLongPressMoveUpdate` `onTertiaryLongPressUp` `onTertiaryLongPressEnd` `onTertiaryLongPress` `onVerticalDragDown` `onVerticalDragStart` `onVerticalDragUpdate` `onVerticalDragEnd` `onVerticalDragCancel` `onHorizontalDragDown` `onHorizontalDragStart` `onHorizontalDragUpdate` `onHorizontalDragEnd` `onHorizontalDragCancel` `onPanDown` `onPanStart` `onPanUpdate` `onPanEnd` `onPanCancel` `onScaleStart` `onScaleUpdate` `onScaleEnd` `onForcePressStart` `onForcePressPeak` `onForcePressUpdate` `onForcePressEnd` `child` | 手势容器（对应 GestureDetector）：单击、双击、长按、右键、中键、拖动（垂直 / 水平 / 平移）、缩放、压感各自可接动作，另带按下、抬起、移动、取消这些过程回调；没写任何回调时只是个透明容器。行为默认 opaque（整块接收，与 Flutter 的 deferToChild 不同：透明子块也能点到）；同时写单击与双击时，单击要等双击判定超时（约 300 毫秒）。缩放、平移、单向拖动三组不能同时生效（与 Flutter 相同），同时写了按「缩放 > 平移 > 单向拖动」只接一组，其余忽略并记一条警告。回调动作会带上指针位置（参数里的 pointer 对象） |
| `GestureListener` | optional | — | `behavior` `onPointerDown` `onPointerMove` `onPointerUp` `onPointerCancel` `onPointerHover` `onPointerSignal` `onPointerPanZoomStart` `onPointerPanZoomUpdate` `onPointerPanZoomEnd` `child` | 原始指针事件容器（对应 Listener）：按下 / 移动 / 抬起 / 取消 / 悬停 / 滚轮 / 触控板平移缩放各自可接一个动作；没有回调时不拦截任何事件。动作参数带 pointer 对象（本地坐标、设备类型、按键位，移动类回调还有位移、滚轮还有滚动量）；移动类回调触发很密，插件自己节流 |
| `MouseRegion` | optional | — | `cursor` `opaque` `onEnter` `onExit` `onHover` `child` | 鼠标区域（对应 MouseRegion）：进入 / 离开 / 悬停各自可接一个动作，cursor 定鼠标指针形状（默认 defer = 交给外层）；opaque 为真（默认）时拦截子块下方的悬停事件。悬停只在桌面端有效，触屏不会触发 |
| `KV` | core | — | `pairs`* `keyWidth` `sep` | 键值两列 |
| `Table` | core | — | `header` `columns`* `rows` | 表格（未指定宽度的列按内容比例分剩余空间） |
| `Tree` | core | — | `connector` `nodes`* | 层级列表 |
| `Progress` | core | — | `value`* `total` `label` `unit` `showValue` `color` `thresholds` `width` | 进度/计量 |
| `Badge` | core | — | `text`* `color` | 状态小标签 |
| `Control` | core | — | `control`* `id`* `label` `help` `options` `value` `disabled` `integer` `min` `max` `step` `multiline` | 交互控件（值变化即派发） |
| `Markdown` | core | — | `text`* | markdown 源码 |
| `Icon` | optional | — | `name` `glyph` `size` `color` `alt` | 图标：GUI 用 name，终端用 glyph（都没有就跳过） |
| `Stack` | optional | — | `align` `vertical` `children` | 叠放（终端适配为取最后一个子节点） |
| `Image` | optional | — | `source` `src` `width` `height` `aspect` `radius` `blur` `opacity` `fit` `alt` | 图片：source 不做限制（惯例 cover/file/asset/url），取不到用 alt 替代；支持圆角、模糊与不透明度 |
| `Sparkline` | optional | — | `data`* `height` `glyphStyle` `min` `max` `color` `colors` `showLast` | 迷你趋势图（未实现时适配为末值文本） |
| `ListViewBase` | optional | — | `id` `items`* `layout` `variant` `height` `padding` `header` `footer` `emptyText` `itemAction` | 按应用的列表组件显示多条数据（只显示，没有工具条与编辑）。列表项除了 title/subtitle/trailing/image/icon/color/selected/action，还可写 custom（任意块，写了就整项内容由它画，行内自动插入的编辑/多选/拖拽按钮不受影响）、path（路径/身份）、isDir（目录项）与 data（附加数据，任意 JSON：本库只当原文携带，由客户端自己解释） |
| `ListView` | optional | — | `id` `items`* `layout` `variant` `height` `padding` `header` `footer` `emptyText` `itemAction` `toolbar` `menu` `itemMenu` `editAction` `saveAction` `addAction` `removeAction` `removeCheckedAction` `removeTipTitle` `positionAction` `refreshAction` `loadMoreAction` `enableCheck` `enableDrop` `showCount` | 带工具条的列表（编辑 / 多选 / 加删 / 定位 / 菜单 / 下拉刷新 / 加载更多）。列表项除 title/subtitle/trailing/image/icon/color/selected/action 外还可写 custom（任意块，整项内容由它画；行内自动插入的编辑/多选/拖拽按钮保留）、path、isDir、data |
| `UISlot` | optional | — | `slot`* `args` `fallback` | 在那位置渲染另一个插槽的内容：可以是应用预留的插槽，也可以是插件自己声明（`<客户端>.ui.slot.define`）的插槽。作用域变量继续有效，并额外提供 scope:<客户端>.slot.args（块上的 args）；没有注册内容、内容解析不出来、插槽被撤销或嵌套循环时画 fallback，没有 fallback 就不占位。只接受 insert / replace 两种插槽，嵌套深度最多 4 层 |

`*` = 必填。字段类型：`size` = 上面三种尺寸形态；`edges` = 四边数值；`text` = TextValue；
`action` = 上面四种动作；`item` = 一个子块（对象）；`items` = 子块数组；其余同名。

## 适配规则（客户端不支持的块怎么降级）

| kind | 规则 | 含义 |
|---|---|---|
| `Text` | `terminal` | 最终降级目标（Text）：任何客户端都必须支持 |
| `Divider` | `plainTextMono` | 该节点的纯文本，包成 Text(mono=true) |
| `Gap` | `plainTextMono` | 该节点的纯文本，包成 Text(mono=true) |
| `Button` | `plainTextMono` | 该节点的纯文本，包成 Text(mono=true) |
| `Block` | `flatten` | 展开子节点（容器不再成立，子节点各自降级） |
| `Row` | `flatten` | 展开子节点（容器不再成立，子节点各自降级） |
| `Column` | `flatten` | 展开子节点（容器不再成立，子节点各自降级） |
| `Expanded` | `flatten` | 展开子节点（容器不再成立，子节点各自降级） |
| `Spacer` | `skip` | 跳过（无降级形态） |
| `SizedBox` | `flatten` | 展开子节点（容器不再成立，子节点各自降级） |
| `Padding` | `flatten` | 展开子节点（容器不再成立，子节点各自降级） |
| `Align` | `flatten` | 展开子节点（容器不再成立，子节点各自降级） |
| `Collapse` | `flatten` | 展开子节点（容器不再成立，子节点各自降级） |
| `Spinner` | `skip` | 跳过（无降级形态） |
| `ThemeScope` | `flatten` | 展开子节点（容器不再成立，子节点各自降级） |
| `GestureDetector` | `flatten` | 展开子节点（容器不再成立，子节点各自降级） |
| `GestureListener` | `flatten` | 展开子节点（容器不再成立，子节点各自降级） |
| `MouseRegion` | `flatten` | 展开子节点（容器不再成立，子节点各自降级） |
| `KV` | `plainTextMono` | 该节点的纯文本，包成 Text(mono=true) |
| `Table` | `plainTextMono` | 该节点的纯文本，包成 Text(mono=true) |
| `Tree` | `plainTextMono` | 该节点的纯文本，包成 Text(mono=true) |
| `Progress` | `plainTextMono` | 该节点的纯文本，包成 Text(mono=true) |
| `Badge` | `plainTextMono` | 该节点的纯文本，包成 Text(mono=true) |
| `Control` | `plainTextMono` | 该节点的纯文本，包成 Text(mono=true) |
| `Markdown` | `plainTextMono` | 该节点的纯文本，包成 Text(mono=true) |
| `Icon` | `glyphText` | Text(glyph)（无 glyph 则跳过） |
| `Stack` | `lastChild` | 保留最后一个子节点 |
| `Image` | `altText` | Text(alt)（无 alt 则跳过） |
| `Sparkline` | `plainTextMono` | 该节点的纯文本，包成 Text(mono=true) |
| `ListViewBase` | `plainTextMono` | 该节点的纯文本，包成 Text(mono=true) |
| `ListView` | `plainTextMono` | 该节点的纯文本，包成 Text(mono=true) |
| `UISlot` | `skip` | 跳过（无降级形态） |

适配保证可降级：降级结果只包含客户端声明支持的块，最多降到 `Text`（`terminal` 规则）。

## 能力段（客户端如实上报）

```jsonc
{
  "apiVersion": 6,
  "kind": "gui",                       // tui / gui，只用于粗判断
  "blocks": ["Text", "Divider", "…"],  // 实际支持的块
  "controls": ["buttons", "select", "…"],
  "cell": { "width": 8, height: 20 },  // 终端才有；GUI 省略（1u = 1 逻辑像素）
  "gap": 12,                          // 本客户端的默认行距
  "icons": ["play", "pause"],          // 可选：认识的图标名
  "percent": true, "aspect": true,     // 尺寸形态支持
}
```

> 解析规模不设上限（早期版本的层级 / 数量 / 文本字节 / 表格行列等限制已移除）。

## 越界处理

没有"按上限截断"这回事了：整份描述按原样解析，只有结构性错误（JSON 非法、
字段类型不符、组件不认识）才按规则跳过或降级。

---

本文件由 `tools/gen_ui.dart` 生成，请勿手改。
