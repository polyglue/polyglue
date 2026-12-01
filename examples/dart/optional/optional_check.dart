import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:polyglue_generated_preferences/polyglue.dart';

import 'profile_settings_provider.dart';
import 'selection_provider.dart';

typedef _BindNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _BindDart = int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _VerifyNative = Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);
typedef _VerifyDart = int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

Future<void> main(List<String> args) async {
  final library = DynamicLibrary.open(File(args.single).resolveSymbolicLinksSync());
  final bind = library.lookupFunction<_BindNative, _BindDart>('polyglue_fixture_bind_preferences');
  final verify = library.lookupFunction<_VerifyNative, _VerifyDart>('polyglue_fixture_verify_selection');
  final bindings = NativeBindings.attach(library);
  final context = bindings.openContext();
  final nativeOwner = bindings.bindNative(context, bind);
  final selectionOwner = bindings.bindOptionalSelection(context, SelectionProvider());

  try {
    await bindings
        .connectPreferences(nativeOwner, (preferences) async {
          final bytes = Uint8List.fromList([0, 255]);
          final expected = Selection(label: '', enabled: false, limit: 0, attachment: bytes);
          bytes.fillRange(0, bytes.length, 7);
          final received = preferences.select(Search(filter: expected));
          check(received == expected && received?.attachment?[1] == 255, 'Present values and byte ownership must survive the bridge');
          received?.attachment?[1] = 42;
          check(received?.attachment?[1] == 255, 'A returned byte array must own its copy');
          check(preferences.select(Search()) == null, 'Omitted field must be absent');
          check(preferences.select(Search(filter: Selection())) == Selection(), 'A present record may contain only absent fields');
          final emptyBytes = preferences.select(Search(filter: Selection(attachment: Uint8List(0))));
          check(emptyBytes?.attachment?.isEmpty == true, 'Present empty bytes must survive the bridge');

          check(await preferences.lookup(null) == null, 'Async absence changed');
          check(await preferences.lookup('') == '', 'Async empty text changed');
          const text = 'é\u0000💡';
          check(await preferences.lookup(text) == text, 'Async text changed');

          final accepted = preferences.probe(null);
          final rejected = preferences.probe(-1);
          check(accepted.isSuccess && accepted.value == null && !rejected.isSuccess && rejected.error == null, 'Business tags must survive absent payloads');

          try {
            await preferences.lookup('fail');
            throw StateError('Expected an invocation failure');
          } on PolyGlueError catch (error) {
            check(error.status == PolyGlueStatus.providerFailed, 'Runtime failure must stay separate from absence');
          }
        })
        .timeout(const Duration(seconds: 10));

    selectionOwner.withNativeOwner((attachment, token) => PolyGlueError.check(verify(attachment, token)));
    verifySettings(library, bindings, context);
  } finally {
    selectionOwner.close();
    nativeOwner.close();
    await bindings.drainCallbacks();
    context.close();
    bindings.close();
  }

  print('Dart optional values passed');
}

void verifySettings(DynamicLibrary library, NativeBindings bindings, NativeContext context) {
  final bind = library.lookupFunction<_BindNative, _BindDart>('polyglue_fixture_bind_settings');
  final verify = library.lookupFunction<_VerifyNative, _VerifyDart>('polyglue_fixture_verify_settings');
  final nativeOwner = bindings.bindNative(context, bind);

  try {
    bindings.connectProfileSettingsStore(nativeOwner, (settings) {
      final defaults = ProfileSettings(BigInt.from(7));
      check(defaults.biography == 'New user\u0000💡' && defaults.mode == ProfileMode.Ready, 'Text and enum defaults changed');
      check(!defaults.disabled && defaults.scale.isNegative && defaults.attachment == null, 'Scalar and null defaults changed');
      check(defaults.maximum == BigInt.parse('18446744073709551615'), 'Unsigned default lost precision');
      check(defaults.revision == BigInt.parse('-9223372036854775808'), 'Optional signed default lost precision');
      check(settings.echo(defaults) == defaults, 'Defaults did not survive the FFI boundary');

      final cleared = settings.echo(ProfileSettings(BigInt.from(8), biography: null, maximum: FieldValue(BigInt.zero), revision: const FieldValue(null)));
      check(cleared.biography == null && cleared.maximum == BigInt.zero && cleared.revision == null, 'Explicit null and zero must survive decoding');
    });
  } finally {
    nativeOwner.close();
  }

  final managedOwner = bindings.bindProfileSettingsStore(context, ProfileSettingsProvider());

  try {
    managedOwner.withNativeOwner((attachment, token) => PolyGlueError.check(verify(attachment, token)));
  } finally {
    managedOwner.close();
  }
}
