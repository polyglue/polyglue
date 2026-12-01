// This file must not compile: two child tasks capture the same mutable object that is not Sendable, which Swift 6 strict concurrency rejects as a data race. The Swift workflow checks that the compiler reports it.
final class Counter {
    var value = 0
}

func seededRace() async -> Int {
    let counter = Counter()

    await withTaskGroup(of: Void.self) { group in
        group.addTask {
            counter.value += 1
        }

        group.addTask {
            counter.value += 1
        }
    }

    return counter.value
}
