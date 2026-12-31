# 变更记录

## 0.2.0（未发布）

- **新增 `ValueScope` 基础块（`uiApiVersion` 7）**：在子树里声明一组具名值。`values` 是条目数组，每项
  `{ id, value, final? }`：`id` 是作用域里的名字；`final` 缺省 `false` 是可写值（第一次出现时用 `value`
  做初值，之后由客户端按块 `id` 保留，客户端的写入动作可以改它）；`final: true` 是只读值（用当前上下文
  求值，不能写、不存状态）。块字段由库原样往返（`Item.valueScopeValuesJson` / `ItemData.valueScopeValues`），
  值的含义与状态由客户端解释；不支持它的客户端按 `adapt` 展开 `child`，纯文本只看子块。
- **kit 展开器**：`$map` 节点可以写 `item` 给当前项换名（缺省用 `item`），嵌套映射因此仍能
  读到外层项，也能直接逐项遍历外层项；`$` 开头但不是合法变量名的文本（如 `$100`）按普通
  文本原样保留；JS 产物模板按组件分行输出，并补上 `kit.expandTemplate`（与 C++
  `expandKitTemplate`、Dart `KitRuntime.expandNode` 一致）。
- **文档按挂载点句柄各算一份**：同一插槽可以有多个挂载点、作用域各不相同；以前每份内容只有
  一份文档（按最后激活的挂载点求值）：
  - `ContentRuntime::render(entry, handle)` 的记忆化按 (内容全名, 句柄) 存，
    `deactivate(handle)` 删掉那个句柄的记忆化；新增 `render(entry, scope, scopeKey = 0)`
    给主程序自带作用域的场合指定记忆化键（`0` = 位置当前作用域）；
  - 生成上下文与 `updateScope` 的作用域改成“拥有这条内容的句柄”（最后激活、`ids`
    为空或包含它的那个）；`updateScope` 只重请这个句柄 `ids` 里的条目；
  - `ContentHost::rendered(fullId, handle)` 按这个句柄求值（`rendered(fullId)` 仍是不带句柄的
    “位置当前作用域”）；求值缓存按 (句柄, 内容全名) 分两层，`deactivate` 清掉那一层；
    `Options::renderScopeOf` 多一个 `handle` 参数。
- **内容运行时只有一份（C++），Dart 删掉 `ContentHub`**：
  - Dart 包删掉 `content_hub.dart`（`ContentHub`）与 `SlotCatalogue`：只留渲染侧的模块
    （模型、解析、适配、纯文本、绑定 / 值 / 文字 / 尺寸运行时与 kit），加上内容来源接口
    `content_source.dart`（`PluginUiContentSource` / `PluginUiContentItem` /
    `PluginUiSlotHandle` / `PluginUiContentCandidate`）；内容运行时改成主程序那边的一份；
  - 新增目标 `cxx_pluginxx_ui_host`（`pluginxx/ui/host/content_host.h`）：`ContentHost`
    把注册表、内容运行时与求值结果接在一起（注册 / 注销 / 推送 / 生成结束、激活与作用域、
    `rendered(fullId)` 给出文档与版本、`schedulePump` 交给主程序定时器）；
    `BroadcastContentVariables` 基于主程序广播表读值并记订阅；两家主程序都用它；
  - 新增 `ContentRuntime::registrationsOf(slot)`（按位置列注册）与
    `ContentRuntime::updateScope(handle, args, values)`（改作用域两段，变了才通知位置与按需
    再请求）；
  - 夹具 `fixtures/content-runtime-basic.json` 归 C++ 的 `tests/test_runtime.cpp`。
- **作用域构造器 `ScopeBuilder`**：`scopeValueId(ns, name)` 按 `scope:<命名空间>.<名字>`
  拼变量 id；`ScopeBuilder(ns)` 依次填 `slot` / `args` / `data` 与各变量（`value(名字, 值)`），
  `scope()` 取到 `UiScope`。三段的名字与键的拼法收在库里，客户端只定每个位置填哪些名字
  （名字不要以 `.data` / `.slot.args` 结尾：取值时这两个后缀先指向 `data` / `args`）。
