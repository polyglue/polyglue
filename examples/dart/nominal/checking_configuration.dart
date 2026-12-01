import 'package:polyglue_generated_modes/polyglue_generated_modes.dart';

final class CheckingConfiguration implements Configuration {
  @override
  Envelope configure(Envelope input) => input;

  @override
  Access invalidFlags() => Access.Read;

  @override
  Mode invalidResult() => Mode.Current;

  @override
  Mode select(Mode mode, Access access) => access == Access.None ? Mode.Current : mode;
}
