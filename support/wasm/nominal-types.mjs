import { Reader } from "./reader.mjs";
import { structuralHash, structurallyEqual } from "./structural-values.mjs";
import { addType, keep, typeOf } from "./type-registry.mjs";

function whole(value, name) {
    if (!Number.isInteger(value)) {
        throw new TypeError(`Expected ${name}`);
    }

    return value;
}

// An enum is a frozen object with the number of each member.
export function enumeration(name, members) {
    const values = new Set(Object.values(members));

    function check(value) {
        if (!values.has(whole(value, name))) {
            throw new RangeError(`${name} has no value ${value}`);
        }

        return value;
    }

    const declaration = Object.freeze(members);
    addType(declaration, Object.freeze({ check, write: (writer, value) => writer.number("Int32", check(value)), read: (reader) => readChecked(check, reader.number("Int32")) }));
    return declaration;
}

// Flags are a frozen object with the bits of each member, whose values combine with the bit operators.
export function flags(name, members) {
    const known = Object.values(members).reduce((mask, bits) => mask | bits, 0);

    // The bit operators of JavaScript give signed numbers, so the highest bit makes a mask negative.
    function check(value) {
        if ((whole(value, name) & ~known) !== 0 || value > 0xffffffff || value < -0x80000000) {
            throw new RangeError(`${name} has unknown bits in ${value}`);
        }

        return value >>> 0;
    }

    const declaration = Object.freeze(members);
    addType(declaration, Object.freeze({ check, write: (writer, value) => writer.number("Uint32", check(value)), read: (reader) => readChecked(check, reader.number("Uint32")) }));
    return declaration;
}

// A variant is an object that makes its cases. A value of it is a frozen object with the name of the case as its tag.
export function variant(name) {
    const declaration = {};
    addType(declaration, { name, cases: [] });
    return declaration;
}

// Describes the cases of a variant in the order of the IDL. A case without a value has null for its type.
export function defineVariant(declaration, described) {
    const type = typeOf(declaration);
    type.cases = Object.entries(described).map(([tag, payload]) => ({ tag, payload: payload === null ? null : typeOf(payload) }));

    function make({ tag, payload }, use) {
        return Object.freeze(payload === null ? { tag } : keep({ tag }, "value", payload, use(payload)));
    }

    function caseOf(value) {
        if (value === null || typeof value !== "object") {
            throw new TypeError(`Expected ${type.name}`);
        }

        const index = type.cases.findIndex(({ tag }) => tag === value.tag);

        if (index < 0) {
            throw new TypeError(`${type.name} has no case ${String(value.tag)}`);
        }

        return index;
    }

    type.check = (value) => make(type.cases[caseOf(value)], (payload) => payload.check(value.value));
    type.write = (writer, value) => {
        const index = caseOf(value);
        writer.number("Uint32", index);
        type.cases[index].payload?.write(writer, value.value);
    };
    type.read = (reader) => {
        const index = reader.number("Uint32");
        Reader.require(index < type.cases.length);
        return make(type.cases[index], (payload) => payload.read(reader));
    };

    for (const described of type.cases) {
        declaration[described.tag] = (value) => make(described, (payload) => payload.check(value));
    }

    declaration.equals = structurallyEqual;
    declaration.hashCode = structuralHash;
    Object.freeze(declaration);
}

// Native code never gives a member that the IDL does not have, so an unknown one is a malformed value.
function readChecked(check, value) {
    try {
        return check(value);
    } catch {
        return Reader.require(false);
    }
}