- **Dart 补齐文档求值、动画判定；载荷形状工具与每帧值运行时下沉**：
  - Dart 新增 `applyDocumentValues(raw, values, {broadcasts, enabled})`：没有值位置时原样返回，
    有值位置时求值并去掉顶层的 `broadcasts` / `vars`（与 C++ 同名同义）；Dart 的
    `DefaultContentPipeline` 改走它；
  - Dart 新增 `runsAnimation(node)`（JSON 形态，与 C++ 同规则；Dart 的模型不保留节点原文，
    暂无按文档判定的重载）；
  - C++ 新增 `blocksOf(payload)` / `dataOf(payload)`；`broadcastTableOfJson(raw, notes)`
    新增可选的 `notes` 出口（表不是对象、`local` 是保留名、名字为空或值不是非空字符串），
    主程序只负责按自己的日志格式打出来；
  - C++ 新增 `FrameValueRuntime`（`pluginxx/ui/frame_runtime.h`）：每帧值节点的缓存、
    `applyFrame(items, nowMs)` 写回字段与 `reset()`，可选日志出口；agentxx 终端的
    `UiValueRuntime` 改成它的别名（保留共用实例与时钟）；
  - 注释与示例里的项目名改成中性说法（`demo.*` / “Dart 侧” / “主程序”）。
- **Dart 默认管线与 C++ 对齐**：
  - 新增 `applyValues(raw, values, {broadcasts})`（先 `$bind` 表达式再 `{"var": …}` 与
    `{…}` 插值，合并 `missing` / `refs` / `problems`）与 `hasValuePositions(node)`，
    与 C++ 同名同义；
  - `applyBinds` 新增可选参数 `broadcasts`：表达式根名在表里时按表把它当广播短名
    （取 `values[表里的 id]`，`refs` 记广播 id，与 C++ `collectValueRefs` 一致）；
  - `DefaultContentPipeline` 用文档顶层的 `broadcasts` 表跑 `applyValues`（`$bind` +
    变量与插值），没有值位置时原文直接解析；已设 `capabilities` 照旧适配；
  - 新增 `ContentHub.refsOf(itemId)`：取一条内容最近一次结果引用到的值（与 C++
    `ContentRuntime::refsOf` 同名同义）；
  - 两端单测（`bind_expr_test.dart` / `content_hub_test.dart`）补上对应用例。
- **文档求值与动画判定**：
  - 新增 `hasValuePositions(node)` / `applyDocumentValues(raw, context, table, report)`：
    没有值位置时原文原样返回（保留字段顺序与未知字段），有值位置时求值并去掉顶层的
    `broadcasts` / `vars`（旧键）；
  - 新增 `runsAnimation(node)` / `runsAnimation(document)`：界面里有没有随时间变化的内容
    （每帧值节点、`Spinner.active`、`Collapse.loading`）；
  - `DefaultContentPipeline` 改走 `applyDocumentValues`，并留下求值后的 JSON 文本
    （`resolvedText()`）与调用次数（`calls()`）；构造函数新增可选的告警出口（逐条收到求值告警）；
  - 新增 `ContentRuntime::refsOf(itemId)`：某条内容最近一次结果引用到的值（主程序据此
    拼远端需求）；
- **运行时记忆化与值变化处理**：
  - 记忆化键含作用域（`args` / `data` / `values`）：同一份内容换了作用域会重新求值，
    不会被上一份文档顶上；
  - 值变化改为脏标记：`notifyVariableChanged` 给引用到它的内容标脏，`render` /
    `renderDocument` 在“没脏、版本与作用域都没变”时直接返回上一份文档，不重读值；
    同一个插槽上没引用该值的内容不会被重新解析（Dart 侧原来整插槽清记忆化的做法同时去掉）；
  - 订阅 / 退订按批交给取值方：新增 `ContentVariableReader::watchMany` / `unwatchMany`
    （默认逐个调 `watch` / `unwatch`）；
  - C++ 的 `ContentEntry` 去掉 `bytes`（不再为字节数把整份结果序列化一遍；Dart 保留 `bytes`）；
  - 夹具新增“只有引用到值的那条内容重解析”用例，两端都跑。
- **扩展 kit 生成脚本共用一份**（新增 `tools/gen_ui_kit.ps1`）：调用方只给扩展 kit 定义、
  客户端块定义、前缀 / 命名空间与各产物目录，生成器调用、临时目录与文件摆放（文档名用连字符）
  都收在这里；客户端仓库的 `gen_ui_kit.ps1` 只剩参数与调用。
- **渲染返回共享文档**：`ContentRuntime::render(entry, handle)` 改成返回
  `std::shared_ptr<const Document>`（按 `rev` 与值指纹记忆化，同一份输入返回同一个对象，
  调用方可以拿指针比“变没变”）；新增 `render(entry, const UiScope* scope)` 让主程序按内容
  给作用域（agentxx 的 `scope:agentxx.*`），以及 `cachedEntryOf(slot, itemId)` 取缓存条目
  而不拷贝。
