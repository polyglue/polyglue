import { resolve } from "node:path";
import { pathToFileURL } from "node:url";

import { verifyModules } from "./verify-modules.mjs";

const [binary] = process.argv.slice(2);
await verifyModules(pathToFileURL(resolve(binary)));
console.log("The accounts and domain packages passed in Node");
