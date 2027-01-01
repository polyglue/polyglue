// The JavaScript HttpTransport. fetch runs on the event loop, so a request never blocks it.
export class FetchTransport {
    constructor(api) {
        this.api = api;
    }

    async fetch(input, body) {
        const headers = new Headers(input.headers.map((field) => [field.name, field.value]));
        const response = await fetch(input.url, { method: input.method, headers, body: body ?? undefined, signal: AbortSignal.timeout(5000) });
        const data = new Uint8Array(await response.arrayBuffer());
        const fields = [...response.headers].map(([name, value]) => new this.api.HttpHeader(name, value));
        return new this.api.HttpReply(response.status, fields, data);
    }
}
