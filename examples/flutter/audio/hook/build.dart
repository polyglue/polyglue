import 'dart:io';

import 'package:code_assets/code_assets.dart';
import 'package:hooks/hooks.dart';

Future<void> main(List<String> args) async {
  await build(args, (input, output) async {
    if (!input.config.buildCodeAssets) {
      return;
    }

    final os = input.config.code.targetOS;
    if (os != OS.macOS && os != OS.iOS) {
      throw UnsupportedError('The audio example currently builds for macOS and the iOS simulator');
    }

    final library = input.packageRoot.resolve('native/libplayback.dylib');
    if (!File.fromUri(library).existsSync()) {
      throw StateError('Build the native playback library before running Flutter');
    }

    output.dependencies.add(library);
    output.assets.code.add(CodeAsset(package: input.packageName, name: 'audio_session.dart', linkMode: DynamicLoadingBundled(), file: library));
  });
}
