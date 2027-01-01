import asyncio

from accounts_domain.user import User
from accounts_domain.user_status import UserStatus
from accounts_repository.auth import Auth
from accounts_repository.login_error import LoginError
from accounts_repository.user_repository import UserRepository
from polyglue_support.failure import Failure
from polyglue_support.success import Success


class AccountsCheck:
    """Signs in and works through every repository operation from Python, awaiting the C++ implementation on the event loop."""

    @staticmethod
    def expect(condition: bool, what: str) -> None:
        if not condition:
            raise AssertionError(f"The check failed: {what}")

    async def run(self) -> None:
        auth = Auth.create()
        signed_in = await auth.login("ana", "correct-horse")
        AccountsCheck.expect(signed_in == Success(User(id=1, name="Ana", email="ana@example.com", logged_in=True, status=UserStatus.ACTIVE)), "the signed in user")
        AccountsCheck.expect(await auth.login("ana", "wrong") == Failure(LoginError.INVALID_CREDENTIALS), "a wrong password is refused")
        assert isinstance(signed_in, Success)

        repository = UserRepository.shared()
        await repository.delete_all()
        AccountsCheck.expect(await repository.count() == 0, "an empty repository")
        AccountsCheck.expect(await repository.save(signed_in.value) == signed_in.value, "the saved user")
        others = [User(id=2, name="Bruno", email=None), User(id=3, name="Carla", email="carla@example.com", status=UserStatus.BLOCKED)]
        AccountsCheck.expect(list(await repository.save_all(others)) == others, "the saved list")
        AccountsCheck.expect(await repository.count() == 3, "three users")
        AccountsCheck.expect(len(await repository.find_all()) == 3, "every user")
        AccountsCheck.expect([user.name for user in await repository.find_by_status(UserStatus.BLOCKED)] == ["Carla"], "the blocked users")
        AccountsCheck.expect(await repository.find_by_id(2) == User(id=2, name="Bruno", email=None, logged_in=False, status=UserStatus.ACTIVE), "a user found by id with its defaults")
        AccountsCheck.expect(await repository.find_by_id(9) is None, "a missing user")
        AccountsCheck.expect(await repository.exists(3), "an existing user")
        AccountsCheck.expect(await repository.delete(3), "a removed user")
        AccountsCheck.expect(not await repository.delete(3), "a user removed twice")
        AccountsCheck.expect(not await repository.exists(3), "a removed user is gone")
        await repository.delete_all()
        AccountsCheck.expect(await repository.count() == 0, "a cleared repository")

        # A worker thread runs its own event loop, and the call there leaves this loop free.
        counted = await asyncio.to_thread(asyncio.run, UserRepository.shared().count())
        AccountsCheck.expect(counted == 0, "a count from a worker thread")
        print("Python accounts passed")


if __name__ == "__main__":
    asyncio.run(AccountsCheck().run())