- **默认管线按文档广播表求值**：`DefaultContentPipeline` 现在用文档顶层的 `broadcasts`
  （旧键 `vars`）把表达式里的短名换成广播 id，与 `collectValueRefs` 用同一张表。
- **结果里引用到的值自动进订阅**：结果写进缓存后运行时扫一遍整份 JSON（`collectValueRefs`，
  Dart 侧同名同规则），把文档里引用到的值（`{"var": …}`、`$bind`、文本 `{值 id}` 插值、
  每帧节点的 `name` / `source`）放进订阅集合与渲染值表。订阅集合 = 每条内容的
  `inputs` ∪ `watched` ∪ 结果引用（`refs.all`），注册 / 注销 / 换 watched / 新结果 /
  插件卸载都会重算一遍再与已订阅的求差集。值变化分两种：`inputs` 重新请求插件，
  引用到的值只通知挂载点重画（`$bind` 里 `follow: false` 的只取值、不触发重画）。
  新增 `broadcastTableOfJson(raw)`：取文档顶层 `broadcasts`（兼容旧键 `vars`）的
  短名 → 广播 id 表，交给 `collectValueRefs` 用。
- **`watched` 保留为显式声明**：结果里没出现、但值变了要触发只重画的值才写这里
  （`setWatchedInputs` 仍在，等价于改 `watched` 后重算订阅）。
- **内容运行时**（新增 `runtime.h` / `runtime.cpp`）：一份内容从注册到渲染的状态机 ——
  注册表与缓存、激活（含嵌套深度 / 循环 / 能否嵌的检查）、输入订阅计数、串行请求
  （进行中的请求只保留最新一份输入）、结果版本（晚到丢弃、相同不重复通知）、
  失败保留上一次内容、按 `(rev, 输入值)` 记忆化、`replace` / `selectable` / `pageBackground`
  的取舍、`onlyIds` 只看指定内容。与 Dart 侧 `content_hub.dart` 的 `ContentHub` 同形同名。
  主程序实现 `ContentVariableReader`（取值与订阅）、`ContentPipeline`（结果 → 文档，
  默认实现 `DefaultContentPipeline`）与 `Options::send`（让插件生成内容）。
- **`minIntervalMs` 在内容运行时里生效**：同一内容两次请求的开始时刻至少隔这么久，
  没到点只留最新一份待发；C++ 用 `nextDueInMs()` + `pump()`（`Options::now` 可注入），
  Dart `ContentHub` 用 `autoPump` + `Timer`，测试与夹具手动 `pump()`。
- **只重画的订阅**（`ContentRegistration.watched` / `setWatchedInputs`）：文档直接引用、
  生成函数不读的值放这里。值变了只通知挂载点重画，不进请求的 `context`、不重新生成；
  渲染时这些值照常参与绑定求值。内容里的 `broadcasts` 表变了，主程序按差集订阅 / 退订。
- **注销内容退掉只有它需要的订阅**：`applyChange(Unregistered)` 会把这一份的 `inputs` /
  `watched` 里没人再用的 id 退订（同一位置其他内容还要用的保留），注销后不再收值变化。
- **`ExprValue::toJson()`**：`fromJson` 的反向，作用域值取出来要求变成 JSON 时用。
- **Dart 侧 `$bind` 求值**（新增 `dart/lib/src/expr.dart` 与 `applyBinds`）：表达式语法 /
  求值规则与 C++ 的 `expr.h` 一致，两端跑同一份 `fixtures/bind-expr.json`；
  `applyBinds(raw, values, {enabled})` 是纯 JSON 变换，返回 `value` / `missing` / `refs` /
  `problems`（先 `applyBinds` 再 `bindVariables`，`default` 里的 `{"var": …}` 由后者换值）。

- **值位置统一成一层**（新增 `value.h` / `value.cpp`、`scope.h` / `scope.cpp`）：
  - 一个值位置只能写一种写法：字面量 / `{"var": "<id>"}` / `$bind` / 字符串插值 /
    每帧节点；判定顺序固定（先 `kind`、再 `$bind`、再 `var`、最后插值）；
  - `applyValues(raw, context, table, report)`：构建期把整份 JSON 的值位置换成当前值
    （`var` 缺值用 `default`，没有则删键；`$bind` 求值给 null 时同样；插值里的值 id 取不到
    换空串并记一条 `missing`；不是值 id 的占位原样保留，留给 `TextValue` 的 `{n}`）；
  - `ValueReader` / `CallbackValueReader`：主程序按 id 给值的唯一入口（agentxx 读广播登记表，
    musicxx 读应用状态与广播）；`ValueContext` 额外带 `local` 与作用域；
  - `isValueId()`：值 id 只认 `plugin.*` / `<客户端命名空间>.*` / `scope:…`，其余当文本；
  - `interpolateText()` 与 `collectValueRefs()`（`refs.all` / `refs.live`）供主程序单独用；
  - `isValueNodeKind()`：每帧值的 19 个节点名（与 Dart 侧 `value_runtime.dart` 同一份）。
