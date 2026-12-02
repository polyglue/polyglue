import { Availability, Envelope, Settings, Sharing } from "./bundle/household.mjs";
import type { Configuration } from "./bundle/household.mjs";

export function configure(api: Configuration): Envelope {
    const flags: Sharing = Sharing.combine(Sharing.Read, Sharing.Remote);
    const availability: Availability = api.select(Availability.Default, flags);
    // @ts-expect-error The numeric mask must be validated before it is used as a Sharing value.
    api.select(availability, 1);
    // @ts-expect-error The mask is a separate public type from the enum.
    api.select(flags, flags);
    return api.configure(new Envelope(new Settings(availability, flags)));
}
