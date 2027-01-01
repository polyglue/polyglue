/** What a failed call reports. */
export const PolyGlueStatus: {
    readonly Ok: "ok";
    readonly InvalidArgument: "invalidArgument";
    readonly InvalidDescriptor: "invalidDescriptor";
    readonly InvalidOrigin: "invalidOrigin";
    readonly StaleHandle: "staleHandle";
    readonly WrongHandleKind: "wrongHandleKind";
    readonly IncompatibleContract: "incompatibleContract";
    readonly IncompatibleAbi: "incompatibleAbi";
    readonly ClosedContext: "closedContext";
    readonly InvalidState: "invalidState";
    readonly ResourceExhausted: "resourceExhausted";
    readonly DrainPending: "drainPending";
    readonly InternalError: "internalError";
    readonly ProviderFailed: "providerFailed";
    readonly Cancelled: "cancelled";
    readonly HostLost: "hostLost";
    readonly NotReady: "notReady";
    readonly SchedulerRejected: "schedulerRejected";
    readonly ClosedAttachment: "closedAttachment";
    readonly MissingService: "missingService";
    readonly UnsupportedCapability: "unsupportedCapability";
    readonly UnavailablePlatform: "unavailablePlatform";
    readonly WrongExecutor: "wrongExecutor";
    readonly ReentrantWait: "reentrantWait";
    readonly ConversionFailed: "conversionFailed";
    readonly PrecisionLoss: "precisionLoss";
    readonly DeadlineExceeded: "deadlineExceeded";
    readonly MissingBinary: "missingBinary";
};
export type PolyGlueStatus = (typeof PolyGlueStatus)[keyof typeof PolyGlueStatus];

/** The operation, phase and safe message that explain a failed call across languages. */
export interface PolyGlueErrorDetails {
    readonly operation: string;
    readonly phase: string;
    readonly message: string;
}

export class PolyGlueError extends Error {
    constructor(status: Exclude<PolyGlueStatus, "ok">, details?: PolyGlueErrorDetails | null);
    readonly status: Exclude<PolyGlueStatus, "ok">;
    /** The details the failing side published, or null when it published none. */
    readonly details: PolyGlueErrorDetails | null;
}

/** The app binary, which every module of the app shares. */
export const PolyGlue: {
    /** Loads the app binary. Await it once when the app starts, before any other PolyGlue call. The default is the binary in the native folder next to the support folder. The options are settings of the binary's loader, such as `print`. */
    load(wasm?: string | URL, options?: Record<string, unknown>): Promise<void>;
    /** Detaches JavaScript and leaves the other languages working. It clears the services JavaScript set and ends every reference it holds. The next use attaches JavaScript again. */
    close(): void;
    /** Frees the native object behind an object or function from a PolyGlue call at once. The garbage collector frees it otherwise. A later use fails with StaleHandle, and an object of JavaScript stays as it is. */
    release(value: object): void;
};

/** Every interface has one service slot in the app. The last implementation that is set wins, and every language reaches it. */
export const ServiceRegistry: {
    /** Sets the implementation of an interface that JavaScript can implement. */
    set<Service>(type: abstract new () => Service, implementation: Service): void;
    /** Gives an object whose calls reach the implementation that is in the slot at that time. */
    get<Service>(type: { readonly prototype: Service }): Service;
    clear(type: { readonly prototype: unknown }): void;
    contains(type: { readonly prototype: unknown }): boolean;
};

/** The base of a record, which is immutable and compares by its content. */
export abstract class DataClass {
    protected constructor();
    /** Compares by content. Every NaN equals every other NaN, and 0 differs from -0. */
    equals(other: unknown): boolean;
    /** A hash that is the same for records that are equal. */
    hashCode(): number;
}

/** A business result. Its ok tells whether it holds a value or an error. */
export type PolyGlueResult<Value, Failure> = ([Value] extends [void] ? { readonly ok: true } : { readonly ok: true; readonly value: Value }) | { readonly ok: false; readonly error: Failure };

/** The functions that make the cases of a variant. */
export type VariantCases<Variant extends { readonly tag: string }> = {
    readonly [Tag in Variant["tag"]]: Extract<Variant, { readonly tag: Tag }> extends { readonly value: infer Value } ? (value: Value) => Extract<Variant, { readonly tag: Tag }> : () => Extract<Variant, { readonly tag: Tag }>;
};

/** The functions that make the cases of a variant and compare them by content. */
export type Variant<Variant extends { readonly tag: string }> = VariantCases<Variant> & {
    equals(left: Variant, right: Variant): boolean;
    hashCode(value: Variant): number;
};

/** A reference to shared native bytes, which a call lends to native code without a copy. */
export class PolyGlueData {
    private constructor();
    /** New storage of the given size, filled with zeros. */
    static allocate(size: number): PolyGlueData;
    /** New storage with a copy of the bytes. */
    static copyOf(bytes: Uint8Array): PolyGlueData;
    /** The copies the runtime has made since the app started, and their total size in bytes. */
    static copyCount(): { readonly copies: number; readonly bytes: number };
    readonly size: number;
    /** A reference to a range of the same storage. */
    slice(offset: number, length: number): PolyGlueData;
    /** A copy of the bytes. */
    toBytes(): Uint8Array;
    /** Copies the bytes into the storage. Bytes past the end fail with InvalidArgument, and storage that another owner also holds is read-only and fails with InvalidState. */
    write(bytes: Uint8Array, offset?: number): void;
    /** Frees this reference at once. The garbage collector frees it otherwise. */
    release(): void;
}

/** Names an object from a PolyGlue call without keeping it alive. */
export class PolyGlueWeakRef<Target extends object> {
    constructor(value: Target);
    /** The object while it lives, or null after its last owner has gone. */
    lock(): Target | null;
    /** Frees this reference at once. The object is not affected. */
    release(): void;
}
