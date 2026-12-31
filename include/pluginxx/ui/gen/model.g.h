// 本文件由 tools/gen_ui.dart 生成，请勿手工修改。
// 定义来源：schema/ui.def.json / schema/kit.def.json
#pragma once

// 按 kind 拆分的界面模型（C++ 绑定）：一个 kind 一个子类 + 字段表 + 通用访问器。
//
// 每个块只带自己 kind 的字段（成员名 = JSON 字段名）；公共字段在 Item（item.h）。
// 字段表给绑定写回、每帧值与跨 kind 的通用逻辑按名字读写字段用。

#include "pluginxx/ui/item.h"

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace pluginxx {
namespace ui {

/// Text：一段文字
struct TextItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Text;

    TextValue text;
    std::string type = "body";
    std::string color = "normal";
    bool bold = false;
    bool dim = false;
    bool mono = false;
    bool wrap = true;
    int maxLines = 0;
    std::string align = "start";

    TextItem() { kind = BlockKind::Text; }
    ItemPtr clone() const override {
        return std::make_unique<TextItem>(*this);
    }
    std::string_view kindName() const override { return "Text"; }
};

/// Divider：分隔线（样式由客户端主题决定）
struct DividerItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Divider;


    DividerItem() { kind = BlockKind::Divider; }
    ItemPtr clone() const override {
        return std::make_unique<DividerItem>(*this);
    }
    std::string_view kindName() const override { return "Divider"; }
};

/// Gap：竖直留白（缺省取 defaults.gap）
struct GapItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Gap;

    SizeValue size;

    GapItem() { kind = BlockKind::Gap; }
    ItemPtr clone() const override {
        return std::make_unique<GapItem>(*this);
    }
    std::string_view kindName() const override { return "Gap"; }
};

/// Button：按钮（自己处理点击）：variant 定样式与宽度，highlight 定选中态，size 定高度；不写 label 就是纯图标按钮（图标与文字都没有时用 glyph 当文字），color 定内容色（会盖住选中 / 禁用态）
struct ButtonItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Button;

    TextValue label;
    std::string variant = "normal";
    bool highlight = false;
    std::string icon;
    std::string glyph;
    std::string color;
    SizeValue size;
    bool disabled = false;

    ButtonItem() { kind = BlockKind::Button; }
    ItemPtr clone() const override {
        return std::make_unique<ButtonItem>(*this);
    }
    std::string_view kindName() const override { return "Button"; }
};

/// Block：卡片/内容块
struct BlockItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Block;

    TextValue title;
    std::string variant = "card";
    Edges padding;
    bool hasPadding = false; ///< padding 有没有给
    Edges margin;
    bool hasMargin = false; ///< margin 有没有给

    BlockItem() { kind = BlockKind::Block; }
    ItemPtr clone() const override {
        return std::make_unique<BlockItem>(*this);
    }
    std::string_view kindName() const override { return "Block"; }
};

/// Row：横向排列
struct RowItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Row;

    SizeValue gap;
    bool hasGap = false; ///< gap 有没有给
    std::string main = "start";
    std::string cross = "start";

    RowItem() { kind = BlockKind::Row; }
    ItemPtr clone() const override {
        return std::make_unique<RowItem>(*this);
    }
    std::string_view kindName() const override { return "Row"; }
};

/// Column：纵向排列
struct ColumnItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Column;

    SizeValue gap;
    bool hasGap = false; ///< gap 有没有给
    std::string main = "start";
    std::string cross = "start";

    ColumnItem() { kind = BlockKind::Column; }
    ItemPtr clone() const override {
        return std::make_unique<ColumnItem>(*this);
    }
    std::string_view kindName() const override { return "Column"; }
};

/// Expanded：按比例分剩余空间
struct ExpandedItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Expanded;

    int flex = 1;

    ExpandedItem() { kind = BlockKind::Expanded; }
    ItemPtr clone() const override {
        return std::make_unique<ExpandedItem>(*this);
    }
    std::string_view kindName() const override { return "Expanded"; }
};

/// Spacer：纯占位（撑开）
struct SpacerItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Spacer;

    int flex = 1;

    SpacerItem() { kind = BlockKind::Spacer; }
    ItemPtr clone() const override {
        return std::make_unique<SpacerItem>(*this);
    }
    std::string_view kindName() const override { return "Spacer"; }
};

/// SizedBox：固定尺寸/占位
struct SizedBoxItem final : Item {
    static constexpr BlockKind kKind = BlockKind::SizedBox;

    SizeValue width;
    SizeValue height;
    double aspect;

    SizedBoxItem() { kind = BlockKind::SizedBox; }
    ItemPtr clone() const override {
        return std::make_unique<SizedBoxItem>(*this);
    }
    std::string_view kindName() const override { return "SizedBox"; }
};

/// Padding：内边距
struct PaddingItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Padding;

    Edges padding;
    bool hasPadding = false; ///< padding 有没有给

    PaddingItem() { kind = BlockKind::Padding; }
    ItemPtr clone() const override {
        return std::make_unique<PaddingItem>(*this);
    }
    std::string_view kindName() const override { return "Padding"; }
};

/// Align：对齐（终端垂直分量尽力而为）
struct AlignItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Align;

    std::string align = "center";
    std::string vertical = "center";

    AlignItem() { kind = BlockKind::Align; }
    ItemPtr clone() const override {
        return std::make_unique<AlignItem>(*this);
    }
    std::string_view kindName() const override { return "Align"; }
};

/// Collapse：折叠分组（展开状态由客户端按 id 维护）；前导标记与 loading 的加载动画由客户端决定，形态可能随版本变化；loading 为真时仍可点击展开/折叠
struct CollapseItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Collapse;

    TextValue title;
    bool expanded = true;
    bool loading = false;

    CollapseItem() { kind = BlockKind::Collapse; }
    ItemPtr clone() const override {
        return std::make_unique<CollapseItem>(*this);
    }
    std::string_view kindName() const override { return "Collapse"; }
};

/// Spinner：加载动画的一帧：帧由客户端动画时钟推进，不支持的客户端不画（不占位）
struct SpinnerItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Spinner;

    bool active = true;
    int intervalMs = 0;
    std::string color = "hint";

    SpinnerItem() { kind = BlockKind::Spinner; }
    ItemPtr clone() const override {
        return std::make_unique<SpinnerItem>(*this);
    }
    std::string_view kindName() const override { return "Spinner"; }
};

/// ThemeScope：子树样式作用域：包住一块内容，子树按 data 里声明的配色取色；data 的含义由客户端定义（客户端不支持时展开 child，样式不生效，内容照常显示）
struct ThemeScopeItem final : Item {
    static constexpr BlockKind kKind = BlockKind::ThemeScope;

    std::string data;

    ThemeScopeItem() { kind = BlockKind::ThemeScope; }
    ItemPtr clone() const override {
        return std::make_unique<ThemeScopeItem>(*this);
    }
    std::string_view kindName() const override { return "ThemeScope"; }
};

/// ValueScope：值作用域：在子树里声明一组具名值。块 id 是可写值的保存键（有可写条目时必填，由客户端保留）；values 每项 { id, value, final? }：id 是作用域里的名字，value 是字面量或同步计算表达式，final 缺省 false 是可写值（第一次出现时用 value 当初值，之后由客户端的写入动作修改），final 为 true 是只读值（用当前上下文求值，不能写、不存状态）。子树里的同步计算表达式用 source 读这些名字。客户端不实现时展开 child
struct ValueScopeItem final : Item {
    static constexpr BlockKind kKind = BlockKind::ValueScope;

    std::string values;

    ValueScopeItem() { kind = BlockKind::ValueScope; }
    ItemPtr clone() const override {
        return std::make_unique<ValueScopeItem>(*this);
    }
    std::string_view kindName() const override { return "ValueScope"; }
};

/// GestureDetector：手势容器（对应 GestureDetector）：单击、双击、长按、右键、中键、拖动（垂直 / 水平 / 平移）、缩放、压感各自可接动作，另带按下、抬起、移动、取消这些过程回调；没写任何回调时只是个透明容器。行为默认 opaque（整块接收，与 Flutter 的 deferToChild 不同：透明子块也能点到）；同时写单击与双击时，单击要等双击判定超时（约 300 毫秒）。缩放、平移、单向拖动三组不能同时生效（与 Flutter 相同），同时写了按「缩放 > 平移 > 单向拖动」只接一组，其余忽略并记一条警告。回调动作会带上指针位置（参数里的 pointer 对象）
struct GestureDetectorItem final : Item {
    static constexpr BlockKind kKind = BlockKind::GestureDetector;

    std::string behavior = "opaque";
    Action onTapDown;
    Action onTapUp;
    Action onTapCancel;
    Action onTap;
    Action onDoubleTapDown;
    Action onDoubleTapCancel;
    Action onDoubleTap;
    Action onLongPressDown;
    Action onLongPressCancel;
    Action onLongPressStart;
    Action onLongPressMoveUpdate;
    Action onLongPressUp;
    Action onLongPressEnd;
    Action onLongPress;
    Action onSecondaryTapDown;
    Action onSecondaryTapUp;
    Action onSecondaryTapCancel;
    Action onSecondaryTap;
    Action onTapMove;
    Action onTertiaryTapDown;
    Action onTertiaryTapUp;
    Action onTertiaryTapCancel;
    Action onSecondaryLongPressDown;
    Action onSecondaryLongPressCancel;
    Action onSecondaryLongPressStart;
    Action onSecondaryLongPressMoveUpdate;
    Action onSecondaryLongPressUp;
    Action onSecondaryLongPressEnd;
    Action onSecondaryLongPress;
    Action onTertiaryLongPressDown;
    Action onTertiaryLongPressCancel;
    Action onTertiaryLongPressStart;
    Action onTertiaryLongPressMoveUpdate;
    Action onTertiaryLongPressUp;
    Action onTertiaryLongPressEnd;
    Action onTertiaryLongPress;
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
    Action onPanDown;
    Action onPanStart;
    Action onPanUpdate;
    Action onPanEnd;
    Action onPanCancel;
    Action onScaleStart;
    Action onScaleUpdate;
    Action onScaleEnd;
    Action onForcePressStart;
    Action onForcePressPeak;
    Action onForcePressUpdate;
    Action onForcePressEnd;

    GestureDetectorItem() { kind = BlockKind::GestureDetector; }
    ItemPtr clone() const override {
        return std::make_unique<GestureDetectorItem>(*this);
    }
    std::string_view kindName() const override { return "GestureDetector"; }
};

/// GestureListener：原始指针事件容器（对应 Listener）：按下 / 移动 / 抬起 / 取消 / 悬停 / 滚轮 / 触控板平移缩放各自可接一个动作；没有回调时不拦截任何事件。动作参数带 pointer 对象（本地坐标、设备类型、按键位，移动类回调还有位移、滚轮还有滚动量）；移动类回调触发很密，插件自己节流
struct GestureListenerItem final : Item {
    static constexpr BlockKind kKind = BlockKind::GestureListener;

    std::string behavior = "opaque";
    Action onPointerDown;
    Action onPointerMove;
    Action onPointerUp;
    Action onPointerCancel;
    Action onPointerHover;
    Action onPointerSignal;
    Action onPointerPanZoomStart;
    Action onPointerPanZoomUpdate;
    Action onPointerPanZoomEnd;

