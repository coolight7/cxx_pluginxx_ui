#pragma once

/// 插件界面描述层的**规范模型**（schema v1）
///
/// 本文件是描述层的数据模型：插件交一份界面 JSON，客户端把它解析成本文件的
/// [Document] / [Item]，再按自己的渲染器画出来。模型只描述"界面上有什么"，
/// 不含任何渲染概念（没有终端转义、没有像素精度要求、没有"必须悬停"这类交互）。
///
/// 三条约定：
/// - **不依赖任何第三方库**（只用标准库）：插件、主程序、终端渲染、GUI 渲染共用
///   同一份模型；JSON 解析在 parse.h（实现依赖 cxx_utilxx_base）。
/// - **JSON 片段按原文携带**：动作参数、控件值这类"任意 JSON"字段保存的是**紧凑
///   JSON 文本**（`argsJson` / `valueJson`），客户端需要结构化时自行再解析。这样
///   模型不引入 JSON 依赖，也不会因为"反序列化再序列化"改掉原值。
/// - **尺寸只有一个单位 u**（逻辑长度，允许小数）：GUI 1u = 1 逻辑像素，终端按
///   客户端的 `cell`（每个字符格相当于多少 u）换算成列/行，见 capabilities.h。
///
/// 组件全集与字段见生成的 docs/ui-schema.md（源：schema/ui.def.json）。
#include "pluginxx/ui/export.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace pluginxx {
namespace ui {

namespace detail {

/// 命名占位替换：把 `{n}` 换成 argsJson 里 `n` 对应的值（字符串形态）
PLUGINXX_UI_API std::string applyTextArgs(std::string_view text, std::string_view argsJson);

/// 枚举取值规范化：在表里忽略大小写查找，命中返回表里的规范写法，未命中返回空串
PLUGINXX_UI_API std::string_view
    enumNormalize(const std::string_view* values, std::size_t count, std::string_view v);

/// 枚举取值是否合法（忽略大小写）
PLUGINXX_UI_API bool
    enumContains(const std::string_view* values, std::size_t count, std::string_view v);

/// 数值格式化（两端一致的文本形态）：整数不带小数点，小数最多两位且去掉尾随 0
PLUGINXX_UI_API std::string formatNumber(double value);

/// 忽略大小写的相等比较（组件名与枚举值都用它比较）
PLUGINXX_UI_API bool iequals(std::string_view a, std::string_view b);

} // namespace detail

// ===== 基本取值形态 =====

/// 尺寸取值：数值（u）/ `auto` / `{ "percent": n }`
struct SizeValue {
    enum class Mode : std::uint8_t {
        Value   = 0, ///< 数值（u）
        Auto    = 1, ///< 由内容决定
        Percent = 2, ///< 占直接父容器可分配空间的比例
    };

    Mode   mode  = Mode::Auto;
    double value = 0.0; ///< Mode::Value / Mode::Percent 时有意义

    bool isAuto() const {
        return mode == Mode::Auto;
    }

    bool isPercent() const {
        return mode == Mode::Percent;
    }

    bool isValue() const {
        return mode == Mode::Value;
    }

    static SizeValue of(const double v) {
        return SizeValue{Mode::Value, v};
    }

    static SizeValue autoValue() {
        return SizeValue{Mode::Auto, 0.0};
    }

    static SizeValue percent(const double p) {
        return SizeValue{Mode::Percent, p};
    }
};

/// 四边数值（内边距 / 外边距的统一写法）
struct Edges {
    double left   = 0.0;
    double top    = 0.0;
    double right  = 0.0;
    double bottom = 0.0;

    bool isZero() const {
        return left == 0.0 && top == 0.0 && right == 0.0 && bottom == 0.0;
    }

    static Edges all(const double v) {
        return Edges{v, v, v, v};
    }

    static Edges axis(const double horizontal, const double vertical) {
        return Edges{horizontal, vertical, horizontal, vertical};
    }
};

/// 文本取值：字面字符串，或 `{ "key": …, "fallback": …, "args": {…} }`，或原文保留的值位置
///
/// 客户端优先按 `key` 取自己的语言表，取不到用 `fallback`（再取不到用 key 原文）；
/// `argsJson` 是 `{n: 3}` 这类命名占位参数，用于替换文本里的 `{n}`。
///
/// `rawJson`：还不能算的值位置原文（`{"var": …}` / `{"kind": …}`）。主程序求值时它会
/// 换成当前值；未求值就交给渲染层时，客户端按 `resolve()` 拿到原文（原样显示，不做猜测）。
struct TextValue {
    std::string key;      ///< 语言表键（可为空）
    std::string fallback; ///< 字面文本 / 缺键回退
    std::string argsJson; ///< 占位参数（紧凑 JSON 对象文本，可为空）
    std::string rawJson;  ///< 值位置原文（紧凑 JSON，可为空；非空时优先于上面三项）

