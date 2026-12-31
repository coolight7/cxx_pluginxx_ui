# 接入指引（integration）

这份文档写给三类人：

| 角色 | 要做的事 | 看哪几节 |
|---|---|---|
| **客户端**（真正的渲染器：终端界面、Flutter 界面） | 声明并发布自己的能力，解析插件的描述、适配、渲染、把控件与动作接起来 | §2、§4（控件与动作）、§8（新增渲染器清单） |
| **插件框架**（转发内容、不渲染，例如主程序的原生插件框架库） | 只把能力段与内容原样搬运，更新 C ABI 配置 | §3 |
| **插件作者** | 用构建器或 kit 生成描述，按能力协商选择组件 | §5、§6 |

组件的字段、枚举与适配规则见生成的 [`ui-schema.md`](ui-schema.md)，基础 kit 见
[`kit.md`](kit.md)。

---

## 1. 依赖接入

### 1.1 C++

```cmake
find_package(cxx_pluginxx_ui CONFIG REQUIRED)
target_link_libraries(<你的目标> PRIVATE cxx_pluginxx_ui_static)
```

- `cxx_pluginxx_ui`（INTERFACE，只有头）：只写构建器、只序列化 `<pluginxx/ui.h>` 里的模型时够用；
- `cxx_pluginxx_ui_static`（静态库）：用到 `parse*` / `adapt*` / `plainText*` / `lint*` /
  `capabilitiesToJson` 这些有实现的部分时必须链接它（插件框架库与插件 SDK 都要链，插件才画得出描述）。

库本身依赖 `cxx_utilxx_base`（JSON）与 `fmt`，由 CMake 的 `find_dependency` 自动解析；
头文件部分零依赖（`item.h` 只用标准库）。

### 1.2 Dart

```yaml
dependencies:
  pluginxx_ui:
    path: <本库>/dart
```

客户端包建议再写一个**转发出口**（一个只做 re-export 的 `lib/pluginxx_ui.dart`）：
应用层只从转发出口导入，就不必在自己的 `pubspec.yaml` 里再声明一次路径依赖。

导入后可直接用（与 C++ 绑定同名同义）：

```dart
import 'package:pluginxx_ui/pluginxx_ui.dart';

final ParseReport report = ParseReport();
final UiDocument doc = parseDocument(jsonFromPlugin, report: report);
final UiDocument renderable = adaptDocument(doc, myCapabilities);
for (final ItemData block in renderable.blocks) {
  // 按 block.kind 渲染
}
```

模型字段都是 `final`（构造时赋值）：解析、适配返回的对象可以直接共享，主程序不要再改它们的字段。
需要调整某个块（例如主程序往块里塞自己的子块）用 `copyWith(...)` 换一份新对象，没传的字段沿用原值；
`clone()` 与 `copyWith()` 等价（`ClientItem` 例外：`clone()` 会连专属字段表一起复制一份）。

### 1.3 JS

把 `js/pluginxx_ui_kit.js`（或客户端扩展 kit）**随插件目录分发**，让插件清单按顺序加载它：

```yaml
# plugin.yaml
scripts: [pluginxx_ui_kit.js, <client>_ui_kit.js, plugin.js]
```

脚本执行后全局有 `pluginxx.ui.kit`（扩展 kit 与基础 kit 写的是同一个对象，后加载的覆盖同名组件）。
主程序与插件框架**不要**内置预置 kit：改了 kit 就会影响已经装好的插件。

### 1.4 子模块与生成物

- 库通常以 git submodule 接入，子模块路径由各项目自己定（写在各自项目的构建文档里）；
- `gen/*`、`dart/lib/src/gen/*`、`js/pluginxx_ui_kit.js`、生成的文档与 fixture **都提交入库**，
  日常开发不跑生成器；只有改 `schema/` 时才跑：

```bash
dart run tools/gen_ui.dart            # 重新生成
dart run tools/gen_ui.dart --check    # 提交前检查：生成物与定义不一致时退出码 1
```

---

## 2. 客户端接入（渲染器）

### 2.1 声明能力段（第一步）

客户端**如实上报**自己能画什么。能力段既决定 `adapt()` 怎么降级，也是插件挑选组件的依据。

| 字段 | 说明 |
|---|---|
| `apiVersion` | 组件词汇版本（通常不用自己填） |
| `kind` | 渲染类型 `tui` / `gui`；**只用于粗判断**（"终端不给图片、不推着色器"），细判断一律用 `blocks` |
| `blocks` | 真正实现了的组件（少声明只会降级，多声明会画不出来） |
| `controls` | 真正实现了的控件形态（`buttons` / `select` / `checkbox` / `switch` / `text` / `number`） |
| `cell` | 只有格子模型的客户端才有：每个字符格相当于多少 u（默认 `{8, 20}`）；GUI 省略 = 1u 就是 1 逻辑像素 |
| `gap` | 本客户端的默认行距（`Gap.size` 缺省时用它，默认 12） |
| `icons` | 可选：认识的图标名清单 —— **只有"客户端自己有一套固定图标"时才写**；客户端没有这套图标（图标由插件自带资源提供）就不要写这一项，`Icon.name` 的含义由客户端在自己的文档里约定 |
| `percent` / `aspect` | 是否支持这两种尺寸形态（支持就照实写，不支持由 `adapt` 换掉） |
| `limits` | 解析与渲染上限（层级/数量/文本长度/表格行列…）；不填取库默认值 |

C++ 侧最省事的写法：

```cpp
pluginxx::ui::Capabilities caps = pluginxx::ui::fullCapabilities();  // 先取全集
caps.kind   = "tui";
caps.cell   = {8, 20};                                             // 终端才写
caps.blocks = {"Text", "Divider", /* … */};                        // 再按实际实现裁掉不支持的可选块
```

