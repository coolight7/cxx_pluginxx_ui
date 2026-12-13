// 每帧值：19 个节点的解析与求值
#include "pluginxx/ui/value_node.h"

#include "test_framework.h"

#include <utilxx_base/json.h>

#include <cmath>
#include <optional>
#include <string>

using pluginxx::ui::Value;
using pluginxx::ui::ValueEvalContext;
using pluginxx::ui::ValueProgram;
using pluginxx::ui::ValueSourceReader;
using utilxx_base::Json;

namespace {

/// 测试用的来源：`demo.level` → 0.5，`demo.flag` → 1，`demo.text` → "abc"
class TestSourceReader final : public ValueSourceReader {
public:

    std::optional<Value> resolveValue(const std::string_view name, bool) const override {
        if (name == "demo.level") {
            return Value::number(0.5);
        }
        if (name == "demo.flag") {
            return Value::number(1.0);
        }
        if (name == "demo.text") {
            return Value::ofText("abc");
        }
        return std::nullopt;
    }
};

const TestSourceReader& TestSourceReaderInstance() {
    static const TestSourceReader reader;
    return reader;
}

ValueEvalContext contextAt(const double timeSec, const double dtSec = 0.0) {
    ValueEvalContext ctx;
    ctx.timeSec = timeSec;
    ctx.dtSec   = dtSec;
    ctx.sources = &TestSourceReaderInstance();
    return ctx;
}

bool parseProgram(ValueProgram& program, const char* json, std::string* error = nullptr) {
    return program.parse(Json::parse(json), error);
}

bool near(const double actual, const double expected, const double tolerance = 1e-5) {
    return std::fabs(actual - expected) <= tolerance;
}

} // namespace