    bool empty() const {
        return key.empty() && fallback.empty() && rawJson.empty();
    }

    bool hasKey() const {
        return !key.empty();
    }

    static TextValue of(std::string_view text) {
        TextValue v;
        v.fallback.assign(text);
        return v;
    }

    /// 原文保留一个值位置（`{"var": …}` 这类）
    static TextValue ofRaw(std::string raw) {
        TextValue v;
        v.rawJson = std::move(raw);
        return v;
    }

    /// 解析成最终文本
    /// - `rawJson` 非空（值位置还没求值）时直接返回原文，由调用方决定怎么处理
    /// - `lookup` 非空时先按键取语言表；返回空串视为缺键
    /// - 缺键时用 `fallback`，`fallback` 也为空时用 key 原文
    /// - 最后按 `argsJson` 做 `{n}` 命名占位替换
    std::string resolve(const std::function<std::string(std::string_view)>& lookup = {}) const {
        if (!rawJson.empty()) {
            return rawJson;
        }
        std::string out;
        if (lookup && !key.empty()) {
            out = lookup(key);
        }
        if (out.empty()) {
            out = fallback.empty() ? key : fallback;
        }
        return argsJson.empty() ? out : detail::applyTextArgs(out, argsJson);
    }
};

// ===== 动作与控件 =====

/// 动作：`call`（调能力）/ `route`（跳转）/ `none`
struct Action {
    enum class Kind : std::uint8_t {
        None = 0,
        Call = 1,
        Route = 2,
    };

    Kind        kind = Kind::None;
    std::string name;     ///< call 的能力名（短名 / `plugin.<插件id>.<名字>` / `<客户端>.*`）
    std::string route;    ///< route 的目标地址
    std::string argsJson; ///< 动作参数（紧凑 JSON 对象文本）

    /// call 的等待上限（毫秒；0 = 不额外收紧，由应用声明与实现者决定）
    int timeoutMs = 0;

    bool empty() const {
        return kind == Kind::None;
    }
};

/// 控件候选项（`buttons` / `select`）
struct ControlOption {
    std::string valueJson; ///< 候选项的原值（紧凑 JSON 文本）
    TextValue   label;     ///< 显示标签
    std::string color;      ///< 文本色（空 = 按控件样式）
};

/// 计量条阈值（达到该值起用对应语义色；客户端按由高到低匹配首个满足项）
struct Threshold {
    double      at = 0.0;
    std::string color;
};

// ===== 属性绑定 =====

/// 一个属性绑定
///
/// - `expr`：表达式（见 expr.h），作用域里能用的是文档的 `broadcasts` 名字、`scope:*`
///   作用域变量与旧写法 `local`；
/// - `src`：内联的广播 id（旧写法，已废弃；表达式里叫 `payload`。新写法先在
///   `broadcasts` 里起个名字）；
/// - `fallbackJson`：取不到值时用的字面量（JSON 文本；空 = 用字段默认值）。JSON 里写
///   `$bind.default`，旧键 `$bind.fallback` 仍能读；
/// - `follow`：这条绑定引用的广播要不要触发重算（默认触发）。为假只表示"这条广播
///   变化时不必因为我重算"，不冻结取值：同一份界面因为别的广播重算时照样读当前值。
struct AttrBind {
    std::string attr;
    std::string expr;
    std::string src;
    std::string fallbackJson;
    bool        follow = true;
};

/// 每帧值（值位置写成 `{"kind": …}` 节点时的原文）
///
/// - 与 `AttrBind` 平行：`$bind` 求值一次写回字段，节点每帧求值、不写回；
/// - `nodeJson` 是节点原文：构建期不解析内部，渲染层按 `attr` 问值运行时要这一帧的值；
/// - 同一个属性既写了字面量又写了节点时以节点为准（字段保留字面量或默认值）。
struct AttrNode {
    std::string attr;
    std::string nodeJson;
};

// ===== 结构化数据 =====

/// 表格列
struct TableColumn {
    TextValue   title;
    std::string align = "start"; ///< start / center / end
    SizeValue   width;           ///< 缺省 = 自动分配（按内容比例分剩余空间）
    std::string color;
    /// 属性绑定（`title` / `width` / `color`）
    std::vector<AttrBind> binds;
};

/// 表格单元格
struct TableCell {
    TextValue   text;
    std::string color;
    Action      action;
    /// 属性绑定（`text` / `color`）
    std::vector<AttrBind> binds;
};

/// 键值对
struct KeyValuePair {
    TextValue   key;
    TextValue   value;
    std::string kColor;
    std::string vColor;
    /// 属性绑定（JSON 字段名：`k` / `v` / `kColor` / `vColor`；`key` / `value` 也接受）
    std::vector<AttrBind> binds;
};

/// 树节点
struct TreeNode {
    TextValue             label;
    std::string           color;
    Action                action;
    std::vector<TreeNode> children;
    /// 属性绑定（`label` / `color`）
    std::vector<AttrBind> binds;

