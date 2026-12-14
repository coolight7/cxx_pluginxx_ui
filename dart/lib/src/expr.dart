// 绑定表达式：解析与求值
//
// 界面描述里的属性可以写成 `{"$bind": "<表达式>"}`。表达式只读广播值，不访问文件、
// 环境变量或网络，也不调脚本引擎 —— 语法固定、求值有上限（见 [uiExprMaxNodes]）。
//
// 与 C++ 的 `include/pluginxx/ui/expr.h` 是同一套语法与求值规则，两端跑同一份夹具
// （`fixtures/bind-expr.json`）。改这里时先改夹具，两边一起过。
//
// 语法（优先级从低到高）：
// ```
// expr    := or
// or      := and ("||" and)*
// and     := equal ("&&" equal)*
// equal   := compare (("==" | "!=") compare)*
// compare := additive (("<" | "<=" | ">" | ">=") additive)*
// additive := multiplicative (("+" | "-") multiplicative)*
// multiplicative := unary (("*" | "/" | "%") unary)*
// unary   := ("!" | "-") unary | postfix
// postfix := primary ("." name | "[" expr "]")*
// primary := "true" | "false" | "null" | number | string | name | call | "(" expr ")"
// call    := name "(" (expr ("," expr)*)? ")"
// ```
// 取值：对象按名字、数组按下标；取不到给 null。真值：null / false / 0 / 空串 /
// 空数组 / 空对象为假，其余为真。比较对 null 一律为假（`== null` / `!= null` 除外）。
//
// 函数：`len(x)`、`lookup(list, "键", 值)`、`coalesce(a, b, …)`、`str(x)`、
// `num(x)`、`contains(text, 子串)`、`has(obj, "键")`。
//
// 不可变：解析出的 [UiExpr] 只读，可以在多处共用。
import 'dart:convert' show utf8;

/// 表达式里的值的形态
enum UiExprKind {
  /// 没有值（`null`）
  nullValue,

  /// 真 / 假
  boolean,

  /// 数字（统一按双精度）
  number,

  /// 文本
  string,

  /// 数组
  array,

  /// 对象（成员的顺序保留）
  object,
}

/// 表达式里能引用的值（JSON 的子集）
///
/// 数字统一按双精度保存：JSON 里的整数读进来也是 `3.0`，写回 JSON 时是整数就写整数。
class UiExprValue {
  const UiExprValue._(this.kind, this._data);

  /// 空值
  const UiExprValue.nullValue() : this._(UiExprKind.nullValue, null);

  /// 布尔值
  const UiExprValue.ofBool(bool value) : this._(UiExprKind.boolean, value);

  /// 数字
  const UiExprValue.ofNumber(double value) : this._(UiExprKind.number, value);

  /// 文本
  const UiExprValue.ofString(String value) : this._(UiExprKind.string, value);

  /// 数组
  UiExprValue.ofArray(List<UiExprValue> items)
    : this._(UiExprKind.array, List<UiExprValue>.unmodifiable(items));

  /// 对象（成员的顺序保留）
  UiExprValue.ofObject(Map<String, UiExprValue> members)
    : this._(UiExprKind.object, Map<String, UiExprValue>.unmodifiable(members));

  /// 从 JSON 构造（数组与对象递归转换）
  factory UiExprValue.fromJson(Object? json) {
    if (json is bool) {
      return UiExprValue.ofBool(json);
    }
    if (json is num) {
      return UiExprValue.ofNumber(json.toDouble());
    }
    if (json is String) {
      return UiExprValue.ofString(json);
    }
    if (json is List) {
      return UiExprValue.ofArray(<UiExprValue>[
        for (final Object? item in json) UiExprValue.fromJson(item),
      ]);
    }
    if (json is Map) {
      final Map<String, UiExprValue> members = <String, UiExprValue>{};
      for (final MapEntry<Object?, Object?> entry in json.entries) {
        members['${entry.key}'] = UiExprValue.fromJson(entry.value);
      }
      return UiExprValue.ofObject(members);
    }
    return const UiExprValue.nullValue();
  }

