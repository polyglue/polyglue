import { PolyGlue, PolyGlueError, ServiceRegistry } from "../../greetings/generated/support/wasm/polyglue.mjs";
import { Badge, Greeter, Greeting, GreetingListener, Note } from "../../greetings/generated/js/greetings.mjs";
import type { PolyGlueErrorDetails } from "../../greetings/generated/support/wasm/polyglue.mjs";
import type { GreeterRelay } from "../../greetings/generated/js/greetings.mjs";

export async function greet(): Promise<number> {
    await PolyGlue.load();
    const greeter: Greeter = Greeter.create("Hello");
    const listener: GreetingListener = {
        onGreeting(greeting: Greeting): void {
            console.log(greeting.text);
        },
    };
    const greeting: Greeting = greeter.greet("Ana");
    const count: number = greeter.announce(listener, greeting.text);
    const relay: GreeterRelay = {
        forward(received: Greeter, name: string): Greeter {
            received.greet(name);
            return received;
        },
    };
    const relayed: Greeting = greeter.relay(relay, "Caio");
    console.log(relayed.count);
    const badge: Badge = greeter.badge("Hey");
    const fromBadge: Greeting = badge.greeter.greet("Eva");
    const posted: number = greeter.post(new Note(fromBadge.text, listener), null);
    console.log(posted);
    ServiceRegistry.set(GreetingListener, listener);
    // @ts-expect-error Greeter is implemented in C++, so JavaScript cannot set its service.
    ServiceRegistry.set(Greeter, greeter);
    // @ts-expect-error A static factory takes the declared prefix argument.
    Greeter.create();
    // Releasing is optional: it frees the C++ greeter now instead of when the garbage collector collects it.
    PolyGlue.release(greeter);
    return count;
}

// A failed call carries the operation, phase and safe message the failing side published, or null.
export function detailsOf(error: PolyGlueError): string {
    const details: PolyGlueErrorDetails | null = error.details;
    return details === null ? error.message : `${details.operation} ${details.phase}: ${details.message}`;
}
