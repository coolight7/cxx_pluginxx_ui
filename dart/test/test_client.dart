// 测试用的客户端定义：命名空间 `demo`
//
// 库里的变量名判定、客户端块分派、`isHostCall` 都要求先安装一份客户端定义；
// 测试统一用它，避免把真实客户端的名字写进库的测试。
import 'package:pluginxx_ui/pluginxx_ui.dart';

/// 安装一个最小的客户端定义（命名空间 `demo` + 一个“参数不参与绑定”的块）
ClientDefinition installDemoClient() {
  final ClientDefinition definition = ClientDefinition(
    host: 'demo',
    blocks: const <ClientBlockMeta>[
      // 用来验证“客户端块里声明为不绑定的字段原样保留”
      ClientBlockMeta(
        kind: 'demo.Shader',
        client: 'demo',
        rule: AdaptRule.skip,
        noBindFields: <String>['args'],
      ),
    ],
  );
  installClientDefinition(definition);
  return definition;
}
