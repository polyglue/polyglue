import { answer, call } from "./calls.mjs";
import { currentHost, implement, objectOf } from "./javascript-host.mjs";
import { Reference } from "./reference.mjs";
import { addMaker, knownType, typeOf } from "./type-registry.mjs";

// The host and the object that follow the token of an interface.
const identityBytes = 16;

// The base of every interface. Native code makes the references, and a JavaScript class may extend an interface that JavaScript implements.
export class NativeObject {
    constructor() {
        if (knownType(new.target) !== undefined) {
            throw new TypeError(`${new.target.name} cannot be constructed. Implement it in a class of your own, or get one from a PolyGlue call`);
        }
    }
}

// How the references and the JavaScript objects of one interface cross.
export class InterfaceType {
    #Class;
    #base;
    #own = [];
    #prototype = null;
    // The interfaces that extend this one, with the most derived ones first.
    #derived = [];

    constructor(Class) {
        const Base = Object.getPrototypeOf(Class);
        this.#Class = Class;
        this.#base = Base === NativeObject ? null : typeOf(Base);
    }

    // Describes the interface: its module, its C name and its own methods in the order of the IDL.
    describe(module, prefix, methods, implementable) {
        this.module = module;
        this.prefix = prefix;
        this.implementable = implementable;
        this.#own = Object.entries(methods).map(([name, description]) => ({ name, description, module }));

        for (let base = this.#base; base !== null; base = base.#base) {
            base.#derived.push(this);
            base.#derived.sort((left, right) => right.#depth - left.#depth);
        }
    }

    get #depth() {
        return this.#base === null ? 0 : this.#base.#depth + 1;
    }

    // Every method with the inherited ones first, which is their order in native code.
    get #methods() {
        return this.#base === null ? this.#own : [...this.#base.#methods, ...this.#own];
    }

    check(value) {
        if (value === null || typeof value !== "object" || (Reference.of(value) === undefined && !this.#accepts(value))) {
            throw new TypeError(`Expected ${this.#Class.name}${this.implementable ? " with all of its methods" : " from a PolyGlue call, because it is implemented in another language"}`);
        }

        return value;
    }

    // Whether JavaScript can implement the interface and the object has all of its methods.
    #accepts(value) {
        return this.implementable && this.#methods.every(({ name }) => typeof value[name] === "function");
    }

    write(writer, value) {
        const reference = Reference.of(this.check(value));

        if (reference !== undefined) {
            writer.bytes(reference.token);
        } else {
            writer.lend("provider", this.implement(value));
        }
    }

    // An owner of a JavaScript object, which serves the most derived interface that it implements, so another language can cast it.
    implement(value) {
        return implement(this.#derived.find((type) => type.#accepts(value)) ?? this, value);
    }

    // An object of JavaScript comes back as itself.
    read(reader) {
        const token = reader.token();
        const key = currentHost().keyOf(reader.bytes(identityBytes));
        return key === 0 ? this.open(reader.retain("provider", token)) : objectOf(key);
    }

    // Makes the object that stands for a reference, as the most derived interface that its implementation has.
    open(reference) {
        const type = this.#derived.find(({ prefix }) => currentHost().supports(prefix, reference.token)) ?? this;
        return reference.bind(Object.freeze(Object.create(type.#references)));
    }

    // A reference to a service, whose calls reach the implementation that is in the slot at that time. An empty slot is known by its own interface.
    openService(reference) {
        return currentHost().containsService(this.prefix) ? this.open(reference) : reference.bind(Object.freeze(Object.create(this.#references)));
    }

    // The prototype of the references, whose methods call native code.
    get #references() {
        if (this.#prototype === null) {
            const prototype = Object.create(this.#Class.prototype);

            for (const { name, description, module } of this.#methods) {
                const methods = {
                    [name](...values) {
                        return call(module, description, Reference.of(this), values);
                    },
                };
                prototype[name] = methods[name];
            }

            this.#prototype = prototype;
        }

        return this.#prototype;
    }

    dispatch(target, index, block, submit, completion) {
        const { name, description } = this.#methods[index];
        answer(description, (values) => target[name](...values), block, submit, completion);
    }
}

addMaker(NativeObject, (Class) => new InterfaceType(Class));
