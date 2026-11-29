import 'dart:io';

import 'package:code_assets/code_assets.dart';
import 'package:hooks/hooks.dart';

Future<void> main(List<String> args) async {
  await build(args, (input, output) async {
    if (!input.config.buildCodeAssets) {
      return;
    }

    final path = switch (input.config.code.targetOS) {
      OS.android => 'native/${input.config.code.targetArchitecture}/libplayback.so',
      OS.iOS || OS.macOS => 'native/libplayback.dylib',
      final os => throw UnsupportedError('The audio example cannot build for $os'),
    };

    final library = input.packageRoot.resolve(path);
    if (!File.fromUri(library).existsSync()) {
      throw StateError('Build the native playback library before running Flutter');
    }

    output.dependencies.add(library);
    output.assets.code.add(CodeAsset(package: input.packageName, name: 'audio_session.dart', linkMode: DynamicLoadingBundled(), file: library));
  });
}
