// What a thrown value says about itself. App code may throw anything, even a value whose getters or text conversion throw, and reading it must never replace the failure it describes.
export function failureMessage(error) {
    try {
        return String(error?.message ?? error);
    } catch {
        return "The thrown value has no readable message";
    }
}

export function isAbort(error) {
    try {
        return error?.name === "AbortError";
    } catch {
        return false;
    }
}