  /// 形态
  final UiExprKind kind;

  /// 具体内容（按 [kind] 解释）
  final Object? _data;

  /// 是不是空值
  bool get isNull => kind == UiExprKind.nullValue;

  /// 布尔值（不是布尔时给 false）
  bool get asBool => kind == UiExprKind.boolean && _data == true;

  /// 数字（不是数字时给 0）
  double get asNumber => kind == UiExprKind.number ? _data! as double : 0.0;

  /// 文本（不是文本时给空串）
  String get asString => kind == UiExprKind.string ? _data! as String : '';

  /// 数组元素（不是数组时给空）
  List<UiExprValue> get items =>
      kind == UiExprKind.array
      ? _data! as List<UiExprValue>
      : const <UiExprValue>[];

  /// 对象成员（不是对象时给空）
  Map<String, UiExprValue> get members =>
      kind == UiExprKind.object
      ? _data! as Map<String, UiExprValue>
      : const <String, UiExprValue>{};

  /// 真值判定（见文件头说明）
  bool get truthy {
    switch (kind) {
      case UiExprKind.nullValue:
        return false;
      case UiExprKind.boolean:
        return _data == true;
      case UiExprKind.number:
        return (_data! as double) != 0.0;
      case UiExprKind.string:
        return (_data! as String).isNotEmpty;
      case UiExprKind.array:
        return (_data! as List<UiExprValue>).isNotEmpty;
      case UiExprKind.object:
        return (_data! as Map<String, UiExprValue>).isNotEmpty;
    }
  }

  /// 取成员；取不到给 null
  UiExprValue at(String key) => members[key] ?? const UiExprValue.nullValue();

  /// 取下标；取不到给 null
  UiExprValue atIndex(int index) {
    final List<UiExprValue> list = items;
    if (index < 0 || index >= list.length) {
      return const UiExprValue.nullValue();
    }
    return list[index];
  }

  /// 转回 JSON（[UiExprValue.fromJson] 的反向：数组与对象递归转换）
  Object? toJson() {
    switch (kind) {
      case UiExprKind.nullValue:
        return null;
      case UiExprKind.boolean:
        return _data;
      case UiExprKind.number:
        final double value = _data! as double;
        // 整数写成整数：`3.0` → `3`，避免下游把尺寸 / 计数当成小数
        if (value.isFinite &&
            value == value.roundToDouble() &&
            value.abs() < 1e15) {
          return value.toInt();
        }
        return value;
      case UiExprKind.string:
        return _data;
      case UiExprKind.array:
        return <Object?>[for (final UiExprValue item in items) item.toJson()];
      case UiExprKind.object:
        final Map<String, Object?> out = <String, Object?>{};
        for (final MapEntry<String, UiExprValue> entry in members.entries) {
          out[entry.key] = entry.value.toJson();
        }
        return out;
    }
  }

  @override
  String toString() => 'UiExprValue(${kind.name}: $_data)';
}

/// 语法树节点数上限（防止超长表达式）
const int uiExprMaxNodes = 512;

/// 求值时最多访问多少个节点（防止极端表达式占住线程）
const int _uiExprMaxVisits = 100000;

enum _NodeKind { literal, variable, field, indexInto, unary, binary, call }

/// 语法树节点
class _Node {
  _Node(
    this.kind, {
    this.name = '',
    this.literal = const UiExprValue.nullValue(),
  });

  final _NodeKind kind;

  /// Var 名 / 运算符 / 函数名 / 字段名
  final String name;
  final UiExprValue literal;
  final List<_Node> args = <_Node>[];
}

/* ==================== 词法 ==================== */

enum _Tok { end, number, string, name, punct }

class _Token {
  _Tok kind = _Tok.end;

  /// Name / Punct 原文
  String text = '';
  double number = 0.0;

  /// 已解转义的文本
  String string = '';