    GestureListenerItem() { kind = BlockKind::GestureListener; }
    ItemPtr clone() const override {
        return std::make_unique<GestureListenerItem>(*this);
    }
    std::string_view kindName() const override { return "GestureListener"; }
};

/// MouseRegion：鼠标区域（对应 MouseRegion）：进入 / 离开 / 悬停各自可接一个动作，cursor 定鼠标指针形状（默认 defer = 交给外层）；opaque 为真（默认）时拦截子块下方的悬停事件。悬停只在桌面端有效，触屏不会触发
struct MouseRegionItem final : Item {
    static constexpr BlockKind kKind = BlockKind::MouseRegion;

    std::string cursor = "defer";
    bool opaque = true;
    Action onEnter;
    Action onExit;
    Action onHover;

    MouseRegionItem() { kind = BlockKind::MouseRegion; }
    ItemPtr clone() const override {
        return std::make_unique<MouseRegionItem>(*this);
    }
    std::string_view kindName() const override { return "MouseRegion"; }
};

/// KV：键值两列
struct KVItem final : Item {
    static constexpr BlockKind kKind = BlockKind::KV;

    std::vector<KeyValuePair> pairs;
    SizeValue keyWidth;
    std::string sep = " : ";

    KVItem() { kind = BlockKind::KV; }
    ItemPtr clone() const override {
        return std::make_unique<KVItem>(*this);
    }
    std::string_view kindName() const override { return "KV"; }
};

/// Table：表格（未指定宽度的列按内容比例分剩余空间）
struct TableItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Table;

    bool header = true;
    std::vector<TableColumn> columns;
    std::vector<std::vector<TableCell>> rows;

    TableItem() { kind = BlockKind::Table; }
    ItemPtr clone() const override {
        return std::make_unique<TableItem>(*this);
    }
    std::string_view kindName() const override { return "Table"; }
};

/// Tree：层级列表
struct TreeItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Tree;

    bool connector = true;
    std::vector<TreeNode> nodes;

    TreeItem() { kind = BlockKind::Tree; }
    ItemPtr clone() const override {
        return std::make_unique<TreeItem>(*this);
    }
    std::string_view kindName() const override { return "Tree"; }
};

/// Progress：进度/计量
struct ProgressItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Progress;

    double value;
    double total = 100;
    TextValue label;
    std::string unit = "%";
    bool showValue = true;
    std::string color = "accent";
    std::vector<Threshold> thresholds;
    SizeValue width;

    ProgressItem() { kind = BlockKind::Progress; }
    ItemPtr clone() const override {
        return std::make_unique<ProgressItem>(*this);
    }
    std::string_view kindName() const override { return "Progress"; }
};

/// Badge：状态小标签
struct BadgeItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Badge;

    TextValue text;
    std::string color = "accent";

    BadgeItem() { kind = BlockKind::Badge; }
    ItemPtr clone() const override {
        return std::make_unique<BadgeItem>(*this);
    }
    std::string_view kindName() const override { return "Badge"; }
};

/// Control：交互控件（值变化即派发）
struct ControlItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Control;

    std::string control;
    TextValue label;
    TextValue help;
    std::vector<ControlOption> options;
    std::string value;
    bool disabled = false;
    bool integer = false;
    double min;
    bool hasMin = false; ///< min 有没有给
    double max;
    bool hasMax = false; ///< max 有没有给
    double step;
    bool hasStep = false; ///< step 有没有给
    bool multiline = false;

    ControlItem() { kind = BlockKind::Control; }
    ItemPtr clone() const override {
        return std::make_unique<ControlItem>(*this);
    }
    std::string_view kindName() const override { return "Control"; }
};

/// Markdown：markdown 源码
struct MarkdownItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Markdown;

    std::string text;

    MarkdownItem() { kind = BlockKind::Markdown; }
    ItemPtr clone() const override {
        return std::make_unique<MarkdownItem>(*this);
    }
    std::string_view kindName() const override { return "Markdown"; }
};

/// Icon：图标：GUI 用 name，终端用 glyph（都没有就跳过）
struct IconItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Icon;

    std::string name;
    std::string glyph;
    SizeValue size;
    std::string color = "normal";
    TextValue alt;

    IconItem() { kind = BlockKind::Icon; }
    ItemPtr clone() const override {
        return std::make_unique<IconItem>(*this);
    }
    std::string_view kindName() const override { return "Icon"; }
};

/// Stack：叠放（终端适配为取最后一个子节点）
struct StackItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Stack;

    std::string align = "start";
    std::string vertical = "start";

    StackItem() { kind = BlockKind::Stack; }
    ItemPtr clone() const override {
        return std::make_unique<StackItem>(*this);
    }
    std::string_view kindName() const override { return "Stack"; }
};

/// Image：图片：source 不做限制（惯例 cover/file/asset/url），取不到用 alt 替代；支持圆角、模糊与不透明度
struct ImageItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Image;

    std::string source = "file";
    std::string src;
    SizeValue width;
    SizeValue height;
    double aspect;
    double radius;
    double blur = 0;
    double opacity = 1;
    std::string fit = "contain";
    TextValue alt;

    ImageItem() { kind = BlockKind::Image; }
    ItemPtr clone() const override {
        return std::make_unique<ImageItem>(*this);
    }
    std::string_view kindName() const override { return "Image"; }
};

/// Sparkline：迷你趋势图（未实现时适配为末值文本）
struct SparklineItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Sparkline;

    std::vector<double> data;
    int height = 1;
    std::string glyphStyle = "block";
    double min;
    bool hasMin = false; ///< min 有没有给
    double max;
    bool hasMax = false; ///< max 有没有给
    std::string color = "accent";
    std::vector<std::string> colors;
    bool showLast = true;

    SparklineItem() { kind = BlockKind::Sparkline; }
    ItemPtr clone() const override {
        return std::make_unique<SparklineItem>(*this);
    }
    std::string_view kindName() const override { return "Sparkline"; }
};

/// ListViewBase：按应用的列表组件显示多条数据（只显示，没有工具条与编辑）。列表项除了 title/subtitle/trailing/image/icon/color/selected/action，还可写 custom（任意块，写了就整项内容由它画，行内自动插入的编辑/多选/拖拽按钮不受影响）、path（路径/身份）、isDir（目录项）与 data（附加数据，任意 JSON：本库只当原文携带，由客户端自己解释）
struct ListViewBaseItem final : Item {
    static constexpr BlockKind kKind = BlockKind::ListViewBase;

    std::vector<ListItem> items;
    std::string layout = "auto";
    std::string variant = "card";
    SizeValue height;
    Edges padding;
    bool hasPadding = false; ///< padding 有没有给
    std::vector<ItemPtr> header;
    std::vector<ItemPtr> footer;
    TextValue emptyText;
    Action itemAction;

    ListViewBaseItem() { kind = BlockKind::ListViewBase; }
    ListViewBaseItem(const ListViewBaseItem& other) : Item(other), items(other.items), layout(other.layout), variant(other.variant), height(other.height), padding(other.padding), hasPadding(other.hasPadding), header(cloneItems(other.header)), footer(cloneItems(other.footer)), emptyText(other.emptyText), itemAction(other.itemAction) {}
    ListViewBaseItem& operator=(const ListViewBaseItem& other) {
        if (this != &other) {
            Item::operator=(other);
            items = other.items;
            layout = other.layout;
            variant = other.variant;
            height = other.height;
            padding = other.padding;
            hasPadding = other.hasPadding;
            header = cloneItems(other.header);
            footer = cloneItems(other.footer);
            emptyText = other.emptyText;
            itemAction = other.itemAction;
        }
        return *this;
    }
    ListViewBaseItem(ListViewBaseItem&&) = default;
    ListViewBaseItem& operator=(ListViewBaseItem&&) = default;
    ItemPtr clone() const override {
        return std::make_unique<ListViewBaseItem>(*this);
    }
    std::string_view kindName() const override { return "ListViewBase"; }
};

/// ListView：带工具条的列表（编辑 / 多选 / 加删 / 定位 / 菜单 / 下拉刷新 / 加载更多）。列表项除 title/subtitle/trailing/image/icon/color/selected/action 外还可写 custom（任意块，整项内容由它画；行内自动插入的编辑/多选/拖拽按钮保留）、path、isDir、data
struct ListViewItem final : Item {
    static constexpr BlockKind kKind = BlockKind::ListView;

    std::vector<ListItem> items;
    std::string layout = "auto";
    std::string variant = "card";
    SizeValue height;
    Edges padding;
    bool hasPadding = false; ///< padding 有没有给
    std::vector<ItemPtr> header;
    std::vector<ItemPtr> footer;
    TextValue emptyText;
    Action itemAction;
    std::vector<ItemPtr> toolbar;
    std::vector<MenuItem> menu;
    std::vector<MenuItem> itemMenu;
    Action editAction;
    Action saveAction;
    Action addAction;
    Action removeAction;
    Action removeCheckedAction;
    TextValue removeTipTitle;
    Action positionAction;
    Action refreshAction;
    Action loadMoreAction;
    bool enableCheck = true;
    bool enableDrop = true;
    bool showCount = false;

    ListViewItem() { kind = BlockKind::ListView; }
    ListViewItem(const ListViewItem& other) : Item(other), items(other.items), layout(other.layout), variant(other.variant), height(other.height), padding(other.padding), hasPadding(other.hasPadding), header(cloneItems(other.header)), footer(cloneItems(other.footer)), emptyText(other.emptyText), itemAction(other.itemAction), toolbar(cloneItems(other.toolbar)), menu(other.menu), itemMenu(other.itemMenu), editAction(other.editAction), saveAction(other.saveAction), addAction(other.addAction), removeAction(other.removeAction), removeCheckedAction(other.removeCheckedAction), removeTipTitle(other.removeTipTitle), positionAction(other.positionAction), refreshAction(other.refreshAction), loadMoreAction(other.loadMoreAction), enableCheck(other.enableCheck), enableDrop(other.enableDrop), showCount(other.showCount) {}
    ListViewItem& operator=(const ListViewItem& other) {
        if (this != &other) {
            Item::operator=(other);
            items = other.items;
            layout = other.layout;
            variant = other.variant;
            height = other.height;
            padding = other.padding;
            hasPadding = other.hasPadding;
            header = cloneItems(other.header);
            footer = cloneItems(other.footer);
            emptyText = other.emptyText;
            itemAction = other.itemAction;
            toolbar = cloneItems(other.toolbar);
            menu = other.menu;
            itemMenu = other.itemMenu;
            editAction = other.editAction;
            saveAction = other.saveAction;
            addAction = other.addAction;
            removeAction = other.removeAction;
            removeCheckedAction = other.removeCheckedAction;
            removeTipTitle = other.removeTipTitle;
            positionAction = other.positionAction;
            refreshAction = other.refreshAction;
            loadMoreAction = other.loadMoreAction;
            enableCheck = other.enableCheck;
            enableDrop = other.enableDrop;
            showCount = other.showCount;
        }
        return *this;
    }
    ListViewItem(ListViewItem&&) = default;
    ListViewItem& operator=(ListViewItem&&) = default;
    ItemPtr clone() const override {
        return std::make_unique<ListViewItem>(*this);
    }
    std::string_view kindName() const override { return "ListView"; }
};

