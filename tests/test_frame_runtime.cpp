// 每帧值运行时：节点缓存、时间推进、写回字段
#include "pluginxx/ui/frame_runtime.h"

#include "pluginxx/ui/parse.h"

#include "test_framework.h"

#include <utilxx_base/json.h>

#include <cmath>
#include <string>
#include <vector>

using pluginxx::ui::FrameValueRuntime;
using pluginxx::ui::Item;
using utilxx_base::Json;

namespace {

bool near(const double actual, const double expected, const double tolerance = 0.5) {
    return std::fabs(actual - expected) <= tolerance;
}

std::vector<Item> parseBlocksJson(const char* text) {
    return pluginxx::ui::parseBlocks(Json::parse(text));
}

} // namespace

PLUGINXX_UI_TEST(每帧值运行时按时间推进tween) {
    FrameValueRuntime rt;
    std::vector<Item>  items = parseBlocksJson(
        R"([{"kind":"Progress","value":{"kind":"tween","durationMs":1000,)"
        R"("from":0,"to":100,"repeat":"loop"}}])"
    );
    PLUGINXX_UI_CHECK_EQ(items.size(), std::size_t{1}, "一块 Progress");
    PLUGINXX_UI_CHECK_EQ(items[0].valueNodes.size(), std::size_t{1}, "记下了每帧值节点");
    PLUGINXX_UI_CHECK(rt.applyFrame(items, 0), "有节点被求值");
    PLUGINXX_UI_CHECK_EQ(items[0].value, 0.0, "起点");
    rt.applyFrame(items, 500);
    PLUGINXX_UI_CHECK(near(items[0].value, 50.0), "走到一半");
    rt.applyFrame(items, 1000);
    PLUGINXX_UI_CHECK_EQ(items[0].value, 0.0, "loop 回到起点");

    // 没有每帧值的块不算动画
    std::vector<Item> plain = parseBlocksJson(R"([{"kind":"Text","text":"ok"}])");
    PLUGINXX_UI_CHECK(!rt.applyFrame(plain, 1500), "字面量没有每帧值");
}

PLUGINXX_UI_TEST(每帧值运行时递归子块并写回开关) {
    FrameValueRuntime rt;
    // 每帧值写在子块里也算; 开关按 0 / 1 处理
    std::vector<Item> items = parseBlocksJson(
        R"([{"kind":"Column","children":[)"
        R"({"kind":"Text","text":"隐藏","visible":{"kind":"const","value":0}}]}])"
    );
    PLUGINXX_UI_CHECK_EQ(items[0].children.size(), std::size_t{1}, "子块在 children 里");
    PLUGINXX_UI_CHECK(items[0].children[0].visible, "未求值前按声明的默认值");
    rt.applyFrame(items, 0);
    PLUGINXX_UI_CHECK(!items[0].children[0].visible, "求值后按节点写成关");

    // 列表项的自定义内容也会被走到
    std::vector<Item> list = parseBlocksJson(
        R"([{"kind":"ListView","items":[{"title":"a","custom":[)"
        R"({"kind":"Progress","value":{"kind":"const","value":7}}]}]}])"
    );
    PLUGINXX_UI_CHECK_EQ(list[0].items.size(), std::size_t{1}, "一个列表项");
    rt.applyFrame(list, 0);
    PLUGINXX_UI_CHECK_EQ(list[0].items[0].custom[0].value, 7.0, "列表项自定义内容已求值");
}

PLUGINXX_UI_TEST(每帧值运行时smooth按帧间隔追目标) {
    FrameValueRuntime rt;
    std::vector<Item>  items = parseBlocksJson(
        R"([{"kind":"Progress","value":{"kind":"smooth","ms":100,)"
        R"("of":{"kind":"tween","durationMs":1000,"from":0,"to":100}}}])"
    );
    rt.applyFrame(items, 0);
    PLUGINXX_UI_CHECK_EQ(items[0].value, 0.0, "首帧从 0 开始");
    rt.applyFrame(items, 500);
    PLUGINXX_UI_CHECK(items[0].value > 0.0 && items[0].value < 50.0, "追到一半");
    rt.applyFrame(items, 550);
    PLUGINXX_UI_CHECK(items[0].value > 0.0 && items[0].value < 100.0, "继续追目标");
}

PLUGINXX_UI_TEST(每帧值运行时非法节点按没有值处理) {
    std::vector<std::string> logs;
    FrameValueRuntime         rt([&logs](const std::string_view message) {
        logs.emplace_back(message);
    });
    std::vector<Item> items = parseBlocksJson(
        R"([{"kind":"Text","text":{"kind":"smooth"}},{"kind":"Text","text":"after"}])"
    );
    rt.applyFrame(items, 0);
    // 文本位置不能把节点原文当文本留着; 其余块照常
    PLUGINXX_UI_CHECK(items[0].text.empty(), "非法节点的文本位置清空");
    PLUGINXX_UI_CHECK_EQ(items[1].text.resolve(), std::string("after"), "其它块不受影响");
    PLUGINXX_UI_CHECK_EQ(logs.size(), std::size_t{1}, "解析失败提示一次");
}

PLUGINXX_UI_TEST(每帧值运行时笔记按节点原文共享并可以清空) {
    FrameValueRuntime rt;
    // 同一份节点原文用在两块上: 时间基准共用一份（第二次出现不从头开始）
    std::vector<Item> items = parseBlocksJson(
        R"([{"kind":"Progress","value":{"kind":"tween","durationMs":1000,"from":0,"to":100}},)"
        R"({"kind":"Progress","value":{"kind":"tween","durationMs":1000,"from":0,"to":100}}])"
    );
    rt.applyFrame(items, 0);
    rt.applyFrame(items, 500);
    PLUGINXX_UI_CHECK(near(items[0].value, 50.0), "第一块");
    PLUGINXX_UI_CHECK(near(items[1].value, 50.0), "第二块用同一份状态");

    // 清空后重新计时: 全为新对象
    rt.reset();
    rt.applyFrame(items, 2000);
    PLUGINXX_UI_CHECK_EQ(items[0].value, 0.0, "reset 后从头开始");
}
