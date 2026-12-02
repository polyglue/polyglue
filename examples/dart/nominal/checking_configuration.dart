import 'package:household/household.dart';

final class CheckingConfiguration implements Configuration {
  @override
  Envelope configure(Envelope input) => input;

  @override
  Sharing invalidFlags() => Sharing.Read;

  @override
  Availability invalidResult() => Availability.Current;

  @override
  Availability select(Availability availability, Sharing sharing) => sharing == Sharing.None ? Availability.Current : availability;
}