Dart 侧：

```dart
final PluginCapabilities caps = PluginCapabilities(
  kind: 'gui',
  blocks: ExternPluginUiCaps_c.blocks,
  controls: ExternPluginUiCaps_c.controls,
  // 没有图标清单：图标由插件自带资源，客户端不发布 icons
);
```

**纪律**：能力段里的每一项都要与渲染分支对得上。声明了却画不出来，插件就会拿到一份
"看起来支持"的能力，最终用户看到的是空白块。

### 2.2 发布能力段

内容由库生成（`capabilitiesToJson(caps)`），通道由客户端自己定（主程序配置、客户端状态快照、取内容时的参数……
要求见 §8.4 的三处一致）；插件侧通过自己的框架读这份能力（`host.info().ui` / `supportsBlock(name)` 这类）。

能力段在客户端生命周期内不变，插件侧按实例缓存解析结果即可。

### 2.3 解析

```cpp
pluginxx::ui::ParseReport report;
auto doc = pluginxx::ui::parseDocument(json, limits, &report);   // 也接受 {"blocks":[…]} / {"items":[…]} / 裸数组
for (const auto& w : report.warnings) { log(w); }
```

解析不会让整份描述失效：未知组件（`known == false`，客户端显示 `fallback` 或跳过）、未知字段、
未知枚举值、超限内容都各自降级处理。**不要因为一条 warning 就把整页丢掉。**

### 2.3.1 解析前先把值位置换成当前值

插件给的是 JSON 描述，`{"var": …}` / 字符串插值 / 异步计算表达式 `$bind` 要客户端在解析前换一次
（写法与语法见 `docs/ui-schema.md` 的“值位置”与“异步计算表达式”）：

| 步骤 | C++ | Dart |
|---|---|---|
| 1. `$bind` 求值（异步计算表达式） | 解析时记进 `AttrBind`，`resolveItem` 按 `BindEnv` 求值 | `applyBinds(raw, values, broadcasts: …)`：纯 JSON 变换 |
| 2. `{"var": …}` 与 `{id}` 插值 | `applyValues(raw, context, table, report)` | `bindVariables(raw, values)` |
| 两步合起来 | `applyValues` / `applyDocumentValues(raw, context, table, report)` | `applyValues` / `applyDocumentValues(raw, values, broadcasts: …)` |
| 3. 解析 | `parseDocument` | `parseDocument` |

- 顺序固定：先 `$bind` 再 `var` / 插值 —— 绑定的 `default` 里可以写 `{"var": …}`，
  由第二步换成真正的值；
- `$bind` 返回的 `refs` 是表达式引用的名字，`follow: false` 的也在里面（只是不参与
  “因它触发重算”）；缺值的名字在 `missing` 里，跟 `var` 的 `missing` 一起记日志；
- 名字解析都认文档顶层的 `broadcasts` 表（旧键 `vars`）：`$bind` 里的短名按表换成广播 id
  再取值（Dart 侧把表传给 `applyBinds` / `applyValues` 的 `broadcasts` 参数，
  `refs` 也记广播 id）；
- 没有值位置时（`hasValuePositions` 为假）求值只是把原文重新拼一遍：两端都原样返回原文，
  字段顺序与未知字段不变；
- 两端都有 `applyDocumentValues`：在有值位置时去掉顶层的 `broadcasts` / `vars`（它们是输入，
  不是展示内容）；只调 `applyValues` 时表还在结果里，两端的 `parseDocument` 都不动它们；
- `runsAnimation(node)`（两端）判界面 JSON 里有没有随时间变化的内容（每帧值节点、
  `Spinner.active`、`Collapse.loading`），客户端据此决定要不要按帧重绘；C++ 另有
  `runsAnimation(document)` 按解析后的文档判定（Dart 的模型不保留节点原文）；
- 能力段 `values.bind` 为假时不要求值，只铺 `default`（`applyBinds(..., enabled: false)`）。

### 2.4 适配

```cpp
pluginxx::ui::AdaptReport adaptReport;
auto renderable = pluginxx::ui::adaptDocument(doc, myCaps(), &adaptReport);
```

- 纯函数：同一输入 + 同一能力 → 同一输出；
- **保证降级到底**：结果只包含 `caps.blocks` 里声明的组件，最多降到 `Text`（`Icon` → `glyph` 文本、
  `Image` → `alt` 文本、`Stack` → 最后一个子节点、`Sparkline`/`Markdown` 不支持时
  降成等宽文本、尺寸形态不支持时换内容尺寸…）；
- 规则表在 `schema/ui.def.json` 的 `adapt` 段，由生成器产出（`gen/adapt_rules.g.h` /
  `gen/adapt_rules.g.dart`）。

**渲染层不要再写"我不支持谁"的分支**：那是两套实现，早晚与规则表不一致。渲染层只需要处理
"`caps.blocks` 里的组件"，其余情况在 `adapt` 那一步已经解决。

### 2.5 渲染要点

**尺寸**（`SizeValue` / `Edges`）

| 形态 | 客户端怎么做 |
|---|---|
| 数值（u，可小数） | GUI：1u = 1 设计像素，交给现有尺寸换算工具。终端：`caps.colsOf(u)` / `caps.rowsOf(u)` 换算成列/行（四舍五入；**留白换算成 0 就消失**；固定尺寸给正数时至少占 1 格） |
| `{"percent": n}` | 基准是**直接父容器本轮可分配的宽度**（已扣掉同级固定尺寸与间距）；高度基准是父容器可用高度，父容器高度无界时退化成内容尺寸 |
| `"auto"` / 省略 | 内容决定（文字长度、表格列内容、图标默认尺寸） |
| `Edges` | 一个字段（`padding` / `margin`）：数值 = 四边相同，`{horizontal, vertical}` = 两轴，`{left, top, …}` = 单边 |

