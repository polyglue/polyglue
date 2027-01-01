import '../bridge/reader.dart';
import '../bridge/writer.dart';

/// How the values of one type of the IDL cross between Dart and native code.
abstract class Codec<T> {
  const Codec();

  /// Whether the type has no value at all, as the result of a method that returns nothing.
  bool get empty => false;

  T read(Reader reader);

  void write(Writer writer, T value);
}
