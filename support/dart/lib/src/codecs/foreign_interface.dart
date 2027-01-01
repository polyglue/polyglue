import 'interface_codec.dart';

/// An interface that extends one of another module. That module does not know it, so an implementation names its own interface when it crosses as the base.
abstract interface class ForeignInterface {
  InterfaceCodec<Object> get interfaceCodec;
}
