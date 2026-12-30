// 解析 / 往返 / 上限
#include "pluginxx/ui/parse.h"
#include "pluginxx/ui/value.h"

#include "pluginxx/ui/gen/model.g.h"
#include "test_framework.h"

#include <utilxx_base/json.h>

#include <cstddef>
#include <string>

using pluginxx::ui::Action;
using pluginxx::ui::Document;
using pluginxx::ui::Item;
using pluginxx::ui::ItemPtr;
using pluginxx::ui::Limits;
using pluginxx::ui::ParseReport;
using pluginxx::ui::SizeValue;
using utilxx_base::Json;

namespace {

/// 块的 `text` 文本（没有这个字段返回空）
const pluginxx::ui::TextValue* textOf(const Item& item, const char* name = "text") {
    return pluginxx::ui::fieldText(item, name);
}

} // namespace

PLUGINXX_UI_TEST(样例夹具里的组件全部被识别) {
    const std::string text = pluginxx_ui_test::readFixture("schema_samples.json");
    PLUGINXX_UI_CHECK(!text.empty(), "schema_samples.json 存在");
    ParseReport report;
    const Document doc = pluginxx::ui::parseDocument(Json::parse(text), {}, &report);
    PLUGINXX_UI_CHECK_EQ(doc.blocks.size(), pluginxx::ui::gen::kBlockCount, "样例块数 = 组件数");
    for (const ItemPtr& item : doc.blocks) {
        PLUGINXX_UI_CHECK(item->isKnown(), "样例组件被识别：" + std::string(item->kindName()));
    }
}

PLUGINXX_UI_TEST(组件名忽略大小写) {
    const ItemPtr item = pluginxx::ui::parseBlock(Json::parse(R"({"kind":"TEXT","text":"大小写"})"));
    PLUGINXX_UI_CHECK_EQ(std::string(item->kindName()), std::string("Text"), "规范名");
    PLUGINXX_UI_CHECK_EQ(textOf(*item)->fallback, std::string("大小写"), "文本");
}

PLUGINXX_UI_TEST(未知组件保留兜底文本) {
    const ItemPtr item =
        pluginxx::ui::parseBlock(Json::parse(R"({"kind":"Whatever","fallback":"兜底"})"));
    PLUGINXX_UI_CHECK(!item->isKnown(), "未知组件标记为未识别");
    PLUGINXX_UI_CHECK_EQ(item->fallback, std::string("兜底"), "保留 fallback");
}

PLUGINXX_UI_TEST(负尺寸按0处理并记提示) {
    ParseReport report;
    const ItemPtr  item =
        pluginxx::ui::parseBlock(Json::parse(R"({"kind":"SizedBox","width":-10})"), {}, &report);
    const SizeValue* width = pluginxx::ui::fieldSize(*item, "width");
    PLUGINXX_UI_CHECK(width != nullptr && width->isValue(), "仍是数值尺寸");
    PLUGINXX_UI_CHECK_EQ(width->value, 0.0, "负值按 0");
    PLUGINXX_UI_CHECK(!report.warnings.empty(), "记了一条提示");
}

PLUGINXX_UI_TEST(尺寸的三种形态) {
    const ItemPtr a = pluginxx::ui::parseBlock(Json::parse(R"({"kind":"Gap","size":12})"));
    const SizeValue* aSize = pluginxx::ui::fieldSize(*a, "size");
    PLUGINXX_UI_CHECK(aSize->isValue(), "数值");
    PLUGINXX_UI_CHECK_EQ(aSize->value, 12.0, "数值大小");

    const ItemPtr b = pluginxx::ui::parseBlock(Json::parse(R"({"kind":"Gap","size":"auto"})"));
    PLUGINXX_UI_CHECK(pluginxx::ui::fieldSize(*b, "size")->isAuto(), "auto");

    const ItemPtr c = pluginxx::ui::parseBlock(
        Json::parse(R"({"kind":"Gap","size":{"percent":40}})")
    );
    const SizeValue* cSize = pluginxx::ui::fieldSize(*c, "size");
    PLUGINXX_UI_CHECK(cSize->isPercent(), "percent");
    PLUGINXX_UI_CHECK_EQ(cSize->value, 40.0, "percent 大小");

    // 缺省 = auto（客户端用 caps.gap 回退）
    const ItemPtr d = pluginxx::ui::parseBlock(Json::parse(R"({"kind":"Gap"})"));
    PLUGINXX_UI_CHECK(pluginxx::ui::fieldSize(*d, "size")->isAuto(), "缺省 auto");
}

PLUGINXX_UI_TEST(文本取值支持键与命名占位) {
    const ItemPtr item = pluginxx::ui::parseBlock(Json::parse(
        R"({"kind":"Text","text":{"key":"demo.total","fallback":"共 {n} 项","args":{"n":3}}})"
    ));
    const pluginxx::ui::TextValue* text = textOf(*item);
    PLUGINXX_UI_CHECK_EQ(text->key, std::string("demo.total"), "键");
    PLUGINXX_UI_CHECK_EQ(text->resolve(), std::string("共 3 项"), "缺键时用 fallback 并替换占位");
    const auto lookup = [](const std::string_view key) {
        return key == "demo.total" ? std::string("total {n}") : std::string();
    };
    PLUGINXX_UI_CHECK_EQ(text->resolve(lookup), std::string("total 3"), "命中语言表");
}

