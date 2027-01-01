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
    const sharing = Sharing.Read | Sharing.Remote;

    check(Object.isFrozen(Availability) && Object.isFrozen(Sharing), "Nominal declarations are immutable");
    check(Availability.Default === -2147483648, "Enum stores the assigned signed minimum");
    check(new Settings(Availability.Default, sharing).sharing === 2147483649 && Sharing.All === 2147483649 && Sharing.None === 0, "Flags preserve bit 31 and zero");
    rejects(() => new Settings(Availability.Default, 2), isRangeError);
    rejects(() => new Settings(Availability.Default, 0x100000001), isRangeError);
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
