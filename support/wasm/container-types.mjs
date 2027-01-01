import { convert } from "./failure.mjs";
import { Reader } from "./reader.mjs";
import { keep, typeOf } from "./type-registry.mjs";

// The items of a list, set or map in the order native code wrote them.
function readItems(reader, read) {
    const count = reader.count();
    const items = [];

    for (let index = 0; index < count; index += 1) {
        items.push(read());
    }

    return items;
}

export function optional(payload) {
    const type = typeOf(payload);
    return Object.freeze({
        check: (value) => (value === null ? null : type.check(value)),
        copy: type.copy && ((value) => (value === null ? null : type.copy(value))),
        write(writer, value) {
            writer.flag(value !== null);

            if (value !== null) {
                type.write(writer, value);
            }
        },
        read: (reader) => (reader.flag() ? type.read(reader) : null),
    });
}

// A list is a frozen array.
export function list(element) {
    const type = typeOf(element);

    function items(value) {
        if (!Array.isArray(value)) {
            throw new TypeError("Expected an array");
        }

        return value;
    }

    return Object.freeze({
        check: (value) => Object.freeze(Array.from(items(value), (item) => type.check(item))),
        copy: type.copy && ((value) => Object.freeze(value.map((item) => type.copy(item)))),
        write(writer, value) {
            writer.count(items(value).length);

            for (const item of value) {
                type.write(writer, item);
            }
        },
        read: (reader) => Object.freeze(readItems(reader, () => type.read(reader))),
    });
}

export function set(key) {
    const type = typeOf(key);

    function keys(value) {
        if (!(value instanceof Set)) {
            throw new TypeError("Expected a Set");
        }

        return value;
    }

    return Object.freeze({
        check: (value) => new Set(Array.from(keys(value), (item) => type.check(item))),
        copy: (value) => new Set(value),
        write(writer, value) {
            writer.count(keys(value).size);
            value.forEach((item) => type.write(writer, item));
        },
        read(reader) {
            const items = readItems(reader, () => type.read(reader));
            const result = new Set(items);
            Reader.require(result.size === items.length);
            return result;
        },
    });
}

export function map(key, value) {
    const [keyType, type] = [typeOf(key), typeOf(value)];

    function entries(input) {
        if (!(input instanceof Map)) {
            throw new TypeError("Expected a Map");
        }

        return input;
    }

    return Object.freeze({
        check: (input) => new Map(Array.from(entries(input), ([name, item]) => [keyType.check(name), type.check(item)])),
        copy: (input) => new Map(type.copy ? Array.from(input, ([name, item]) => [name, type.copy(item)]) : input),
        write(writer, input) {
            writer.count(entries(input).size);

            for (const [name, item] of input) {
                keyType.write(writer, name);
                type.write(writer, item);
            }
        },
        read(reader) {
            const items = readItems(reader, () => [keyType.read(reader), type.read(reader)]);
            const result = new Map(items);
            Reader.require(result.size === items.length);
            return result;
        },
    });
}

// A result is a frozen object whose ok tells which of value and error it has. A result without a success value has null for its type.
export function result(success, failure) {
    const [successType, failureType] = [success === null ? null : typeOf(success), typeOf(failure)];

    function make(ok, use) {
        const [name, type] = ok ? ["value", successType] : ["error", failureType];
        return Object.freeze(type === null ? { ok } : keep({ ok }, name, type, use(type, name)));
    }

    function requireResult(value) {
        if (value === null || typeof value !== "object" || typeof value.ok !== "boolean") {
            throw new TypeError("Expected a result object with a boolean ok");
        }

        return value;
    }

    return Object.freeze({
        check: (value) => make(requireResult(value).ok, (type, name) => type.check(value[name])),
        write(writer, value) {
            writer.flag(!requireResult(value).ok);

            if (!value.ok) {
                failureType.write(writer, value.error);
            } else if (successType !== null) {
                successType.write(writer, value.value);
            }
        },
        read(reader) {
            const failed = reader.flag();
            return make(!failed, (type) => type.read(reader));
        },
    });
}

// A type of the app, which its adapter converts to the representation that crosses and back.
export function external(representation, toRepresentation, fromRepresentation) {
    const type = typeOf(representation);
    return Object.freeze({
        check: (value) => value,
        write: (writer, value) => type.write(writer, convert(toRepresentation, value)),
        read: (reader) => convert(fromRepresentation, type.read(reader)),
    });
}