PLUGINXX_UI_TEST(动作的四种形态) {
    const auto actionOf = [](const char* text) {
        const std::string source =
            std::string(R"({"kind":"Button","label":"x","action":)") + text + "}";
        const ItemPtr block = pluginxx::ui::parseBlock(Json::parse(source));
        return block->action;
    };
    const Action shortForm = actionOf(R"("openSettings")");
    PLUGINXX_UI_CHECK(shortForm.kind == Action::Kind::Call, "字符串短写 = call");
    PLUGINXX_UI_CHECK_EQ(shortForm.name, std::string("openSettings"), "动作名");

    const Action route = actionOf(R"({"kind":"route","route":"ext://demo/settings"})");
    PLUGINXX_UI_CHECK(route.kind == Action::Kind::Route, "route");
    PLUGINXX_UI_CHECK_EQ(route.route, std::string("ext://demo/settings"), "跳转目标");

    const Action command =
        actionOf(R"({"kind":"call","name":"demo.player.play","args":{"x":1}})");
    PLUGINXX_UI_CHECK(command.kind == Action::Kind::Call, "call");
    PLUGINXX_UI_CHECK_EQ(command.argsJson, std::string(R"({"x":1})"), "参数按原文本携带");

    const Action none = actionOf(R"({"kind":"none"})");
    PLUGINXX_UI_CHECK(none.empty(), "none 是空动作");
}

PLUGINXX_UI_TEST(动作解析器可直接用) {
    // 块字段与客户端扩展点（UI 项的 data.action）共用同一个解析器
    const Action shortForm = pluginxx::ui::parseAction(Json("openSettings"));
    PLUGINXX_UI_CHECK(shortForm.kind == Action::Kind::Call, "字符串短写 = call");
    PLUGINXX_UI_CHECK_EQ(shortForm.name, std::string("openSettings"), "动作名");

    const Action route = pluginxx::ui::parseAction(
        Json::parse(R"({"kind":"ROUTE","route":"ext://demo/card"})"));
    PLUGINXX_UI_CHECK(route.kind == Action::Kind::Route, "kind 忽略大小写");
    PLUGINXX_UI_CHECK_EQ(route.route, std::string("ext://demo/card"), "跳转地址");

    const Action none = pluginxx::ui::parseAction(Json::parse(R"({"kind":"none"})"));
    PLUGINXX_UI_CHECK(none.empty(), "none 是空动作");
    PLUGINXX_UI_CHECK(pluginxx::ui::parseAction(Json::parse(R"({"kind":"unknown"})")).empty(),
                      "未知 kind 取 none");
    PLUGINXX_UI_CHECK(pluginxx::ui::parseAction(Json(3)).empty(), "非法取值是空动作");

    // 序列化：空动作输出 null，其余可往返
    PLUGINXX_UI_CHECK(pluginxx::ui::dumpAction(none).is_null(), "空动作输出 null");
    const Action again =
        pluginxx::ui::parseAction(pluginxx::ui::dumpAction(route));
    PLUGINXX_UI_CHECK_EQ(again.route, route.route, "往返保留地址");
}

PLUGINXX_UI_TEST(解析与序列化往返稳定) {
    const std::string text = pluginxx_ui_test::readFixture("core.json");
    PLUGINXX_UI_CHECK(!text.empty(), "core.json 存在");
    const Json first  = Json::parse(text);
    const Json dumped = pluginxx::ui::dumpDocument(pluginxx::ui::parseDocument(first));
    const Json second = pluginxx::ui::dumpDocument(pluginxx::ui::parseDocument(dumped));
    PLUGINXX_UI_CHECK_EQ(dumped.dump(), second.dump(), "dump(parse(dump(parse(x)))) 稳定");
}

PLUGINXX_UI_TEST(列表块解析与往返) {
    const std::string text = R"JSON(
{
  "kind": "ListView",
  "id": "subs",
  "layout": "grid",
  "variant": "plain",
  "items": [
    { "id": "weekly", "title": "每周新歌", "subtitle": "每周一更新", "trailing": "12 首",
      "image": "cover", "selected": true, "action": "openPlaylist" },
    { "title": "我的收藏", "color": "hint" }
  ],
  "toolbar": [ { "kind": "Text", "text": "共 2 项" } ],
  "menu": [ { "title": "全部刷新", "icon": "resource/svg/refresh.svg", "action": "refreshAll" } ],
  "itemMenu": [ { "title": "重命名", "action": "rename" } ],
  "editAction": "beginEdit",
  "saveAction": "saveOrder",
  "removeTipTitle": "确认删除",
  "showCount": true
}
)JSON";
    const ItemPtr parsed = pluginxx::ui::parseBlock(Json::parse(text));
    const auto* item = pluginxx::ui::as<pluginxx::ui::ListViewItem>(*parsed);
    PLUGINXX_UI_CHECK(item != nullptr, "列表块被识别");
    PLUGINXX_UI_CHECK_EQ(item->layout, std::string("grid"), "布局取值");
    PLUGINXX_UI_CHECK_EQ(item->variant, std::string("plain"), "列表变体");
    PLUGINXX_UI_CHECK(item->items.size() == 2, "两项");
    PLUGINXX_UI_CHECK_EQ(item->items[0].id, std::string("weekly"), "项 id");
    PLUGINXX_UI_CHECK_EQ(item->items[0].title.resolve(), std::string("每周新歌"), "项标题");
    PLUGINXX_UI_CHECK_EQ(item->items[0].subtitle.resolve(), std::string("每周一更新"), "项副标题");
    PLUGINXX_UI_CHECK_EQ(item->items[0].trailing.resolve(), std::string("12 首"), "项右侧文字");
    PLUGINXX_UI_CHECK_EQ(item->items[0].image, std::string("cover"), "项封面");
    PLUGINXX_UI_CHECK(item->items[0].selected, "项高亮");
    PLUGINXX_UI_CHECK(item->items[0].action.kind == pluginxx::ui::Action::Kind::Call, "项动作");
    PLUGINXX_UI_CHECK_EQ(item->items[1].color, std::string("hint"), "项语义色");
    PLUGINXX_UI_CHECK(item->toolbar.size() == 1, "工具条块");
    PLUGINXX_UI_CHECK(item->menu.size() == 1, "顶部菜单");
    PLUGINXX_UI_CHECK_EQ(item->menu[0].icon, std::string("resource/svg/refresh.svg"), "菜单图标");
    PLUGINXX_UI_CHECK(item->itemMenu.size() == 1, "每项菜单");
    PLUGINXX_UI_CHECK(item->editAction.kind == pluginxx::ui::Action::Kind::Call, "编辑动作");
    PLUGINXX_UI_CHECK(item->saveAction.kind == pluginxx::ui::Action::Kind::Call, "保存动作");
    PLUGINXX_UI_CHECK_EQ(item->removeTipTitle.resolve(), std::string("确认删除"), "删除确认标题");
    PLUGINXX_UI_CHECK(item->showCount, "显示条数");

    // 默认值
    const ItemPtr plain = pluginxx::ui::parseBlock(
        Json::object({{"kind", "ListViewBase"}, {"items", Json::array()}})
    );
    const auto* plainList = pluginxx::ui::as<pluginxx::ui::ListViewBaseItem>(*plain);
    PLUGINXX_UI_CHECK_EQ(plainList->layout, std::string("auto"), "默认布局");
    PLUGINXX_UI_CHECK_EQ(plainList->variant, std::string("card"), "默认变体");
    PLUGINXX_UI_CHECK(plainList->items.empty(), "默认空列表");

    // 往返稳定
    const Json dumped = pluginxx::ui::dumpItem(*parsed);
    PLUGINXX_UI_CHECK_EQ(dumped.dump(), pluginxx::ui::dumpItem(*pluginxx::ui::parseBlock(dumped)).dump(),
                         "列表块 dump/parse 稳定");

    // 非对象项只记提示，不使整份描述失效
    ParseReport report;
    const ItemPtr  mixed = pluginxx::ui::parseBlock(
        Json::parse(R"JSON({ "kind": "ListViewBase", "items": ["乱写的", 3] })JSON"),
        {},
        &report
    );
    const auto* mixedList = pluginxx::ui::as<pluginxx::ui::ListViewBaseItem>(*mixed);
    PLUGINXX_UI_CHECK(mixedList->items.empty(), "非对象项被跳过");
    PLUGINXX_UI_CHECK(!report.warnings.empty(), "记了提示");
}

PLUGINXX_UI_TEST(控件形态包含密码) {
    const ItemPtr item = pluginxx::ui::parseBlock(Json::parse(
        R"JSON({ "kind": "Control", "control": "PASSWORD", "id": "token", "value": "abc" })JSON"
    ));
    const auto* control = pluginxx::ui::as<pluginxx::ui::ControlItem>(*item);
    PLUGINXX_UI_CHECK_EQ(control->control, std::string("password"), "形态规范化");
}

PLUGINXX_UI_TEST(不再按数量上限截断) {
    Json array = Json::array();
    for (int i = 0; i < 600; ++i) {
        array.push_back(Json::object({{"kind", "Text"}, {"text", "x"}}));
    }
    ParseReport report;
    const auto  items = pluginxx::ui::parseBlocks(array, {}, &report);
    PLUGINXX_UI_CHECK_EQ(items.size(), static_cast<std::size_t>(600), "全部保留");
    PLUGINXX_UI_CHECK(!report.truncated, "没有截断标记");
}

PLUGINXX_UI_TEST(不再按层级上限丢弃子块) {
    // 造 20 层嵌套：全部保留（早期版本会按 maxDepth 砍掉深层子块）
    Json node = Json::object({{"kind", "Text"}, {"text", "最深处"}});
    for (int i = 0; i < 20; ++i) {
        Json wrapper = Json::object({{"kind", "Column"}});
        Json children = Json::array();
        children.push_back(node);
        wrapper["children"] = children;
        node                = wrapper;
    }
    ParseReport report;
    const ItemPtr item = pluginxx::ui::parseBlock(node, {}, &report);
    PLUGINXX_UI_CHECK(!report.truncated, "没有截断标记");
    const pluginxx::ui::Item* cursor = item.get();
    int                       depth  = 0;
    while (!cursor->children.empty()) {
        cursor = cursor->children.front().get();
        ++depth;
    }
    PLUGINXX_UI_CHECK_EQ(depth, 20, "深层嵌套完整保留");
}

PLUGINXX_UI_TEST(UISlot解析与往返) {
    const pluginxx::ui::ItemPtr parsed = pluginxx::ui::parseBlock(Json::parse(R"({
        "kind":"UISlot",
        "slot":"demo.ui.playing.lyric.top",
        "args":{"rowId":"abc"},
        "fallback":{"kind":"Text","text":"（没有内容）"}
    })"));
    const auto* item = pluginxx::ui::as<pluginxx::ui::UISlotItem>(*parsed);
    PLUGINXX_UI_CHECK(item != nullptr, "UISlot 被识别");
    PLUGINXX_UI_CHECK_EQ(item->slot, std::string("demo.ui.playing.lyric.top"), "插槽 id");
    PLUGINXX_UI_CHECK(!item->args.empty(), "args 按原文本携带");
    PLUGINXX_UI_CHECK_EQ(item->slotFallback.size(), static_cast<std::size_t>(1), "fallback 一块");
    PLUGINXX_UI_CHECK_EQ(textOf(*item->slotFallback.front())->fallback,
                         std::string("（没有内容）"), "fallback 文本");

    const Json dumped = pluginxx::ui::dumpItem(*parsed);
    PLUGINXX_UI_CHECK_EQ(dumped["slot"].get<std::string>(), item->slot, "序列化保留插槽");
    PLUGINXX_UI_CHECK(dumped["fallback"].is_object(), "序列化保留 fallback");
    const pluginxx::ui::ItemPtr again = pluginxx::ui::parseBlock(dumped);
    const auto* againSlot = pluginxx::ui::as<pluginxx::ui::UISlotItem>(*again);
    PLUGINXX_UI_CHECK_EQ(againSlot->slot, item->slot, "往返稳定");
    PLUGINXX_UI_CHECK(pluginxx::ui::fieldText(*again, "text") == nullptr, "UISlot 自己没有文本");
}

PLUGINXX_UI_TEST(ValueScope解析与往返) {
    const pluginxx::ui::ItemPtr parsed = pluginxx::ui::parseBlock(Json::parse(R"({
        "kind":"ValueScope",
        "id":"panel",
        "values":[
            {"id":"count","value":0},
            {"id":"title","value":"值作用域","final":true}
        ],
        "child":{"kind":"Text","text":"值作用域"}
    })"));
    const auto* item = pluginxx::ui::as<pluginxx::ui::ValueScopeItem>(*parsed);
    PLUGINXX_UI_CHECK(item != nullptr, "ValueScope 被识别");
    PLUGINXX_UI_CHECK_EQ(item->id, std::string("panel"), "块 id");
    PLUGINXX_UI_CHECK(!item->values.empty(), "values 按原文本携带");
    PLUGINXX_UI_CHECK_EQ(item->children.size(), static_cast<std::size_t>(1), "child 一块");
    PLUGINXX_UI_CHECK_EQ(textOf(*item->children.front())->fallback, std::string("值作用域"),
                         "child 文本");

    const Json dumped = pluginxx::ui::dumpItem(*parsed);
    PLUGINXX_UI_CHECK_EQ(dumped["id"].get<std::string>(), item->id, "序列化保留 id");
    PLUGINXX_UI_CHECK(dumped["values"].is_array(), "序列化保留 values 数组");
    const pluginxx::ui::ItemPtr again = pluginxx::ui::parseBlock(dumped);
    const auto* againScope = pluginxx::ui::as<pluginxx::ui::ValueScopeItem>(*again);
    PLUGINXX_UI_CHECK_EQ(againScope->values, item->values, "values 往返稳定");
    PLUGINXX_UI_CHECK_EQ(dumped.dump(), pluginxx::ui::dumpItem(*again).dump(), "整体往返稳定");
}

PLUGINXX_UI_TEST(手势与鼠标块解析与往返) {
    const pluginxx::ui::ItemPtr parsed = pluginxx::ui::parseBlock(Json::parse(R"({
        "kind":"GestureDetector",
        "behavior":"translucent",
        "onTap":"open",
        "onLongPress":{"kind":"call","name":"menu","args":{"why":"long"}},
        "onSecondaryTap":{"kind":"route","route":"ext://demo/detail"},
        "child":{"kind":"Text","text":"点我"}
    })"));
    const auto* detector = pluginxx::ui::as<pluginxx::ui::GestureDetectorItem>(*parsed);
    PLUGINXX_UI_CHECK(detector != nullptr, "GestureDetector 被识别");
    PLUGINXX_UI_CHECK_EQ(detector->behavior, std::string("translucent"), "命中行为");
    PLUGINXX_UI_CHECK_EQ(detector->onTap.name, std::string("open"), "onTap 走短名");
    PLUGINXX_UI_CHECK(detector->onLongPress.kind == pluginxx::ui::Action::Kind::Call, "长按是 call");
    PLUGINXX_UI_CHECK_EQ(detector->onLongPress.argsJson, std::string(R"({"why":"long"})"),
                         "长按参数原文本携带");
    PLUGINXX_UI_CHECK(detector->onSecondaryTap.kind == pluginxx::ui::Action::Kind::Route,
                      "右键是 route");
    PLUGINXX_UI_CHECK(detector->onTapDown.empty(), "没写的回调是空动作");
    PLUGINXX_UI_CHECK_EQ(detector->children.size(), static_cast<std::size_t>(1), "child 一块");
    PLUGINXX_UI_CHECK_EQ(detector->gestureActionCount(), static_cast<std::size_t>(3),
                         "写了三个回调");
    PLUGINXX_UI_CHECK(detector->interactive(), "有回调就算可交互");

    const Json              dumped = pluginxx::ui::dumpItem(*parsed);
    const pluginxx::ui::ItemPtr again = pluginxx::ui::parseBlock(dumped);
    const auto* againDetector = pluginxx::ui::as<pluginxx::ui::GestureDetectorItem>(*again);
    PLUGINXX_UI_CHECK_EQ(againDetector->behavior, detector->behavior, "往返：命中行为");
    PLUGINXX_UI_CHECK_EQ(againDetector->onTap.name, detector->onTap.name, "往返：onTap");
    PLUGINXX_UI_CHECK_EQ(againDetector->onLongPress.argsJson, detector->onLongPress.argsJson,
                         "往返：长按参数");
    PLUGINXX_UI_CHECK_EQ(againDetector->onSecondaryTap.route, detector->onSecondaryTap.route,
                         "往返：右键跳转");
    PLUGINXX_UI_CHECK_EQ(dumped["behavior"].get<std::string>(), std::string("translucent"),
                         "非默认行为写出来");
    PLUGINXX_UI_CHECK(dumped["onTapDown"].is_null(), "空动作不写");

    const pluginxx::ui::ItemPtr listenerParsed = pluginxx::ui::parseBlock(Json::parse(R"({
        "kind":"GestureListener",
        "onPointerDown":"down",
        "onPointerSignal":"wheel",
        "child":{"kind":"Text","text":"拖"}
    })"));
    const auto* listener = pluginxx::ui::as<pluginxx::ui::GestureListenerItem>(*listenerParsed);
    PLUGINXX_UI_CHECK(listener != nullptr, "GestureListener 被识别");
    PLUGINXX_UI_CHECK_EQ(listener->behavior, std::string("opaque"), "命中行为缺省 opaque");
    PLUGINXX_UI_CHECK_EQ(listener->onPointerDown.name, std::string("down"), "按下回调");
    PLUGINXX_UI_CHECK_EQ(listener->onPointerSignal.name, std::string("wheel"), "滚轮回调");
    PLUGINXX_UI_CHECK(listener->onPointerMove.empty(), "移动回调没写");
    PLUGINXX_UI_CHECK_EQ(
        pluginxx::ui::dumpItem(*listenerParsed).dump(),
        pluginxx::ui::dumpItem(*pluginxx::ui::parseBlock(pluginxx::ui::dumpItem(*listenerParsed)))
            .dump(),
        "往返稳定");

    const pluginxx::ui::ItemPtr regionParsed = pluginxx::ui::parseBlock(Json::parse(R"({
        "kind":"MouseRegion",
        "cursor":"CLICK",
        "opaque":false,
        "onHover":"hover",
        "child":{"kind":"Text","text":"悬停"}
    })"));
    const auto* region = pluginxx::ui::as<pluginxx::ui::MouseRegionItem>(*regionParsed);
    PLUGINXX_UI_CHECK(region != nullptr, "MouseRegion 被识别");
    PLUGINXX_UI_CHECK_EQ(region->cursor, std::string("click"), "枚举取值规范化（忽略大小写）");
    PLUGINXX_UI_CHECK(!region->opaque, "opaque 读得到");
    PLUGINXX_UI_CHECK_EQ(region->onHover.name, std::string("hover"), "悬停回调");
    const Json regionDump = pluginxx::ui::dumpItem(*regionParsed);
    PLUGINXX_UI_CHECK_EQ(regionDump["cursor"].get<std::string>(), std::string("click"),
                         "往返：光标");
    PLUGINXX_UI_CHECK(!regionDump["opaque"].get<bool>(), "往返：opaque");
    const pluginxx::ui::ItemPtr fallbackRegion =
        pluginxx::ui::parseBlock(Json::parse(R"({"kind":"MouseRegion","cursor":"no-such-cursor"})"));
    PLUGINXX_UI_CHECK_EQ(pluginxx::ui::as<pluginxx::ui::MouseRegionItem>(*fallbackRegion)->cursor,
                         std::string("defer"), "未知光标取 defer");
}

PLUGINXX_UI_TEST(手势块拖动缩放与压感解析与往返) {
    const pluginxx::ui::ItemPtr parsed = pluginxx::ui::parseBlock(Json::parse(R"({
        "kind":"GestureDetector",
        "onTapMove":"move",
        "onTertiaryTapUp":"middle",
        "onSecondaryLongPress":{"kind":"call","name":"rightMenu"},
        "onTertiaryLongPress":"midLong",
        "onVerticalDragUpdate":"vUpdate",
        "onHorizontalDragEnd":"hEnd",
        "onPanUpdate":"panUpdate",
        "onPanEnd":"panEnd",
        "onScaleUpdate":"zoom",
        "onForcePressPeak":"peak",
        "child":{"kind":"Text","text":"拖我"}
    })"));
    const auto* detector = pluginxx::ui::as<pluginxx::ui::GestureDetectorItem>(*parsed);
    PLUGINXX_UI_CHECK(detector != nullptr, "GestureDetector 被识别");
    PLUGINXX_UI_CHECK_EQ(detector->onTapMove.name, std::string("move"), "按下未抬起时的移动");
    PLUGINXX_UI_CHECK_EQ(detector->onTertiaryTapUp.name, std::string("middle"), "中键单击抬起");
    PLUGINXX_UI_CHECK_EQ(detector->onSecondaryLongPress.name, std::string("rightMenu"), "右键长按");
    PLUGINXX_UI_CHECK_EQ(detector->onTertiaryLongPress.name, std::string("midLong"), "中键长按");
    PLUGINXX_UI_CHECK_EQ(detector->onVerticalDragUpdate.name, std::string("vUpdate"),
                         "垂直拖动更新");
    PLUGINXX_UI_CHECK_EQ(detector->onHorizontalDragEnd.name, std::string("hEnd"), "水平拖动结束");
    PLUGINXX_UI_CHECK_EQ(detector->onPanUpdate.name, std::string("panUpdate"), "平移更新");
    PLUGINXX_UI_CHECK_EQ(detector->onScaleUpdate.name, std::string("zoom"), "缩放更新");
    PLUGINXX_UI_CHECK_EQ(detector->onForcePressPeak.name, std::string("peak"), "压感峰值");
    PLUGINXX_UI_CHECK(detector->onScaleStart.empty(), "没写的缩放开始是空动作");
    PLUGINXX_UI_CHECK_EQ(detector->gestureActionCount(), static_cast<std::size_t>(10),
                         "写了十个回调");

    const Json              dumped = pluginxx::ui::dumpItem(*parsed);
    const pluginxx::ui::ItemPtr again = pluginxx::ui::parseBlock(dumped);
    const auto* againDetector = pluginxx::ui::as<pluginxx::ui::GestureDetectorItem>(*again);
    PLUGINXX_UI_CHECK_EQ(againDetector->onTertiaryTapUp.name, detector->onTertiaryTapUp.name,
                         "往返：中键单击抬起");
    PLUGINXX_UI_CHECK_EQ(againDetector->onSecondaryLongPress.name,
                         detector->onSecondaryLongPress.name, "往返：右键长按");
    PLUGINXX_UI_CHECK_EQ(againDetector->onPanUpdate.name, detector->onPanUpdate.name,
                         "往返：平移更新");
    PLUGINXX_UI_CHECK_EQ(againDetector->onScaleUpdate.name, detector->onScaleUpdate.name,
                         "往返：缩放更新");
    PLUGINXX_UI_CHECK_EQ(againDetector->onForcePressPeak.name, detector->onForcePressPeak.name,
                         "往返：压感");
    PLUGINXX_UI_CHECK(dumped["onScaleStart"].is_null(), "空动作不写");
}

PLUGINXX_UI_TEST(广播表解析与往返) {
    const Document doc = pluginxx::ui::parseDocument(Json::parse(R"JSON({
        "broadcasts": { "vol": "plugin.demo.volume", "play": "plugin.demo.state" },
        "blocks": [ { "kind": "Text", "text": { "$bind": "vol.value" } } ]
    })JSON"));
    PLUGINXX_UI_CHECK_EQ(doc.broadcasts.size(), static_cast<std::size_t>(2), "表里两项");
    PLUGINXX_UI_CHECK_EQ(doc.broadcasts.at("vol"), std::string("plugin.demo.volume"), "名字 → 广播 id");

    const Json dumped = pluginxx::ui::dumpDocument(doc);
    PLUGINXX_UI_CHECK(dumped.contains("broadcasts"), "序列化写出 broadcasts");
    PLUGINXX_UI_CHECK_EQ(
        dumped["broadcasts"]["vol"].get<std::string>(),
        std::string("plugin.demo.volume"),
        "序列化保留广播 id"
    );
    const Document again = pluginxx::ui::parseDocument(dumped);
    PLUGINXX_UI_CHECK_EQ(again.broadcasts.size(), doc.broadcasts.size(), "往返：表项数");
    PLUGINXX_UI_CHECK_EQ(again.broadcasts.at("play"), doc.broadcasts.at("play"), "往返：名字与 id");
    PLUGINXX_UI_CHECK_EQ(
        pluginxx::ui::dumpDocument(again).dump(),
        dumped.dump(),
        "dump(parse(dump(x))) 稳定"
    );

    // 没写广播表时不输出该字段
    const Document plain = pluginxx::ui::parseDocument(Json::parse(R"JSON({ "blocks": [] })JSON"));
    PLUGINXX_UI_CHECK(!pluginxx::ui::dumpDocument(plain).contains("broadcasts"), "空表不写");
}

PLUGINXX_UI_TEST(旧键vars仍能解析但会告警) {
    ParseReport report;
    const Document doc = pluginxx::ui::parseDocument(
        Json::parse(R"JSON({ "vars": { "vol": "plugin.demo.volume" }, "blocks": [] })JSON"),
        {},
        &report
    );
    PLUGINXX_UI_CHECK_EQ(doc.broadcasts.size(), static_cast<std::size_t>(1), "旧键按新表解析");
    PLUGINXX_UI_CHECK_EQ(doc.broadcasts.at("vol"), std::string("plugin.demo.volume"), "id");
    PLUGINXX_UI_CHECK(!report.warnings.empty(), "记了一条旧键提示");

    // 新键优先：同时写两份时只看 broadcasts
    const Document both = pluginxx::ui::parseDocument(Json::parse(R"JSON({
        "broadcasts": { "a": "plugin.demo.new" },
        "vars": { "b": "plugin.demo.old" },
        "blocks": []
    })JSON"));
    PLUGINXX_UI_CHECK_EQ(both.broadcasts.size(), static_cast<std::size_t>(1), "只读新键");
    PLUGINXX_UI_CHECK_EQ(both.broadcasts.at("a"), std::string("plugin.demo.new"), "新键生效");
}

PLUGINXX_UI_TEST(广播表的保留名与非法项被忽略) {
    ParseReport report;
    const Document doc = pluginxx::ui::parseDocument(Json::parse(R"JSON({
        "broadcasts": { "local": "plugin.demo.x", "": "plugin.demo.y", "bad": 3, "ok": "plugin.demo.z" },
        "blocks": []
    })JSON"), {}, &report);
    PLUGINXX_UI_CHECK_EQ(doc.broadcasts.size(), static_cast<std::size_t>(1), "只留合法项");
    PLUGINXX_UI_CHECK(doc.broadcasts.contains("ok"), "合法项保留");
    PLUGINXX_UI_CHECK(!doc.broadcasts.contains("local"), "local 是保留名");
    PLUGINXX_UI_CHECK_EQ(report.warnings.size(), static_cast<std::size_t>(3), "三条提示");
}

PLUGINXX_UI_TEST(绑定follow解析与往返) {
    const pluginxx::ui::ItemPtr shortForm = pluginxx::ui::parseBlock(
        Json::parse(R"JSON({ "kind": "Text", "text": { "$bind": "vol.value" } })JSON")
    );
    PLUGINXX_UI_CHECK_EQ(shortForm->binds.size(), static_cast<std::size_t>(1), "一条绑定");
    PLUGINXX_UI_CHECK(shortForm->binds.front().follow, "默认跟随");

    const pluginxx::ui::ItemPtr frozen = pluginxx::ui::parseBlock(Json::parse(R"JSON({
        "kind": "Text",
        "text": { "$bind": { "expr": "vol.name", "fallback": "-", "follow": false } }
    })JSON"));
    PLUGINXX_UI_CHECK(!frozen->binds.front().follow, "follow: false 解析生效");
    PLUGINXX_UI_CHECK_EQ(frozen->binds.front().fallbackJson, std::string("\"-\""), "fallback 原文本");
    const Json dumped = pluginxx::ui::dumpItem(*frozen);
    PLUGINXX_UI_CHECK(dumped["text"]["$bind"].contains("follow"), "序列化写出 follow");
    PLUGINXX_UI_CHECK(!dumped["text"]["$bind"]["follow"].get<bool>(), "值是 false");
    PLUGINXX_UI_CHECK(!pluginxx::ui::dumpItem(*shortForm)["text"]["$bind"].contains("follow"),
                      "默认真不写");
    const pluginxx::ui::ItemPtr again = pluginxx::ui::parseBlock(dumped);
    PLUGINXX_UI_CHECK_EQ(pluginxx::ui::dumpItem(*again).dump(), dumped.dump(), "往返稳定");

    // follow 不是布尔值：记提示，按 true 处理
    ParseReport report;
    const pluginxx::ui::ItemPtr wrong = pluginxx::ui::parseBlock(
        Json::parse(R"JSON({ "kind": "Text", "text": { "$bind": { "expr": "a", "follow": "no" } } })JSON"),
        {},
        &report
    );
    PLUGINXX_UI_CHECK(wrong->binds.front().follow, "按 true 处理");
    PLUGINXX_UI_CHECK(!report.warnings.empty(), "记了一条提示");
}

PLUGINXX_UI_TEST(非块结构的值绑定往返) {
    const std::string text = R"JSON({
        "kind": "ListView",
        "items": [
            { "id": "a", "title": { "$bind": "vol.name" } },
            { "id": "b", "title": "字面", "selected": { "$bind": "vol.on" } }
        ],
        "menu": [ { "title": { "$bind": "vol.name" } } ],
        "toolbar": [ { "kind": "Table",
            "columns": [ { "title": { "$bind": "vol.col" }, "width": { "$bind": "vol.w" } } ],
            "rows": [ [ { "text": { "$bind": "vol.cell" } } ] ] } ]
    })JSON";
    const pluginxx::ui::ItemPtr parsed = pluginxx::ui::parseBlock(Json::parse(text));
    const auto* list = pluginxx::ui::as<pluginxx::ui::ListViewItem>(*parsed);
    PLUGINXX_UI_CHECK_EQ(list->items.size(), static_cast<std::size_t>(2), "两项");
    PLUGINXX_UI_CHECK_EQ(list->items[0].binds.size(), static_cast<std::size_t>(1), "项标题绑定");
    PLUGINXX_UI_CHECK_EQ(list->items[0].binds.front().attr, std::string("title"), "属性名");
    PLUGINXX_UI_CHECK(list->items[0].title.empty(), "字段保持默认值");
    PLUGINXX_UI_CHECK_EQ(list->items[1].binds.front().attr, std::string("selected"), "勾选态绑定");
    PLUGINXX_UI_CHECK_EQ(list->menu[0].binds.size(), static_cast<std::size_t>(1), "菜单项绑定");
    const auto* table = pluginxx::ui::as<pluginxx::ui::TableItem>(*list->toolbar.front());
    PLUGINXX_UI_CHECK(table != nullptr, "工具条里是表格");
    PLUGINXX_UI_CHECK_EQ(table->columns[0].binds.size(), static_cast<std::size_t>(2),
                         "列的标题与宽度");
    PLUGINXX_UI_CHECK_EQ(table->rows[0][0].binds.size(), static_cast<std::size_t>(1), "单元格绑定");
    PLUGINXX_UI_CHECK(table->rows[0][0].binds.front().follow, "默认跟随");

    // 写了绑定的单元格必须写成对象，否则绑定在往返里丢掉
    const Json dumped = pluginxx::ui::dumpItem(*parsed);
    PLUGINXX_UI_CHECK(dumped["items"][0].contains("title"), "序列化保留项标题");
    PLUGINXX_UI_CHECK(dumped["items"][0]["title"]["$bind"].is_object(), "项标题写成绑定");
    PLUGINXX_UI_CHECK_EQ(pluginxx::ui::dumpItem(*pluginxx::ui::parseBlock(dumped)).dump(), dumped.dump(),
                         "往返稳定");
}