/// UISlot：在那位置渲染另一个插槽的内容：可以是应用预留的插槽，也可以是插件自己声明（`<客户端>.ui.slot.define`）的插槽。作用域变量继续有效，并额外提供 scope:<客户端>.slot.args（块上的 args）；没有注册内容、内容解析不出来、插槽被撤销或嵌套循环时画 fallback，没有 fallback 就不占位。只接受 insert / replace 两种插槽，嵌套深度最多 4 层
struct UISlotItem final : Item {
    static constexpr BlockKind kKind = BlockKind::UISlot;

    std::string slot;
    std::string args;
    std::vector<ItemPtr> slotFallback;

    UISlotItem() { kind = BlockKind::UISlot; }
    UISlotItem(const UISlotItem& other) : Item(other), slot(other.slot), args(other.args), slotFallback(cloneItems(other.slotFallback)) {}
    UISlotItem& operator=(const UISlotItem& other) {
        if (this != &other) {
            Item::operator=(other);
            slot = other.slot;
            args = other.args;
            slotFallback = cloneItems(other.slotFallback);
        }
        return *this;
    }
    UISlotItem(UISlotItem&&) = default;
    UISlotItem& operator=(UISlotItem&&) = default;
    ItemPtr clone() const override {
        return std::make_unique<UISlotItem>(*this);
    }
    std::string_view kindName() const override { return "UISlot"; }
};

/// 客户端定义里的块（`musicxx.*` 等）：字段按客户端定义的字段表放进通用容器
struct ClientItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Client;

    /// 规范名（`musicxx.Xxx` 这种全名）
    std::string kindText;

    /// 键 = JSON 字段名；值类型由客户端定义里该字段的 `type` 决定（见 item.h 的 ClientField）
    std::map<std::string, ClientField, std::less<>> fields;

    ClientItem() { kind = BlockKind::Client; }
    ItemPtr clone() const override {
        return std::make_unique<ClientItem>(*this);
    }
    std::string_view kindName() const override { return kindText; }

    /// 一组子块（`items` / `item` 类型）
    const std::vector<ItemPtr>& clientBlocks(std::string_view key) const {
        static const std::vector<ItemPtr> empty;
        const auto it = fields.find(key);
        if (it == fields.end() || it->second.type != ClientFieldType::Blocks) {
            return empty;
        }
        return it->second.blocks;
    }

    /// 文本
    const TextValue& clientText(std::string_view key) const {
        static const TextValue empty;
        const auto it = fields.find(key);
        if (it == fields.end() || it->second.type != ClientFieldType::Text) {
            return empty;
        }
        return it->second.text;
    }

    /// 动作（没给返回 nullptr）
    const Action* clientAction(std::string_view key) const {
        const auto it = fields.find(key);
        if (it == fields.end() || it->second.type != ClientFieldType::Action) {
            return nullptr;
        }
        return &it->second.action;
    }

    /// 尺寸（没给返回 nullptr）
    const SizeValue* clientSize(std::string_view key) const {
        const auto it = fields.find(key);
        if (it == fields.end() || it->second.type != ClientFieldType::Size) {
            return nullptr;
        }
        return &it->second.size;
    }

    /// 四边数值（没给返回 nullptr）
    const Edges* clientEdges(std::string_view key) const {
        const auto it = fields.find(key);
        if (it == fields.end() || it->second.type != ClientFieldType::Edges) {
            return nullptr;
        }
        return &it->second.edges;
    }

    /// 列表项
    const std::vector<ListItem>& clientListItems(std::string_view key) const {
        static const std::vector<ListItem> empty;
        const auto it = fields.find(key);
        if (it == fields.end() || it->second.type != ClientFieldType::ListItems) {
            return empty;
        }
        return it->second.listItems;
    }

    /// 菜单项
    const std::vector<MenuItem>& clientMenuItems(std::string_view key) const {
        static const std::vector<MenuItem> empty;
        const auto it = fields.find(key);
        if (it == fields.end() || it->second.type != ClientFieldType::MenuItems) {
            return empty;
        }
        return it->second.menuItems;
    }

    /// 字符串
    std::string_view clientString(std::string_view key) const {
        const auto it = fields.find(key);
        if (it == fields.end() || it->second.type != ClientFieldType::String) {
            return {};
        }
        return it->second.str;
    }

    /// 布尔
    bool clientBool(std::string_view key, const bool fallback = false) const {
        const auto it = fields.find(key);
        if (it == fields.end() || it->second.type != ClientFieldType::Bool) {
            return fallback;
        }
        return it->second.flag;
    }

    /// 数值
    double clientNumber(std::string_view key, const double fallback = 0.0) const {
        const auto it = fields.find(key);
        if (it == fields.end() || it->second.type != ClientFieldType::Number) {
            return fallback;
        }
        return it->second.number;
    }

    /// 原始 JSON（`json` / `value` 类型；紧凑 JSON 文本，没给返回空串）
    std::string_view clientJson(std::string_view key) const {
        const auto it = fields.find(key);
        if (it == fields.end() ||
            (it->second.type != ClientFieldType::Json &&
             it->second.type != ClientFieldType::Value)) {
            return {};
        }
        return it->second.str;
    }

    /// 字符串字段（拼内容时用）
    void setClientString(std::string_view key, std::string text) {
        ClientField& field = fields[std::string(key)];
        field.type         = ClientFieldType::String;
        field.str          = std::move(text);
    }

    /// 布尔字段
    void setClientBool(std::string_view key, const bool flag) {
        ClientField& field = fields[std::string(key)];
        field.type         = ClientFieldType::Bool;
        field.flag         = flag;
    }

    /// 数值字段
    void setClientNumber(std::string_view key, const double number) {
        ClientField& field = fields[std::string(key)];
        field.type         = ClientFieldType::Number;
        field.number       = number;
    }
};

/// 认不出的 kind（走 fallback）
struct UnknownItem final : Item {
    static constexpr BlockKind kKind = BlockKind::Unknown;

    /// 记下来的 kind 原文（`raw` 为空时是 `Text`）
    std::string kindText;

    UnknownItem() { kind = BlockKind::Unknown; }
    ItemPtr clone() const override {
        return std::make_unique<UnknownItem>(*this);
    }
    std::string_view kindName() const override { return kindText; }
};

/// 按 kind 建一个该 kind 的空块（Client 给 ClientItem，认不出的 kind 给 UnknownItem）
inline ItemPtr makeItem(const BlockKind kind) {
    switch (kind) {
        case BlockKind::Text:
            return std::make_unique<TextItem>();
        case BlockKind::Divider:
            return std::make_unique<DividerItem>();
        case BlockKind::Gap:
            return std::make_unique<GapItem>();
        case BlockKind::Button:
            return std::make_unique<ButtonItem>();
        case BlockKind::Block:
            return std::make_unique<BlockItem>();
        case BlockKind::Row:
            return std::make_unique<RowItem>();
        case BlockKind::Column:
            return std::make_unique<ColumnItem>();
        case BlockKind::Expanded:
            return std::make_unique<ExpandedItem>();
        case BlockKind::Spacer:
            return std::make_unique<SpacerItem>();
        case BlockKind::SizedBox:
            return std::make_unique<SizedBoxItem>();
        case BlockKind::Padding:
            return std::make_unique<PaddingItem>();
        case BlockKind::Align:
            return std::make_unique<AlignItem>();
        case BlockKind::Collapse:
            return std::make_unique<CollapseItem>();
        case BlockKind::Spinner:
            return std::make_unique<SpinnerItem>();
        case BlockKind::ThemeScope:
            return std::make_unique<ThemeScopeItem>();
        case BlockKind::ValueScope:
            return std::make_unique<ValueScopeItem>();
        case BlockKind::GestureDetector:
            return std::make_unique<GestureDetectorItem>();
        case BlockKind::GestureListener:
            return std::make_unique<GestureListenerItem>();
        case BlockKind::MouseRegion:
            return std::make_unique<MouseRegionItem>();
        case BlockKind::KV:
            return std::make_unique<KVItem>();
        case BlockKind::Table:
            return std::make_unique<TableItem>();
        case BlockKind::Tree:
            return std::make_unique<TreeItem>();
        case BlockKind::Progress:
            return std::make_unique<ProgressItem>();
        case BlockKind::Badge:
            return std::make_unique<BadgeItem>();
        case BlockKind::Control:
            return std::make_unique<ControlItem>();
        case BlockKind::Markdown:
            return std::make_unique<MarkdownItem>();
        case BlockKind::Icon:
            return std::make_unique<IconItem>();
        case BlockKind::Stack:
            return std::make_unique<StackItem>();
        case BlockKind::Image:
            return std::make_unique<ImageItem>();
        case BlockKind::Sparkline:
            return std::make_unique<SparklineItem>();
        case BlockKind::ListViewBase:
            return std::make_unique<ListViewBaseItem>();
        case BlockKind::ListView:
            return std::make_unique<ListViewItem>();
        case BlockKind::UISlot:
            return std::make_unique<UISlotItem>();
        case BlockKind::Client:
            return std::make_unique<ClientItem>();
        case BlockKind::Unknown:
        default:
            return std::make_unique<UnknownItem>();
    }
}