- **表达式可以读作用域**：`$bind` 里多了三个固定名字 —— `args`（`scope:<命名空间>.slot.args`）、
  `data`（`scope:<命名空间>.data`）、`values`（完整 id → 值）；`{"var": …}` 与字符串插值
  接受带成员路径的作用域 id（`scope:demo.data.song.title`）。主程序不再填 `local` 时，
  表达式里出现 `local` 记一条提示（值仍为 null）。
- **`TextValue` 能带值位置原文**：`TextValue.rawJson` 保存还没算的值位置（`{"var": …}` /
  `{"kind": …}`），解析与序列化原样往返，主程序求值时再换（`$bind` 仍由属性绑定记录）。
  没有这一项时，kit 构建的 `{"var": …}` 会在解析阶段丢掉。
- **值位置的快捷构造**：`build::valueVar(id, default)` / `valueText(text)` / `valueBind(expr, default,
  follow)` / `valueNode(kind, params)`（Dart 侧同名，在 `src/value_build.dart`）。生成的 JSON
  就是解析器认得的形状；名字带 `value` 前缀，与 kit 里的组件构建器（`varValue` / `textVar`）区分。
- **作用域链**（`UiScope`）：`slot` / `args` / `values` / `data` / `parent` / `depth` /
  `ancestors` / `onlyIds`；取值顺序固定：`scope:<命名空间>.slot.args` → 本层 `args`，
  `scope:<命名空间>.data` → 本层 `data`，其余 `scope:` id 从当前层向上找 `values`。
  主程序不需要时传空指针（行为与升级前一致）。
- **能力段补 `values` / `slots`**：`Capabilities` 新增 `values`（`var` / `bind` /
  `interpolation` / `expressions` / `kinds`）与 `slots`（`kinds` / `args` / `fallback` /
  `declare` / `maxNesting`）。旧的 `bind` 与 `values.bindings` 保留：写时两处都写，读时细分优先、
  没有 `values` 段时折回粗粒度的 `bind`。`values.bindings` 与 `slots` 以前由客户端手拼，
  现在统一由 `capabilitiesToJson` / `capabilitiesFromJson` 生成与解析。
- `$bind` 的字面量键改叫 `default`（取不到值时用的字面量）：写出只写 `default`，
  读时 `default` 优先、旧键 `fallback` 作为读别名仍然可用。`TextValue.fallback`（语言表缺键时
  显示的字面文本）与块 / 插槽的 `fallback`（结构回退）不变。
- 测试新增 `tests/test_value.cpp`（五种写法、缺值、单位、短名与全 id、插值转义、表达式与
  `default`、节点原样保留、作用域链、作用域表达式与成员路径、`local` 提示、引用收集），
  `test_resolve.cpp` 补 `$bind.default` 往返。
- **C++ 侧属性绑定的方言调整**（Dart 包不变，`{"var": …}` 与值表达式照旧）：
  - 文档顶层 `vars` 改名为 `broadcasts`（仍是“名字 → 广播 id”的对象）；`vars` 仍能解析，
    但会记一条“已改名”的提示；`local` 是保留名（由主程序填这份界面的信息），写在表里忽略；
  - `AttrBind` 新增 `follow`（默认 `true`）：为假表示这条广播变化不必因为它重算；不冻结取值；
    JSON 里写在 `$bind` 对象内，`false` 时回写，`true` 时省略；
  - 新增 `collectBindTopics(doc, inherited)` / `collectBindTopics(blocks, table)` 与
    `BindTopics{all, live}`：主程序据这里给出的名单知道一份界面求值要读哪些广播、哪些广播要触发重算；
  - 新增 `BroadcastTable`（名字 → 广播 id）与 `mergeBroadcasts(inherited, own)`；
  - `src`（内联广播 id）与 `BindEnv::topics` 保留、标记废弃：已发布的消费者不受影响，新写法
    先在 `broadcasts` 里起名字。
- `resolveItem()` 修两处：子块不再被复制（求值后的子块数量与原文一致）；嵌套容器
  （列表项 `custom`、列表头尾、工具条、`UISlot.fallback`、客户端专属块的块字段）里的绑定
  同样被求值。
- 列表项 / 表格列 / 表格单元格 / 键值对 / 菜单项 / 树节点也支持 `$bind`（字段名即属性名，
  键值对用 JSON 字段名 `k` / `v`，`key` / `value` 也接受）；解析、求值与序列化成对。

