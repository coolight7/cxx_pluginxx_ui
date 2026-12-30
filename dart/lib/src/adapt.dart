// 降级适配：规范模型 + 客户端能力 → 客户端能渲染的模型（Dart 绑定）
//
// 规则表来自生成的 adapt_rules.g.dart（源：schema/ui.def.json 的 adapt 段）；
// 保证适配结果只包含客户端声明支持的组件，最多降到 Text。
import 'capabilities.dart';
import 'client.dart';
import 'gen/adapt_rules.g.dart';
import 'model.dart';
import 'plain_text.dart';

/// 适配过程中的说明（客户端记日志）
class AdaptReport {
  final List<String> notes = <String>[];

  void note(String message) => notes.add(message);
}

const int _maxAdaptDepth = 16;

String _clampBytes(String text, int maxBytes) {
  if (maxBytes <= 0 || text.length <= maxBytes) {
    return text;
  }
  int cut = maxBytes;
  if (cut > 0 && cut < text.length) {
    final int unit = text.codeUnitAt(cut);
    if (unit >= 0xDC00 && unit <= 0xDFFF) {
      cut -= 1;
    }
  }
  return text.substring(0, cut);
}

TextItem _makeText(String text, {bool mono = false, String textType = 'body', String color = 'normal', UiAction? action}) =>
    TextItem(
      text: TextValue.of(text),
      mono: mono,
      type: textType,
      color: color,
      action: action,
    );

/// 一个块的语义色（没有 color 字段的块按 `normal`）
String _colorOf(ItemData item) => switch (item) {
      TextItem t => t.color,
      ButtonItem b => b.color,
      SpinnerItem s => s.color,
      ProgressItem p => p.color,
      BadgeItem b => b.color,
      IconItem i => i.color,
      SparklineItem s => s.color,
      _ => 'normal',
    };

/// 一个块的 `title`（没有这个字段的块是空文本）
TextValue _titleOf(ItemData item) => switch (item) {
      BlockItem b => b.title,
      CollapseItem c => c.title,
      _ => TextValue.empty,
    };

/// 能力相关的取值调整：percent 不支持 → 内容尺寸；aspect 不支持 → 忽略比例
///
/// 字段是 `final`：每改一次换一份副本（两项要依次生效：先 percent 再 aspect）。
ItemData _applyCapabilityAdjust(ItemData item, PluginCapabilities caps) {
  SizeValue fix(SizeValue value) => value.isPercent ? SizeValue.autoValue : value;
  ItemData out = item;
  if (!caps.percent) {
    final ItemData src = out;
    out = switch (src) {
      GapItem g => g.copyWith(size: fix(g.size)),
      ButtonItem b => b.copyWith(size: fix(b.size)),
      IconItem i => i.copyWith(size: fix(i.size)),
      RowItem r => r.copyWith(gap: fix(r.gap)),
      ColumnItem c => c.copyWith(gap: fix(c.gap)),
      SizedBoxItem s => s.copyWith(width: fix(s.width), height: fix(s.height)),
      KVItem k => k.copyWith(keyWidth: fix(k.keyWidth)),
      ProgressItem p => p.copyWith(width: fix(p.width)),
      ImageItem i => i.copyWith(width: fix(i.width), height: fix(i.height)),
      ListViewBaseItem l => l.copyWith(height: fix(l.height)),
      ListViewItem l => l.copyWith(height: fix(l.height)),
      _ => src,
    };
  }
  if (!caps.aspect) {
    final ItemData src = out;
    out = switch (src) {
      SizedBoxItem s => s.copyWith(aspect: 0),
      ImageItem i => i.copyWith(aspect: 0),
      _ => src,
    };
  }
  return out;
}

ItemData _degradeToText(ItemData source, String text,
        {bool mono = false, String textType = 'body', String color = 'normal'}) =>
    _makeText(text, mono: mono, textType: textType, color: color, action: source.action);

/// `flatten` 要展开的子块
///
/// 容器的子块一般放在 [ItemData.children]；客户端块可以声明 `flattenFrom`（例如把两套内容放在
/// 不同字段里的块，降级时展开其中一套）。
List<ItemData> _flattenChildrenOf(ItemData item) {
  if (item is ClientItem) {
    final ClientBlockMeta? meta = installedClientDefinition?.metaOf(item.kind);
    if (null != meta && meta.flattenFrom.isNotEmpty) {
      return item.clientBlocks(meta.flattenFrom);
    }
  }
  return item.children;
}

/// 列表项里的自定义块（过一遍适配，保持列表项其它字段不变）
List<ListItem> _adaptListItems(
  List<ListItem> items,
  List<ItemData> Function(List<ItemData> blocks) adaptAll,
) =>
    <ListItem>[
      for (final ListItem item in items)
        item.custom.isEmpty
            ? item
            : ListItem(
                id: item.id,
                title: item.title,
                subtitle: item.subtitle,
                trailing: item.trailing,
                image: item.image,
                icon: item.icon,
                color: item.color,
                selected: item.selected,
                path: item.path,
                isDir: item.isDir,
                data: item.data,
                custom: adaptAll(item.custom),
                action: item.action,
              ),
    ];

