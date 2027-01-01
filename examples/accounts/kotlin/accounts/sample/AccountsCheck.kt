package accounts.sample

import accounts.domain.User
import accounts.domain.UserStatus
import accounts.repository.LoginError
import accounts.repository.kotlin.Auth
import accounts.repository.kotlin.UserRepository
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import polyglue.support.kotlin.PolyGlueResult

private fun expect(condition: Boolean, what: String) {
    check(condition) { "The check failed: $what" }
}

// Signs in and works through every repository operation from Kotlin, suspending on each call the C++ implementation completes.
fun main() = runBlocking {
    System.loadLibrary("samples")
    val auth = Auth.create()
    val ana = User(1, "Ana", "ana@example.com", true, UserStatus.ACTIVE)
    expect(auth.login("ana", "correct-horse") == PolyGlueResult.Success(ana), "the signed in user")
    expect(auth.login("ana", "wrong") == PolyGlueResult.Failure(LoginError.INVALID_CREDENTIALS), "a wrong password is refused")

    val repository = UserRepository.shared()
    repository.deleteAll()
    expect(repository.count() == 0L, "an empty repository")
    expect(repository.save(ana) == ana, "the saved user")
    val others = listOf(User(2, "Bruno", null), User(3, "Carla", "carla@example.com", false, UserStatus.BLOCKED))
    expect(repository.saveAll(others) == others, "the saved list")
    expect(repository.count() == 3L, "three users")
    expect(repository.findAll().size == 3, "every user")
    expect(repository.findByStatus(UserStatus.BLOCKED).map { it.name() } == listOf("Carla"), "the blocked users")
    expect(repository.findById(2) == User(2, "Bruno", null, false, UserStatus.ACTIVE), "a user found by id with its defaults")
    expect(repository.findById(9) == null, "a missing user")
    expect(repository.exists(3), "an existing user")
    expect(repository.delete(3), "a removed user")
    expect(!repository.delete(3), "a user removed twice")
    expect(!repository.exists(3), "a removed user is gone")
    repository.deleteAll()
    expect(repository.count() == 0L, "a cleared repository")

    // A coroutine on another dispatcher calls the same objects, and suspending blocks no thread.
    val counted = withContext(Dispatchers.IO) { UserRepository.shared().count() }
    expect(counted == 0L, "a count from a worker thread")
    println("Kotlin accounts passed")
}