  /// 起始下标（报错用）
  int pos = 0;
}

/// 词法分析：一次读一个记号
class _Lexer {
  _Lexer(this._text);

  final String _text;
  int _pos = 0;

  /// 读下一个记号；失败返回 false 并把原因写进 [error]
  bool next(_Token out, StringBuffer error) {
    _skipSpace();
    out.pos = _pos;
    if (_pos >= _text.length) {
      out.kind = _Tok.end;
      return true;
    }
    final String c = _text[_pos];
    if (_isDigit(c) ||
        (c == '.' && _pos + 1 < _text.length && _isDigit(_text[_pos + 1]))) {
      return _readNumber(out, error);
    }
    if (c == '"' || c == "'") {
      return _readString(out, error);
    }
    if (_isNameStart(c)) {
      final int begin = _pos;
      while (_pos < _text.length) {
        final String ch = _text[_pos];
        if (_isNameStart(ch) || _isDigit(ch)) {
          _pos += 1;
        } else {
          break;
        }
      }
      out.kind = _Tok.name;
      out.text = _text.substring(begin, _pos);
      return true;
    }
    // 双字符运算符优先
    if (_pos + 1 < _text.length) {
      final String two = _text.substring(_pos, _pos + 2);
      if (two == '&&' ||
          two == '||' ||
          two == '==' ||
          two == '!=' ||
          two == '<=' ||
          two == '>=') {
        out.kind = _Tok.punct;
        out.text = two;
        _pos += 2;
        return true;
      }
    }
    if ('()[].,!<>+-*/%'.contains(c)) {
      out.kind = _Tok.punct;
      out.text = c;
      _pos += 1;
      return true;
    }
    error.write("表达式里有不认识的字符 '$c'");
    return false;
  }

  static bool _isDigit(String c) {
    final int code = c.codeUnitAt(0);
    return code >= 0x30 && code <= 0x39;
  }

  static bool _isNameStart(String c) {
    final int code = c.codeUnitAt(0);
    return (code >= 0x41 && code <= 0x5A) ||
        (code >= 0x61 && code <= 0x7A) ||
        c == '_';
  }

  void _skipSpace() {
    while (_pos < _text.length) {
      final String c = _text[_pos];
      if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
        _pos += 1;
      } else {
        break;
      }
    }
  }

  bool _readNumber(_Token out, StringBuffer error) {
    final int begin = _pos;
    bool seenDot = false;
    while (_pos < _text.length) {
      final String c = _text[_pos];
      if (_isDigit(c)) {
        _pos += 1;
      } else if (c == '.' && !seenDot) {
        seenDot = true;
        _pos += 1;
      } else if ((c == 'e' || c == 'E') && _pos + 1 < _text.length) {
        _pos += 1;
        if (_text[_pos] == '+' || _text[_pos] == '-') {
          _pos += 1;
        }
      } else {
        break;
      }
    }
    final String text = _text.substring(begin, _pos);
    final double? value = double.tryParse(text);
    if (null == value) {
      error.write('表达式里的数字不合法: $text');
      return false;
    }
    out.kind = _Tok.number;
    out.number = value;
    return true;
  }

  bool _readString(_Token out, StringBuffer error) {
    final String quote = _text[_pos];
    _pos += 1;
    final StringBuffer value = StringBuffer();
    while (_pos < _text.length) {
      final String c = _text[_pos];
      _pos += 1;
      if (c == quote) {
        out.kind = _Tok.string;
        out.string = value.toString();
        return true;
      }
      if (c != '\\') {
        value.write(c);
        continue;
      }
      if (_pos >= _text.length) {
        break;
      }
      final String escape = _text[_pos];
      _pos += 1;
      switch (escape) {
        case 'n':
          value.write('\n');
        case 't':
          value.write('\t');
        case 'r':
          value.write('\r');
        case '\\':
          value.write('\\');
        case '"':
          value.write('"');
        case "'":
          value.write("'");
        case 'u':
          value.writeCharCode(_readHex4());
        default:
          value.write(escape);
      }
    }
    error.write('表达式里的字符串没有结束引号');
    return false;
  }

  /// 读 `\uXXXX` 的四位十六进制（不足四位就按已读到的算）
  int _readHex4() {
    int value = 0;
    for (int i = 0; i < 4 && _pos < _text.length; ++i) {
      final int code = _text.codeUnitAt(_pos);
      int digit;
      if (code >= 0x30 && code <= 0x39) {
        digit = code - 0x30;
      } else if (code >= 0x61 && code <= 0x66) {
        digit = code - 0x61 + 10;
      } else if (code >= 0x41 && code <= 0x46) {
        digit = code - 0x41 + 10;
      } else {
        break;
      }
      value = value * 16 + digit;
      _pos += 1;
    }
    return value;
  }
}

