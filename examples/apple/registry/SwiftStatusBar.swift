import Foundation
import Services

/// The status bar of the app, which belongs to the main actor. The IDL asks for that, so the main thread creates it even when a worker thread asks for it first.
@MainActor
final class SwiftStatusBar: StatusBar {
    private let createdOnMainThread: Bool

    init() {
        createdOnMainThread = Thread.isMainThread
    }

    nonisolated func title() throws -> String {
        createdOnMainThread ? "Created on the main thread" : "Created on another thread"
    }
}
