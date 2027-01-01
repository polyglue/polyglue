export class Mark {
    constructor(label: string, weight: number);
    readonly label: string;
    readonly weight: number;
    equals(other: unknown): boolean;
}