    /// 展开后的节点总数（含自身）
    std::size_t count() const {
        std::size_t n = 1;
        for (const TreeNode& child : children) {
            n += child.count();
        }
        return n;
    }
};

struct Item; ///< 前向声明：列表项的 `custom` 要用 `std::vector<Item>`

/// 列表项（`ListViewBase.items` / `ListView.items` 的元素）
///
/// 它默认是**数据**而不是块：外观由客户端统一决定
/// （列表：图片/图标 + 主标题 + 副标题 + 右侧文字；网格：封面 + 标题）。
/// 写了 `custom` 则**整项内容**由那些块画（行内自动插入的编辑 / 多选 / 拖拽按钮不受影响）。
struct ListItem {
    std::string id;       ///< 稳定标识（动作参数里作为 `itemId`）
    TextValue   title;    ///< 主标题
    TextValue   subtitle; ///< 副标题
    TextValue   trailing; ///< 右侧状态文本
    std::string image;    ///< 前置图片（`cover` 或插件目录相对路径）
    std::string icon;     ///< 前置图标（插件目录相对路径；image 优先）
    std::string color = "normal"; ///< 主标题语义色
    bool        selected = false; ///< 是否高亮（只由插件给的数据决定）

    std::string path;  ///< 这一项的路径 / 身份（目录列表用它，动作参数里原样回带）
    bool        isDir = false; ///< 是不是目录项

    /// 附加数据（紧凑 JSON 文本，可为空）
    ///
    /// **通用数据字段**：客户端自己为这一项定义的对象放这里（例如某一项对应的业务数据）。
    /// 模型只当原文携带，解析与序列化都原样往返；本库不解释内容，也不为任何项目
    /// 在模型里加字段或结构体（依赖库只放通用内容，见 README「只放通用内容」）。
    std::string dataJson;

    std::vector<Item> custom; ///< 自定义内容（非空 = 整项内容由它画）

    Action action; ///< 点这一项派发的动作

    /// 属性绑定（`title` / `subtitle` / `trailing` / `color` / `selected`）
    std::vector<AttrBind> binds;
};

/// 菜单项（`ListView.menu` / `ListView.itemMenu` 的元素）
struct MenuItem {
    TextValue   title;
    std::string icon;
    Action      action;

    /// 属性绑定（`title` / `icon`）
    std::vector<AttrBind> binds;
};

// ===== 组件元信息（由 schema 生成，见 gen/blocks.g.h） =====

/// 组件级别
enum class BlockLevel : std::uint8_t {
    Core     = 0, ///< 两个渲染目标都必须实现
    Optional = 1, ///< 允许客户端不实现（按适配规则降级）
    Client   = 2, ///< 客户端专属（`<client>.<Name>`）
};

/// 适配规则（客户端不支持某个块时怎么降级）
enum class AdaptRule : std::uint8_t {
    Terminal      = 0, ///< 最终降级目标（Text）
    PlainTextMono = 1, ///< 该节点的纯文本，包成 Text(mono=true)
    Flatten       = 2, ///< 展开子节点
    Skip          = 3, ///< 跳过
    LastChild     = 4, ///< 保留最后一个子节点
    GlyphText     = 5, ///< Text(glyph)（无 glyph 则跳过）
    AltText       = 6, ///< Text(alt)（无 alt 则跳过）
};

/// 组件的元信息
struct BlockMeta {
    std::string_view kind;
    BlockLevel       level;
    std::string_view client; ///< 客户端专属组件的归属（其余为空）
    AdaptRule        rule;
    std::string_view doc;
};

// ===== 组件项 =====

/// 客户端块字段的类型标签（与定义文件里字段的 `type` 对应）
enum class ClientFieldType {
    None,      ///< 没给
    Text,      ///< `text`
    String,    ///< `string` / `color` / `enum:*`
    Bool,      ///< `bool`
    Number,    ///< `int` / `float`
    Size,      ///< `size`
    Edges,     ///< `edges`
    Action,    ///< `action`
    Value,     ///< `value`（紧凑 JSON 文本）
    Blocks,    ///< `items` / `item`
    ListItems, ///< `listItems`
    MenuItems, ///< `menuItems`
    Json,      ///< `json`（紧凑 JSON 文本）
};

/// 客户端专属块的一个字段值
///
/// 库只当通用容器携带：字段含义、渲染、回写都由客户端负责。只使用 [type] 对应
/// 的那一个成员；其它成员保持缺省值。
struct ClientField {
    ClientFieldType type = ClientFieldType::None;

