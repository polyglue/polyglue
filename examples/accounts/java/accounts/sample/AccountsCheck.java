package accounts.sample;

import accounts.domain.User;
import accounts.domain.UserStatus;
import accounts.repository.Auth;
import accounts.repository.LoginError;
import accounts.repository.UserRepository;
import java.util.List;
import polyglue.support.PolyGlueResult;

/** Signs in and works through every repository operation from Java, waiting on each future the C++ implementation completes. */
public final class AccountsCheck {
    private AccountsCheck() {}

    private static void expect(boolean condition, String what) {
        if (!condition) {
            throw new IllegalStateException("The check failed: " + what);
        }
    }

    private static void joinWorker(Thread worker) {
        try {
            worker.join();
        } catch (InterruptedException error) {
            Thread.currentThread().interrupt();
            throw new IllegalStateException("The worker thread was interrupted", error);
        }
    }

    public static void main(String[] arguments) {
        System.loadLibrary("samples");
        Auth auth = Auth.create();
        User ana = new User(1, "Ana", "ana@example.com", true, UserStatus.ACTIVE);
        expect(auth.login("ana", "correct-horse").join().equals(PolyGlueResult.success(ana)), "the signed in user");
        expect(auth.login("ana", "wrong").join().equals(PolyGlueResult.failure(LoginError.INVALID_CREDENTIALS)), "a wrong password is refused");

        UserRepository repository = UserRepository.shared();
        repository.deleteAll().join();
        expect(repository.count().join() == 0, "an empty repository");
        expect(repository.save(ana).join().equals(ana), "the saved user");
        List<User> others = List.of(new User(2, "Bruno", null), new User(3, "Carla", "carla@example.com", false, UserStatus.BLOCKED));
        expect(repository.saveAll(others).join().equals(others), "the saved list");
        expect(repository.count().join() == 3, "three users");
        expect(repository.findAll().join().size() == 3, "every user");
        expect(repository.findByStatus(UserStatus.BLOCKED).join().stream().map(User::name).toList().equals(List.of("Carla")), "the blocked users");
        expect(new User(2, "Bruno", null, false, UserStatus.ACTIVE).equals(repository.findById(2).join()), "a user found by id with its defaults");
        expect(repository.findById(9).join() == null, "a missing user");
        expect(repository.exists(3).join(), "an existing user");
        expect(repository.delete(3).join(), "a removed user");
        expect(!repository.delete(3).join(), "a user removed twice");
        expect(!repository.exists(3).join(), "a removed user is gone");
        repository.deleteAll().join();
        expect(repository.count().join() == 0, "a cleared repository");

        // A thread the app creates calls the same objects, and join() blocks only that thread.
        long[] counted = {-1};
        Thread worker = new Thread(() -> counted[0] = UserRepository.shared().count().join());
        worker.start();
        joinWorker(worker);
        expect(counted[0] == 0, "a count from a worker thread");
        System.out.println("Java accounts passed");
    }
}
