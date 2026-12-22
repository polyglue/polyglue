import 'package:geo/geo.dart';
import 'package:maps/distance.dart';

// Adds each distance to the meters walked before, so a negative start makes a result that fails to convert.
final class TripOdometer implements Odometer {
  TripOdometer(this.meters);

  double meters;

  @override
  Distance add(Distance walked) {
    meters += walked.meters;
    return Distance(meters);
  }
}