/* ==================== 语法 ==================== */

/// 递归下降解析：按文件头的语法表一层层往下
class _Parser {
  _Parser(String text) : _lexer = _Lexer(text);

  final _Lexer _lexer;

  _Token _token = _Token();
  int _nodes = 0;
  StringBuffer _error = StringBuffer();

  /// 解析一段表达式；失败时返回 null，原因写进 [error]
  _Node? parse(StringBuffer error) {
    _error = error;
    if (!_advance()) {
      return null;
    }
    final _Node? root = _parseOr();
    if (null == root) {
      return null;
    }
    if (_token.kind != _Tok.end) {
      error.write("表达式在 '${_token.text}' 处多余");
      return null;
    }
    return root;
  }

  bool _advance() {
    final _Token next = _Token();
    if (!_lexer.next(next, _error)) {
      return false;
    }
    _token = next;
    return true;
  }

  _Node? _make(_NodeKind kind, {String name = '', UiExprValue? literal}) {
    if (_nodes >= uiExprMaxNodes) {
      _error.write('表达式太长');
      return null;
    }
    _nodes += 1;
    return _Node(
      kind,
      name: name,
      literal: literal ?? const UiExprValue.nullValue(),
    );
  }

  /// 左结合的二元运算
  _Node? _binary(_Node? Function() next, bool Function(String op) accepts) {
    _Node? left = next();
    while (left != null &&
        _token.kind == _Tok.punct &&
        accepts(_token.text)) {
      final String op = _token.text;
      if (!_advance()) {
        return null;
      }
      final _Node? right = next();
      if (null == right) {
        return null;
      }
      final _Node? node = _make(_NodeKind.binary, name: op);
      if (null == node) {
        return null;
      }
      node.args.add(left);
      node.args.add(right);
      left = node;
    }
    return left;
  }

  _Node? _parseOr() => _binary(_parseAnd, (String op) => op == '||');

  _Node? _parseAnd() => _binary(_parseEquality, (String op) => op == '&&');

  _Node? _parseEquality() =>
      _binary(_parseRelational, (String op) => op == '==' || op == '!=');

  _Node? _parseRelational() => _binary(
    _parseAdditive,
    (String op) => op == '<' || op == '<=' || op == '>' || op == '>=',
  );

  _Node? _parseAdditive() =>
      _binary(_parseMultiplicative, (String op) => op == '+' || op == '-');

  _Node? _parseMultiplicative() => _binary(
    _parseUnary,
    (String op) => op == '*' || op == '/' || op == '%',
  );

  _Node? _parseUnary() {
    if (_token.kind == _Tok.punct &&
        (_token.text == '!' || _token.text == '-')) {
      final String op = _token.text;
      if (!_advance()) {
        return null;
      }
      final _Node? operand = _parseUnary();
      if (null == operand) {
        return null;
      }
      final _Node? node = _make(_NodeKind.unary, name: op);
      if (null == node) {
        return null;
      }
      node.args.add(operand);
      return node;
    }
    return _parsePostfix();
  }