    TextValue                 text;      ///< [ClientFieldType::Text]
    std::string               str;       ///< String / Value / Json（后两者是紧凑 JSON 文本）
    bool                      flag = false; ///< Bool
    double                    number = 0.0; ///< Number
    SizeValue                 size;      ///< Size
    Edges                     edges;     ///< Edges
    Action                    action;    ///< Action
    std::vector<Item>         blocks;    ///< Blocks
    std::vector<ListItem>     listItems; ///< ListItems
    std::vector<MenuItem>     menuItems; ///< MenuItems
};

/// 一个组件项
///
/// 各组件只使用与自己相关的字段（用不到的字段保持缺省值）；字段含义见生成的
/// docs/ui-schema.md。JSON 片段（`argsJson` / `valueJson`）保存紧凑 JSON 文本。
///
/// 客户端专属块（`<客户端>.<名字>`）的字段放在 [client] 里：库只当通用容器携带，
/// 字段含义、渲染与回写都由客户端负责。
struct Item {
    /// 组件类型（规范名，如 `Text`；解析时忽略大小写）
    std::string kind;
    /// 组件标识（控件必填；其它组件可选，用于状态保持与诊断）
    std::string id;
    /// 解析结果是否被识别（false = 未知 kind / 解析失败 → 走 `fallback`）
    bool known = true;

    /// 是不是别的客户端的块（`<其它客户端>.<名字>`）：适配时整块丢弃
    bool foreign = false;

    // ---- 文本与排版 ----
    TextValue   text;               ///< Text.text
    std::string textType = "body";  ///< body / caption / title
    std::string color     = "normal";
    bool        bold     = false;
    bool        dim      = false;
    bool        mono     = false;
    bool        wrap     = true;
    int         maxLines = 0;       ///< 0 = 不限制
    std::string align    = "start"; ///< start / center / end（Align 用 start/center/end/stretch）
    std::string vertical = "center";///< Align.vertical
    std::string main     = "start"; ///< Row/Column.main（含 spaceBetween）
    std::string cross    = "start"; ///< Row/Column.cross

    // ---- 尺寸与留白 ----
    SizeValue   size;             ///< Gap.size / Icon.size / Button.size（按钮高度）
    SizeValue   width;            ///< SizedBox.width / Image.width / Progress.width
    SizeValue   height;           ///< SizedBox.height / Image.height
    SizeValue   keyWidth;         ///< KV.keyWidth（Auto = 按最长键自适应）
    double      aspect = 0.0;     ///< >0 = 纵横比（宽/高）
    double      radius = 0.0;     ///< 圆角（Image）
    double      blur = 0.0;       ///< 模糊强度（Image.blur，sigma，逻辑像素；0 = 不模糊）
    double      opacity = 1.0;    ///< 不透明度（Image.opacity，0~1）
    std::string fit;              ///< Image.fit（contain/cover/…）
    int         flex = 1;         ///< Expanded.flex / Spacer.flex（≥1）

    bool      hasGap     = false; ///< Row/Column.gap 是否给出
    SizeValue gap;
    bool      hasPadding = false;
    Edges     padding;
    bool      hasMargin  = false;
    Edges     margin;

    std::vector<Item> children; ///< 子块（单块容器的 `child` 也存在这里，最多一项）

    /// 是否画出这一块（`visible` 的字面量；写成绑定时为真，求值后由 [applyBindings] 写回）
    bool visible = true;

    /// 属性绑定（属性名 → 表达式）
    ///
    /// 声明里写成 `{"$bind": ...}` 的属性在解析时记进这里，对应字段保持声明的默认值；
    /// 客户端按 [BindEnv] 求值后写回字段（见 resolve.h）。属性名与 schema 字段名一致。
    std::vector<AttrBind> binds;