/// 除了 `children` 之外还装着块的地方：客户端块的字段容器与列表项的 `custom`
///
/// 它们是**块**（不是列表数据），所以同样要过适配：不支持的组件在那里也要按规则降级
/// （否则只会在客户端里静默消失，也不会出现在 `AdaptReport` 里）。
/// 改了哪些字段就返回一份换过字段的副本（字段是 `final`，不原地改）。
ItemData _adaptNestedBlocks(
  ItemData node,
  PluginCapabilities caps,
  AdaptReport? report,
  int depth,
) {
  List<ItemData> adaptAll(List<ItemData> blocks) =>
      blocks.isEmpty ? blocks : _adaptList(blocks, caps, report, depth);

  // 客户端块：容器里的子块（字段名由客户端定义，这里不按名字白名单）
  if (node is ClientItem && node.client.isNotEmpty) {
    Map<String, Object?>? updated;
    for (final String key in node.client.keys.toList()) {
      final Object? value = node.client[key];
      if (value is List<ItemData> && value.isNotEmpty) {
        updated ??= Map<String, Object?>.of(node.client);
        updated[key] = adaptAll(value);
      }
    }
    if (null != updated) {
      node = node.copyWith(client: updated);
    }
  }
  if (node is ListViewBaseItem && node.items.isNotEmpty) {
    node = node.copyWith(items: _adaptListItems(node.items, adaptAll));
  } else if (node is ListViewItem && node.items.isNotEmpty) {
    node = node.copyWith(items: _adaptListItems(node.items, adaptAll));
  }
  return node;
}

List<ItemData> _adaptList(
  List<ItemData> items,
  PluginCapabilities caps,
  AdaptReport? report,
  int depth,
) {
  final List<ItemData> out = <ItemData>[];
  for (final ItemData item in items) {
    out.addAll(_adaptItem(item, caps, report, depth));
  }
  return out;
}