namespace detail {

/// 字段表的类型标签（按存储类型区分；绑定写回与按名读字段靠它）
enum class FieldType : std::uint8_t {
    Text,       ///< TextValue
    String,     ///< std::string（枚举 / 颜色也是它）
    Bool,       ///< bool
    Int,        ///< int
    Float,      ///< double
    Size,       ///< SizeValue
    Edges,      ///< Edges
    Action,     ///< Action
    Blocks,     ///< std::vector<ItemPtr>
    ListItems,  ///< std::vector<ListItem>
    MenuItems,  ///< std::vector<MenuItem>
    Pairs,      ///< std::vector<KeyValuePair>
    Columns,    ///< std::vector<TableColumn>
    Rows,       ///< std::vector<std::vector<TableCell>>
    Nodes,      ///< std::vector<TreeNode>
    Thresholds, ///< std::vector<Threshold>
    Options,    ///< std::vector<ControlOption>
    Numbers,    ///< std::vector<double>
    Colors,     ///< std::vector<std::string>
    ValueJson,  ///< std::string（原始 JSON 文本）
};

struct FieldDef {
    std::string_view name;
    FieldType        type;
    void*      (*ptr)(Item&);
    const void* (*cptr)(const Item&);
};

struct KindFields {
    const FieldDef* fields = nullptr;
    std::size_t     count  = 0;
};

inline constexpr FieldDef kFieldsText[] = {
    {"text", FieldType::Text,
     [](Item& i) -> void* { return &static_cast<TextItem&>(i).text; },
     [](const Item& i) -> const void* {
         return &static_cast<const TextItem&>(i).text;
     }},
    {"type", FieldType::String,
     [](Item& i) -> void* { return &static_cast<TextItem&>(i).type; },
     [](const Item& i) -> const void* {
         return &static_cast<const TextItem&>(i).type;
     }},
    {"color", FieldType::String,
     [](Item& i) -> void* { return &static_cast<TextItem&>(i).color; },
     [](const Item& i) -> const void* {
         return &static_cast<const TextItem&>(i).color;
     }},
    {"bold", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<TextItem&>(i).bold; },
     [](const Item& i) -> const void* {
         return &static_cast<const TextItem&>(i).bold;
     }},
    {"dim", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<TextItem&>(i).dim; },
     [](const Item& i) -> const void* {
         return &static_cast<const TextItem&>(i).dim;
     }},
    {"mono", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<TextItem&>(i).mono; },
     [](const Item& i) -> const void* {
         return &static_cast<const TextItem&>(i).mono;
     }},
    {"wrap", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<TextItem&>(i).wrap; },
     [](const Item& i) -> const void* {
         return &static_cast<const TextItem&>(i).wrap;
     }},
    {"maxLines", FieldType::Int,
     [](Item& i) -> void* { return &static_cast<TextItem&>(i).maxLines; },
     [](const Item& i) -> const void* {
         return &static_cast<const TextItem&>(i).maxLines;
     }},
    {"align", FieldType::String,
     [](Item& i) -> void* { return &static_cast<TextItem&>(i).align; },
     [](const Item& i) -> const void* {
         return &static_cast<const TextItem&>(i).align;
     }},
};
inline constexpr FieldDef kFieldsDivider[1] = {{}}; // Divider 没有自己的字段
inline constexpr FieldDef kFieldsGap[] = {
    {"size", FieldType::Size,
     [](Item& i) -> void* { return &static_cast<GapItem&>(i).size; },
     [](const Item& i) -> const void* {
         return &static_cast<const GapItem&>(i).size;
     }},
};
inline constexpr FieldDef kFieldsButton[] = {
    {"label", FieldType::Text,
     [](Item& i) -> void* { return &static_cast<ButtonItem&>(i).label; },
     [](const Item& i) -> const void* {
         return &static_cast<const ButtonItem&>(i).label;
     }},
    {"variant", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ButtonItem&>(i).variant; },
     [](const Item& i) -> const void* {
         return &static_cast<const ButtonItem&>(i).variant;
     }},
    {"highlight", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<ButtonItem&>(i).highlight; },
     [](const Item& i) -> const void* {
         return &static_cast<const ButtonItem&>(i).highlight;
     }},
    {"icon", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ButtonItem&>(i).icon; },
     [](const Item& i) -> const void* {
         return &static_cast<const ButtonItem&>(i).icon;
     }},
    {"glyph", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ButtonItem&>(i).glyph; },
     [](const Item& i) -> const void* {
         return &static_cast<const ButtonItem&>(i).glyph;
     }},
    {"color", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ButtonItem&>(i).color; },
     [](const Item& i) -> const void* {
         return &static_cast<const ButtonItem&>(i).color;
     }},
    {"size", FieldType::Size,
     [](Item& i) -> void* { return &static_cast<ButtonItem&>(i).size; },
     [](const Item& i) -> const void* {
         return &static_cast<const ButtonItem&>(i).size;
     }},
    {"disabled", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<ButtonItem&>(i).disabled; },
     [](const Item& i) -> const void* {
         return &static_cast<const ButtonItem&>(i).disabled;
     }},
};
inline constexpr FieldDef kFieldsBlock[] = {
    {"title", FieldType::Text,
     [](Item& i) -> void* { return &static_cast<BlockItem&>(i).title; },
     [](const Item& i) -> const void* {
         return &static_cast<const BlockItem&>(i).title;
     }},
    {"variant", FieldType::String,
     [](Item& i) -> void* { return &static_cast<BlockItem&>(i).variant; },
     [](const Item& i) -> const void* {
         return &static_cast<const BlockItem&>(i).variant;
     }},
    {"padding", FieldType::Edges,
     [](Item& i) -> void* { return &static_cast<BlockItem&>(i).padding; },
     [](const Item& i) -> const void* {
         return &static_cast<const BlockItem&>(i).padding;
     }},
    {"margin", FieldType::Edges,
     [](Item& i) -> void* { return &static_cast<BlockItem&>(i).margin; },
     [](const Item& i) -> const void* {
         return &static_cast<const BlockItem&>(i).margin;
     }},
};
inline constexpr FieldDef kFieldsRow[] = {
    {"gap", FieldType::Size,
     [](Item& i) -> void* { return &static_cast<RowItem&>(i).gap; },
     [](const Item& i) -> const void* {
         return &static_cast<const RowItem&>(i).gap;
     }},
    {"main", FieldType::String,
     [](Item& i) -> void* { return &static_cast<RowItem&>(i).main; },
     [](const Item& i) -> const void* {
         return &static_cast<const RowItem&>(i).main;
     }},
    {"cross", FieldType::String,
     [](Item& i) -> void* { return &static_cast<RowItem&>(i).cross; },
     [](const Item& i) -> const void* {
         return &static_cast<const RowItem&>(i).cross;
     }},
};
inline constexpr FieldDef kFieldsColumn[] = {
    {"gap", FieldType::Size,
     [](Item& i) -> void* { return &static_cast<ColumnItem&>(i).gap; },
     [](const Item& i) -> const void* {
         return &static_cast<const ColumnItem&>(i).gap;
     }},
    {"main", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ColumnItem&>(i).main; },
     [](const Item& i) -> const void* {
         return &static_cast<const ColumnItem&>(i).main;
     }},
    {"cross", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ColumnItem&>(i).cross; },
     [](const Item& i) -> const void* {
         return &static_cast<const ColumnItem&>(i).cross;
     }},
};
inline constexpr FieldDef kFieldsExpanded[] = {
    {"flex", FieldType::Int,
     [](Item& i) -> void* { return &static_cast<ExpandedItem&>(i).flex; },
     [](const Item& i) -> const void* {
         return &static_cast<const ExpandedItem&>(i).flex;
     }},
};
inline constexpr FieldDef kFieldsSpacer[] = {
    {"flex", FieldType::Int,
     [](Item& i) -> void* { return &static_cast<SpacerItem&>(i).flex; },
     [](const Item& i) -> const void* {
         return &static_cast<const SpacerItem&>(i).flex;
     }},
};
inline constexpr FieldDef kFieldsSizedBox[] = {
    {"width", FieldType::Size,
     [](Item& i) -> void* { return &static_cast<SizedBoxItem&>(i).width; },
     [](const Item& i) -> const void* {
         return &static_cast<const SizedBoxItem&>(i).width;
     }},
    {"height", FieldType::Size,
     [](Item& i) -> void* { return &static_cast<SizedBoxItem&>(i).height; },
     [](const Item& i) -> const void* {
         return &static_cast<const SizedBoxItem&>(i).height;
     }},
    {"aspect", FieldType::Float,
     [](Item& i) -> void* { return &static_cast<SizedBoxItem&>(i).aspect; },
     [](const Item& i) -> const void* {
         return &static_cast<const SizedBoxItem&>(i).aspect;
     }},
};
inline constexpr FieldDef kFieldsPadding[] = {
    {"padding", FieldType::Edges,
     [](Item& i) -> void* { return &static_cast<PaddingItem&>(i).padding; },
     [](const Item& i) -> const void* {
         return &static_cast<const PaddingItem&>(i).padding;
     }},
};
inline constexpr FieldDef kFieldsAlign[] = {
    {"align", FieldType::String,
     [](Item& i) -> void* { return &static_cast<AlignItem&>(i).align; },
     [](const Item& i) -> const void* {
         return &static_cast<const AlignItem&>(i).align;
     }},
    {"vertical", FieldType::String,
     [](Item& i) -> void* { return &static_cast<AlignItem&>(i).vertical; },
     [](const Item& i) -> const void* {
         return &static_cast<const AlignItem&>(i).vertical;
     }},
};
inline constexpr FieldDef kFieldsCollapse[] = {
    {"title", FieldType::Text,
     [](Item& i) -> void* { return &static_cast<CollapseItem&>(i).title; },
     [](const Item& i) -> const void* {
         return &static_cast<const CollapseItem&>(i).title;
     }},
    {"expanded", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<CollapseItem&>(i).expanded; },
     [](const Item& i) -> const void* {
         return &static_cast<const CollapseItem&>(i).expanded;
     }},
    {"loading", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<CollapseItem&>(i).loading; },
     [](const Item& i) -> const void* {
         return &static_cast<const CollapseItem&>(i).loading;
     }},
};
inline constexpr FieldDef kFieldsSpinner[] = {
    {"active", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<SpinnerItem&>(i).active; },
     [](const Item& i) -> const void* {
         return &static_cast<const SpinnerItem&>(i).active;
     }},
    {"intervalMs", FieldType::Int,
     [](Item& i) -> void* { return &static_cast<SpinnerItem&>(i).intervalMs; },
     [](const Item& i) -> const void* {
         return &static_cast<const SpinnerItem&>(i).intervalMs;
     }},
    {"color", FieldType::String,
     [](Item& i) -> void* { return &static_cast<SpinnerItem&>(i).color; },
     [](const Item& i) -> const void* {
         return &static_cast<const SpinnerItem&>(i).color;
     }},
};
inline constexpr FieldDef kFieldsThemeScope[] = {
    {"data", FieldType::ValueJson,
     [](Item& i) -> void* { return &static_cast<ThemeScopeItem&>(i).data; },
     [](const Item& i) -> const void* {
         return &static_cast<const ThemeScopeItem&>(i).data;
     }},
};
inline constexpr FieldDef kFieldsValueScope[] = {
    {"values", FieldType::ValueJson,
     [](Item& i) -> void* { return &static_cast<ValueScopeItem&>(i).values; },
     [](const Item& i) -> const void* {
         return &static_cast<const ValueScopeItem&>(i).values;
     }},
};
inline constexpr FieldDef kFieldsGestureDetector[] = {
    {"behavior", FieldType::String,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).behavior; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).behavior;
     }},
    {"onTapDown", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTapDown; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTapDown;
     }},
    {"onTapUp", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTapUp; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTapUp;
     }},
    {"onTapCancel", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTapCancel; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTapCancel;
     }},
    {"onTap", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTap; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTap;
     }},
    {"onDoubleTapDown", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onDoubleTapDown; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onDoubleTapDown;
     }},
    {"onDoubleTapCancel", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onDoubleTapCancel; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onDoubleTapCancel;
     }},
    {"onDoubleTap", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onDoubleTap; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onDoubleTap;
     }},
    {"onLongPressDown", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onLongPressDown; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onLongPressDown;
     }},
    {"onLongPressCancel", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onLongPressCancel; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onLongPressCancel;
     }},
    {"onLongPressStart", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onLongPressStart; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onLongPressStart;
     }},
    {"onLongPressMoveUpdate", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onLongPressMoveUpdate; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onLongPressMoveUpdate;
     }},
    {"onLongPressUp", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onLongPressUp; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onLongPressUp;
     }},
    {"onLongPressEnd", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onLongPressEnd; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onLongPressEnd;
     }},
    {"onLongPress", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onLongPress; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onLongPress;
     }},
    {"onSecondaryTapDown", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onSecondaryTapDown; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onSecondaryTapDown;
     }},
    {"onSecondaryTapUp", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onSecondaryTapUp; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onSecondaryTapUp;
     }},
    {"onSecondaryTapCancel", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onSecondaryTapCancel; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onSecondaryTapCancel;
     }},
    {"onSecondaryTap", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onSecondaryTap; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onSecondaryTap;
     }},
    {"onTapMove", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTapMove; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTapMove;
     }},
    {"onTertiaryTapDown", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTertiaryTapDown; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTertiaryTapDown;
     }},
    {"onTertiaryTapUp", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTertiaryTapUp; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTertiaryTapUp;
     }},
    {"onTertiaryTapCancel", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTertiaryTapCancel; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTertiaryTapCancel;
     }},
    {"onSecondaryLongPressDown", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onSecondaryLongPressDown; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onSecondaryLongPressDown;
     }},
    {"onSecondaryLongPressCancel", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onSecondaryLongPressCancel; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onSecondaryLongPressCancel;
     }},
    {"onSecondaryLongPressStart", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onSecondaryLongPressStart; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onSecondaryLongPressStart;
     }},
    {"onSecondaryLongPressMoveUpdate", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onSecondaryLongPressMoveUpdate; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onSecondaryLongPressMoveUpdate;
     }},
    {"onSecondaryLongPressUp", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onSecondaryLongPressUp; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onSecondaryLongPressUp;
     }},
    {"onSecondaryLongPressEnd", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onSecondaryLongPressEnd; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onSecondaryLongPressEnd;
     }},
    {"onSecondaryLongPress", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onSecondaryLongPress; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onSecondaryLongPress;
     }},
    {"onTertiaryLongPressDown", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTertiaryLongPressDown; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTertiaryLongPressDown;
     }},
    {"onTertiaryLongPressCancel", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTertiaryLongPressCancel; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTertiaryLongPressCancel;
     }},
    {"onTertiaryLongPressStart", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTertiaryLongPressStart; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTertiaryLongPressStart;
     }},
    {"onTertiaryLongPressMoveUpdate", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTertiaryLongPressMoveUpdate; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTertiaryLongPressMoveUpdate;
     }},
    {"onTertiaryLongPressUp", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTertiaryLongPressUp; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTertiaryLongPressUp;
     }},
    {"onTertiaryLongPressEnd", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTertiaryLongPressEnd; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTertiaryLongPressEnd;
     }},
    {"onTertiaryLongPress", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onTertiaryLongPress; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onTertiaryLongPress;
     }},
    {"onVerticalDragDown", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onVerticalDragDown; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onVerticalDragDown;
     }},
    {"onVerticalDragStart", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onVerticalDragStart; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onVerticalDragStart;
     }},
    {"onVerticalDragUpdate", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onVerticalDragUpdate; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onVerticalDragUpdate;
     }},
    {"onVerticalDragEnd", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onVerticalDragEnd; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onVerticalDragEnd;
     }},
    {"onVerticalDragCancel", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onVerticalDragCancel; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onVerticalDragCancel;
     }},
    {"onHorizontalDragDown", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onHorizontalDragDown; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onHorizontalDragDown;
     }},
    {"onHorizontalDragStart", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onHorizontalDragStart; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onHorizontalDragStart;
     }},
    {"onHorizontalDragUpdate", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onHorizontalDragUpdate; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onHorizontalDragUpdate;
     }},
    {"onHorizontalDragEnd", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onHorizontalDragEnd; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onHorizontalDragEnd;
     }},
    {"onHorizontalDragCancel", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onHorizontalDragCancel; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onHorizontalDragCancel;
     }},
    {"onPanDown", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onPanDown; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onPanDown;
     }},
    {"onPanStart", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onPanStart; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onPanStart;
     }},
    {"onPanUpdate", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onPanUpdate; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onPanUpdate;
     }},
    {"onPanEnd", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onPanEnd; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onPanEnd;
     }},
    {"onPanCancel", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onPanCancel; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onPanCancel;
     }},
    {"onScaleStart", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onScaleStart; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onScaleStart;
     }},
    {"onScaleUpdate", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onScaleUpdate; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onScaleUpdate;
     }},
    {"onScaleEnd", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onScaleEnd; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onScaleEnd;
     }},
    {"onForcePressStart", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onForcePressStart; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onForcePressStart;
     }},
    {"onForcePressPeak", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onForcePressPeak; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onForcePressPeak;
     }},
    {"onForcePressUpdate", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onForcePressUpdate; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onForcePressUpdate;
     }},
    {"onForcePressEnd", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureDetectorItem&>(i).onForcePressEnd; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureDetectorItem&>(i).onForcePressEnd;
     }},
};
inline constexpr FieldDef kFieldsGestureListener[] = {
    {"behavior", FieldType::String,
     [](Item& i) -> void* { return &static_cast<GestureListenerItem&>(i).behavior; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureListenerItem&>(i).behavior;
     }},
    {"onPointerDown", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureListenerItem&>(i).onPointerDown; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureListenerItem&>(i).onPointerDown;
     }},
    {"onPointerMove", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureListenerItem&>(i).onPointerMove; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureListenerItem&>(i).onPointerMove;
     }},
    {"onPointerUp", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureListenerItem&>(i).onPointerUp; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureListenerItem&>(i).onPointerUp;
     }},
    {"onPointerCancel", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureListenerItem&>(i).onPointerCancel; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureListenerItem&>(i).onPointerCancel;
     }},
    {"onPointerHover", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureListenerItem&>(i).onPointerHover; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureListenerItem&>(i).onPointerHover;
     }},
    {"onPointerSignal", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureListenerItem&>(i).onPointerSignal; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureListenerItem&>(i).onPointerSignal;
     }},
    {"onPointerPanZoomStart", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureListenerItem&>(i).onPointerPanZoomStart; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureListenerItem&>(i).onPointerPanZoomStart;
     }},
    {"onPointerPanZoomUpdate", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureListenerItem&>(i).onPointerPanZoomUpdate; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureListenerItem&>(i).onPointerPanZoomUpdate;
     }},
    {"onPointerPanZoomEnd", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<GestureListenerItem&>(i).onPointerPanZoomEnd; },
     [](const Item& i) -> const void* {
         return &static_cast<const GestureListenerItem&>(i).onPointerPanZoomEnd;
     }},
};
inline constexpr FieldDef kFieldsMouseRegion[] = {
    {"cursor", FieldType::String,
     [](Item& i) -> void* { return &static_cast<MouseRegionItem&>(i).cursor; },
     [](const Item& i) -> const void* {
         return &static_cast<const MouseRegionItem&>(i).cursor;
     }},
    {"opaque", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<MouseRegionItem&>(i).opaque; },
     [](const Item& i) -> const void* {
         return &static_cast<const MouseRegionItem&>(i).opaque;
     }},
    {"onEnter", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<MouseRegionItem&>(i).onEnter; },
     [](const Item& i) -> const void* {
         return &static_cast<const MouseRegionItem&>(i).onEnter;
     }},
    {"onExit", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<MouseRegionItem&>(i).onExit; },
     [](const Item& i) -> const void* {
         return &static_cast<const MouseRegionItem&>(i).onExit;
     }},
    {"onHover", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<MouseRegionItem&>(i).onHover; },
     [](const Item& i) -> const void* {
         return &static_cast<const MouseRegionItem&>(i).onHover;
     }},
};
inline constexpr FieldDef kFieldsKV[] = {
    {"pairs", FieldType::Pairs,
     [](Item& i) -> void* { return &static_cast<KVItem&>(i).pairs; },
     [](const Item& i) -> const void* {
         return &static_cast<const KVItem&>(i).pairs;
     }},
    {"keyWidth", FieldType::Size,
     [](Item& i) -> void* { return &static_cast<KVItem&>(i).keyWidth; },
     [](const Item& i) -> const void* {
         return &static_cast<const KVItem&>(i).keyWidth;
     }},
    {"sep", FieldType::String,
     [](Item& i) -> void* { return &static_cast<KVItem&>(i).sep; },
     [](const Item& i) -> const void* {
         return &static_cast<const KVItem&>(i).sep;
     }},
};
inline constexpr FieldDef kFieldsTable[] = {
    {"header", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<TableItem&>(i).header; },
     [](const Item& i) -> const void* {
         return &static_cast<const TableItem&>(i).header;
     }},
    {"columns", FieldType::Columns,
     [](Item& i) -> void* { return &static_cast<TableItem&>(i).columns; },
     [](const Item& i) -> const void* {
         return &static_cast<const TableItem&>(i).columns;
     }},
    {"rows", FieldType::Rows,
     [](Item& i) -> void* { return &static_cast<TableItem&>(i).rows; },
     [](const Item& i) -> const void* {
         return &static_cast<const TableItem&>(i).rows;
     }},
};
inline constexpr FieldDef kFieldsTree[] = {
    {"connector", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<TreeItem&>(i).connector; },
     [](const Item& i) -> const void* {
         return &static_cast<const TreeItem&>(i).connector;
     }},
    {"nodes", FieldType::Nodes,
     [](Item& i) -> void* { return &static_cast<TreeItem&>(i).nodes; },
     [](const Item& i) -> const void* {
         return &static_cast<const TreeItem&>(i).nodes;
     }},
};
inline constexpr FieldDef kFieldsProgress[] = {
    {"value", FieldType::Float,
     [](Item& i) -> void* { return &static_cast<ProgressItem&>(i).value; },
     [](const Item& i) -> const void* {
         return &static_cast<const ProgressItem&>(i).value;
     }},
    {"total", FieldType::Float,
     [](Item& i) -> void* { return &static_cast<ProgressItem&>(i).total; },
     [](const Item& i) -> const void* {
         return &static_cast<const ProgressItem&>(i).total;
     }},
    {"label", FieldType::Text,
     [](Item& i) -> void* { return &static_cast<ProgressItem&>(i).label; },
     [](const Item& i) -> const void* {
         return &static_cast<const ProgressItem&>(i).label;
     }},
    {"unit", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ProgressItem&>(i).unit; },
     [](const Item& i) -> const void* {
         return &static_cast<const ProgressItem&>(i).unit;
     }},
    {"showValue", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<ProgressItem&>(i).showValue; },
     [](const Item& i) -> const void* {
         return &static_cast<const ProgressItem&>(i).showValue;
     }},
    {"color", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ProgressItem&>(i).color; },
     [](const Item& i) -> const void* {
         return &static_cast<const ProgressItem&>(i).color;
     }},
    {"thresholds", FieldType::Thresholds,
     [](Item& i) -> void* { return &static_cast<ProgressItem&>(i).thresholds; },
     [](const Item& i) -> const void* {
         return &static_cast<const ProgressItem&>(i).thresholds;
     }},
    {"width", FieldType::Size,
     [](Item& i) -> void* { return &static_cast<ProgressItem&>(i).width; },
     [](const Item& i) -> const void* {
         return &static_cast<const ProgressItem&>(i).width;
     }},
};
inline constexpr FieldDef kFieldsBadge[] = {
    {"text", FieldType::Text,
     [](Item& i) -> void* { return &static_cast<BadgeItem&>(i).text; },
     [](const Item& i) -> const void* {
         return &static_cast<const BadgeItem&>(i).text;
     }},
    {"color", FieldType::String,
     [](Item& i) -> void* { return &static_cast<BadgeItem&>(i).color; },
     [](const Item& i) -> const void* {
         return &static_cast<const BadgeItem&>(i).color;
     }},
};
inline constexpr FieldDef kFieldsControl[] = {
    {"control", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ControlItem&>(i).control; },
     [](const Item& i) -> const void* {
         return &static_cast<const ControlItem&>(i).control;
     }},
    {"label", FieldType::Text,
     [](Item& i) -> void* { return &static_cast<ControlItem&>(i).label; },
     [](const Item& i) -> const void* {
         return &static_cast<const ControlItem&>(i).label;
     }},
    {"help", FieldType::Text,
     [](Item& i) -> void* { return &static_cast<ControlItem&>(i).help; },
     [](const Item& i) -> const void* {
         return &static_cast<const ControlItem&>(i).help;
     }},
    {"options", FieldType::Options,
     [](Item& i) -> void* { return &static_cast<ControlItem&>(i).options; },
     [](const Item& i) -> const void* {
         return &static_cast<const ControlItem&>(i).options;
     }},
    {"value", FieldType::ValueJson,
     [](Item& i) -> void* { return &static_cast<ControlItem&>(i).value; },
     [](const Item& i) -> const void* {
         return &static_cast<const ControlItem&>(i).value;
     }},
    {"disabled", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<ControlItem&>(i).disabled; },
     [](const Item& i) -> const void* {
         return &static_cast<const ControlItem&>(i).disabled;
     }},
    {"integer", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<ControlItem&>(i).integer; },
     [](const Item& i) -> const void* {
         return &static_cast<const ControlItem&>(i).integer;
     }},
    {"min", FieldType::Float,
     [](Item& i) -> void* { return &static_cast<ControlItem&>(i).min; },
     [](const Item& i) -> const void* {
         return &static_cast<const ControlItem&>(i).min;
     }},
    {"max", FieldType::Float,
     [](Item& i) -> void* { return &static_cast<ControlItem&>(i).max; },
     [](const Item& i) -> const void* {
         return &static_cast<const ControlItem&>(i).max;
     }},
    {"step", FieldType::Float,
     [](Item& i) -> void* { return &static_cast<ControlItem&>(i).step; },
     [](const Item& i) -> const void* {
         return &static_cast<const ControlItem&>(i).step;
     }},
    {"multiline", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<ControlItem&>(i).multiline; },
     [](const Item& i) -> const void* {
         return &static_cast<const ControlItem&>(i).multiline;
     }},
};
inline constexpr FieldDef kFieldsMarkdown[] = {
    {"text", FieldType::String,
     [](Item& i) -> void* { return &static_cast<MarkdownItem&>(i).text; },
     [](const Item& i) -> const void* {
         return &static_cast<const MarkdownItem&>(i).text;
     }},
};
inline constexpr FieldDef kFieldsIcon[] = {
    {"name", FieldType::String,
     [](Item& i) -> void* { return &static_cast<IconItem&>(i).name; },
     [](const Item& i) -> const void* {
         return &static_cast<const IconItem&>(i).name;
     }},
    {"glyph", FieldType::String,
     [](Item& i) -> void* { return &static_cast<IconItem&>(i).glyph; },
     [](const Item& i) -> const void* {
         return &static_cast<const IconItem&>(i).glyph;
     }},
    {"size", FieldType::Size,
     [](Item& i) -> void* { return &static_cast<IconItem&>(i).size; },
     [](const Item& i) -> const void* {
         return &static_cast<const IconItem&>(i).size;
     }},
    {"color", FieldType::String,
     [](Item& i) -> void* { return &static_cast<IconItem&>(i).color; },
     [](const Item& i) -> const void* {
         return &static_cast<const IconItem&>(i).color;
     }},
    {"alt", FieldType::Text,
     [](Item& i) -> void* { return &static_cast<IconItem&>(i).alt; },
     [](const Item& i) -> const void* {
         return &static_cast<const IconItem&>(i).alt;
     }},
};
inline constexpr FieldDef kFieldsStack[] = {
    {"align", FieldType::String,
     [](Item& i) -> void* { return &static_cast<StackItem&>(i).align; },
     [](const Item& i) -> const void* {
         return &static_cast<const StackItem&>(i).align;
     }},
    {"vertical", FieldType::String,
     [](Item& i) -> void* { return &static_cast<StackItem&>(i).vertical; },
     [](const Item& i) -> const void* {
         return &static_cast<const StackItem&>(i).vertical;
     }},
};
inline constexpr FieldDef kFieldsImage[] = {
    {"source", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ImageItem&>(i).source; },
     [](const Item& i) -> const void* {
         return &static_cast<const ImageItem&>(i).source;
     }},
    {"src", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ImageItem&>(i).src; },
     [](const Item& i) -> const void* {
         return &static_cast<const ImageItem&>(i).src;
     }},
    {"width", FieldType::Size,
     [](Item& i) -> void* { return &static_cast<ImageItem&>(i).width; },
     [](const Item& i) -> const void* {
         return &static_cast<const ImageItem&>(i).width;
     }},
    {"height", FieldType::Size,
     [](Item& i) -> void* { return &static_cast<ImageItem&>(i).height; },
     [](const Item& i) -> const void* {
         return &static_cast<const ImageItem&>(i).height;
     }},
    {"aspect", FieldType::Float,
     [](Item& i) -> void* { return &static_cast<ImageItem&>(i).aspect; },
     [](const Item& i) -> const void* {
         return &static_cast<const ImageItem&>(i).aspect;
     }},
    {"radius", FieldType::Float,
     [](Item& i) -> void* { return &static_cast<ImageItem&>(i).radius; },
     [](const Item& i) -> const void* {
         return &static_cast<const ImageItem&>(i).radius;
     }},
    {"blur", FieldType::Float,
     [](Item& i) -> void* { return &static_cast<ImageItem&>(i).blur; },
     [](const Item& i) -> const void* {
         return &static_cast<const ImageItem&>(i).blur;
     }},
    {"opacity", FieldType::Float,
     [](Item& i) -> void* { return &static_cast<ImageItem&>(i).opacity; },
     [](const Item& i) -> const void* {
         return &static_cast<const ImageItem&>(i).opacity;
     }},
    {"fit", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ImageItem&>(i).fit; },
     [](const Item& i) -> const void* {
         return &static_cast<const ImageItem&>(i).fit;
     }},
    {"alt", FieldType::Text,
     [](Item& i) -> void* { return &static_cast<ImageItem&>(i).alt; },
     [](const Item& i) -> const void* {
         return &static_cast<const ImageItem&>(i).alt;
     }},
};
inline constexpr FieldDef kFieldsSparkline[] = {
    {"data", FieldType::Numbers,
     [](Item& i) -> void* { return &static_cast<SparklineItem&>(i).data; },
     [](const Item& i) -> const void* {
         return &static_cast<const SparklineItem&>(i).data;
     }},
    {"height", FieldType::Int,
     [](Item& i) -> void* { return &static_cast<SparklineItem&>(i).height; },
     [](const Item& i) -> const void* {
         return &static_cast<const SparklineItem&>(i).height;
     }},
    {"glyphStyle", FieldType::String,
     [](Item& i) -> void* { return &static_cast<SparklineItem&>(i).glyphStyle; },
     [](const Item& i) -> const void* {
         return &static_cast<const SparklineItem&>(i).glyphStyle;
     }},
    {"min", FieldType::Float,
     [](Item& i) -> void* { return &static_cast<SparklineItem&>(i).min; },
     [](const Item& i) -> const void* {
         return &static_cast<const SparklineItem&>(i).min;
     }},
    {"max", FieldType::Float,
     [](Item& i) -> void* { return &static_cast<SparklineItem&>(i).max; },
     [](const Item& i) -> const void* {
         return &static_cast<const SparklineItem&>(i).max;
     }},
    {"color", FieldType::String,
     [](Item& i) -> void* { return &static_cast<SparklineItem&>(i).color; },
     [](const Item& i) -> const void* {
         return &static_cast<const SparklineItem&>(i).color;
     }},
    {"colors", FieldType::Colors,
     [](Item& i) -> void* { return &static_cast<SparklineItem&>(i).colors; },
     [](const Item& i) -> const void* {
         return &static_cast<const SparklineItem&>(i).colors;
     }},
    {"showLast", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<SparklineItem&>(i).showLast; },
     [](const Item& i) -> const void* {
         return &static_cast<const SparklineItem&>(i).showLast;
     }},
};
inline constexpr FieldDef kFieldsListViewBase[] = {
    {"items", FieldType::ListItems,
     [](Item& i) -> void* { return &static_cast<ListViewBaseItem&>(i).items; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewBaseItem&>(i).items;
     }},
    {"layout", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ListViewBaseItem&>(i).layout; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewBaseItem&>(i).layout;
     }},
    {"variant", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ListViewBaseItem&>(i).variant; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewBaseItem&>(i).variant;
     }},
    {"height", FieldType::Size,
     [](Item& i) -> void* { return &static_cast<ListViewBaseItem&>(i).height; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewBaseItem&>(i).height;
     }},
    {"padding", FieldType::Edges,
     [](Item& i) -> void* { return &static_cast<ListViewBaseItem&>(i).padding; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewBaseItem&>(i).padding;
     }},
    {"header", FieldType::Blocks,
     [](Item& i) -> void* { return &static_cast<ListViewBaseItem&>(i).header; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewBaseItem&>(i).header;
     }},
    {"footer", FieldType::Blocks,
     [](Item& i) -> void* { return &static_cast<ListViewBaseItem&>(i).footer; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewBaseItem&>(i).footer;
     }},
    {"emptyText", FieldType::Text,
     [](Item& i) -> void* { return &static_cast<ListViewBaseItem&>(i).emptyText; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewBaseItem&>(i).emptyText;
     }},
    {"itemAction", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<ListViewBaseItem&>(i).itemAction; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewBaseItem&>(i).itemAction;
     }},
};
inline constexpr FieldDef kFieldsListView[] = {
    {"items", FieldType::ListItems,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).items; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).items;
     }},
    {"layout", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).layout; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).layout;
     }},
    {"variant", FieldType::String,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).variant; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).variant;
     }},
    {"height", FieldType::Size,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).height; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).height;
     }},
    {"padding", FieldType::Edges,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).padding; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).padding;
     }},
    {"header", FieldType::Blocks,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).header; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).header;
     }},
    {"footer", FieldType::Blocks,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).footer; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).footer;
     }},
    {"emptyText", FieldType::Text,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).emptyText; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).emptyText;
     }},
    {"itemAction", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).itemAction; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).itemAction;
     }},
    {"toolbar", FieldType::Blocks,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).toolbar; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).toolbar;
     }},
    {"menu", FieldType::MenuItems,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).menu; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).menu;
     }},
    {"itemMenu", FieldType::MenuItems,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).itemMenu; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).itemMenu;
     }},
    {"editAction", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).editAction; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).editAction;
     }},
    {"saveAction", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).saveAction; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).saveAction;
     }},
    {"addAction", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).addAction; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).addAction;
     }},
    {"removeAction", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).removeAction; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).removeAction;
     }},
    {"removeCheckedAction", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).removeCheckedAction; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).removeCheckedAction;
     }},
    {"removeTipTitle", FieldType::Text,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).removeTipTitle; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).removeTipTitle;
     }},
    {"positionAction", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).positionAction; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).positionAction;
     }},
    {"refreshAction", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).refreshAction; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).refreshAction;
     }},
    {"loadMoreAction", FieldType::Action,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).loadMoreAction; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).loadMoreAction;
     }},
    {"enableCheck", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).enableCheck; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).enableCheck;
     }},
    {"enableDrop", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).enableDrop; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).enableDrop;
     }},
    {"showCount", FieldType::Bool,
     [](Item& i) -> void* { return &static_cast<ListViewItem&>(i).showCount; },
     [](const Item& i) -> const void* {
         return &static_cast<const ListViewItem&>(i).showCount;
     }},
};
inline constexpr FieldDef kFieldsUISlot[] = {
    {"slot", FieldType::String,
     [](Item& i) -> void* { return &static_cast<UISlotItem&>(i).slot; },
     [](const Item& i) -> const void* {
         return &static_cast<const UISlotItem&>(i).slot;
     }},
    {"args", FieldType::ValueJson,
     [](Item& i) -> void* { return &static_cast<UISlotItem&>(i).args; },
     [](const Item& i) -> const void* {
         return &static_cast<const UISlotItem&>(i).args;
     }},
    {"fallback", FieldType::Blocks,
     [](Item& i) -> void* { return &static_cast<UISlotItem&>(i).slotFallback; },
     [](const Item& i) -> const void* {
         return &static_cast<const UISlotItem&>(i).slotFallback;
     }},
};

} // namespace detail

