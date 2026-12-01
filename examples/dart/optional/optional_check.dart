import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:polyglue_generated_preferences/polyglue_generated_preferences.dart';

import 'profile_settings_provider.dart';
import 'selection_provider.dart';

typedef _SetNative = Uint32 Function();
typedef _SetDart = int Function();
typedef _VerifyNative = Uint32 Function(Pointer<DartAttachment>);
typedef _VerifyDart = int Function(Pointer<DartAttachment>);

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

Future<void> main(List<String> args) async {
  final library = DynamicLibrary.open(File(args.single).resolveSymbolicLinksSync());
  final setPreferences = library.lookupFunction<_SetNative, _SetDart>('polyglue_fixture_set_preferences');
  final verify = library.lookupFunction<_VerifyNative, _VerifyDart>('polyglue_fixture_verify_selection');
  final bindings = NativeBindings.attach(library);
  final services = bindings.services;

  try {
    PolyGlueError.check(setPreferences());
    await verifyPreferences(services.get<Preferences>()).timeout(const Duration(seconds: 10));

    services.set<OptionalSelection>(SelectionProvider());
    PolyGlueError.check(verify(bindings.attachment));
    verifySettings(library, bindings);
  } finally {
    await services.close();
    await bindings.drainCallbacks();
    bindings.close();
  }

  print('Dart optional values passed');
}

Future<void> verifyPreferences(Preferences preferences) async {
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
}

void verifySettings(DynamicLibrary library, NativeBindings bindings) {
  final setSettings = library.lookupFunction<_SetNative, _SetDart>('polyglue_fixture_set_settings');
  final verify = library.lookupFunction<_VerifyNative, _VerifyDart>('polyglue_fixture_verify_settings');
  PolyGlueError.check(setSettings());

  final settings = bindings.services.get<ProfileSettingsStore>();
  final defaults = ProfileSettings(BigInt.from(7));
  check(defaults.biography == 'New user\u0000💡' && defaults.mode == ProfileMode.Ready, 'Text and enum defaults changed');
  check(!defaults.disabled && defaults.scale.isNegative && defaults.attachment == null, 'Scalar and null defaults changed');
  check(defaults.maximum == BigInt.parse('18446744073709551615'), 'Unsigned default lost precision');
  check(defaults.revision == BigInt.parse('-9223372036854775808'), 'Optional signed default lost precision');
  check(settings.echo(defaults) == defaults, 'Defaults did not survive the FFI boundary');

  final cleared = settings.echo(ProfileSettings(BigInt.from(8), biography: null, maximum: FieldValue(BigInt.zero), revision: const FieldValue(null)));
  check(cleared.biography == null && cleared.maximum == BigInt.zero && cleared.revision == null, 'Explicit null and zero must survive decoding');

  bindings.services.set<ProfileSettingsStore>(ProfileSettingsProvider());
  PolyGlueError.check(verify(bindings.attachment));
}