**文本**：`TextValue` 是字符串或 `{key, fallback, args}`。按 `key` 查客户端词表 → 取不到用
`fallback` → 再取不到用 `key` 原文；`args` 做 `{n}` 命名占位替换。`type`（`body`/`caption`/`title`）
+ `bold` / `dim` / `mono` 映射到客户端自己的排版（终端没有字号，映射到主题色与加粗）。

**色调**：`color` 是语义色（`normal`/`hint`/`accent`/`success`/`warning`/`error` 等），由客户端
主题解释，不要当成具体颜色值。

**列表项的 `data`**：列表项是数据，项目自己的附加信息（例如“这一项对应的业务对象”）放
`data`（任意 JSON）。库只当原文携带，解析与序列化原样往返，**不校验也不解释里面的键**；语义
由客户端自己定义并在自己的文档里写清楚（例如某个客户端约定 `data.song` = 这一项是一首歌）。
不要让客户端自己的对象模型反向长进库里（见 §6.1）。

**终端额外注意**：`aspect` 只能按字符格的宽高比近似（`rows = ceil(cols × cell.width / (aspect × cell.height))`），
文档与插件指南都要写清这一点；`Table` 列宽自动分配 = 先量各列自然宽度，再把剩余空间按比例分给
未指定宽度的列（只剩一列未指定时它占满全部剩余）；总宽超出可用宽度时按比例压缩（终端可截断，不报错）。

**布局**：`Row`/`Column` 的 `main`（含 `spaceBetween`）与 `cross`、`Expanded`/`Spacer` 的 `flex`
是相对布局的主力，优先用它们，别用固定尺寸硬撑。

### 2.6 控件与动作

**库不提供"表单 + 提交"这一层**。控件只在**值变化时**立即派发自己的动作：

| 项 | 规定 |
|---|---|
| 动作 kind | `dispatch`（交回内容归属方，插件能力属于这一类；字符串短写等于它）/ `route`（跳转，可跳范围由客户端决定）/ `command`（客户端官方动作）/ `none` |
| 控件派发 | 值变化（勾选、输入完成、候选项点击）即派发：客户端把 `{"id":…,"value":…}` 合并进参数（插件自己写的 `args` 保留，冲突时以客户端补的为准） |
| 控件值类型 | `checkbox`/`switch` → 布尔；`text` → 字符串；`number` → 数值；`buttons`/`select` → 候选项 `value` 原值 |
| 控件状态 | 客户端维护（焦点、编辑中的文本、选中项、**本地覆盖值**），不属于描述；`value` 只在没有状态时作初值。**新视图到达时清空本地覆盖值**，否则插件改过配置后界面还显示旧值 |
| 校验 | 客户端做能立刻判断的校验（`number` 的 `min`/`max`/`step`、`select` 无候选项），失败在控件附近提示；插件自己仍要回退 |
| 未知 `control` 形态 | 退化成只读展示（`label` + 当前值），不影响页面其余部分 |

需要"一组值一起提交"时，**由客户端域内实现**（收自己维护的控件状态 + 自定义提交动作 id，
例如约定一个 `__submit` 动作），不要指望描述层有提交语义。

### 2.7 排障与降级输出

- `lintWithCaps(items, caps)`：开发期检查（u 值不是格的整数倍、同一行里固定宽度与 flex 混用、
  `percent` 出现在高度无界的父容器里、表格列宽合计超出、`wrap:false` 与 `maxLines` 互相抵消）。
  在 debug 构建里调用并记日志即可，不参与渲染。
- `plainText*`：模型 → 纯文本，用于日志、CLI、FFI 输出与"画不出来时的回退"。客户端把内容同时
  降级成纯文本后，排障时不用开图形界面也能看到插件给了什么。
- `ParseReport` / `AdaptReport` 的提示要落日志（`--debug` 或文件日志），它们是"插件为什么没显示"
  的第一手线索。

### 2.8 插槽与内容运行时（异步内容）

插件不再在渲染路径上被同步调用：它把界面写进内容缓存，客户端**只读缓存渲染**。

内容运行时只有一份（C++ 的 `pluginxx::ui::ContentRuntime`，在本库）：注册、激活、值订阅、
串行请求与最短间隔、结果记忆化都在里面。主程序用 `ContentHost`
（`pluginxx/ui/host/content_host.h`，目标 `cxx_pluginxx_ui_host`）把它接起来；渲染器只读主程序
给的条目与文档。

主程序接入（三步）：

1. **插槽表**：主程序自己的插槽表回答每个位置是哪种形态（`insert` / `replace` / `selectable` /
   `pageBackground` / `page` / `overlay` / `item`，能不能被 `UISlot` 嵌进来），经
   `ContentHost::Options::slotOf` 交给运行时；插件声明的插槽（`plugin.<插件 id>.ui.*`）另存。
2. **变量**：实现 `ContentVariableReader`（`read(id, scope)` / `watchMany` / `unwatchMany`）：
   - 全局变量（主程序的域前缀，如 `<client>.*`）与插件广播（`plugin.*`）由主程序读（广播表 / 当前值）；
   - 作用域变量（`scope:*`）走运行时给的作用域（`readScopeValue`，沿作用域链找；
     `scope:<client>.slot.args` 就是外层传的 `args`）；
   - `watchMany` / `unwatchMany` 把要订阅的值 id 交给主程序（引用计数由运行时管）；
   - 值变了主程序调 `notifyVariableChanged(id)`。
   `BroadcastContentVariables`（同头文件）可以直接读广播表。
