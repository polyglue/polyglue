import { openDartPage, runDartProgram } from "./dart-web-page.mjs";

// Runs the Dart external types check in Chromium. Dart converts the app's GeoPoint itself, so the generated JavaScript module carries the representation.
await openDartPage(process.argv.slice(2), async (page, generatedFile, version) => {
    await runDartProgram(page, "Dart Web external types passed");
    console.log(`Dart Web external types passed in Chromium ${version}`);
});
