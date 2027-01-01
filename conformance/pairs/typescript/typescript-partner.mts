import { Partner } from "../generated/js/pairs.mjs";

import { TypeScriptCases } from "./typescript-cases.mjs";

// The partner that TypeScript implements.
export class TypeScriptPartner extends Partner {
    nextBool(value: boolean): boolean {
        return TypeScriptCases.follow(TypeScriptCases.booleans, value);
    }

    nextInt8(value: number): number {
        return TypeScriptCases.follow(TypeScriptCases.int8, value);
    }

    nextInt16(value: number): number {
        return TypeScriptCases.follow(TypeScriptCases.int16, value);
    }

    nextInt32(value: number): number {
        return TypeScriptCases.follow(TypeScriptCases.int32, value);
    }

    nextInt64(value: bigint): bigint {
        return TypeScriptCases.follow(TypeScriptCases.int64, value);
    }

    nextUint8(value: number): number {
        return TypeScriptCases.follow(TypeScriptCases.uint8, value);
    }

    nextUint16(value: number): number {
        return TypeScriptCases.follow(TypeScriptCases.uint16, value);
    }

    nextUint32(value: number): number {
        return TypeScriptCases.follow(TypeScriptCases.uint32, value);
    }

    nextUint64(value: bigint): bigint {
        return TypeScriptCases.follow(TypeScriptCases.uint64, value);
    }

    nextFloat32(value: number): number {
        return TypeScriptCases.follow(TypeScriptCases.float32, value);
    }

    nextFloat64(value: number): number {
        return TypeScriptCases.follow(TypeScriptCases.float64, value);
    }

    nextText(value: string): string {
        return TypeScriptCases.follow(TypeScriptCases.texts, value);
    }

    nextBytes(value: Uint8Array): Uint8Array {
        return TypeScriptCases.follow(TypeScriptCases.bytes, value);
    }

    echoBool(value: boolean): boolean {
        return value;
    }

    echoInt8(value: number): number {
        return value;
    }

    echoInt16(value: number): number {
        return value;
    }

    echoInt32(value: number): number {
        return value;
    }

    echoInt64(value: bigint): bigint {
        return value;
    }

    echoUint8(value: number): number {
        return value;
    }

    echoUint16(value: number): number {
        return value;
    }

    echoUint32(value: number): number {
        return value;
    }

    echoUint64(value: bigint): bigint {
        return value;
    }

    echoFloat32(value: number): number {
        return value;
    }

    echoFloat64(value: number): number {
        return value;
    }

    echoText(value: string): string {
        return value;
    }

    echoBytes(value: Uint8Array): Uint8Array {
        return value;
    }

    malformedText(): string {
        return TypeScriptCases.malformedText;
    }
}
