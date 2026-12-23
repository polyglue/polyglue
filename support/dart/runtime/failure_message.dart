/// The text of a failure that another language reports. The app owns the class of the failure, so its toString can fail as well, and the failure itself must still reach its caller.
String failureMessage(Object failure) {
  try {
    return failure.toString();
  } catch (_) {
    return 'The failure has no message, because its toString failed';
  }
}
