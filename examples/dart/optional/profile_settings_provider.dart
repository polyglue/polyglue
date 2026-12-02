import 'package:preferences/preferences.dart';

final class ProfileSettingsProvider implements ProfileSettingsStore {
  @override
  ProfileSettings echo(ProfileSettings input) => input;
}
