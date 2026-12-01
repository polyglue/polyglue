import 'dart:typed_data';

import 'package:polyglue_generated_arrays/polyglue_generated_arrays.dart';

final class ArrayProvider implements SyncStore {
  @override
  Packet echo(Packet input) => input;

  @override
  List<BigInt> wide(List<BigInt> input) => input;

  @override
  Result<Float32List, List<bool>> inspect(Float32List? input) => input == null ? Result.failure([true, false]) : Result.success(input);

  @override
  ArrayDefaults defaults(ArrayDefaults input) => input;

  @override
  ListPacket lists(ListPacket input) => input;

  @override
  List<int> numbers(List<int> input) => input.length == 1 && input.single == 7 ? [256] : input;
}
