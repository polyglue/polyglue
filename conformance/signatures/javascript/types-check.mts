import { Place, Survey, Terrain } from "../generated/js/atlas.mjs";
import type { Visit } from "../generated/js/atlas.mjs";

type Same<Left, Right> = (<Value>() => Value extends Left ? 1 : 2) extends <Value>() => Value extends Right ? 1 : 2 ? true : false;
type Require<Condition extends true> = Condition;

// Each assertion compares a generated declaration with the hand-written signature, so a swapped, missing or retyped parameter fails to compile.
type Checks = [
    Require<Same<Parameters<typeof Survey.create>, [name: string]>>,
    Require<Same<Parameters<Survey["locate"]>, [row: number, column: number]>>,
    Require<Same<ReturnType<Survey["locate"]>, number>>,
    Require<Same<Parameters<Survey["name"]>, [prefix: string, suffix: string]>>,
    Require<Same<Parameters<Survey["add"]>, [place: Place, note: string | null]>>,
    Require<Same<ReturnType<Survey["add"]>, bigint>>,
    Require<Same<Parameters<Survey["places"]>, [terrain: Terrain, limit: number]>>,
    Require<Same<ReturnType<Survey["places"]>, ReadonlyArray<Place>>>,
    Require<Same<Parameters<Survey["visit"]>, [visitor: Visit, limit: number]>>,
    Require<Same<Visit, (place: Place) => boolean>>,
    Require<Same<Parameters<Survey["distance"]>, [from: Place, to: Place, options?: { signal?: AbortSignal | null } | undefined]>>,
    Require<Same<ReturnType<Survey["distance"]>, Promise<number>>>,
    Require<Same<Parameters<Survey["tally"]>, [status: number, result: number, details: number]>>,
    Require<Same<Parameters<typeof Survey.mark>, [state: number, free: boolean, operation: string, options?: { signal?: AbortSignal | null } | undefined]>>,
    Require<Same<ReturnType<typeof Survey.mark>, Promise<number>>>,
    Require<Same<ConstructorParameters<typeof Place>, [name: string, row: number, column: number, terrain: Terrain]>>,
];

export const checks: Checks = [true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true];