/// 一个按名字查到的字段
struct FieldRef {
    detail::FieldType type = detail::FieldType::Text;
    void*             ptr  = nullptr; ///< 非 const 访问（const 查询时为空）
    const void*       cptr = nullptr; ///< const 访问
    bool found() const { return cptr != nullptr; }
};

namespace detail {

/// 内置块的字段表（下标 = BlockKind 数值；Client / Unknown 没有表）
inline constexpr KindFields kKindFields[kBuiltinBlockKindCount] = {
    {kFieldsText, 9}, // Text
    {kFieldsDivider, 0}, // Divider
    {kFieldsGap, 1}, // Gap
    {kFieldsButton, 8}, // Button
    {kFieldsBlock, 4}, // Block
    {kFieldsRow, 3}, // Row
    {kFieldsColumn, 3}, // Column
    {kFieldsExpanded, 1}, // Expanded
    {kFieldsSpacer, 1}, // Spacer
    {kFieldsSizedBox, 3}, // SizedBox
    {kFieldsPadding, 1}, // Padding
    {kFieldsAlign, 2}, // Align
    {kFieldsCollapse, 3}, // Collapse
    {kFieldsSpinner, 3}, // Spinner
    {kFieldsThemeScope, 1}, // ThemeScope
    {kFieldsValueScope, 1}, // ValueScope
    {kFieldsGestureDetector, 59}, // GestureDetector
    {kFieldsGestureListener, 10}, // GestureListener
    {kFieldsMouseRegion, 5}, // MouseRegion
    {kFieldsKV, 3}, // KV
    {kFieldsTable, 3}, // Table
    {kFieldsTree, 2}, // Tree
    {kFieldsProgress, 8}, // Progress
    {kFieldsBadge, 2}, // Badge
    {kFieldsControl, 11}, // Control
    {kFieldsMarkdown, 1}, // Markdown
    {kFieldsIcon, 5}, // Icon
    {kFieldsStack, 2}, // Stack
    {kFieldsImage, 10}, // Image
    {kFieldsSparkline, 8}, // Sparkline
    {kFieldsListViewBase, 9}, // ListViewBase
    {kFieldsListView, 24}, // ListView
    {kFieldsUISlot, 3}, // UISlot
};

} // namespace detail

