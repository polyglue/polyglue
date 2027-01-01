import { structuralHash, structurallyEqual } from "./structural-values.mjs";
import { addMaker, keep, typeOf, typeOfInstance } from "./type-registry.mjs";

// The base of every record. A record is frozen, and it compares by its content.
export class DataClass {
    constructor(values) {
        for (const [name, type] of typeOfInstance(new.target).fields) {
            keep(this, name, type, type.check(values[name]));
        }

        Object.freeze(this);
    }

    equals(other) {
        return other?.constructor === this.constructor && typeOfInstance(this.constructor).fields.every(([name]) => structurallyEqual(this[name], other[name]));
    }

    hashCode() {
        return structuralHash(typeOfInstance(this.constructor).fields.map(([name]) => this[name]));
    }
}

function requireRecord(Class, value) {
    if (!(value instanceof Class)) {
        throw new TypeError(`Expected ${Class.name}`);
    }

    return value;
}

addMaker(DataClass, (Class) => {
    const type = {
        fields: [],
        check: (value) => requireRecord(Class, value),
        write(writer, value) {
            requireRecord(Class, value);

            for (const [name, field] of type.fields) {
                field.write(writer, value[name]);
            }
        },
        read(reader) {
            const value = Object.create(Class.prototype);

            for (const [name, field] of type.fields) {
                keep(value, name, field, field.read(reader));
            }

            return Object.freeze(value);
        },
    };
    return type;
});

// Describes the fields of a record in the order of the IDL.
export function defineRecord(Class, fields) {
    typeOf(Class).fields = Object.entries(fields).map(([name, type]) => [name, typeOf(type)]);
}