3. **生成与定时**：`ContentHost::Options::generate`（入 `ContentRequest` 与完成回调；主程序调
   `pluginxx::host::runUiGenerate` 或自己的派发）与 `Options::schedulePump`（主程序按
   `nextDueInMs()` 定定时器，到点调 `pump()`；运行时不自带定时器）。

渲染器挂载（三步）：

1. 页面 / 插入块创建时 `activate(slot)`（可带作用域 `args` / `values` 与只关心的内容 `ids`），
   销毁时 `deactivate(handle)`；渲染时读 `contentsOf(slot)` 与 `renderDocument(entry, scope)`
   （Dart 侧是 `PluginUiContentSource.activate` / `deactivate` / `contentsOf` / `documentOf`）；
2. 嵌套插槽（`UISlot`）用 `activate(slot, parent: handle, args: …)`，返回的句柄 `valid == false`
   时画 `fallback`（深度超限 / 循环 / 不可嵌）；
3. 值变化与注册变化由主程序通知（插槽监听）；渲染器不写“哪些内容看哪些值”的规则。

规则：

- **渲染路径不能同步调插件**：没有缓存时 `insert` 不占位、`replace` 画内置界面、`UISlot` 画 `fallback`；
- **同一插槽可以有多份内容**（不同插件、同一插件不同 id），按 `order` 与注册顺序排；
  `replace` 只认第一份、`selectable` 只认选中那份（`setSelected`）；
- **刷新串行 + 只保留最新一次**：每条内容最多一个进行中请求，执行期间的变化只留最新一份
  `context`，执行完按 `minIntervalMs` 补发（没写就立即补发）；同一份 `context` 不重复请求
  （显式的 `slot.update` 例外）；
- **变量变化先重新绑定**（用户马上看到新值），**再**请求结构；两条路不要混；
- 缓存只在内存，插件停用 / 卸载 / 关闭时清掉；`ContentPipeline` 可替换（默认 = 绑定 → 解析 → 适配）。

补充（2026-11）：

- **注册带 `routes`**：普通页面背景在注册时就给适用的页面路由（内容还没生成，客户端得先按路由挑"这一页用哪一份"）。
  取舍规则由客户端定（例如"显式路由优先 → 注册顺序最靠后"），库只保存 `ContentRegistration.routes` 并在重新注册时更新；
  重新注册不带 `routes` = 回到"所有页面"。
- **只请求自己要的那份**：页面 / 浮层一个插槽上挂很多份、每次只用一份时，用 `activate(slot, values, ids: [itemId])`；
  变量订阅与变量变化引起的刷新也只限这几份。`ids` 与 `entryOf(slot, itemId)` 都只认**内容全名**
  `plugin.<插件 id>.<短 id>`：不同插件可以用同一个短 id，短 id 分不清是哪一份。
- **可选样式的候选先有名字**：`ContentRegistration.title` / `subtitle` 在用户选中之前就要显示；`entryOf` 对只注册未生成的内容也返回条目，
  名字取 `title`（没写就用短 id）；`setSelected` 存的也是全名。
- 插件停用（`PluginDetached`）只摘这个插槽上的订阅，**不删**插槽：插槽归主程序所有（应用预留的与插件声明的分开管）。

补充（2026-12）：**结果版本叫 `rev`**

- 每份结果（内容、弹窗内容、工具装饰、工具行）在自己的键上带一个单调递增的 `rev`：
  结果真的变了 +1，结果相同不递增也不通知界面；
- 界面侧只换比已显示的新版本，晚到的旧结果直接丢掉；
- `version` 只表示结构 / 接口版本（结构体 `version` 字段、`apiVersion`、接口表代次）；
  实例代次也不叫 `rev`：它回答的是"这次点击还属于同一个插件实例吗"。

补充（2026-12）：**最短刷新间隔在运行时里生效**

- 注册里写了 `minIntervalMs` 时，同一份内容两次请求的**开始时刻**至少隔这么久；
  没到点只记最新一份待发，到点才发；
- 运行时不自带定时器：调用方按 `nextDueInMs()` 定定时器，到点调 `ContentRuntime::pump()`；
  `Options::now` 可换成假时钟（测试与夹具用）；
- `force`（激活 / 显式 `slot.update`）不绕过这个间隔：只会让待发那一份在到点后一定发出。

补充（2026-12）：**结果里引用到的值自动订阅**

- 结果写进缓存后运行时扫一遍整份 JSON（`collectValueRefs`）：
  文档里引用到的值进订阅集合与渲染值表，插件不必再手写"只用于重画的值"；
- 引用来源：`{"var": "<id>"}`、`$bind`（表达式根名按文档 `broadcasts` 表换成广播 id；
  `follow: false` 的只取值、不触发重画）、文本里的 `{值 id}` 插值、每帧节点的 `name` / `source`
  （只取值、不触发重画）；`scope:` 作用域值不算订阅；
- 订阅集合 = 每条内容的 `inputs` ∪ `watched` ∪ 结果引用（`refs.all`）；注册 / 注销 /
  换 watched / 新结果 / 插件卸载都会重算这张集合再与已订阅的求差集，所以不会漏退也不会重复订阅；
- 值变化分两种：生成要读的（`inputs`）重新请求插件；只在文档里引用到的（`follow` 的引用 +
  `watched`）只通知挂载点重画，不进请求的 `context`；
- `ContentRegistration.watched` 保留，给"结果里没出现、但值变了要触发只重画"的 id 用；
  `setWatchedInputs(slot, itemId, ids)` 仍在，等价于改 `watched` 后重算订阅；
- 注销一条内容（`ContentUnregistered`）会退掉只有它需要的订阅，同一位置其他内容还要用的
  值继续订阅。

