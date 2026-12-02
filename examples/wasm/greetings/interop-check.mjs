function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

function throws(expected, action, description) {
    try {
        action();
    } catch (error) {
        check(expected(error), `${description}: received ${error}`);
        return;
    }

    throw new Error(description);
}

// JavaScript calls the C++ factory directly, calls the object it returns and passes its own listener, which C++ calls back during the call.
export async function verifyInterop(createModule, api) {
    const { Greeter, services } = await api.loadBindings(createModule);
    const greeter = Greeter.create("Hello");
    const heard = [];
    const listener = {
        onGreeting(greeting) {
            heard.push(`${greeting.text} ${greeting.count}`);
        },
    };

    const greeting = greeter.greet("Ana");
    check(greeting instanceof api.Greeting && greeting.text === "Hello, Ana" && greeting.count === 1, "The C++ object returned by the factory answers calls");
    check(greeter.announce(listener, "Bia") === 2, "C++ returns its count after calling the listener");
    check(heard.join("|") === "Hello, Bia 2", "C++ called the JavaScript listener during the call");
    check(Greeter.create("Hi").greet("Caio").text === "Hi, Caio", "Every factory call creates a separate C++ object");
    const relay = {
        forward(received, name) {
            received.greet(name);
            return received;
        },
    };
    const relayed = greeter.relay(relay, "Duda");
    check(relayed.text === "Relayed, Duda" && relayed.count === 2, "C++ keeps calling the greeter the JavaScript relay returned");
    const badge = greeter.badge("Hey");
    check(badge instanceof api.Badge && badge.title === "Hey" && badge.greeter.greet("Eva").text === "Hey, Eva", "A record carries a C++ greeter to JavaScript");
    const notes = [];
    const noted = { onGreeting: (greeting) => notes.push(greeting.text) };
    const copy = { onGreeting: (greeting) => notes.push(`copy ${greeting.text}`) };
    check(greeter.post(new api.Note("Fia", noted), copy) === 3, "C++ greets through the note");
    check(notes.join("|") === "Hello, Fia|copy Hello, Fia", "C++ calls the listener inside the record and the optional copy");
    throws((error) => error.status === api.PolyGlueStatus.ProviderFailed, () => greeter.announce({ onGreeting: async () => {} }, "Hugo"), "A listener that answers with a Promise fails the call");
    throws((error) => error.status === api.PolyGlueStatus.ProviderFailed && error.details?.operation === "greetings.Greeter.greet" && error.details?.message === "A greeting needs a name" && error.message === "A greeting needs a name", () => greeter.greet(""), "A C++ failure reaches JavaScript with the operation and safe message it published");
    const refusing = { onGreeting: () => { throw new Error("The listener refused"); } };
    throws((error) => error.status === api.PolyGlueStatus.ProviderFailed && error.details?.operation === "greetings.GreetingListener.onGreeting" && error.details?.message === "The listener refused", () => greeter.announce(refusing, "Gil"), "A JavaScript listener's failure crosses into C++ and comes back with its operation and message");
    throws((error) => error instanceof TypeError, () => new api.Note("Gil", null), "A record rejects a missing listener");
    throws((error) => error instanceof TypeError, () => greeter.announce({}, "Davi"), "A listener without onGreeting is rejected before C++ runs");
    throws((error) => error instanceof TypeError, () => services.set(Greeter, greeter), "JavaScript cannot set a service that only C++ implements");
    throws((error) => error instanceof TypeError, () => services.set(api.Greeter, greeter), "The exported token names the same C++ service");

    // Releasing is optional. It frees the C++ greeter at once instead of waiting for the garbage collector, a second release does nothing and a later call fails.
    greeter.release();
    greeter.release();
    throws((error) => error.status === api.PolyGlueStatus.StaleHandle, () => greeter.greet("Eva"), "A released proxy no longer reaches C++");
    check(heard.length === 1, "The listener was called exactly once");
}
