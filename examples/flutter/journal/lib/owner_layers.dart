import 'dart:js_interop';

import 'package:journal_flutter/journal_flutter.dart';
import 'package:polyglue_dart_web_example/journal_checks.dart';

import 'dart_page_owner.dart';

@JS('journalUseJavaScriptOwner')
external void _useJavaScriptOwner();

/// Sets the C++, JavaScript and Dart layers in one page owner slot in turn, and checks that every caller reaches the latest one and that clearing a layer never restores a hidden one.
final class OwnerLayers {
  const OwnerLayers._();

  static void verify() {
    final owner = ServiceRegistry.get<PageOwner>();

    try {
      check(_missing(owner), 'The slot starts empty');
      PageOwner.useCpp();
      check(owner.owner() == 'cpp', 'A reference taken before the first set reaches the C++ layer');
      _useJavaScriptOwner();
      check(owner.owner() == 'javascript', 'The JavaScript layer replaces the C++ layer for every caller');
      ServiceRegistry.set<PageOwner>(DartPageOwner());
      check(owner.owner() == 'dart', 'The Dart layer replaces the JavaScript layer');
      ServiceRegistry.clear<PageOwner>();
      check(_missing(owner), 'Clearing the Dart layer never brings back the hidden JavaScript layer');
      _useJavaScriptOwner();
      check(owner.owner() == 'javascript' && ServiceRegistry.get<PageOwner>().owner() == 'javascript', 'Only an explicit set restores a layer, and a new reference reaches the same slot');
      ServiceRegistry.set<PageOwner>(DartPageOwner());
      check(owner.owner() == 'dart', 'Setting the Dart layer again replaces the restored JavaScript layer');
      PageOwner.useCpp();
      check(owner.owner() == 'cpp', 'C++ replaces the Dart layer for every caller');
    } finally {
      ServiceRegistry.clear<PageOwner>();
    }
  }

  static bool _missing(PageOwner owner) {
    try {
      owner.owner();
      return false;
    } on PolyGlueError catch (error) {
      return error.status == PolyGlueStatus.missingService;
    }
  }
}