/// 按名字找字段（这个 kind 没有这个字段时 `found()` 为假）
inline FieldRef fieldOf(Item& item, const std::string_view name) {
    const std::size_t kindIndex = static_cast<std::size_t>(item.kind);
    if (kindIndex >= kBuiltinBlockKindCount) {
        return {};
    }
    const detail::KindFields& table = detail::kKindFields[kindIndex];
    for (std::size_t i = 0; i < table.count; ++i) {
        const detail::FieldDef& def = table.fields[i];
        if (def.name == name) {
            return FieldRef{def.type, def.ptr(item), def.cptr(item)};
        }
    }
    return {};
}

/// 同上（只读）
inline FieldRef fieldOf(const Item& item, const std::string_view name) {
    const std::size_t kindIndex = static_cast<std::size_t>(item.kind);
    if (kindIndex >= kBuiltinBlockKindCount) {
        return {};
    }
    const detail::KindFields& table = detail::kKindFields[kindIndex];
    for (std::size_t i = 0; i < table.count; ++i) {
        if (table.fields[i].name == name) {
            return FieldRef{table.fields[i].type, nullptr, table.fields[i].cptr(item)};
        }
    }
    return {};
}

/// 按名字取文本字段（类型不符或这个 kind 没有该字段 → nullptr）
inline TextValue* fieldText(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Text && ref.ptr != nullptr
               ? static_cast<TextValue*>(ref.ptr)
               : nullptr;
}
inline const TextValue* fieldText(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Text && ref.cptr != nullptr
               ? static_cast<const TextValue*>(ref.cptr)
               : nullptr;
}
/// 按名字取字符串字段（类型不符或这个 kind 没有该字段 → nullptr）
inline std::string* fieldString(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::String && ref.ptr != nullptr
               ? static_cast<std::string*>(ref.ptr)
               : nullptr;
}
inline const std::string* fieldString(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::String && ref.cptr != nullptr
               ? static_cast<const std::string*>(ref.cptr)
               : nullptr;
}
/// 按名字取布尔字段（类型不符或这个 kind 没有该字段 → nullptr）
inline bool* fieldBool(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Bool && ref.ptr != nullptr
               ? static_cast<bool*>(ref.ptr)
               : nullptr;
}
inline const bool* fieldBool(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Bool && ref.cptr != nullptr
               ? static_cast<const bool*>(ref.cptr)
               : nullptr;
}
/// 按名字取整数字段（类型不符或这个 kind 没有该字段 → nullptr）
inline int* fieldInt(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Int && ref.ptr != nullptr
               ? static_cast<int*>(ref.ptr)
               : nullptr;
}
inline const int* fieldInt(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Int && ref.cptr != nullptr
               ? static_cast<const int*>(ref.cptr)
               : nullptr;
}
/// 按名字取数值字段（类型不符或这个 kind 没有该字段 → nullptr）
inline double* fieldFloat(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Float && ref.ptr != nullptr
               ? static_cast<double*>(ref.ptr)
               : nullptr;
}
inline const double* fieldFloat(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Float && ref.cptr != nullptr
               ? static_cast<const double*>(ref.cptr)
               : nullptr;
}
/// 按名字取尺寸字段（类型不符或这个 kind 没有该字段 → nullptr）
inline SizeValue* fieldSize(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Size && ref.ptr != nullptr
               ? static_cast<SizeValue*>(ref.ptr)
               : nullptr;
}
inline const SizeValue* fieldSize(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Size && ref.cptr != nullptr
               ? static_cast<const SizeValue*>(ref.cptr)
               : nullptr;
}
/// 按名字取四边数值字段（类型不符或这个 kind 没有该字段 → nullptr）
inline Edges* fieldEdges(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Edges && ref.ptr != nullptr
               ? static_cast<Edges*>(ref.ptr)
               : nullptr;
}
inline const Edges* fieldEdges(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Edges && ref.cptr != nullptr
               ? static_cast<const Edges*>(ref.cptr)
               : nullptr;
}
/// 按名字取动作字段（类型不符或这个 kind 没有该字段 → nullptr）
inline Action* fieldAction(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Action && ref.ptr != nullptr
               ? static_cast<Action*>(ref.ptr)
               : nullptr;
}
inline const Action* fieldAction(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Action && ref.cptr != nullptr
               ? static_cast<const Action*>(ref.cptr)
               : nullptr;
}
/// 按名字取子块字段（类型不符或这个 kind 没有该字段 → nullptr）
inline std::vector<ItemPtr>* fieldBlocks(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Blocks && ref.ptr != nullptr
               ? static_cast<std::vector<ItemPtr>*>(ref.ptr)
               : nullptr;
}
inline const std::vector<ItemPtr>* fieldBlocks(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Blocks && ref.cptr != nullptr
               ? static_cast<const std::vector<ItemPtr>*>(ref.cptr)
               : nullptr;
}
/// 按名字取列表项字段（类型不符或这个 kind 没有该字段 → nullptr）
inline std::vector<ListItem>* fieldListItems(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::ListItems && ref.ptr != nullptr
               ? static_cast<std::vector<ListItem>*>(ref.ptr)
               : nullptr;
}
inline const std::vector<ListItem>* fieldListItems(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::ListItems && ref.cptr != nullptr
               ? static_cast<const std::vector<ListItem>*>(ref.cptr)
               : nullptr;
}
/// 按名字取菜单项字段（类型不符或这个 kind 没有该字段 → nullptr）
inline std::vector<MenuItem>* fieldMenuItems(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::MenuItems && ref.ptr != nullptr
               ? static_cast<std::vector<MenuItem>*>(ref.ptr)
               : nullptr;
}
inline const std::vector<MenuItem>* fieldMenuItems(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::MenuItems && ref.cptr != nullptr
               ? static_cast<const std::vector<MenuItem>*>(ref.cptr)
               : nullptr;
}
/// 按名字取键值对字段（类型不符或这个 kind 没有该字段 → nullptr）
inline std::vector<KeyValuePair>* fieldPairs(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Pairs && ref.ptr != nullptr
               ? static_cast<std::vector<KeyValuePair>*>(ref.ptr)
               : nullptr;
}
inline const std::vector<KeyValuePair>* fieldPairs(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Pairs && ref.cptr != nullptr
               ? static_cast<const std::vector<KeyValuePair>*>(ref.cptr)
               : nullptr;
}
/// 按名字取表格列字段（类型不符或这个 kind 没有该字段 → nullptr）
inline std::vector<TableColumn>* fieldColumns(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Columns && ref.ptr != nullptr
               ? static_cast<std::vector<TableColumn>*>(ref.ptr)
               : nullptr;
}
inline const std::vector<TableColumn>* fieldColumns(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Columns && ref.cptr != nullptr
               ? static_cast<const std::vector<TableColumn>*>(ref.cptr)
               : nullptr;
}
/// 按名字取表格行字段（类型不符或这个 kind 没有该字段 → nullptr）
inline std::vector<std::vector<TableCell>>* fieldRows(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Rows && ref.ptr != nullptr
               ? static_cast<std::vector<std::vector<TableCell>>*>(ref.ptr)
               : nullptr;
}
inline const std::vector<std::vector<TableCell>>* fieldRows(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Rows && ref.cptr != nullptr
               ? static_cast<const std::vector<std::vector<TableCell>>*>(ref.cptr)
               : nullptr;
}
/// 按名字取树节点字段（类型不符或这个 kind 没有该字段 → nullptr）
inline std::vector<TreeNode>* fieldNodes(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Nodes && ref.ptr != nullptr
               ? static_cast<std::vector<TreeNode>*>(ref.ptr)
               : nullptr;
}
inline const std::vector<TreeNode>* fieldNodes(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Nodes && ref.cptr != nullptr
               ? static_cast<const std::vector<TreeNode>*>(ref.cptr)
               : nullptr;
}
/// 按名字取阈值字段（类型不符或这个 kind 没有该字段 → nullptr）
inline std::vector<Threshold>* fieldThresholds(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Thresholds && ref.ptr != nullptr
               ? static_cast<std::vector<Threshold>*>(ref.ptr)
               : nullptr;
}
inline const std::vector<Threshold>* fieldThresholds(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Thresholds && ref.cptr != nullptr
               ? static_cast<const std::vector<Threshold>*>(ref.cptr)
               : nullptr;
}
/// 按名字取候选项字段（类型不符或这个 kind 没有该字段 → nullptr）
inline std::vector<ControlOption>* fieldOptions(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Options && ref.ptr != nullptr
               ? static_cast<std::vector<ControlOption>*>(ref.ptr)
               : nullptr;
}
inline const std::vector<ControlOption>* fieldOptions(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Options && ref.cptr != nullptr
               ? static_cast<const std::vector<ControlOption>*>(ref.cptr)
               : nullptr;
}
/// 按名字取数值数组字段（类型不符或这个 kind 没有该字段 → nullptr）
inline std::vector<double>* fieldNumbers(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Numbers && ref.ptr != nullptr
               ? static_cast<std::vector<double>*>(ref.ptr)
               : nullptr;
}
inline const std::vector<double>* fieldNumbers(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Numbers && ref.cptr != nullptr
               ? static_cast<const std::vector<double>*>(ref.cptr)
               : nullptr;
}
/// 按名字取颜色数组字段（类型不符或这个 kind 没有该字段 → nullptr）
inline std::vector<std::string>* fieldColors(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Colors && ref.ptr != nullptr
               ? static_cast<std::vector<std::string>*>(ref.ptr)
               : nullptr;
}
inline const std::vector<std::string>* fieldColors(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::Colors && ref.cptr != nullptr
               ? static_cast<const std::vector<std::string>*>(ref.cptr)
               : nullptr;
}
/// 按名字取原始 JSON 文本字段（类型不符或这个 kind 没有该字段 → nullptr）
inline std::string* fieldValueJson(Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::ValueJson && ref.ptr != nullptr
               ? static_cast<std::string*>(ref.ptr)
               : nullptr;
}
inline const std::string* fieldValueJson(const Item& item, const std::string_view name) {
    const FieldRef ref = fieldOf(item, name);
    return ref.type == detail::FieldType::ValueJson && ref.cptr != nullptr
               ? static_cast<const std::string*>(ref.cptr)
               : nullptr;
}
/// header 字段（没有该字段的 kind 返回 nullptr）
inline std::vector<ItemPtr>* itemHeader(Item& item) {
    switch (item.kind) {
        case BlockKind::ListViewBase:
            return &static_cast<ListViewBaseItem&>(item).header;
        case BlockKind::ListView:
            return &static_cast<ListViewItem&>(item).header;
        default:
            return nullptr;
    }
}
inline const std::vector<ItemPtr>* itemHeader(const Item& item) {
    switch (item.kind) {
        case BlockKind::ListViewBase:
            return &static_cast<const ListViewBaseItem&>(item).header;
        case BlockKind::ListView:
            return &static_cast<const ListViewItem&>(item).header;
        default:
            return nullptr;
    }
}
/// footer 字段（没有该字段的 kind 返回 nullptr）
inline std::vector<ItemPtr>* itemFooter(Item& item) {
    switch (item.kind) {
        case BlockKind::ListViewBase:
            return &static_cast<ListViewBaseItem&>(item).footer;
        case BlockKind::ListView:
            return &static_cast<ListViewItem&>(item).footer;
        default:
            return nullptr;
    }
}
inline const std::vector<ItemPtr>* itemFooter(const Item& item) {
    switch (item.kind) {
        case BlockKind::ListViewBase:
            return &static_cast<const ListViewBaseItem&>(item).footer;
        case BlockKind::ListView:
            return &static_cast<const ListViewItem&>(item).footer;
        default:
            return nullptr;
    }
}
/// toolbar 字段（没有该字段的 kind 返回 nullptr）
inline std::vector<ItemPtr>* itemToolbar(Item& item) {
    switch (item.kind) {
        case BlockKind::ListView:
            return &static_cast<ListViewItem&>(item).toolbar;
        default:
            return nullptr;
    }
}
inline const std::vector<ItemPtr>* itemToolbar(const Item& item) {
    switch (item.kind) {
        case BlockKind::ListView:
            return &static_cast<const ListViewItem&>(item).toolbar;
        default:
            return nullptr;
    }
}
/// slotFallback 字段（没有该字段的 kind 返回 nullptr）
inline std::vector<ItemPtr>* itemSlotFallback(Item& item) {
    switch (item.kind) {
        case BlockKind::UISlot:
            return &static_cast<UISlotItem&>(item).slotFallback;
        default:
            return nullptr;
    }
}
inline const std::vector<ItemPtr>* itemSlotFallback(const Item& item) {
    switch (item.kind) {
        case BlockKind::UISlot:
            return &static_cast<const UISlotItem&>(item).slotFallback;
        default:
            return nullptr;
    }
}
/// items 字段（没有该字段的 kind 返回 nullptr）
inline std::vector<ListItem>* itemListItems(Item& item) {
    switch (item.kind) {
        case BlockKind::ListViewBase:
            return &static_cast<ListViewBaseItem&>(item).items;
        case BlockKind::ListView:
            return &static_cast<ListViewItem&>(item).items;
        default:
            return nullptr;
    }
}
inline const std::vector<ListItem>* itemListItems(const Item& item) {
    switch (item.kind) {
        case BlockKind::ListViewBase:
            return &static_cast<const ListViewBaseItem&>(item).items;
        case BlockKind::ListView:
            return &static_cast<const ListViewItem&>(item).items;
        default:
            return nullptr;
    }
}
/// menu 字段（没有该字段的 kind 返回 nullptr）
inline std::vector<MenuItem>* itemMenu(Item& item) {
    switch (item.kind) {
        case BlockKind::ListView:
            return &static_cast<ListViewItem&>(item).menu;
        default:
            return nullptr;
    }
}
inline const std::vector<MenuItem>* itemMenu(const Item& item) {
    switch (item.kind) {
        case BlockKind::ListView:
            return &static_cast<const ListViewItem&>(item).menu;
        default:
            return nullptr;
    }
}
/// itemMenu 字段（没有该字段的 kind 返回 nullptr）
inline std::vector<MenuItem>* itemItemMenu(Item& item) {
    switch (item.kind) {
        case BlockKind::ListView:
            return &static_cast<ListViewItem&>(item).itemMenu;
        default:
            return nullptr;
    }
}
inline const std::vector<MenuItem>* itemItemMenu(const Item& item) {
    switch (item.kind) {
        case BlockKind::ListView:
            return &static_cast<const ListViewItem&>(item).itemMenu;
        default:
            return nullptr;
    }
}
/// pairs 字段（没有该字段的 kind 返回 nullptr）
inline std::vector<KeyValuePair>* itemPairs(Item& item) {
    switch (item.kind) {
        case BlockKind::KV:
            return &static_cast<KVItem&>(item).pairs;
        default:
            return nullptr;
    }
}
inline const std::vector<KeyValuePair>* itemPairs(const Item& item) {
    switch (item.kind) {
        case BlockKind::KV:
            return &static_cast<const KVItem&>(item).pairs;
        default:
            return nullptr;
    }
}
/// columns 字段（没有该字段的 kind 返回 nullptr）
inline std::vector<TableColumn>* itemColumns(Item& item) {
    switch (item.kind) {
        case BlockKind::Table:
            return &static_cast<TableItem&>(item).columns;
        default:
            return nullptr;
    }
}
inline const std::vector<TableColumn>* itemColumns(const Item& item) {
    switch (item.kind) {
        case BlockKind::Table:
            return &static_cast<const TableItem&>(item).columns;
        default:
            return nullptr;
    }
}
/// rows 字段（没有该字段的 kind 返回 nullptr）
inline std::vector<std::vector<TableCell>>* itemRows(Item& item) {
    switch (item.kind) {
        case BlockKind::Table:
            return &static_cast<TableItem&>(item).rows;
        default:
            return nullptr;
    }
}
inline const std::vector<std::vector<TableCell>>* itemRows(const Item& item) {
    switch (item.kind) {
        case BlockKind::Table:
            return &static_cast<const TableItem&>(item).rows;
        default:
            return nullptr;
    }
}
/// nodes 字段（没有该字段的 kind 返回 nullptr）
inline std::vector<TreeNode>* itemNodes(Item& item) {
    switch (item.kind) {
        case BlockKind::Tree:
            return &static_cast<TreeItem&>(item).nodes;
        default:
            return nullptr;
    }
}
inline const std::vector<TreeNode>* itemNodes(const Item& item) {
    switch (item.kind) {
        case BlockKind::Tree:
            return &static_cast<const TreeItem&>(item).nodes;
        default:
            return nullptr;
    }
}
/// 客户端块的字段容器（不是客户端块返回 nullptr）
inline std::map<std::string, ClientField, std::less<>>* itemClientFields(Item& item) {
    return item.kind == BlockKind::Client
               ? &static_cast<ClientItem&>(item).fields
               : nullptr;
}
inline const std::map<std::string, ClientField, std::less<>>* itemClientFields(
    const Item& item) {
    return item.kind == BlockKind::Client
               ? &static_cast<const ClientItem&>(item).fields
               : nullptr;
}

