// The type behind each declaration of a module, such as a class, an enum or a callback.
const types = new WeakMap();

// How the type of a class starts before the module describes it, by the base class of the support.
const makers = [];

export function addType(declaration, type) {
    types.set(declaration, type);
    return type;
}

export function addMaker(Base, make) {
    makers.push([Base, make]);
}

// The type of a declaration, or a type itself. A class can be named before the module describes it, so declarations can name each other.
export function typeOf(declaration) {
    if (types.has(declaration)) {
        return types.get(declaration);
    }

    const maker = typeof declaration === "function" ? makers.find(([Base]) => declaration.prototype instanceof Base) : undefined;
    return maker === undefined ? declaration : addType(declaration, maker[1](declaration));
}

export function knownType(declaration) {
    return types.get(declaration);
}

// The type of an instance of a class or of a class that extends it.
export function typeOfInstance(Class) {
    let found = Class;

    while (found !== null && !types.has(found)) {
        found = Object.getPrototypeOf(found);
    }

    return found === null ? undefined : types.get(found);
}

// Adds a checked value to an object that is frozen next. Storage that JavaScript can change, such as bytes, reads as a copy, so no caller changes the object that holds it.
export function keep(target, name, type, value) {
    return Object.defineProperty(target, name, type.copy ? { enumerable: true, get: () => type.copy(value) } : { enumerable: true, value });
}
