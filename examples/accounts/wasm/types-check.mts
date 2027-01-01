import { PolyGlue } from "../../generated/support/wasm/polyglue.mjs";
import { Auth, LoginError, UserRepository } from "../repository/generated/js/repository.mjs";
import { User, UserStatus } from "../domain/generated/js/Domain.mjs";

// The repository declarations use the domain user, so TypeScript checks every result against the domain types.
export async function check(): Promise<number> {
    await PolyGlue.load();
    const signedIn = await Auth.create().login("ana", "correct-horse");
    const user: User = signedIn.ok ? signedIn.value : new User(0n, "Guest");
    const error: LoginError | null = signedIn.ok ? null : signedIn.error;
    const repository = UserRepository.shared();
    const saved: User = await repository.save(user);
    const found: User | null = await repository.findById(saved.id);
    const blocked: readonly User[] = await repository.findByStatus(UserStatus.Blocked);
    const removed: boolean = await repository.delete(saved.id);

    // @ts-expect-error A user id is a bigint.
    await repository.findById(1);

    return Number(await repository.count()) + blocked.length + (found === null ? 0 : 1) + (removed ? 1 : 0) + (error ?? 0);
}