补充（2026-12）：**渲染记忆化按版本、值与作用域；值变化用脏标记**

- 记忆化键 = 结果版本 + 它引用到的值 + 作用域（`args` / `data` / `values`）：同一份内容在不同
  作用域下（例如嵌套 `UISlot` 换了 `args`）会重新求值，不会被上一份文档顶上；
- 值变化由主程序调 `notifyVariableChanged(id)`：
  引用到它的内容被标脏，`render` / `renderDocument` 下一次才重读值并重算；没脏、版本与作用域
  都没变时直接返回上一份文档，不读值也不做指纹；
- 只有真正引用该值的内容会重新解析：同一个插槽上没引用它的内容沿用记忆化（夹具里有用例）；
- 订阅 / 退订按批交给取值方：`ContentVariableReader::watchMany` / `unwatchMany` 默认逐个调
  `watch` / `unwatch`，实现方可以一次处理（例如只重建一次需求）；
- `ContentEntry` 不存 `bytes`（只为它把整份 JSON 序列化一遍不划算）；自省要字节数时取
  `json` 文本长度。

补充（2026-12）：**界面载荷形状工具与按帧值运行时**

- 界面载荷（`{blocks, broadcasts, data}` 这类对象）的形状工具在 C++ 侧下沉到库：
  `blocksOf(payload)`（裸数组 / `{blocks: [...]}` / 单个带 `kind` 的块对象，其余给空数组）、
  `dataOf(payload)`（`data` 对象，没写给空对象）；
- `broadcastTableOfJson(raw, notes)` 多了一个可选的 `notes` 出口：把忽略的原因逐条记进去
  （表不是对象、`local` 是保留名、名字为空或值不是非空字符串），主程序只负责按自己的日志格式打出来；
- C++ 新增 `FrameValueRuntime`（`pluginxx/ui/frame_runtime.h`）：每帧值节点按
  `属性名@节点原文` 缓存只解析一次，`applyFrame(items, nowMs)` 把这一帧的值写回字段并返回
  “有没有节点被求值”（调用方据此决定要不要继续按帧重画），`reset()` 清空缓存（动画从头开始）；
  时间基准按节点第一次出现算，同一份节点原文共用一份状态；节点解析失败、缓存满的提示走构造时
  给的可选日志出口。Dart 侧模型不保留节点原文，暂无对应物。

补充（2026-12）：**作用域构造约定（ScopeBuilder）**

- 作用域的三段（`slot` / `args` / `data`）与 `scope:<命名空间>.<名字>` 的拼法收在库的
  `ScopeBuilder`（`pluginxx/ui/scope.h`）：`ScopeBuilder(ns).slot(…).args(…).data(…).value(名字, 值)`
  填完取 `scope()`；`value` 的键由 `scopeValueId(ns, 名字)` 拼，客户端不再自己拼字符串；
- 每个位置在 `values` 里放哪些名字仍是项目数据（客户端决定），库只定三段名字与键的拼法；
  名字不要以 `.data` / `.slot.args` 结尾 —— 取值时这两个后缀先指向 `data` / `args`。

补充（2026-12）：**按位置列注册与改作用域值（C++）**

- `ContentRuntime::registrationsOf(slot)`：按 `order` 与注册顺序列出这个位置上的全部注册
  （只有注册信息，不带生成结果），渲染器列候选与自省用它；
- `ContentRuntime::updateScope(handle, args, values)`：改一个激活句柄的作用域两段（整份替换）；
  值没变什么都不做，变了通知这个位置重画（下一次渲染按新值重算）、生成要读作用域值的内容
  按需再请求一次（输入值没变就不会重复请求）；无效句柄返回 false；
- 主程序按 `registrationsOf(slot)` 列候选、按 `updateScope(handle, args, values)` 改作用域；
  自己改值那一套（旧 Dart 运行时的 `requestUpdate` 路径）不再需要。

补充（2026-12）：**内容运行时只有一份（C++）**

- 内容运行时收在 C++ 的 `ContentRuntime`（本库）：注册 / 激活 / 订阅 / 串行请求与最短间隔 /
  结果引用自动订阅 / 记忆化（版本、值、作用域）/ 脏标记 / 插槽形态取舍（`replace` /
  `selectable` / `pageBackground`）/ 嵌套深度与循环保护 / `valuesOf` / `refsOf` 都在它里；
  时间段由主程序按 `nextDueInMs()` 自己定定时器；
- Dart 的 `ContentHub` 与 `SlotCatalogue` 已删：Dart 包只留渲染侧的模块（模型、解析、适配、
  纯文本、绑定 / 值 / 文字运行时与 kit），加上内容来源接口 `content_source.dart`
  （`PluginUiContentSource` / `PluginUiContentItem` / `PluginUiSlotHandle`）；内容来源的实现
  由主程序给（音乐客户端是 `HostPluginUiContentSource`，数据来自主程序的 C++ 运行时）；
- 主程序共用的接线层是 `ContentHost`（`cxx_pluginxx_ui_host` 目标）：两家主程序都只写自己
  的插槽表、变量读取、生成派发与挂载策略；
- 求值：`runsAnimation(document)`（按解析后的文档判定）、`FrameValueRuntime`（每帧值写回字段）与
  `DefaultContentPipeline` 的 `resolvedText()` / `calls()`（快照拿求值后的文本）只有 C++；
  Dart 的 `applyBinds` / `applyValues` 带 `enabled` 开关（能力段 `values.bind` 为假时不求值），
  `applyDocumentValues` 与 JSON 形态的 `runsAnimation(node)` 两边都有（求值步骤见 §2.3.1）；
- 夹具 `fixtures/content-runtime-basic.json` 归 C++ 的 `tests/test_runtime.cpp`（Dart 不再
  跑内容运行时）；解析 / 适配的夹具仍由 C++ 与 Dart 两侧一起跑。

