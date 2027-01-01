import 'src/equality.dart';

/// A value that equals another one with the same content.
abstract class DataClass {
  const DataClass();

  /// The content of the value, in the order of its declaration.
  List<Object?> get props => const [];

  @override
  bool operator ==(Object other) => identical(this, other) || (other is DataClass && other.runtimeType == runtimeType && Equality.same(props, other.props));

  @override
  int get hashCode => Object.hash(runtimeType, Equality.hash(props));

  @override
  String toString() => '$runtimeType(${props.join(', ')})';
}
