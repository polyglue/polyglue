import { Greeting, GreetingListener, loadBindings } from "./bundle/polyglue-wasm.mjs";
import type { Bindings, Greeter, GreeterRelay } from "./bundle/polyglue-wasm.mjs";

export async function greet(createModule: (options: Record<string, unknown>) => Promise<object>): Promise<number> {
    const bindings: Bindings = await loadBindings(createModule);
    const greeter: Greeter & { close(): void } = bindings.Greeter.create("Hello");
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
    bindings.services.set(GreetingListener, listener);
    // @ts-expect-error Greeter is implemented in C++, so JavaScript cannot set its service.
    bindings.services.set(bindings.Greeter, greeter);
    // @ts-expect-error A static factory takes the declared prefix argument.
    bindings.Greeter.create();
    greeter.close();
    return count;
}