List<ItemData> _adaptItem(
  ItemData item,
  PluginCapabilities caps,
  AdaptReport? report,
  int depth,
) {
  final List<ItemData> out = <ItemData>[];
  if (depth > _maxAdaptDepth) {
    report?.note('降级层数超过上限，`${item.kind}` 被丢弃');
    return out;
  }

  // 别的客户端的块：不是“本客户端不支持”，整块忽略（不画、不留提示）
  if (item.foreign) {
    report?.note('忽略其它客户端的块 `${item.kind}`');
    return out;
  }

  // 未识别的组件：有 fallback 就显示它，否则跳过
  if (!item.known) {
    if (item.fallback.isNotEmpty) {
      out.add(_degradeToText(item, item.fallback, textType: 'caption', color: 'hint'));
    } else {
      report?.note('跳过未识别的组件（没有 fallback）');
    }
    return out;
  }

  if (caps.supportsBlock(item.kind)) {
    ItemData node = _applyCapabilityAdjust(item, caps);

    // 控件的这个形态不认识 → 退成只读展示（与纯文本形态一致）
    if (node is ControlItem && !caps.supportsControl(node.control)) {
      report?.note('控件形态 `${node.control}` 不受支持，退成只读文本');
      final String text = plainTextItem(node);
      if (text.isNotEmpty) {
        out.add(_degradeToText(node, text));
      }
      return out;
    }

    // 子块：不再按层级/数量上限截断（限制已移除；`caps.limits` 的值 0 表示不限制）
    if (node.children.isNotEmpty) {
      List<ItemData> children = node.children;
      if (caps.limits.maxDepth > 0 && depth >= caps.limits.maxDepth) {
        report?.note('${node.kind} 的层级超过上限 ${caps.limits.maxDepth}，子块被丢弃');
        children = const <ItemData>[];
      } else {
        if (caps.limits.maxItems > 0 && children.length > caps.limits.maxItems) {
          report?.note('${node.kind} 的子块超过上限 ${caps.limits.maxItems}，已截断');
          children = children.sublist(0, caps.limits.maxItems);
        }
        children = _adaptList(children, caps, report, depth + 1);
      }
      node = node.copyWith(children: children);
    }

    // 除了 `children` 之外还装着块的地方（客户端块的字段容器、列表项的 `custom`）：
    // 不支持的组件在那里同样要按规则降级，否则会在客户端里静默消失
    node = _adaptNestedBlocks(node, caps, report, depth + 1);

    // 文本与数据点的长度上限（只动有这些字段的块）
    TextValue clampText(TextValue value) {
      if (value.fallback.isEmpty) {
        return value;
      }
      return TextValue(
        key: value.key,
        fallback: _clampBytes(value.fallback, caps.limits.maxTextBytes),
        args: value.args,
        expr: value.expr,
      );
    }

    final ItemData src = node;
    node = switch (src) {
      TextItem t => t.copyWith(text: clampText(t.text)),
      BadgeItem b => b.copyWith(text: clampText(b.text)),
      SparklineItem s => (caps.limits.maxDataPoints > 0 &&
              s.data.length > caps.limits.maxDataPoints)
          ? s.copyWith(data: s.data.sublist(0, caps.limits.maxDataPoints))
          : s,
      _ => src,
    };
    out.add(node);
    return out;
  }

  final AdaptRule? clientRule = installedClientDefinition?.metaOf(item.kind)?.rule;
  switch (clientRule ?? kAdaptRules[item.kind] ?? AdaptRule.terminal) {
    case AdaptRule.terminal:
      // 收敛终点：即使能力表里没写也保留
      out.add(item);
      return out;
    case AdaptRule.flatten:
      report?.note('展开 ${item.kind}（客户端不支持该容器）');
      final TextValue title = _titleOf(item);
      if (title.isNotEmpty) {
        out.add(_degradeToText(item, title.resolve(), textType: 'title'));
      } else if (item is TextItem && item.text.isNotEmpty) {
        final String text = item.text.resolve();
        if (text.isNotEmpty) {
          out.add(_degradeToText(item, text, mono: item.mono));
        }
      } else if (item is BadgeItem && item.text.isNotEmpty) {
        final String text = item.text.resolve();
        if (text.isNotEmpty) {
          out.add(_degradeToText(item, text));
        }
      }
      for (final ItemData child in _flattenChildrenOf(item)) {
        out.addAll(_adaptItem(child, caps, report, depth + 1));
      }
      return out;
    case AdaptRule.lastChild:
      report?.note('${item.kind} 不支持，保留最后一个子块');
      if (item.children.isNotEmpty) {
        return _adaptItem(item.children.last, caps, report, depth + 1);
      }
      return out;
    case AdaptRule.glyphText:
      final String glyph = switch (item) {
        IconItem i => i.glyph,
        ButtonItem b => b.glyph,
        _ => '',
      };
      final String name = switch (item) {
        IconItem i => i.name,
        ButtonItem b => b.icon,
        _ => '',
      };
      final String text = glyph.isNotEmpty ? glyph : name;
      if (text.isNotEmpty) {
        out.add(_degradeToText(item, text, mono: true, color: _colorOf(item)));
      } else if (item.fallback.isNotEmpty) {
        out.add(_degradeToText(item, item.fallback, textType: 'caption', color: 'hint'));
      } else {
        report?.note('${item.kind} 不支持且没有 glyph/name，跳过');
      }
      return out;
    case AdaptRule.altText:
      final TextValue alt = switch (item) {
        IconItem i => i.alt,
        ImageItem i => i.alt,
        _ => TextValue.empty,
      };
      final String text = alt.resolve();
      if (text.isNotEmpty) {
        out.add(_degradeToText(item, text, color: _colorOf(item)));
      } else if (item.fallback.isNotEmpty) {
        out.add(_degradeToText(item, item.fallback, textType: 'caption', color: 'hint'));
      } else {
        report?.note('${item.kind} 不支持且没有 alt，跳过');
      }
      return out;
    case AdaptRule.skip:
    case AdaptRule.plainTextMono:
      String text = item.fallback;
      text = text.isEmpty ? plainTextItem(item) : text;
      if (text.isNotEmpty) {
        report?.note('${item.kind} 不支持，退成文本');
        out.add(_degradeToText(item, text, mono: true, color: _colorOf(item)));
      } else {
        report?.note('${item.kind} 不支持且没有可显示的文本，跳过');
      }
      return out;
  }
}

/// 某组件在当前能力下的适配规则（未声明返回 [AdaptRule.terminal]）
AdaptRule adaptRuleOf(String kind) => kAdaptRules[kind] ?? AdaptRule.terminal;

/// 适配一组块（展开型降级可能让一个块变成多个）
List<ItemData> adaptBlocks(
  List<ItemData> items,
  PluginCapabilities caps, {
  AdaptReport? report,
}) =>
    _adaptList(items, caps, report, 0);

/// 适配单个块（返回 0..N 个块）
List<ItemData> adaptItem(
  ItemData item,
  PluginCapabilities caps, {
  AdaptReport? report,
}) =>
    _adaptItem(item, caps, report, 0);

/// 适配整份内容（标题/副标题保留，块逐个适配）
UiDocument adaptDocument(
  UiDocument doc,
  PluginCapabilities caps, {
  AdaptReport? report,
}) {
  final UiDocument out = UiDocument(title: doc.title, subtitle: doc.subtitle);
  out.blocks = _adaptList(doc.blocks, caps, report, 0);
  return out;
}
