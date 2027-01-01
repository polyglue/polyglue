import { User, UserStatus } from "../domain/generated/js/Domain.mjs";
import { PolyGlue } from "../../generated/support/wasm/polyglue.mjs";
import { Auth, LoginError, UserRepository } from "../repository/generated/js/repository.mjs";

function expect(condition, what) {
    if (!condition) {
        throw new Error(`The check failed: ${what}`);
    }
}

// Signs in and works through every repository operation from JavaScript, awaiting the C++ implementation inside the one app binary.
await PolyGlue.load();

const auth = Auth.create();
const signedIn = await auth.login("ana", "correct-horse");
const ana = new User(1n, "Ana", { email: "ana@example.com", loggedIn: true, status: UserStatus.Active });
expect(signedIn.ok && signedIn.value.equals(ana), "the signed in user");
const refused = await auth.login("ana", "wrong");
expect(!refused.ok && refused.error === LoginError.InvalidCredentials, "a wrong password is refused");

const repository = UserRepository.shared();
await repository.deleteAll();
expect((await repository.count()) === 0n, "an empty repository");
expect((await repository.save(ana)).equals(ana), "the saved user");
const others = [new User(2n, "Bruno"), new User(3n, "Carla", { email: "carla@example.com", status: UserStatus.Blocked })];
const saved = await repository.saveAll(others);
expect(saved.length === 2 && saved.every((user, index) => user.equals(others[index])), "the saved list");
expect((await repository.count()) === 3n, "three users");
expect((await repository.findAll()).length === 3, "every user");
const blocked = await repository.findByStatus(UserStatus.Blocked);
expect(blocked.length === 1 && blocked[0].name === "Carla", "the blocked users");
const bruno = await repository.findById(2n);
expect(bruno !== null && bruno.equals(new User(2n, "Bruno", { email: null, loggedIn: false, status: UserStatus.Active })), "a user found by id with its defaults");
expect((await repository.findById(9n)) === null, "a missing user");
expect(await repository.exists(3n), "an existing user");
expect(await repository.delete(3n), "a removed user");
expect(!(await repository.delete(3n)), "a user removed twice");
expect(!(await repository.exists(3n)), "a removed user is gone");
await repository.deleteAll();
expect((await repository.count()) === 0n, "a cleared repository");
console.log("JavaScript accounts passed");
