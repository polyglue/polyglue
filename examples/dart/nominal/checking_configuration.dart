import 'package:household/household.dart';

final class CheckingConfiguration implements Configuration {
  @override
  Envelope configure(Envelope input) => input;

  @override
  Sharing invalidFlags() => Sharing.read;

  @override
  Availability invalidResult() => Availability.current;

  @override
  Availability select(Availability availability, Sharing sharing) => sharing == Sharing.none ? Availability.current : availability;
}
