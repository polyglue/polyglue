import 'implementation.dart';

/// A generated module: the prefix of its functions, the digest of its IDL and the Dart classes the IDL names.
final class Module {
  const Module(this.prefix, this.contract, [this.implementations]);

  final String prefix;

  /// The hexadecimal digest that the app binary must have been compiled with.
  final String contract;

  final List<Implementation<Object>> Function()? implementations;
}