- **破坏性**：`Diff` / `Diagram` 不再是基础块（以前是可选块）。差异对比图与状态图是某个客户端的
  界面形态，现在由需要的客户端在自己的客户端定义里声明；定义里没有它们的客户端拿到这两种块就
  当未知块处理（唯一例外：其它命名空间的块整块忽略）。
- 公共字段 `visible` 在 C++ 侧补上（`Item::visible`）：字面量直接生效，写成 `{"$bind": …}` 时
  解析记进 `binds`、求值后写回（`applyItemAttr` 认这个属名）；Dart 侧原本就用 `ValueField` 携带。
- `Collapse` 的说明改为：前导标记与 `loading` 的加载动画由客户端决定，形态可能随版本变化；
  库只约定“展开状态按 id 维护”与“loading 为真时在前导位置画自己的加载动画”这些语义。
- 文档与代码注释不再写具体客户端名：接入位置、能力段通道、图标来源、变量前缀这些由各客户端
  在自己的仓库里写；库里统一用 `<client>` 这类占位写法。
- 测试补 `tests/test_resolve.cpp`（公共字段 `visible` 的字面量与绑定、`Progress.value` 的绑定与
  fallback、认不出的属性名只记提示）。

- 客户端专属块不再写进基础定义：新增「客户端定义」（C++ `client.h` / Dart `client.dart`）。
  客户端安装一张 `ClientDefinition`（命名空间、块表、字段表、枚举），库按表解析、回写、
  降级适配与纯文本降级；`Item` 用类型化的 `client` 容器携带字段值，库不认识字段含义。
  - 别的命名空间的块（`<其它客户端>.<名字>`）整块忽略（`foreign`）：不走 fallback，也不展开子块。
  - 变量名（`<host>.*`）与 `scope:<host>.slot.args` 的前缀跟着安装的命名空间走。
  - 生成器新增 `--ext-ui <定义文件>`：单独生成客户端专属的块表与字段表（`<前缀>_ui_blocks.*`）。
  - 定义可以只追加枚举取值（不声明块）：`color` 追加的取值对基础组件的 `color` 字段同样有效
    （终端会话角色色 `tool` / `thinking` 这类不常见的语义色由各自的客户端声明），其它枚举名只
    作用于客户端块的字段；基础表的 `color` 只留通用语义名（`normal` / `hint` / `accent` /
    `title` / `error` / `warning` / `success`）。
- 新增通用块 `GestureDetector` / `GestureListener` / `MouseRegion`（都是可选块、适配规则 `flatten`）：
  手势（单击 / 双击 / 左键长按 / 右键 / 中键 / 单向拖动 / 平移 / 缩放 / 压感及各自的
  down / start / update / end / cancel 过程）、原始指针事件
  （按下 / 移动 / 抬起 / 取消 / 悬停 / 滚轮 / 触控板平移缩放）、鼠标悬停与指针形状；
  回调都是 `action`，不实现它们的客户端只展开子块。
- `uiApiVersion` 抬到 6（上一次抬到 5 的也是这批手势块，先是四个常用手势，后来补齐 `GestureDetector`
  的全部回调）。

- 新增通用块 `UISlot`（`slot` / `args` / `fallback`）：在界面里嵌一个插槽，可以嵌应用预留的，
  也可以是插件自己声明、由别的插件填内容的位置；适配规则是 `skip`，纯文本降级画 `fallback`。
- 动作合并成 `call` / `route` / `none`：字符串短写等于 `call`；`call` 的能力名按前缀决定交给谁
  （短名回自己、`plugin.<插件 id>.<名字>` 找那个插件、`<client>.*` 找应用）；`call` 可以带 `timeoutMs`。
- 值位置扩展为四种写法（字面量 / 变量绑定 / 字符串插值 / 值表达式），新增 Dart 运行时：
  `bind.dart`、`value_runtime.dart`、`text_runtime.dart`、`size_runtime.dart`。
- 新增插槽与内容运行时：`slot.dart`（`SlotSpec` / `SlotCatalogue` / `SlotChoice`）与
  `content_hub.dart`（`ContentHub`：缓存、激活、依赖订阅、串行刷新、记忆化、嵌套保护）。
- 能力段增加 `slots` / `values` 两段：客户端如实上报支持哪些插槽形态、是否支持 `args` / `fallback` /
  声明插槽、嵌套深度，以及三种值写法。
- kit 增加 `slot` / `textVar` / `varValue`。
- `uiApiVersion` 抬到 4（Slots 与值系统这批）。
