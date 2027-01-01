import { chromium } from "playwright";

import { openSite, siteUrl } from "./site.mjs";

// Opens Chromium on a page of a Dart Web app. The page is in the folder that holds the native folder with the app binary and the support folder, where Dart looks for both.
export async function openDartPage(appFolder, run) {
    const browser = await chromium.launch();

    try {
        const page = await browser.newPage();
        await openSite(page, siteUrl(`${appFolder}/`));
        await run(page, browser.version());
    } finally {
        await browser.close();
    }
}

// Starts the Dart program and waits until it prints its success line. A console error or an uncaught failure fails the check.
export async function runDartProgram(page, programPath, success) {
    const finished = new Promise((resolveFinished, rejectFinished) => {
        page.on("console", (message) => {
            console.log(message.text());

            if (message.text() === success) {
                resolveFinished();
            }

            if (message.type() === "error") {
                rejectFinished(new Error(message.text()));
            }
        });
        page.on("pageerror", rejectFinished);
        setTimeout(() => rejectFinished(new Error("The Dart Web program did not finish")), 60_000).unref();
    });

    await page.evaluate((url) => {
        const script = document.createElement("script");
        script.src = url;
        document.body.append(script);
    }, siteUrl(programPath));
    await finished;
}