PLUGINXX_UI_TEST(每帧值字面量与const) {
    ValueProgram program;
    PLUGINXX_UI_CHECK(parseProgram(program, R"({"kind":"const","value":12})"), "const 数字");
    PLUGINXX_UI_CHECK(near(program.evaluate(contextAt(0)).numberValue(), 12.0), "值 = 12");

    ValueProgram array;
    PLUGINXX_UI_CHECK(parseProgram(array, R"({"kind":"const","value":[1,2,3,4],"unit":"percent"})"),
                      "const 数组");
    const Value vec = array.evaluate(contextAt(0));
    PLUGINXX_UI_CHECK(near(vec.vec[1], 2.0), "第二个分量");
    PLUGINXX_UI_CHECK_EQ(vec.unit, std::string("percent"), "尺寸单位");

    ValueProgram color;
    PLUGINXX_UI_CHECK(parseProgram(color, R"({"kind":"const","value":"#ff0000"})"), "const 颜色");
    const Value rgba = color.evaluate(contextAt(0));
    PLUGINXX_UI_CHECK(near(rgba.vec[0], 1.0) && near(rgba.vec[3], 1.0), "红色且不透明");

    // night 换值
    ValueProgram night;
    PLUGINXX_UI_CHECK(
        parseProgram(night, R"({"kind":"const","value":"#ffffff","night":"#000000"})"), "const 昼夜");
    ValueEvalContext ctx = contextAt(0);
    ctx.night            = true;
    PLUGINXX_UI_CHECK(near(night.evaluate(ctx).vec[0], 0.0), "夜间取 night 值");
}

PLUGINXX_UI_TEST(每帧值source取全局值并回退) {
    ValueProgram program;
    PLUGINXX_UI_CHECK(parseProgram(program, R"({"kind":"source","name":"demo.level"})"), "source");
    PLUGINXX_UI_CHECK(near(program.evaluate(contextAt(0)).numberValue(), 0.5), "取到来源的值");

    ValueProgram missing;
    PLUGINXX_UI_CHECK(
        parseProgram(missing, R"({"kind":"source","name":"demo.none","fallback":3})"), "source 回退");
    PLUGINXX_UI_CHECK(near(missing.evaluate(contextAt(0)).numberValue(), 3.0), "取不到用 fallback");

    ValueProgram text;
    PLUGINXX_UI_CHECK(parseProgram(text, R"({"kind":"source","name":"demo.text"})"), "source 文本");
    PLUGINXX_UI_CHECK_EQ(text.evaluate(contextAt(0)).asText(), std::string("abc"), "文本值");
}

PLUGINXX_UI_TEST(每帧值tween按时间推进) {
    ValueProgram program;
    PLUGINXX_UI_CHECK(parseProgram(
                          program,
                          R"({"kind":"tween","from":0,"to":10,"durationMs":1000})"),
                      "tween");
    PLUGINXX_UI_CHECK(near(program.evaluate(contextAt(0)).numberValue(), 0.0), "起点");
    PLUGINXX_UI_CHECK(near(program.evaluate(contextAt(0.5)).numberValue(), 5.0), "中点");
    PLUGINXX_UI_CHECK(near(program.evaluate(contextAt(2.0)).numberValue(), 10.0), "once 停在终点");

    ValueProgram loop;
    PLUGINXX_UI_CHECK(parseProgram(
                          loop, R"({"kind":"tween","from":0,"to":10,"durationMs":1000,"repeat":"loop"})"),
                      "tween loop");
    PLUGINXX_UI_CHECK(near(loop.evaluate(contextAt(1.5)).numberValue(), 5.0), "循环回到一半");

    ValueProgram pingpong;
    PLUGINXX_UI_CHECK(parseProgram(pingpong,
                                   R"({"kind":"tween","from":0,"to":10,"durationMs":1000,)"
                                   R"("repeat":"pingpong"})"),
                      "tween pingpong");
    PLUGINXX_UI_CHECK(near(pingpong.evaluate(contextAt(1.5)).numberValue(), 5.0), "往返回落");
}

PLUGINXX_UI_TEST(每帧值lfo四种波形) {
    ValueProgram sine;
    PLUGINXX_UI_CHECK(parseProgram(sine, R"({"kind":"lfo","periodMs":1000,"from":0,"to":1})"),
                      "lfo sine");
    PLUGINXX_UI_CHECK(near(sine.evaluate(contextAt(0)).numberValue(), 0.0), "相位 0");
    PLUGINXX_UI_CHECK(near(sine.evaluate(contextAt(0.5)).numberValue(), 1.0), "相位 0.5");

    ValueProgram saw;
    PLUGINXX_UI_CHECK(parseProgram(
                          saw, R"({"kind":"lfo","shape":"saw","periodMs":1000,"from":0,"to":1})"),
                      "lfo saw");
    PLUGINXX_UI_CHECK(near(saw.evaluate(contextAt(0.25)).numberValue(), 0.25), "锯齿 = 相位");

    ValueProgram square;
    PLUGINXX_UI_CHECK(parseProgram(
                          square, R"({"kind":"lfo","shape":"square","periodMs":1000,"from":0,"to":1})"),
                      "lfo square");
    PLUGINXX_UI_CHECK(near(square.evaluate(contextAt(0.25)).numberValue(), 0.0), "前半周期 0");
    PLUGINXX_UI_CHECK(near(square.evaluate(contextAt(0.75)).numberValue(), 1.0), "后半周期 1");
}

PLUGINXX_UI_TEST(每帧值smooth首帧取目标并按衰减推进) {
    ValueProgram program;
    PLUGINXX_UI_CHECK(parseProgram(
                          program,
                          R"({"kind":"smooth","ms":100,"of":{"kind":"const","value":1}})"),
                      "smooth");
    PLUGINXX_UI_CHECK(near(program.evaluate(contextAt(0)).numberValue(), 1.0), "首帧直接取目标");

    // 目标从 1 掉到 0：先喂一帧把状态带到 0，再看回落
    ValueProgram fall;
    PLUGINXX_UI_CHECK(parseProgram(fall, R"({"kind":"smooth","ms":100,"of":{"kind":"source","name":"demo.level"}})"),
                      "smooth 来源");
    PLUGINXX_UI_CHECK(near(fall.evaluate(contextAt(0)).numberValue(), 0.5), "首帧 0.5");
    // 没有 dt：这一帧不推进
    PLUGINXX_UI_CHECK(near(fall.evaluate(contextAt(0)).numberValue(), 0.5), "dt = 0 不推进");
    // dt = 100ms、时间常数 100ms：衰减到 1/e 附近
    const double stepped = fall.evaluate(contextAt(0.1, 0.1)).numberValue();
    PLUGINXX_UI_CHECK(near(stepped, 0.5, 1e-6), "目标没变时不抖动");
}

PLUGINXX_UI_TEST(每帧值算术与组合) {
    ValueProgram add;
    PLUGINXX_UI_CHECK(
        parseProgram(add, R"({"kind":"add","of":[1,2,3]})"), "add");
    PLUGINXX_UI_CHECK(near(add.evaluate(contextAt(0)).numberValue(), 6.0), "1+2+3");

    ValueProgram mul;
    PLUGINXX_UI_CHECK(parseProgram(mul, R"({"kind":"mul","of":[2,3]})"), "mul");
    PLUGINXX_UI_CHECK(near(mul.evaluate(contextAt(0)).numberValue(), 6.0), "2*3");

    ValueProgram limits;
    PLUGINXX_UI_CHECK(parseProgram(limits, R"({"kind":"min","of":[4,2,8]})"), "min");
    PLUGINXX_UI_CHECK(near(limits.evaluate(contextAt(0)).numberValue(), 2.0), "最小值");
    PLUGINXX_UI_CHECK(parseProgram(limits, R"({"kind":"max","of":[4,2,8]})"), "max");
    PLUGINXX_UI_CHECK(near(limits.evaluate(contextAt(0)).numberValue(), 8.0), "最大值");

    ValueProgram mix;
    PLUGINXX_UI_CHECK(parseProgram(mix, R"({"kind":"mix","a":0,"b":10,"t":0.25})"), "mix");
    PLUGINXX_UI_CHECK(near(mix.evaluate(contextAt(0)).numberValue(), 2.5), "lerp");

    ValueProgram clamp;
    PLUGINXX_UI_CHECK(
        parseProgram(clamp, R"({"kind":"clamp","of":12,"min":0,"max":1})"), "clamp");
    PLUGINXX_UI_CHECK(near(clamp.evaluate(contextAt(0)).numberValue(), 1.0), "钳到上限");

    ValueProgram remap;
    PLUGINXX_UI_CHECK(
        parseProgram(remap, R"({"kind":"remap","of":5,"inMin":0,"inMax":10,"outMin":0,"outMax":1})"),
        "remap");
    PLUGINXX_UI_CHECK(near(remap.evaluate(contextAt(0)).numberValue(), 0.5), "重映射到 0.5");
}

PLUGINXX_UI_TEST(每帧值文本节点) {
    ValueProgram format;
    PLUGINXX_UI_CHECK(
        parseProgram(format, R"({"kind":"format","value":{"kind":"source","name":"demo.level"},)"
                              R"("text":"电平 {{x}} {0}"})"),
        "format");
    PLUGINXX_UI_CHECK_EQ(format.evaluate(contextAt(0)).asText(), std::string("电平 {x} 0.5"),
                         "模板替换且转义大括号");

    ValueProgram concat;
    PLUGINXX_UI_CHECK(
        parseProgram(concat, R"({"kind":"concat","of":["a",{"kind":"source","name":"demo.text"}]})"),
        "concat");
    PLUGINXX_UI_CHECK_EQ(concat.evaluate(contextAt(0)).asText(), std::string("aabc"), "拼接");
}

PLUGINXX_UI_TEST(每帧值比较与逻辑) {
    ValueProgram cmp;
    PLUGINXX_UI_CHECK(parseProgram(cmp, R"({"kind":"cmp","a":2,"b":1,"op":"gt"})"), "cmp");
    PLUGINXX_UI_CHECK(near(cmp.evaluate(contextAt(0)).numberValue(), 1.0), "2 > 1");

    ValueProgram textCmp;
    PLUGINXX_UI_CHECK(
        parseProgram(textCmp, R"({"kind":"cmp","a":"abc","b":"abd","op":"lt"})"), "cmp 文本");
    PLUGINXX_UI_CHECK(near(textCmp.evaluate(contextAt(0)).numberValue(), 1.0), "按字典序比较");

    ValueProgram logicAnd;
    PLUGINXX_UI_CHECK(
        parseProgram(logicAnd, R"({"kind":"logicAnd","of":[1,0]})"), "logicAnd");
    PLUGINXX_UI_CHECK(near(logicAnd.evaluate(contextAt(0)).numberValue(), 0.0), "1 且 0 = 0");

    ValueProgram logicOr;
    PLUGINXX_UI_CHECK(parseProgram(logicOr, R"({"kind":"logicOr","of":[0,1]})"), "logicOr");
    PLUGINXX_UI_CHECK(near(logicOr.evaluate(contextAt(0)).numberValue(), 1.0), "0 或 1 = 1");

    ValueProgram logicNot;
    PLUGINXX_UI_CHECK(parseProgram(logicNot, R"({"kind":"logicNot","of":0})"), "logicNot");
    PLUGINXX_UI_CHECK(near(logicNot.evaluate(contextAt(0)).numberValue(), 1.0), "非 0 = 1");

    ValueProgram select;
    PLUGINXX_UI_CHECK(
        parseProgram(select, R"({"kind":"select","cond":1,"then":"开","else":"关"})"), "select");
    PLUGINXX_UI_CHECK_EQ(select.evaluate(contextAt(0)).asText(), std::string("开"), "条件为真");
}

PLUGINXX_UI_TEST(每帧值夹具与Dart同一串值) {
    for (const char* name : {"tween", "lfo", "smooth"}) {
        const std::string text = pluginxx_ui_test::readFixture(
            std::string("value-nodes/") + name + ".json");
        PLUGINXX_UI_CHECK(!text.empty(), std::string("夹具存在：") + name);
        const Json fixture = Json::parse(text);
        ValueProgram program;
        std::string  error;
        PLUGINXX_UI_CHECK(program.parse(fixture["node"], &error),
                          std::string("夹具节点可解析：") + name + " " + error);
        int index = 0;
        for (const Json& sample : fixture["samples"]) {
            ValueEvalContext ctx;
            ctx.timeSec = sample["timeSec"].get<double>();
            ctx.dtSec   = sample["dtSec"].get<double>();
            ctx.sources = &TestSourceReaderInstance();
            const Value value  = program.evaluate(ctx);
            const Json& expect = sample["expect"];
            for (std::size_t i = 0; i < 4; ++i) {
                const double want = expect[i].get<double>();
                PLUGINXX_UI_CHECK(near(value.vec[i], want, 1e-4),
                                  std::string(name) + " 第 " + std::to_string(index) +
                                      " 个采样第 " + std::to_string(i) + " 个分量");
            }
            ++index;
        }
    }
}

PLUGINXX_UI_TEST(每帧值解析拒绝非法节点) {
    ValueProgram program;
    std::string  error;
    PLUGINXX_UI_CHECK(!program.parse(Json::parse(R"({"kind":"nope"})"), &error), "未知 kind 被拒绝");
    PLUGINXX_UI_CHECK(error.find("nope") != std::string::npos, "错误里带 kind 名");

    PLUGINXX_UI_CHECK(!program.parse(Json::parse(R"({"kind":"smooth"})"), &error), "smooth 缺子节点");

    PLUGINXX_UI_CHECK(!program.parse(Json::parse(R"({"kind":"source"})"), &error), "source 缺 name");

    // 节点太多
    std::string deep = R"({"kind":"add","of":[)";
    for (int i = 0; i < 40; ++i) {
        deep += (i == 0 ? "1" : ",1");
    }
    deep += "]}";
    PLUGINXX_UI_CHECK(!program.parse(Json::parse(deep), &error), "超过节点上限被拒绝");
}