  _Node? _parsePostfix() {
    _Node? value = _parsePrimary();
    while (value != null) {
      if (_token.kind == _Tok.punct && _token.text == '.') {
        if (!_advance()) {
          return null;
        }
        if (_token.kind != _Tok.name) {
          _error.write("表达式的 '.' 后面要跟字段名");
          return null;
        }
        final _Node? node = _make(_NodeKind.field, name: _token.text);
        if (null == node) {
          return null;
        }
        node.args.add(value);
        value = node;
        if (!_advance()) {
          return null;
        }
        continue;
      }
      if (_token.kind == _Tok.punct && _token.text == '[') {
        if (!_advance()) {
          return null;
        }
        final _Node? index = _parseOr();
        if (null == index) {
          return null;
        }
        if (_token.kind != _Tok.punct || _token.text != ']') {
          _error.write("表达式少了 ']'");
          return null;
        }
        final _Node? node = _make(_NodeKind.indexInto);
        if (null == node) {
          return null;
        }
        node.args.add(value);
        node.args.add(index);
        value = node;
        if (!_advance()) {
          return null;
        }
        continue;
      }
      break;
    }
    return value;
  }

  _Node? _parsePrimary() {
    if (_token.kind == _Tok.number) {
      final _Node? node = _make(
        _NodeKind.literal,
        literal: UiExprValue.ofNumber(_token.number),
      );
      if (null == node) {
        return null;
      }
      if (!_advance()) {
        return null;
      }
      return node;
    }
    if (_token.kind == _Tok.string) {
      final _Node? node = _make(
        _NodeKind.literal,
        literal: UiExprValue.ofString(_token.string),
      );
      if (null == node) {
        return null;
      }
      if (!_advance()) {
        return null;
      }
      return node;
    }
    if (_token.kind == _Tok.name) {
      final String name = _token.text;
      if (!_advance()) {
        return null;
      }
      // 函数调用
      if (_token.kind == _Tok.punct && _token.text == '(') {
        final _Node? call = _make(_NodeKind.call, name: name);
        if (null == call) {
          return null;
        }
        if (!_advance()) {
          return null;
        }
        if (_token.kind == _Tok.punct && _token.text == ')') {
          if (!_advance()) {
            return null;
          }
          return call;
        }
        for (;;) {
          final _Node? arg = _parseOr();
          if (null == arg) {
            return null;
          }
          call.args.add(arg);
          if (_token.kind == _Tok.punct && _token.text == ',') {
            if (!_advance()) {
              return null;
            }
            continue;
          }
          if (_token.kind == _Tok.punct && _token.text == ')') {
            if (!_advance()) {
              return null;
            }
            break;
          }
          _error.write("表达式的函数参数少了 ')'");
          return null;
        }
        return call;
      }
      if (name == 'true' || name == 'false' || name == 'null') {
        final UiExprValue literal = name == 'true'
            ? const UiExprValue.ofBool(true)
            : name == 'false'
            ? const UiExprValue.ofBool(false)
            : const UiExprValue.nullValue();
        return _make(_NodeKind.literal, literal: literal);
      }
      return _make(_NodeKind.variable, name: name);
    }
    if (_token.kind == _Tok.punct && _token.text == '(') {
      if (!_advance()) {
        return null;
      }
      final _Node? inner = _parseOr();
      if (null == inner) {
        return null;
      }
      if (_token.kind != _Tok.punct || _token.text != ')') {
        _error.write("表达式少了 ')'");
        return null;
      }
      if (!_advance()) {
        return null;
      }
      return inner;
    }
    _error.write('表达式缺少数值或名字');
    return null;
  }
}

/* ==================== 求值 ==================== */

/// 数字转文本（整数不带小数点，其余按 6 位有效数字）
String _numberText(double value) {
  if (value.isFinite && value == value.roundToDouble() && value.abs() < 1e15) {
    return value.toInt().toString();
  }
  final String text = value.toStringAsPrecision(6);
  if (!text.contains('.') || text.contains('e') || text.contains('E')) {
    return text;
  }
  // 去掉小数末尾的 0（`1.50000` → `1.5`）
  int end = text.length;
  while (end > 0 && text[end - 1] == '0') {
    end -= 1;
  }
  if (end > 0 && text[end - 1] == '.') {
    end -= 1;
  }
  return text.substring(0, end);
}

