import Downloads

@main
enum CancellationCheck {
    static func main() async throws {
        let downloads = try Downloads.shared()
        try await cancelRacesWithTheStart(downloads)
        try await cancelRacesWithTheEnd(downloads)
        print("Swift cancellation passed")
    }

    static func verify(_ condition: Bool, _ message: String) {
        guard condition else {
            fatalError(message)
        }
    }

    // An empty download only ends through its cancel, so a cancel that got lost before, during or after the start would wait here forever.
    static func cancelRacesWithTheStart(_ downloads: Downloads) async throws {
        for round in 0..<500 {
            let download = Task { try await downloads.download(size: 0) }

            for _ in 0..<(round % 5) {
                await Task.yield()
            }

            download.cancel()
            verify(await outcome(of: download) == nil, "A cancelled download throws CancellationError")
        }

        while try downloads.waiting() > 0 {
            await Task.yield()
        }
    }

    // The value or the cancel wins, and nothing else can come out.
    static func cancelRacesWithTheEnd(_ downloads: Downloads) async throws {
        for round in 1...500 {
            let download = Task { try await downloads.download(size: Int32(round)) }

            for _ in 0..<(round % 7) {
                await Task.yield()
            }

            download.cancel()
            let size = await outcome(of: download)
            verify(size == nil || size == Int32(round), "A download ends with its size or as cancelled")
            download.cancel()
        }

        verify(try await downloads.download(size: 3) == 3, "A download without a cancel completes")
    }

    // The size of the download, or nil when the cancel won.
    static func outcome(of download: Task<Int32, any Error>) async -> Int32? {
        do {
            return try await download.value
        } catch is CancellationError {
            return nil
        } catch {
            fatalError("Unexpected failure: \(error)")
        }
    }
}
