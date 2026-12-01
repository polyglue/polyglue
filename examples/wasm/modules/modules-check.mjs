import { resolve } from "node:path";
import { pathToFileURL } from "node:url";

function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

// The accounts module imports the domain module's types, and both modules reach one WebAssembly instance.
const [accountsPath, domainPath, compiledPath] = process.argv.slice(2);
const accounts = await import(pathToFileURL(resolve(accountsPath)));
const domain = await import(pathToFileURL(resolve(domainPath)));
const { default: createModule } = await import(pathToFileURL(resolve(compiledPath)));
const bindings = await accounts.loadBindings(createModule);
const domainBindings = domain.attachBindings(bindings);
const service = bindings.Accounts.create();
const clock = service.clock();

try {
    const user = service.find(7n);
    check(user instanceof domain.User && user.id === 7n && user.name === "user 7", "C++ returns a domain user to the accounts module");
    check(service.save(new accounts.Account(new domain.User(1n, "ann"), domain.Role.Member)) === domain.Role.Member, "An account carries a domain user and role to C++");
    check(service.save(new accounts.Account(new domain.User(2n, "annabel"), domain.Role.Member)) === domain.Role.Admin, "C++ answers with a domain role");
    check(clock.now() === 1001n && service.stamp(clock) === 10020n, "A C++ domain clock returned by the accounts module goes back to C++");
    check(service.stamp({ now: () => 5n }) === 50n, "A JavaScript domain clock reaches C++ through the accounts module");

    domainBindings.services.set(domain.Clock, { now: () => 9n });
    const shared = domainBindings.services.get(domain.Clock);
    check(shared.now() === 9n && service.stamp(shared) === 90n, "The attached domain bindings use the same instance");
    shared.close();
    domainBindings.services.clear(domain.Clock);

    let rejected = false;

    try {
        domain.attachBindings({});
    } catch (error) {
        rejected = error instanceof TypeError;
    }

    check(rejected, "Only the bindings of a PolyGlue module can be attached");
} finally {
    clock.close();
    service.close();
}

console.log("WASM32 modules interop passed");