/// 遍历一个块直接持有的全部子块数组（children / 列表头尾 / 工具条 / 插槽回退块 /
/// 客户端块的块字段与列表项），回调签名 fn(std::vector<ItemPtr>&)
template <typename Fn>
void forEachChildBlocks(Item& item, Fn&& fn) {
    fn(item.children);
    if (auto* v = itemHeader(item)) {
        fn(*v);
    }
    if (auto* v = itemFooter(item)) {
        fn(*v);
    }
    if (auto* v = itemToolbar(item)) {
        fn(*v);
    }
    if (auto* v = itemSlotFallback(item)) {
        fn(*v);
    }
    if (auto* listItems = itemListItems(item)) {
        for (ListItem& listItem : *listItems) {
            fn(listItem.custom);
        }
    }
    if (auto* fields = itemClientFields(item)) {
        for (auto& entry : *fields) {
            if (entry.second.type == ClientFieldType::Blocks) {
                fn(entry.second.blocks);
            } else if (entry.second.type == ClientFieldType::ListItems) {
                for (ListItem& listItem : entry.second.listItems) {
                    fn(listItem.custom);
                }
            }
        }
    }
}

/// 同上（只读）
template <typename Fn>
void forEachChildBlocks(const Item& item, Fn&& fn) {
    fn(item.children);
    if (const auto* v = itemHeader(item)) {
        fn(*v);
    }
    if (const auto* v = itemFooter(item)) {
        fn(*v);
    }
    if (const auto* v = itemToolbar(item)) {
        fn(*v);
    }
    if (const auto* v = itemSlotFallback(item)) {
        fn(*v);
    }
    if (const auto* listItems = itemListItems(item)) {
        for (const ListItem& listItem : *listItems) {
            fn(listItem.custom);
        }
    }
    if (const auto* fields = itemClientFields(item)) {
        for (const auto& entry : *fields) {
            if (entry.second.type == ClientFieldType::Blocks) {
                fn(entry.second.blocks);
            } else if (entry.second.type == ClientFieldType::ListItems) {
                for (const ListItem& listItem : entry.second.listItems) {
                    fn(listItem.custom);
                }
            }
        }
    }
}

} // namespace ui
} // namespace pluginxx