    /// 每帧值（属性名 → 节点原文）
    ///
    /// 值位置写成 `{"kind": …}` 节点时记进这里，字段保留声明的字面量或默认值（同属性两者都有时
    /// 节点优先）；求值不改结构、不触发内容重生成，渲染层每帧问值运行时一次（见 resolve.h）。
    ///
    /// 名字不叫 `nodes`：`Item::nodes` 已经是 `Tree` 的子节点列表。
    std::vector<AttrNode> valueNodes;

    // ---- 按钮 / 图标 ----
    TextValue   label;   ///< Button.label
    std::string variant; ///< Button.variant / Block.variant
    std::string icon;    ///< Button.icon / Icon.name（客户端图标名）
    std::string glyph;   ///< Icon.glyph（文本替代字符）
    bool        disabled  = false;
    bool        highlight = false; ///< Button.highlight（选中态）

    // ---- 内容块 / 折叠 / 加载动画 ----
    TextValue title;           ///< Block.title / Collapse.title
    bool      expanded = true; ///< Collapse.expanded
    bool      loading  = false; ///< Collapse.loading（真 = 前导标记换成加载动画）
    bool      active   = true;  ///< Spinner.active
    int       intervalMs = 0;   ///< Spinner.intervalMs（0 = 客户端默认帧间隔）

    // ---- 键值 / 表格 / 树 ----
    std::vector<KeyValuePair>           pairs;
    std::string                         sep = " : ";
    bool                                header = true;
    std::vector<TableColumn>            columns;
    std::vector<std::vector<TableCell>> rows;
    bool                                connector = true;
    std::vector<TreeNode>               nodes;

    // ---- 进度 / 趋势 ----
    double                   value      = 0.0;
    double                   total      = 100.0;
    std::string              unit;             ///< 数值单位（如 `%`）
    bool                     showValue  = true;
    std::vector<Threshold>   thresholds;
    std::vector<double>      data;             ///< Sparkline 数据点
    int                      glyphHeight = 1;  ///< Sparkline 图形高度（行）
    std::string              glyphStyle = "block"; ///< block / bar
    bool                     showLast   = true;
    std::vector<std::string> colors;           ///< 按值分档的语义色（空 = 单色）

    // ---- 控件 ----
    std::string                control; ///< buttons / select / checkbox / switch / text / number
    TextValue                  help;
    std::vector<ControlOption> options;
    std::string                valueJson; ///< 初始值（紧凑 JSON 文本）
    bool                       integer   = false;
    bool                       multiline = false;

    // 数值型字段的上下限（Control.min/max/step 与 Sparkline.min/max 共用）
    bool   hasMin   = false;
    double minValue = 0.0;
    bool   hasMax   = false;
    double maxValue = 0.0;
    bool   hasStep  = false;
    double step     = 0.0;

    // ---- Markdown ----
    std::string markdown; ///< Markdown.text（markdown 源码）

    // ---- 图片 ----
    std::string source; ///< Image.source（惯例 cover/file/asset/url，不做限制）
    std::string src;    ///< Image.src
    TextValue   alt;    ///< 取不到图时的替代文本

    // ---- 列表块（ListViewBase / ListView）----
    std::vector<ListItem> items;     ///< items
    TextValue             emptyText; ///< 空列表提示

    /// 列表头 / 尾（任意块；对应列表组件的 headerBuilder / footerBuilder）
    ///
    /// 字段名故意与 `header`（Table 的布尔）区分：描述里两者都叫 `header`，模型里不能重名。
    std::vector<Item> headerBlocks;
    std::vector<Item> footerBlocks;

    /// 顶部工具条中间的自定义内容（任意块，ListView 才有）
    std::vector<Item> toolbar;

    Action itemAction; ///< 所有项共用的点击动作（项自己的 action 优先）

    std::vector<MenuItem> menu;     ///< 顶部“更多”菜单（完全由插件定义）
    std::vector<MenuItem> itemMenu; ///< 每项的菜单（长按 / 右键）

    std::string layout = "auto"; ///< auto / list / grid / multiList

    // 工具条 / 编辑相关动作（没写的就不出现对应按钮）
    Action editAction;
    Action saveAction;
    Action addAction;
    Action removeAction;
    Action removeCheckedAction;
    Action positionAction;
    Action refreshAction;  ///< 下拉刷新
    Action loadMoreAction; ///< 加载更多（同上；给了才套刷新头）

