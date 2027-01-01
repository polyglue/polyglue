import { CallbackType } from "./callback-type.mjs";
import { asyncMethod, call, describe, method } from "./calls.mjs";
import { failureMessage } from "./failure.mjs";
import { NativeObject } from "./interface-type.mjs";
import { addCreator, currentHost } from "./javascript-host.mjs";
import { defineVariant, enumeration, flags, variant } from "./nominal-types.mjs";
import { PolyGlueError } from "./polyglue-error.mjs";
import { DataClass, defineRecord } from "./data-class.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";
import { ServiceRegistry } from "./service-registry.mjs";
import { addType, typeOf } from "./type-registry.mjs";

export { external, list, map, optional, result, set } from "./container-types.mjs";
export { dataRef, dataView, mutableDataView } from "./polyglue-data.mjs";
export { weakRef } from "./polyglue-weak-ref.mjs";
export { array, bool, bytes, float32, float64, int16, int32, int64, int8, text, uint16, uint32, uint64, uint8, uuid } from "./scalar-types.mjs";
export { stream } from "./stream-type.mjs";
export { date, duration, time, timestamp } from "./temporal-types.mjs";
export { NativeObject, DataClass, asyncMethod, enumeration, flags, method, variant };

// Declares a callback, which the module describes once every declaration exists.
export function callback() {
    const declaration = Object.freeze({});
    addType(declaration, new CallbackType());
    return declaration;
}

// Describes the declarations of one generated module to the support.
export class Module {
    #prefix;
    #digest;
    #checked = false;

    // The digest names the version of the IDL that the module was generated from.
    constructor(prefix, digest) {
        this.#prefix = prefix;
        this.#digest = digest;
    }

    // The host for a call of the module. The first call checks that the app binary was built from the same IDL.
    host() {
        const host = currentHost(`the ${this.#prefix} module`);

        if (!this.#checked) {
            host.checkContract(this.#prefix, this.#digest);
            this.#checked = true;
        }

        return host;
    }

    record(Class, fields) {
        defineRecord(Class, fields);
    }

    variant(declaration, cases) {
        defineVariant(declaration, cases);
    }

    callback(declaration, prefix, parameters = [], result = null) {
        typeOf(declaration).describe(this, prefix, describe(`${prefix}_wire_call`, parameters, result, false));
    }

    asyncCallback(declaration, prefix, parameters = [], result = null) {
        typeOf(declaration).describe(this, prefix, describe(`${prefix}_wire_call`, parameters, result, true));
    }

    // Adds the static methods of an interface.
    statics(Class, methods) {
        for (const [name, description] of Object.entries(methods)) {
            Object.defineProperty(Class, name, { value: (...values) => call(this, description, null, values) });
        }

        typeOf(Class);
    }

    // An interface that JavaScript can implement.
    interface(Class, prefix, methods) {
        typeOf(Class).describe(this, prefix, methods, true);
    }

    // An interface that only other languages implement.
    class(Class, prefix, methods) {
        typeOf(Class).describe(this, prefix, methods, false);
    }

    // Names the class that native code creates the first time it calls the service. The library that defines the class can import the module back, so the class is read only then.
    implementation(Class, service, library, name, location) {
        addCreator(service, () => {
            if (typeof library[name] !== "function") {
                throw new PolyGlueError(PolyGlueStatus.MissingService, { operation: "", phase: "create", message: `${location} does not export the class ${name} that the IDL names for ${service}. Export it from that module` });
            }

            try {
                ServiceRegistry.set(Class, new library[name]());
            } catch (error) {
                throw error instanceof PolyGlueError ? error : new PolyGlueError(PolyGlueStatus.ProviderFailed, { operation: "", phase: "create", message: `Creating ${name} for ${service} failed: ${failureMessage(error)}` });
            }
        });
    }
}