/// 求值时把值当成文本（数组与对象给空串）
String _textOf(UiExprValue value) {
  switch (value.kind) {
    case UiExprKind.string:
      return value.asString;
    case UiExprKind.number:
      return _numberText(value.asNumber);
    case UiExprKind.boolean:
      return value.asBool ? 'true' : 'false';
    case UiExprKind.nullValue:
    case UiExprKind.array:
    case UiExprKind.object:
      return '';
  }
}

/// 按 UTF-8 字节序比较两段文本（与 C++ 侧 `std::string::compare` 一致）
int _compareText(String a, String b) {
  final List<int> left = utf8.encode(a);
  final List<int> right = utf8.encode(b);
  final int shared = left.length < right.length ? left.length : right.length;
  for (int i = 0; i < shared; ++i) {
    if (left[i] != right[i]) {
      return left[i] < right[i] ? -1 : 1;
    }
  }
  // 前缀相同：短的算小
  return left.length == right.length ? 0 : (left.length < right.length ? -1 : 1);
}
bool _equals(UiExprValue a, UiExprValue b) {  if (a.isNull || b.isNull) {
    return a.isNull && b.isNull;
  }
  if (a.kind == UiExprKind.number && b.kind == UiExprKind.number) {
    return a.asNumber == b.asNumber;
  }
  if (a.kind == UiExprKind.boolean && b.kind == UiExprKind.boolean) {
    return a.asBool == b.asBool;
  }
  if (a.kind == UiExprKind.string && b.kind == UiExprKind.string) {
    return a.asString == b.asString;
  }
  return false;
}

/// 按一棵语法树求值
class _Evaluator {
  _Evaluator(this._vars);

  final Map<String, UiExprValue> _vars;
  int _visited = 0;

  UiExprValue eval(_Node node) {
    _visited += 1;
    if (_visited > _uiExprMaxVisits) {
      return const UiExprValue.nullValue();
    }
    switch (node.kind) {
      case _NodeKind.literal:
        return node.literal;
      case _NodeKind.variable:
        return _vars[node.name] ?? const UiExprValue.nullValue();
      case _NodeKind.field:
        return eval(node.args[0]).at(node.name);
      case _NodeKind.indexInto:
        return _index(node);
      case _NodeKind.unary:
        return _unary(node);
      case _NodeKind.binary:
        return _binary(node);
      case _NodeKind.call:
        return _call(node);
    }
  }

  UiExprValue _index(_Node node) {
    final UiExprValue base = eval(node.args[0]);
    final UiExprValue index = eval(node.args[1]);
    if (base.kind == UiExprKind.array) {
      if (index.kind == UiExprKind.number) {
        final double raw = index.asNumber;
        if (raw < 0) {
          return const UiExprValue.nullValue();
        }
        return base.atIndex(raw.toInt());
      }
      if (index.kind == UiExprKind.string) {
        return base.at(index.asString);
      }
      return const UiExprValue.nullValue();
    }
    if (index.kind == UiExprKind.string) {
      return base.at(index.asString);
    }
    return const UiExprValue.nullValue();
  }

  UiExprValue _unary(_Node node) {
    final UiExprValue value = eval(node.args[0]);
    if (node.name == '!') {
      return UiExprValue.ofBool(!value.truthy);
    }
    if (node.name == '-') {
      return UiExprValue.ofNumber(-value.asNumber);
    }
    return const UiExprValue.nullValue();
  }