    TextValue removeTipTitle; ///< 编辑态删除选中项时的确认弹窗标题

    bool enableCheck = true;
    bool enableDrop  = true;
    bool showCount   = false;

    // ---- 手势 / 指针 / 鼠标块（GestureDetector / GestureListener / MouseRegion）----
    //
    // 三个块各自只用自己的字段；没写任何回调动作时它们只是透明容器（不拦事件）。
    // 回调动作派发时，客户端会把指针信息合并进动作参数（参数里的 `pointer` 对象）。

    /// 命中行为：deferToChild / opaque / translucent（GestureDetector 与 GestureListener）
    std::string behavior = "opaque";

    /// GestureDetector：单击
    Action onTapDown;
    Action onTapUp;
    Action onTapCancel;
    Action onTap;
    /// GestureDetector：按下未抬起时的位置变化
    Action onTapMove;

    /// GestureDetector：双击
    Action onDoubleTapDown;
    Action onDoubleTapCancel;
    Action onDoubleTap;

    /// GestureDetector：长按
    Action onLongPressDown;
    Action onLongPressCancel;
    Action onLongPressStart;
    Action onLongPressMoveUpdate;
    Action onLongPressUp;
    Action onLongPressEnd;
    Action onLongPress;

    /// GestureDetector：右键（secondary tap）
    Action onSecondaryTapDown;
    Action onSecondaryTapUp;
    Action onSecondaryTapCancel;
    Action onSecondaryTap;

    /// GestureDetector：中键（tertiary tap）
    ///
    /// 与单击一样只有按下 / 抬起 / 取消三个过程回调（Flutter 没提供“中键单击完成”这个回调）。
    Action onTertiaryTapDown;
    Action onTertiaryTapUp;
    Action onTertiaryTapCancel;

    /// GestureDetector：右键长按
    Action onSecondaryLongPressDown;
    Action onSecondaryLongPressCancel;
    Action onSecondaryLongPressStart;
    Action onSecondaryLongPressMoveUpdate;
    Action onSecondaryLongPressUp;
    Action onSecondaryLongPressEnd;
    Action onSecondaryLongPress;

    /// GestureDetector：中键长按
    Action onTertiaryLongPressDown;
    Action onTertiaryLongPressCancel;
    Action onTertiaryLongPressStart;
    Action onTertiaryLongPressMoveUpdate;
    Action onTertiaryLongPressUp;
    Action onTertiaryLongPressEnd;
    Action onTertiaryLongPress;

    /// GestureDetector：单向拖动
    ///
    /// 垂直与水平两组同时写时客户端只接一组（与 Flutter 的断言对应）。
    Action onVerticalDragDown;
    Action onVerticalDragStart;
    Action onVerticalDragUpdate;
    Action onVerticalDragEnd;
    Action onVerticalDragCancel;
    Action onHorizontalDragDown;
    Action onHorizontalDragStart;
    Action onHorizontalDragUpdate;
    Action onHorizontalDragEnd;
    Action onHorizontalDragCancel;

    /// GestureDetector：平移
    ///
    /// 与缩放、单向拖动互斥；同时写时客户端按「缩放 > 平移 > 单向拖动」只接一组。
    Action onPanDown;
    Action onPanStart;
    Action onPanUpdate;
    Action onPanEnd;
    Action onPanCancel;

    /// GestureDetector：缩放
    Action onScaleStart;
    Action onScaleUpdate;
    Action onScaleEnd;

    /// GestureDetector：压感（只在支持压感的屏幕上有事件）
    Action onForcePressStart;
    Action onForcePressPeak;
    Action onForcePressUpdate;
    Action onForcePressEnd;

    /// GestureListener：原始指针事件
    Action onPointerDown;
    Action onPointerMove;
    Action onPointerUp;
    Action onPointerCancel;
    Action onPointerHover;
    Action onPointerSignal;
    Action onPointerPanZoomStart;
    Action onPointerPanZoomUpdate;
    Action onPointerPanZoomEnd;

    /// MouseRegion：鼠标指针形状（defer / basic / click / …，未知取 defer）
    std::string cursor = "defer";
    /// MouseRegion.opaque：是否拦子块下方的悬停事件
    bool opaque = true;

    /// MouseRegion：进入 / 离开 / 悬停
    Action onEnter;
    Action onExit;
    Action onHover;

    // ---- 动作与回退 ----
    /// `ThemeScope.data`：子树样式的原始 JSON（紧凑文本，可为空）
    ///
    /// **通用扩展数据**：含义由客户端定义（客户端的配色规格在它自己的仓库里），
    /// 解析与序列化都原样往返，库不解释它。
    std::string themeDataJson;