PLUGINXX_UI_TEST(每帧值节点存原文且往返稳定) {
    const Json json = Json::parse(R"({
        "kind":"Text",
        "text":"静态文本",
        "color":{"kind":"smooth","ms":120,"of":{"kind":"source","name":"demo.level"}}
    })");
    ParseReport report;
    const pluginxx::ui::ItemPtr item = pluginxx::ui::parseBlock(json, {}, &report);
    PLUGINXX_UI_CHECK(item->isKnown(), "块被识别");
    PLUGINXX_UI_CHECK_EQ(item->valueNodes.size(), static_cast<std::size_t>(1), "只记了一个节点");
    PLUGINXX_UI_CHECK_EQ(item->valueNodes.front().attr, std::string("color"), "节点位置是 color");
    PLUGINXX_UI_CHECK(textOf(*item)->fallback == std::string("静态文本"), "别的字段照常解析");
    PLUGINXX_UI_CHECK(pluginxx::ui::hasPerFrameValues(*item), "有每帧值");
    PLUGINXX_UI_CHECK(pluginxx::ui::nodeOf(*item, "color") != nullptr, "按属性找得到节点");
    PLUGINXX_UI_CHECK(pluginxx::ui::nodeOf(*item, "text") == nullptr, "没写节点的属性找不到");

    const Json dumped = pluginxx::ui::dumpItem(*item);
    PLUGINXX_UI_CHECK_EQ(dumped["color"]["kind"].get<std::string>(), std::string("smooth"),
                         "节点原样写回");
    PLUGINXX_UI_CHECK_EQ(pluginxx::ui::dumpItem(*pluginxx::ui::parseBlock(dumped)).dump(), dumped.dump(),
                         "往返稳定");
}