补充（2026-12）：**文档按挂载点句柄求值**

- 作用域在句柄上、文档在内容上：同一插槽有两个作用域不同的挂载点时，以前每份内容只有一份文档
  （按最后激活的挂载点求值）。现在文档与文档版本按 (内容, 句柄) 各存一份：
  - `ContentRuntime::render(entry, handle)` 的记忆化按 (内容全名, 句柄) 存，
    `deactivate(handle)` 删掉那个句柄在各内容上的记忆化；
  - `ContentRuntime::render(entry, scope, scopeKey = 0)` 给主程序自带作用域的场合指定记忆化键
    （`0` = 共用一份，位置当前作用域）；
  - `ContentHost::rendered(fullId, handle)` 按那个句柄的作用域求值；`rendered(fullId)`
    仍是不带句柄的读取（位置当前作用域：最后激活的句柄），快照 / 内容查询这类不分挂载点的
    读取用它；求值缓存按 (句柄, 内容全名) 分两层，`deactivate(handle)` 清掉那一层；
  - `Options::renderScopeOf(content, handle)` 多一个句柄参数：主程序按这个句柄取那份作用域
    （`handle == 0` 时用位置当前作用域）；
- 生成结果仍是一份（按内容存）：生成上下文与 `updateScope` 的作用域取“拥有这条内容的句柄”
  （最后激活、`ids` 为空或包含它的那个）；`updateScope(handle, …)` 只重请这个句柄 `ids` 里的
  条目，不碰别的挂载点的内容；
- 同一份内容被两个作用域不同的挂载点同时看、且生成函数声明了 `scope:` 输入时，生成结果只有
  一份（按“拥有它的句柄”的作用域）：要按作用域出不同结构，就让它们成为不同的内容 id。

---

## 3. 插件框架接入（转发方，不渲染）

插件框架不需要理解组件：它只搬运 JSON。

- 把客户端的能力段原样放进框架信息（例如 C ABI 配置结构体加一个字符串字段
  `ui_capabilities`），插件框架只校验"是不是 JSON 对象"，不解析内容；
- 取内容时把内容生成函数需要的上下文（声明过的依赖变量 → 当前值）原样传过去，插件在生成内容的那一刻就能
  按目标挑选组件；
- **插件框架不做适配、不读组件表**：内容由主程序解析与降级。框架里再放一份组件清单只会多一处要同步；
- 改了 C ABI 结构体（加字段）后：重新生成 Dart 绑定（ffigen）、插件框架与 Dart 侧一起更新
  （`struct_size` 会校验，混用新旧版本会直接报错）。

---

## 4. 插件作者接入

### 4.1 C++

```cpp
#include <pluginxx/ui.h>          // 模型 + 解析 + 适配 + 文本降级 + 构建器
#include <pluginxx/ui/kit.h>      // 基础 kit（生成的组件组合）

using namespace pluginxx::ui;
std::vector<ItemPtr> items;
items.push_back(build::title("系统"));
items.push_back(kit::progressRow({{"label", "CPU"}, {"value", 42}, {"total", 100}}, env));
items.push_back(build::button("刷新", Action::dispatch("refresh")));
```

- 模型按 kind 拆成子类：公共字段在 `Item`（`item.h`），每个 kind 自己的字段在它的子类里
  （`gen/model.g.h`，成员名 = JSON 字段名）；`build::` 与 kit 都返回 `ItemPtr`
  （`std::unique_ptr<Item>`），`Document::blocks` 与列表项的 `custom` 是 `std::vector<ItemPtr>`。
  子类用 `as<TextItem>(item)` 取（免费函数，不靠 RTTI）；按名字读写字段用生成的字段表
  （`fieldText` / `fieldString` / `fieldBool` …）。
- `Item` 不再是值类型：不能建 `std::vector<Item>`，也不要把子类对象拷贝进基类（会丢掉 kind 自己的字段）。
- 构建器（`pluginxx::ui::build`）：`title` / `text` / `button` / `card` / `row` / `column` / `kv` /
  `progress` / `table` / `tree` / `control` …（见 `docs/kit.md` 与头文件）；
- 客户端扩展 kit：`<client>::ui::kit`（命名空间由客户端自己定），提供本客户端常用组合与更贴合的默认留白；扩展 kit 是**自包含**的
  （合并了基础 kit 的全部组件），可以只包含它。

### 4.2 JS

```js
const kit = pluginxx.ui.kit;
const items = [
  kit.title({ text: '系统' }),
  kit.settingRow({ id: 'rate', title: '速率', value: '1×', action: 'setRate' }),
];
```

- `env`（第二个参数，可选）：能力摘要（`kind` / `blocks` / `cell` / `limits`）。传了它，kit 会挑
  更合适的变体（例如目标不支持 `Image` 时用文字行）；不传就是中立描述，由客户端 `adapt` 决定最终形态；
- 判断能力：`env.hasBlock('Table')`、`env.kind === 'tui'`（**不推荐**按 kind 写两套内容，
  优先按组件问）。

### 4.3 能力协商与 i18n

- 默认交给客户端适配（插件不用关心目标）；只有当"某个组件缺失时想要更好的排法"时才用 `env`
  或 `host.info().ui` 分支；
- 文案用 `TextValue`：插件自己的文案通常只有一种语言，直接给字符串；需要多语言时写
  `{key, fallback, args}`，客户端按自己的语言表解析。

### 4.4 纪律

- 只写一个数值单位 u（图形界面里 1u = 1 逻辑像素）；终端会按自己的能力换算，别写"多少列"；
- 相对布局优先：能 `Expanded` 就不要固定宽度，能 `auto` 就不要写高度；
- 不认识的字段与组件会被忽略，不要把内容塞在回退字段里指望客户端读。