    /// `ValueScope.values`：条目数组的原始 JSON（紧凑文本，可为空）
    ///
    /// 每项是 `{ "id": 名字, "value": 字面量或值表达式, "final"?: bool }`：含义由客户端解释
    /// （可写值的状态与写入动作都在客户端），解析与序列化都原样往返，库不解释它。
    std::string valueScopeValuesJson;

    // ---- 通用块：UISlot（在界面里嵌一个插槽） ----
    std::string slot;         ///< UISlot.slot（插槽 id）
    std::string slotArgsJson; ///< UISlot.args（传给嵌套插槽的上下文）

    /// UISlot.fallback（0 或 1 项）：没有内容时画的块
    ///
    /// 写成 vector 是为了能放在 `Item` 里（`Item` 不能按值包含自己）。
    std::vector<Item> slotFallback;

    Action      action;   ///< 点击动作（可点组件）
    std::string fallback; ///< 客户端不认识这个块时显示的文本

    /// 手势块（GestureDetector / GestureListener / MouseRegion）写了几个回调动作
    ///
    /// 0 表示它只是个透明容器：不接收事件、也不算“含可交互内容”。
    std::size_t gestureActionCount() const {
        const Action* const all[] = {
            &onTapDown, &onTapUp, &onTapCancel, &onTap, &onTapMove,
            &onDoubleTapDown, &onDoubleTapCancel, &onDoubleTap,
            &onLongPressDown, &onLongPressCancel, &onLongPressStart,
            &onLongPressMoveUpdate, &onLongPressUp, &onLongPressEnd, &onLongPress,
            &onSecondaryTapDown, &onSecondaryTapUp, &onSecondaryTapCancel, &onSecondaryTap,
            &onTertiaryTapDown, &onTertiaryTapUp, &onTertiaryTapCancel,
            &onSecondaryLongPressDown, &onSecondaryLongPressCancel, &onSecondaryLongPressStart,
            &onSecondaryLongPressMoveUpdate, &onSecondaryLongPressUp, &onSecondaryLongPressEnd,
            &onSecondaryLongPress,
            &onTertiaryLongPressDown, &onTertiaryLongPressCancel, &onTertiaryLongPressStart,
            &onTertiaryLongPressMoveUpdate, &onTertiaryLongPressUp, &onTertiaryLongPressEnd,
            &onTertiaryLongPress,
            &onVerticalDragDown, &onVerticalDragStart, &onVerticalDragUpdate,
            &onVerticalDragEnd, &onVerticalDragCancel,
            &onHorizontalDragDown, &onHorizontalDragStart, &onHorizontalDragUpdate,
            &onHorizontalDragEnd, &onHorizontalDragCancel,
            &onPanDown, &onPanStart, &onPanUpdate, &onPanEnd, &onPanCancel,
            &onScaleStart, &onScaleUpdate, &onScaleEnd,
            &onForcePressStart, &onForcePressPeak, &onForcePressUpdate, &onForcePressEnd,
            &onPointerDown, &onPointerMove, &onPointerUp, &onPointerCancel,
            &onPointerHover, &onPointerSignal,
            &onPointerPanZoomStart, &onPointerPanZoomUpdate, &onPointerPanZoomEnd,
            &onEnter, &onExit, &onHover,
        };
        std::size_t count = 0;
        for (const Action* actionPtr : all) {
            if (!actionPtr->empty()) {
                ++count;
            }
        }
        return count;
    }

    /// 是否含可交互内容（控件 / 带动作的可点组件 / 写了回调的手势块）
    bool interactive() const {
        return kind == "Control" || isListKind() || !action.empty() || gestureActionCount() > 0;
    }

    /// 是否列表块（交互在项上，不算整块可点）
    bool isListKind() const {
        return kind == "ListViewBase" || kind == "ListView";
    }

    // ---- 客户端专属块的字段容器 ----
    //
    // 键 = JSON 字段名；类型由客户端定义里该字段的 `type` 决定。取值用下面这组
    // `client*` 方法：类型不符时返回缺省值（不抛错），与“未知不致命”的解析规则一致。
    std::map<std::string, ClientField, std::less<>> client;

    /// 一组子块（`items` / `item` 类型）
    const std::vector<Item>& clientBlocks(std::string_view key) const {
        static const std::vector<Item> empty;
        const auto it = client.find(key);
        if (it == client.end() || it->second.type != ClientFieldType::Blocks) {
            return empty;
        }
        return it->second.blocks;
    }