PLUGINXX_UI_TEST(每帧值在子块里也算且尺寸位置不告警) {
    const Json json = Json::parse(R"({
        "kind":"Column",
        "gap":{"kind":"source","name":"plugin.demo.gap"},
        "children":[{"kind":"Progress","value":{"kind":"smooth","of":{"kind":"source","name":"plugin.demo.position"}}}]
    })");
    ParseReport report;
    const pluginxx::ui::ItemPtr item = pluginxx::ui::parseBlock(json, {}, &report);
    PLUGINXX_UI_CHECK_EQ(item->valueNodes.size(), static_cast<std::size_t>(1),
                         "只记顶层写了节点的属性");
    const auto* column = pluginxx::ui::as<pluginxx::ui::ColumnItem>(*item);
    PLUGINXX_UI_CHECK(column != nullptr && column->hasGap, "gap 字段仍在（保持默认值）");
    PLUGINXX_UI_CHECK(pluginxx::ui::hasPerFrameValues(*item), "子块里有节点也算");
    PLUGINXX_UI_CHECK(report.warnings.empty(), "节点不当成非法尺寸/子块");
}

PLUGINXX_UI_TEST(能力段往返) {
    const pluginxx::ui::Capabilities full = pluginxx::ui::fullCapabilities();
    const Json                     json = pluginxx::ui::capabilitiesToJson(full);
    PLUGINXX_UI_CHECK_EQ(static_cast<int>(json["apiVersion"].get<double>()), full.apiVersion, "版本");
    PLUGINXX_UI_CHECK_EQ(json["kind"].get<std::string>(), std::string("gui"), "渲染类型");
    const pluginxx::ui::Capabilities back = pluginxx::ui::capabilitiesFromJson(json);
    PLUGINXX_UI_CHECK_EQ(back.blocks.size(), full.blocks.size(), "组件数与上报一致");
    PLUGINXX_UI_CHECK(back.supportsBlock("Text"), "支持 Text");
    PLUGINXX_UI_CHECK_EQ(back.gap, full.gap, "默认行距");

    const pluginxx::ui::Capabilities minimal = pluginxx::ui::minimalCapabilities();
    const Json                     minJson  = pluginxx::ui::capabilitiesToJson(minimal);
    const pluginxx::ui::Capabilities minBack  = pluginxx::ui::capabilitiesFromJson(minJson);
    PLUGINXX_UI_CHECK_EQ(minBack.blocks.size(), static_cast<std::size_t>(1), "最小能力只有 Text");
    PLUGINXX_UI_CHECK(!minBack.percent, "最小能力不支持 percent");
}
