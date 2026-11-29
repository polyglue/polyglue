import 'dart:io';

import 'package:code_assets/code_assets.dart';
import 'package:hooks/hooks.dart';

Future<void> main(List<String> args) async {
  await build(args, (input, output) async {
    if (!input.config.buildCodeAssets) {
      return;
    }

    final library = input.packageRoot.resolve('native/liblogin-dart.dylib');
    if (!File.fromUri(library).existsSync()) {
      throw StateError('Build the native login library before running Flutter');
    }

    output.dependencies.add(library);
    output.assets.code.add(CodeAsset(package: input.packageName, name: 'login_session.dart', linkMode: DynamicLoadingBundled(), file: library));
  });
}
