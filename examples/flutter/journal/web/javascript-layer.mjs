import { PageOwner, ServiceRegistry } from "./journal.mjs";

// The JavaScript layer of the page. The Flutter app calls it after PolyGlue.load, so this module shares the loaded WebAssembly instance.
globalThis.journalUseJavaScriptOwner = () => {
    ServiceRegistry.set(PageOwner, { owner: () => "javascript" });
};
