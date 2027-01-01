import { openDartPage, runDartProgram } from "./dart-web-page.mjs";

// Runs the Dart external types check in Chromium. Dart converts the app's GeoPoint itself, so the generated JavaScript module carries the representation.
await openDartPage("examples/native-external-types/generated", async (page, version) => {
    await runDartProgram(page, process.argv[2], "Dart Web external types passed");
    console.log(`Dart Web external types passed in Chromium ${version}`);
});