  UiExprValue _binary(_Node node) {
    final String op = node.name;
    if (op == '&&') {
      if (!eval(node.args[0]).truthy) {
        return const UiExprValue.ofBool(false);
      }
      return UiExprValue.ofBool(eval(node.args[1]).truthy);
    }
    if (op == '||') {
      if (eval(node.args[0]).truthy) {
        return const UiExprValue.ofBool(true);
      }
      return UiExprValue.ofBool(eval(node.args[1]).truthy);
    }
    final UiExprValue left = eval(node.args[0]);
    final UiExprValue right = eval(node.args[1]);
    if (op == '==') {
      return UiExprValue.ofBool(_equals(left, right));
    }
    if (op == '!=') {
      return UiExprValue.ofBool(!_equals(left, right));
    }
    if (op == '<' || op == '<=' || op == '>' || op == '>=') {
      double a = 0.0;
      double b = 0.0;
      if (left.kind == UiExprKind.number && right.kind == UiExprKind.number) {
        a = left.asNumber;
        b = right.asNumber;
      } else if (left.kind == UiExprKind.string &&
          right.kind == UiExprKind.string) {
        // 字符串按 UTF-8 字节序比较（与 C++ 侧一致）：结果折算成 -1 / 0 / 1
        a = _compareText(left.asString, right.asString).toDouble();
        b = 0.0;
      } else {
        return const UiExprValue.ofBool(false);
      }
      if (op == '<') {
        return UiExprValue.ofBool(a < b);
      }
      if (op == '<=') {
        return UiExprValue.ofBool(a <= b);
      }
      if (op == '>') {
        return UiExprValue.ofBool(a > b);
      }
      return UiExprValue.ofBool(a >= b);
    }
    if (op == '+') {
      // 任一边是文本就按文本拼接
      if (left.kind == UiExprKind.string || right.kind == UiExprKind.string) {
        return UiExprValue.ofString(_textOf(left) + _textOf(right));
      }
      return UiExprValue.ofNumber(left.asNumber + right.asNumber);
    }
    if (op == '-') {
      return UiExprValue.ofNumber(left.asNumber - right.asNumber);
    }
    if (op == '*') {
      return UiExprValue.ofNumber(left.asNumber * right.asNumber);
    }
    if (op == '/') {
      final double divisor = right.asNumber;
      if (divisor == 0.0) {
        return const UiExprValue.nullValue();
      }
      return UiExprValue.ofNumber(left.asNumber / divisor);
    }
    if (op == '%') {
      final double divisor = right.asNumber;
      if (divisor == 0.0) {
        return const UiExprValue.nullValue();
      }
      return UiExprValue.ofNumber(left.asNumber % divisor);
    }
    return const UiExprValue.nullValue();
  }

