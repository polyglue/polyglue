import { InterfaceType } from "./interface-type.mjs";
import { currentHost } from "./javascript-host.mjs";
import { Reference } from "./reference.mjs";
import { typeOf } from "./type-registry.mjs";

function requireInterface(Class) {
    const type = typeOf(Class);

    if (!(type instanceof InterfaceType) || type.prefix === undefined) {
        throw new TypeError("Expected the class of an interface");
    }

    return type;
}

// Every interface has one service slot in the app. The last implementation that is set wins, and every language reaches it.
export const ServiceRegistry = Object.freeze({
    set(Class, implementation) {
        const type = requireInterface(Class);

        if (!type.implementable) {
            throw new TypeError(`${Class.name} is implemented in another language, so JavaScript cannot set it`);
        }

        const host = currentHost(Class.name);
        const reference = Reference.of(type.check(implementation));

        // An object of native code is stored as the reference it already has.
        if (reference !== undefined) {
            host.setService(type.prefix, reference.token);
            return;
        }

        const owner = type.implement(implementation);

        try {
            host.setService(type.prefix, owner);
        } finally {
            host.release("provider", owner);
        }
    },
    get(Class) {
        const type = requireInterface(Class);
        return type.openService(Reference.keep("provider", currentHost(Class.name).getService(type.prefix)));
    },
    clear(Class) {
        currentHost(Class.name).clearService(requireInterface(Class).prefix);
    },
    contains(Class) {
        return currentHost(Class.name).containsService(requireInterface(Class).prefix);
    },
});
