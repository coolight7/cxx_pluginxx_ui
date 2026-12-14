// `$bind` 表达式：与 Dart 侧跑同一份用例（fixtures/bind-expr.json）
#include "pluginxx/ui/expr.h"
#include "test_framework.h"

#include <utilxx_base/json.h>

#include <string>
#include <vector>

namespace {

using pluginxx::ui::Expr;
using pluginxx::ui::ExprValue;

/// 两个值是不是同一个（数字按数值比，忽略整数与浮点的写法差别）
bool sameValue(const ExprValue& actual, const ExprValue& expected) {
    if (actual.kind() != expected.kind()) {
        return false;
    }
    switch (expected.kind()) {
        case ExprValue::Kind::Null:
            return true;
        case ExprValue::Kind::Bool:
            return actual.asBool() == expected.asBool();
        case ExprValue::Kind::Number:
            return actual.asNumber() == expected.asNumber();
        case ExprValue::Kind::String:
            return actual.asString() == expected.asString();
        case ExprValue::Kind::Array: {
            if (actual.items().size() != expected.items().size()) {
                return false;
            }
            for (std::size_t i = 0; i < expected.items().size(); ++i) {
                if (!sameValue(actual.items()[i], expected.items()[i])) {
                    return false;
                }
            }
            return true;
        }
        case ExprValue::Kind::Object: {
            if (actual.members().size() != expected.members().size()) {
                return false;
            }
            for (const auto& member : expected.members()) {
                if (!sameValue(actual.at(member.first), member.second)) {
                    return false;
                }
            }
            return true;
        }
    }
    return false;
}

/// 用例里的变量表：JSON 对象 → 表达式变量
std::vector<std::pair<std::string, ExprValue>> varsOf(const utilxx_base::Json& item) {
    std::vector<std::pair<std::string, ExprValue>> vars;
    if (!item.contains("vars") || !item["vars"].is_object()) {
        return vars;
    }
    for (auto it = item["vars"].begin(); it != item["vars"].end(); ++it) {
        vars.emplace_back(it.key(), ExprValue::fromJson(it.value()));
    }
    return vars;
}

} // namespace

PLUGINXX_UI_TEST(表达式夹具与Dart同一份) {
    const std::string text = pluginxx_ui_test::readFixture("bind-expr.json");
    PLUGINXX_UI_CHECK(!text.empty(), "缺少 fixtures/bind-expr.json");

    utilxx_base::Json root = utilxx_base::Json::parse(text);
    PLUGINXX_UI_CHECK(root.contains("cases"), "夹具要有 cases 一段");
    const utilxx_base::Json& cases = root["cases"];
    PLUGINXX_UI_CHECK(cases.is_array() && cases.size() > 0, "夹具里没有用例");

    for (const utilxx_base::Json& item : cases) {
        const std::string name = item.contains("name") && item["name"].is_string()
                                     ? item["name"].get<std::string>()
                                     : std::string{"(未命名)"};
        const std::string exprText = item.contains("expr") && item["expr"].is_string()
                                         ? item["expr"].get<std::string>()
                                         : std::string{};
        const bool wantsError = item.contains("error") && item["error"].is_boolean()
                                && item["error"].get<bool>();

        std::string error;
        const Expr  expr = Expr::parse(exprText, error);
        if (wantsError) {
            PLUGINXX_UI_CHECK(!expr.valid(), name + "：这条应该解析失败");
            PLUGINXX_UI_CHECK(!error.empty(), name + "：解析失败时要给原因");
            continue;
        }
        PLUGINXX_UI_CHECK(expr.valid(), name + "：解析失败 " + error);

        const ExprValue actual = expr.eval(varsOf(item));
        const ExprValue expected = ExprValue::fromJson(item["value"]);
        PLUGINXX_UI_CHECK(sameValue(actual, expected), name + "：求值结果不对");
    }
}

PLUGINXX_UI_TEST(表达式引用名字与语法错) {
    std::string error;
    const Expr  expr = Expr::parse("b + a + b.c + len(d)", error);
    PLUGINXX_UI_CHECK(expr.valid(), "表达式应该能解析");
    const std::vector<std::string> roots = expr.rootNames();
    PLUGINXX_UI_CHECK_EQ(roots.size(), std::size_t{3}, "顶层名字个数");
    PLUGINXX_UI_CHECK_EQ(roots[0], std::string{"a"}, "第一个名字");
    PLUGINXX_UI_CHECK_EQ(roots[1], std::string{"b"}, "第二个名字");
    PLUGINXX_UI_CHECK_EQ(roots[2], std::string{"d"}, "第三个名字");

    error.clear();
    PLUGINXX_UI_CHECK(!Expr::parse("", error).valid(), "空表达式是语法错");
    error.clear();
    PLUGINXX_UI_CHECK(!Expr::parse("a @ b", error).valid(), "认不出的字符是语法错");
    PLUGINXX_UI_CHECK(!error.empty(), "语法错要给原因");
}
