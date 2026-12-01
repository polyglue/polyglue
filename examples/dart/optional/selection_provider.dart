import 'package:polyglue_generated_preferences/polyglue_generated_preferences.dart';

final class SelectionProvider implements OptionalSelection {
  @override
  Result<Selection?, String?> select(Selection? input) {
    return input?.limit == -1 ? Result<Selection?, String?>.failure(null) : Result<Selection?, String?>.success(input);
  }
}