---

## 5. 扩展 kit（各客户端自己）

基础 kit 在库里（`schema/kit.def.json`），**客户端自己的留白规则与常用组合放各自仓库**：

```bash
cd <本库>            # 生成器按相对路径读 schema/ui.def.json，必须在库根目录执行
dart run tools/gen_ui.dart --ext-kit <客户端 kit 定义> \
    --prefix <前缀> --namespace <C++ 命名空间> --targets cpp,js --out <客户端目录> \
    --source-note '<定义文件的仓库内相对路径>'
```

| 参数 | 说明 |
|---|---|
| `--ext-kit` | 扩展 kit 定义文件（`extends` 指向库的 `schema/kit.def.json`；同名组件覆盖基础 kit） |
| `--prefix` | 产物文件名前缀（`<前缀>_ui_kit.g.h` / `<前缀>_ui_kit.js` / `<前缀>_ui_kit.md`） |
| `--namespace` | C++ 命名空间（`<client>::ui::kit` 这类），只影响 C++；JS 统一写全局 `pluginxx.ui.kit` |
| `--targets` | `cpp,js`（Dart 侧由基础包提供 `KitRuntime` 与模板，不单独生成客户端 kit） |
| `--out` | 输出目录（生成器只往一个目录写；要摆到多个目录就用库里的 `tools/gen_ui_kit.ps1`，见下） |
| `--source-note` | 可选：写进生成物头部的"扩展 kit 定义"注释。用**仓库内相对路径**（如 `schema/<client>-ui-kit.def.json`），不要用绝对路径，否则换台机器重新生成就是整文件 diff；缺省取定义文件名 |

客户端仓库用库里的 `tools/gen_ui_kit.ps1` 调用生成器（包一层：切到库根目录、生成到临时目录、按客户端给的目录摆放成仓库里的文件名，文档名用连字符）：

```powershell
pwsh -NoProfile -File <本库>/tools/gen_ui_kit.ps1 `
    -KitDef <扩展 kit 定义> -BlocksDef <客户端块定义> -Prefix <前缀> `
    -Namespace <C++ kit 命名空间> -BlocksNamespace <C++ 块表命名空间> `
    -SdkDir <C++ 头目录> -JsDir <JS 目录> -DocsDir <文档目录> `
    -Targets cpp,js,dart -DartDir <Dart 目录> -FixtureDir <样例目录> `
    -SourceNote '<定义文件的仓库内相对路径>'
