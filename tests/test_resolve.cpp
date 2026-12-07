// 属性绑定求值
#include "pluginxx/ui/resolve.h"

#include "pluginxx/ui/parse.h"
#include "test_framework.h"

#include <utilxx_base/json.h>

#include <string>

using pluginxx::ui::BindEnv;
using pluginxx::ui::ExprValue;
using pluginxx::ui::Item;
using pluginxx::ui::ResolveReport;
using utilxx_base::Json;

namespace {

/// 解析一个块（不关心提示）
Item parseOne(const char* json) {
    return pluginxx::ui::parseBlock(Json::parse(json));
}

} // namespace

PLUGINXX_UI_TEST(公共字段visible的字面量与绑定) {
    // 字面量：解析时就写进字段
    const Item hidden = parseOne(R"({"kind":"Text","text":"看不见","visible":false})");
    PLUGINXX_UI_CHECK(!hidden.visible, "字面量 false 直接生效");
    const Item shown = parseOne(R"({"kind":"Text","text":"看得见"})");
    PLUGINXX_UI_CHECK(shown.visible, "没写默认可见");

    // 绑定：字段保持默认值，属性名记进 binds，求值后写回
    const Item bound = parseOne(R"({"kind":"Text","text":"跟着播放状态","visible":{"$bind":"playing"}})");
    PLUGINXX_UI_CHECK(bound.visible, "绑定写法解析后还是默认值");
    PLUGINXX_UI_CHECK_EQ(bound.binds.size(), static_cast<std::size_t>(1), "记下一条绑定");
    PLUGINXX_UI_CHECK_EQ(bound.binds.front().attr, std::string("visible"), "属性名");

    BindEnv env;
    env.vars.emplace_back("playing", ExprValue::ofBool(false));
    const Item resolved = pluginxx::ui::resolveItem(bound, env, nullptr);
    PLUGINXX_UI_CHECK(!resolved.visible, "求值 false 后不可见");
    PLUGINXX_UI_CHECK(resolved.binds.empty(), "求值后绑定清空");
}

PLUGINXX_UI_TEST(进度值的绑定与fallback) {
    const Item item = parseOne(
        R"({"kind":"Progress","label":"额度","value":{"$bind":{"expr":"used","fallback":35}},"unit":"%"})"
    );
    PLUGINXX_UI_CHECK_EQ(item.value, 0.0, "解析后保持默认值");

    BindEnv env;
    env.vars.emplace_back("used", ExprValue::ofNumber(72));
    const Item resolved = pluginxx::ui::resolveItem(item, env, nullptr);
    PLUGINXX_UI_CHECK_EQ(resolved.value, 72.0, "求值写回数值");
    PLUGINXX_UI_CHECK_EQ(resolved.unit, std::string("%"), "其它字段不受影响");

    // 客户端不支持绑定：只用声明里的 fallback
    BindEnv disabled;
    disabled.enabled = false;
    const Item fallbackOnly = pluginxx::ui::resolveItem(item, disabled, nullptr);
    PLUGINXX_UI_CHECK_EQ(fallbackOnly.value, 35.0, "关掉求值时用 fallback");
}

PLUGINXX_UI_TEST(认不出的绑定属性只记提示) {
    const Item item = parseOne(R"({"kind":"Text","text":"x","noSuchField":{"$bind":"flag"}})");
    ResolveReport report;
    BindEnv       env;
    env.vars.emplace_back("flag", ExprValue::ofBool(true));
    const Item resolved = pluginxx::ui::resolveItem(item, env, &report);
    PLUGINXX_UI_CHECK_EQ(resolved.text.fallback, std::string("x"), "其它字段不受影响");
    PLUGINXX_UI_CHECK_EQ(report.warnings.size(), static_cast<std::size_t>(1), "记了一条提示");
}