  UiExprValue _call(_Node node) {
    final String name = node.name;
    if (name == 'len') {
      if (node.args.length != 1) {
        return const UiExprValue.nullValue();
      }
      final UiExprValue value = eval(node.args[0]);
      switch (value.kind) {
        case UiExprKind.string:
          // 与 C++ 侧一致：按 UTF-8 字节数
          return UiExprValue.ofNumber(
            utf8.encode(value.asString).length.toDouble(),
          );
        case UiExprKind.array:
          return UiExprValue.ofNumber(value.items.length.toDouble());
        case UiExprKind.object:
          return UiExprValue.ofNumber(value.members.length.toDouble());
        default:
          return const UiExprValue.ofNumber(0.0);
      }
    }
    if (name == 'lookup') {
      if (node.args.length != 3) {
        return const UiExprValue.nullValue();
      }
      final UiExprValue list = eval(node.args[0]);
      final UiExprValue key = eval(node.args[1]);
      final UiExprValue want = eval(node.args[2]);
      if (list.kind != UiExprKind.array || key.kind != UiExprKind.string) {
        return const UiExprValue.nullValue();
      }
      for (final UiExprValue item in list.items) {
        if (_equals(item.at(key.asString), want)) {
          return item;
        }
      }
      return const UiExprValue.nullValue();
    }
    if (name == 'coalesce') {
      for (final _Node arg in node.args) {
        final UiExprValue value = eval(arg);
        if (!value.isNull) {
          return value;
        }
      }
      return const UiExprValue.nullValue();
    }
    if (name == 'str') {
      if (node.args.length != 1) {
        return const UiExprValue.nullValue();
      }
      return UiExprValue.ofString(_textOf(eval(node.args[0])));
    }
    if (name == 'num') {
      if (node.args.length != 1) {
        return const UiExprValue.ofNumber(0.0);
      }
      final UiExprValue value = eval(node.args[0]);
      if (value.kind == UiExprKind.number) {
        return value;
      }
      if (value.kind == UiExprKind.string) {
        final double? parsed = double.tryParse(value.asString);
        return UiExprValue.ofNumber(parsed ?? 0.0);
      }
      if (value.kind == UiExprKind.boolean) {
        return UiExprValue.ofNumber(value.asBool ? 1.0 : 0.0);
      }
      return const UiExprValue.ofNumber(0.0);
    }
    if (name == 'contains') {
      if (node.args.length != 2) {
        return const UiExprValue.ofBool(false);
      }
      final UiExprValue text = eval(node.args[0]);
      final UiExprValue sub = eval(node.args[1]);
      if (text.kind != UiExprKind.string) {
        return const UiExprValue.ofBool(false);
      }
      return UiExprValue.ofBool(text.asString.contains(_textOf(sub)));
    }
    if (name == 'has') {
      if (node.args.length != 2) {
        return const UiExprValue.ofBool(false);
      }
      final UiExprValue object = eval(node.args[0]);
      final UiExprValue key = eval(node.args[1]);
      if (object.kind != UiExprKind.object || key.kind != UiExprKind.string) {
        return const UiExprValue.ofBool(false);
      }
      return UiExprValue.ofBool(!object.at(key.asString).isNull);
    }
    return const UiExprValue.nullValue();
  }
}

/// 收集表达式里引用的顶层名字
void _collectRoots(_Node node, List<String> out) {
  if (node.kind == _NodeKind.variable) {
    out.add(node.name);
  }
  for (final _Node child in node.args) {
    _collectRoots(child, out);
  }
}

/// 解析后的表达式（不可变，可共用）
///
/// 语法错的表达式 [valid] 为 false、求值恒为 null —— 调用方据此决定要不要提示。
class UiExpr {
  const UiExpr._(this._root, this._roots);

  /// 解析一段表达式
  ///
  /// [onError] 收到语法错误的原因（可选）；解析失败时返回的表达式 [valid] 为 false。
  static UiExpr parse(String text, {void Function(String error)? onError}) {
    final StringBuffer error = StringBuffer();
    final _Node? root = _Parser(text).parse(error);
    if (null == root) {
      onError?.call(error.toString());
      return const UiExpr._(null, <String>[]);
    }
    final List<String> roots = <String>[];
    _collectRoots(root, roots);
    roots.sort();
    final List<String> unique = <String>[];
    for (final String name in roots) {
      if (unique.isEmpty || unique.last != name) {
        unique.add(name);
      }
    }
    return UiExpr._(root, List<String>.unmodifiable(unique));
  }

  final _Node? _root;
  final List<String> _roots;

  /// 语法对不对
  bool get valid => null != _root;

  /// 引用了哪些顶层名字（已排序去重）
  List<String> get rootNames => _roots;

  /// 求值；[vars] 是表达式里可直接使用的名字
  UiExprValue evalValues(Map<String, UiExprValue> vars) {
    final _Node? root = _root;
    if (null == root) {
      return const UiExprValue.nullValue();
    }
    return _Evaluator(vars).eval(root);
  }

  /// 求值；[vars] 按 JSON 形态给（方便调用方直接传广播值）
  UiExprValue eval(Map<String, Object?> vars) {
    final Map<String, UiExprValue> converted = <String, UiExprValue>{};
    for (final MapEntry<String, Object?> entry in vars.entries) {
      converted[entry.key] = UiExprValue.fromJson(entry.value);
    }
    return evalValues(converted);
  }
}