```

- `-Targets` 默认 `cpp,js`；没给 `-DartDir` 就不摆 Dart 块表，没给 `-FixtureDir` 就不摆样例；
- 客户端仓库自己的 `gen_ui_kit.ps1` 只传参数调它（不要另写一份摆放逻辑）。

三条纪律：**只写数值 u**（取 8 / 12 / 20 这类贴近格整数倍的值）、**不引用客户端专属块以外的库外概念**、
**只加载不含逻辑**。需要"目标不支持时的替代形态"就写变体：

```jsonc
"variants": [
  { "requires": ["Image"], "template": { "kind": "Image", "src": "$cover", "alt": "$title" } },
  { "template": { "kind": "Text", "text": "$title" } }        // 回退变体（必须有无条件的那一个）
]
```

生成器会校验：枚举取值齐全、recipe 只引用已声明的组件与字段、尺寸取值非负、每个组件都有
无条件的回退分支。**改 kit 后重新生成并把生成物一起提交**（kit 版本随插件冻结）。

JS 插件目录要带 kit 文件：多数项目用脚本同步（把基础 kit 与扩展 kit 复制进示例插件目录），
因为插件框架不预置 kit。

---

## 6. 演进流程（加组件 / 加字段 / 加枚举值）

1. 改 `schema/ui.def.json`（组件、字段、枚举、上限、适配规则、样例）或 `schema/kit.def.json`；
2. `dart run tools/gen_ui.dart` 重新生成 → 三份绑定 + 文档 + fixture；
3. 补 fixture（`fixtures/`）与用例：解析/往返、适配（完整能力 / 终端能力 / 最小能力）、纯文本；
   纯文本金文件按 README 用 `PLUGINXX_UI_WRITE_GOLDEN=1` 重生成；
4. 各客户端实现渲染分支 → 把新组件加进自己的能力段 → 重跑扩展 kit 生成；
5. `dart run tools/gen_ui.dart --check` 与三份绑定的测试全绿后提交；

规则：**只增不改**。新增组件与可选字段 = 老客户端忽略；语义变了就换新的组件名，
**不做别名**（一个概念只有一个名字）。`uiApiVersion` 随词汇变化抬高。

### 6.1 依赖库的边界（只放通用内容）

本库是**多个客户端共用的依赖**（渲染器 + 只转发不渲染的插件框架库），所以：

- 模型与解析**只认描述层概念**（块、列表项、动作、文本、尺寸、控件、能力段与上限）：不为
  某一个客户端加结构体、字段或解析分支。反例：曾经把某个客户端的业务对象（音源类型 / 歌名 /
  歌手）做成了通用列表项上的字段，现在已改成通用数据字段 `data`；
- 客户端自己的对象用通用数据字段传（列表项的 `data`、动作的 `args`），由那个客户端自己解析与
  使用（`data.song` 的解释器在客户端仓库里）；
- 客户端专属块（`level: client`，命名 `<client>.<名字>`）只声明“界面上有什么”，不要让它携带客户端自己的对象结构；
- 客户端常用的组合与自己的间距规则放在**那个客户端的扩展 kit**，不进基础 kit、不进 `schema/`。

改动前先问一句：这段代码换到另一个客户端还成立吗？不成立就留在那个客户端的仓库里。

---

## 7. 常见问题

| 现象 | 原因 | 怎么查 |
|---|---|---|
| 插件页面空白 | 组件名/字段名不是规范写法，被当成未知块跳过 | `ParseReport.warnings`；`plainText` 打印同一份 JSON |
| 某个块画不出来，也没有提示 | 能力段声明了但渲染层没实现 | 对照 `caps.blocks` 与渲染层的分支；插件看不出问题，因为能力是客户端自己报的 |
| 卡片时挤时松 | u 值不是格的整数倍，终端取整后留白消失或撑开 | `lintWithCaps`；把值写成格大小的整数倍（默认 8 / 20） |
| 控件操作后界面没变化 | 控件没写 `action`，或写成了旧名（`capability` / `action`） | 动作只认 `call` / `route` / `none`；字符串短写等于 `call` |
| `percent` 宽度没效果 | 父容器在这一轴无界（例如自动高度的纵向容器） | 高度基准会退化成内容尺寸；改父容器的尺寸约束 |
| 终端里图片/着色器不见了 | 它们是可选级，`adapt` 按能力降级 | 插件侧用 `env.hasBlock('Image')` 之类挑替代结构 |
| 界面里的插槽没有内容 | 客户端还没激活那个插槽 / 插件还没注册内容 | `ContentRuntime::contentsOf(slot)` 看注册与缓存；客户端要看有没有 `activate()` |
| 变量一直是空串 | 变量没写进内容的 `inputs`（没订阅也不会进 `context`） | 看注册的 `inputs`；组日志里有 `missing` |
| JS 插件报 `pluginxx is not defined` | 清单没写 `scripts`（kit 随插件目录分发，插件框架不预置） | 清单加 `scripts: [pluginxx_ui_kit.js, <client>_ui_kit.js, plugin.js]` |
| 扩展 kit 与基础 kit 同名组件 | 两边的命名空间/加载顺序 | C++：各在自己的命名空间，可同时包含；JS：后加载的覆盖同名的 |

---

## 8. 新增渲染器接入清单（GUI 客户端或第三端）

写一个新渲染器要做的只有四件事：**声明能力 → 解析 → 适配 → 渲染 + 接动作**。
描述层、适配规则、纯文本降级、基础 kit、夹具都可以直接复用，不需要改库。

### 8.1 必须实现（核心组件）

`Text` / `Divider` / `Gap` / `Button` / `Block` / `Row` / `Column` / `Expanded` / `Spacer` /
`SizedBox` / `Padding` / `Align` / `Collapse` / `KV` / `Table` / `Tree` / `Progress` / `Badge` /
`Control` / `Markdown`。

实现 `UISlot` 的客户端（能嵌插槽）需要：能按插槽取内容（内容来源接口 / 运行时）、作用域链、
深度与循环保护；不支持时写成 `SlotCapabilities.none`，`adapt` 会把它降成纯文本。

实现时的语义要点：

- `Row` / `Column`：`main`（`start`/`center`/`end`/`spaceBetween`）、`cross`
  （`start`/`center`/`end`/`stretch`）、`gap`（换算后的间距）；
- `Expanded` / `Spacer`：按 `flex` 分剩余空间（不能只按比例分整宽，否则与固定尺寸冲突）；
- `SizedBox`：`width`/`height` 是 `SizeValue`；`{percent:n}` 按直接父容器算；`aspect` 优先于单轴；
- `Padding` / `Block.padding` / `Block.margin`：`Edges` 的三种写法都要支持；
- `Collapse`：按 `id` 维护展开状态（客户端状态，不是描述的一部分）；`loading` 为真时在前导位置
  画自己的加载动画，标记与动画形态由客户端决定（可能随版本变化，描述层只约定语义）；
- `KV`：`keyWidth` 省略 / `auto` = 按最长键自适应，数值 = 固定，`{percent:n}` = 父宽比例；
- `Table`：列宽三态（省略/`auto` 自动分配、数值固定、`percent` 比例），超出可用宽度按比例压缩；
- `Progress`：`value`/`total`/`unit`/`showValue`/`thresholds`（按 `at` 抢 `color`）；
- `Control`：见 §2.6 的派发与状态规则。

### 8.2 可选组件（不实现就靠 `adapt` 降级，**不要声明进能力段**）

`Icon`（GUI 用 `name`：含义由客户端约定 —— 有图标资源就按名字取，没有就退回 `glyph`；
终端用 `glyph`；两边都没有就跳过）、`Image`（取不到源用 `alt`）、
`Stack`、`Sparkline`、`GestureDetector` / `GestureListener` / `MouseRegion`
（手势、指针与鼠标悬停；不实现就只展开子块，内容照常显示），以及各客户端的专属块（`<client>.<名字>`）。

### 8.3 动作与控件通道

- `call` → 调一个能力：短名回自己、`plugin.<插件 id>.<名字>` 找那个插件、`<client>.*` 找客户端；
  客户端把 `{id, value}` 合并进参数；
- `route` → 跳转（可跳范围由客户端自己定，例如只允许跳到本客户端的外壳页或插件的自绘页）；
- `none` → 不响应。

动作**不返回界面**：要换画面就让插件重新生成内容（客户端的插槽更新动作，如 `<client>.ui.slot.update` / `push`）。

### 8.4 能力上报三处一致

1. 客户端信息（`host.info()` 的 `ui` 段 / 客户端状态快照）；
2. 调用插件取内容时作为参数传（`{"view":…,"ui":{…}}`）；
3. 客户端自己的调试页展示（排查"插件为什么没用某个组件"）。

三处内容都来自 `capabilitiesToJson(caps)`，不要各写一份。
