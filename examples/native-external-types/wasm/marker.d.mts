export class Marker {
    constructor(title: string, onTap: () => number);
    readonly title: string;
    tap(): number;
}
