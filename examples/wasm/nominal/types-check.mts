import { Availability, Envelope, Settings, Sharing } from "../../nominal/generated/js/household.mjs";
import type { Configuration } from "../../nominal/generated/js/household.mjs";

export function configure(api: Configuration): Envelope {
    const flags: Sharing = Sharing.Read | Sharing.Remote;
    const availability: Availability = api.select(Availability.Default, flags);
    // @ts-expect-error A mask is not a member of the enum.
    api.select(flags, flags);
    return api.configure(new Envelope(new Settings(availability, flags)));
}
