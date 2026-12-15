import 'polyglue_binding.dart';

/// An implementation of an interface that inherits a base of another module. Each such derived interface is a mixin class that binds the implementation as itself, and the most derived one wins, so the implementation keeps its derived operations when it crosses as a base interface of any module. Generated code calls it.
abstract interface class PolyGlueInherited {
  void polyglueProvide(PolyGlueBinding binding);
}