    /// 文本
    const TextValue& clientText(std::string_view key) const {
        static const TextValue empty;
        const auto it = client.find(key);
        if (it == client.end() || it->second.type != ClientFieldType::Text) {
            return empty;
        }
        return it->second.text;
    }

    /// 动作（没给返回 nullptr）
    const Action* clientAction(std::string_view key) const {
        const auto it = client.find(key);
        if (it == client.end() || it->second.type != ClientFieldType::Action) {
            return nullptr;
        }
        return &it->second.action;
    }

    /// 尺寸（没给返回 nullptr）
    const SizeValue* clientSize(std::string_view key) const {
        const auto it = client.find(key);
        if (it == client.end() || it->second.type != ClientFieldType::Size) {
            return nullptr;
        }
        return &it->second.size;
    }

    /// 四边数值（没给返回 nullptr）
    const Edges* clientEdges(std::string_view key) const {
        const auto it = client.find(key);
        if (it == client.end() || it->second.type != ClientFieldType::Edges) {
            return nullptr;
        }
        return &it->second.edges;
    }

    /// 列表项
    const std::vector<ListItem>& clientListItems(std::string_view key) const {
        static const std::vector<ListItem> empty;
        const auto it = client.find(key);
        if (it == client.end() || it->second.type != ClientFieldType::ListItems) {
            return empty;
        }
        return it->second.listItems;
    }

    /// 菜单项
    const std::vector<MenuItem>& clientMenuItems(std::string_view key) const {
        static const std::vector<MenuItem> empty;
        const auto it = client.find(key);
        if (it == client.end() || it->second.type != ClientFieldType::MenuItems) {
            return empty;
        }
        return it->second.menuItems;
    }

    /// 字符串
    std::string_view clientString(std::string_view key) const {
        const auto it = client.find(key);
        if (it == client.end() || it->second.type != ClientFieldType::String) {
            return {};
        }
        return it->second.str;
    }

    /// 布尔
    bool clientBool(std::string_view key, const bool fallback = false) const {
        const auto it = client.find(key);
        if (it == client.end() || it->second.type != ClientFieldType::Bool) {
            return fallback;
        }
        return it->second.flag;
    }

    /// 数值
    double clientNumber(std::string_view key, const double fallback = 0.0) const {
        const auto it = client.find(key);
        if (it == client.end() || it->second.type != ClientFieldType::Number) {
            return fallback;
        }
        return it->second.number;
    }

    /// 原始 JSON（`json` / `value` 类型；紧凑 JSON 文本，没给返回空串）
    std::string_view clientJson(std::string_view key) const {
        const auto it = client.find(key);
        if (it == client.end() || (it->second.type != ClientFieldType::Json &&
                                   it->second.type != ClientFieldType::Value)) {
            return {};
        }
        return it->second.str;
    }

    // ---- 客户端专属块的字段写入（拼内容时用；字段名与类型按客户端定义） ----

    /// 字符串字段
    void setClientString(std::string_view key, std::string text) {
        ClientField& field = client[std::string(key)];
        field.type         = ClientFieldType::String;
        field.str          = std::move(text);
    }

    /// 布尔字段
    void setClientBool(std::string_view key, const bool flag) {
        ClientField& field = client[std::string(key)];
        field.type         = ClientFieldType::Bool;
        field.flag         = flag;
    }

    /// 数值字段
    void setClientNumber(std::string_view key, const double number) {
        ClientField& field = client[std::string(key)];
        field.type         = ClientFieldType::Number;
        field.number       = number;
    }
};

/// 广播表：表达式里的名字 → 广播 id
///
/// 一份界面读哪些广播就在这张表里起名字；表达式、求值与依赖收集都只认这里的名字
/// （另有一个保留名 `local`，由主程序填这份界面的信息，不进这张表）。
using BroadcastTable = std::map<std::string, std::string, std::less<>>;

/// 一份界面内容：可选包装 + 块数组
struct Document {
    TextValue         title;
    TextValue         subtitle;
    std::vector<Item> blocks;

    /// 广播表（名字 → 广播 id）；绑定表达式里可直接用这些名字
    ///
    /// JSON 里叫 `broadcasts`；旧键 `vars` 仍能解析（已废弃）。
    BroadcastTable broadcasts;

    bool empty() const {
        return blocks.empty() && title.empty() && subtitle.empty();
    }
};

} // namespace ui
} // namespace pluginxx
