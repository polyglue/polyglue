using System;
using System.Linq;
using System.Threading.Tasks;
using Accounts.Domain;
using Accounts.Repository;
using PolyGlue;

namespace AccountsChecks;

// Signs in and works through every repository operation from C#, awaiting the C++ implementation.
internal static class Program
{
    private static void Expect(bool condition, string what)
    {
        if (!condition)
        {
            throw new InvalidOperationException($"The check failed: {what}");
        }
    }

    public static async Task<int> Main()
    {
        var auth = Auth.Create();
        var signedIn = await auth.LoginAsync("ana", "correct-horse");
        var ana = new User(1, "Ana", "ana@example.com", true, UserStatus.Active);
        Expect(signedIn == PolyGlueResult<User, LoginError>.Success(ana), "the signed in user");
        Expect(await auth.LoginAsync("ana", "wrong") == PolyGlueResult<User, LoginError>.Failure(LoginError.InvalidCredentials), "a wrong password is refused");

        var repository = UserRepository.Shared();
        await repository.DeleteAllAsync();
        Expect(await repository.CountAsync() == 0, "an empty repository");
        Expect(await repository.SaveAsync(signedIn.Value) == ana, "the saved user");
        User[] others = [new User(2, "Bruno", null), new User(3, "Carla", "carla@example.com", false, UserStatus.Blocked)];
        Expect((await repository.SaveAllAsync(others)).SequenceEqual(others), "the saved list");
        Expect(await repository.CountAsync() == 3, "three users");
        Expect((await repository.FindAllAsync()).Count == 3, "every user");
        Expect((await repository.FindByStatusAsync(UserStatus.Blocked)).Select(user => user.Name).SequenceEqual(["Carla"]), "the blocked users");
        Expect(await repository.FindByIdAsync(2) == new User(2, "Bruno", null, false, UserStatus.Active), "a user found by id with its defaults");
        Expect(await repository.FindByIdAsync(9) is null, "a missing user");
        Expect(await repository.ExistsAsync(3), "an existing user");
        Expect(await repository.DeleteAsync(3), "a removed user");
        Expect(!await repository.DeleteAsync(3), "a user removed twice");
        Expect(!await repository.ExistsAsync(3), "a removed user is gone");
        await repository.DeleteAllAsync();
        Expect(await repository.CountAsync() == 0, "a cleared repository");

        // A thread pool thread calls the same objects, and awaiting the task blocks no thread.
        var counted = await Task.Run(() => UserRepository.Shared().CountAsync());
        Expect(counted == 0, "a count from a worker thread");
        Console.WriteLine("C# accounts passed");
        return 0;
    }
}
