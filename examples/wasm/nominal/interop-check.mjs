function check(condition, message) {
    if (!condition) {
        throw new Error(message);
    }
}

function rejects(operation, matches) {
    try {
        operation();
    } catch (error) {
        if (matches(error)) {
            return;
        }

        throw error;
    }

    throw new Error("The call was expected to fail");
}

export async function verifyInterop({ ConfigurationFixture, Sharing, Configuration, Envelope, Availability, PolyGlueError, PolyGlueStatus, Settings, ServiceRegistry: services }) {
    ConfigurationFixture.setService();
    const api = services.get(Configuration);
    const isRangeError = (error) => error instanceof RangeError;
    const sharing = Sharing.combine(Sharing.Read, Sharing.Remote);

    check(Object.isFrozen(Availability) && Object.isFrozen(Sharing), "Nominal declarations are immutable");
    check(Availability.fromRawValue(-2147483648) === Availability.Default, "Enum stores the assigned signed minimum");
    check(sharing === 2147483649 && sharing === Sharing.All && Sharing.combine() === Sharing.None, "Flags preserve bit 31 and zero");
    rejects(() => Sharing.fromBits(2), isRangeError);
    rejects(() => Sharing.fromBits(0x100000001), isRangeError);
    rejects(() => Availability.fromRawValue(42), isRangeError);
    rejects(() => new Settings(42, Sharing.Read), isRangeError);
    rejects(() => api.select(Availability.Default, 2), isRangeError);
    rejects(() => api.invalidResult(), (error) => error instanceof PolyGlueError && error.status === PolyGlueStatus.InvalidDescriptor);

    const response = api.configure(new Envelope(new Settings(Availability.Default, sharing)));
    check(response.settings.availability === Availability.Default && response.settings.sharing === Sharing.All, "Nested nominal values survive a native round trip");
    check(api.select(Availability.Default, Sharing.None) === Availability.Current, "Zero survives a direct call");

    services.set(Configuration, {
        configure: (input) => input,
        invalidResult: () => Availability.Current,
        invalidFlags: () => Sharing.Read,
        select: (availability, flags) => flags === Sharing.None ? Availability.Current : availability,
    });

    try {
        ConfigurationFixture.verify();
    } finally {
        services.clear(Configuration);
    }
}
