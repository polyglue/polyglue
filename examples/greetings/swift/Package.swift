// swift-tools-version: 6.0
import Foundation
import PackageDescription

// A clean consumer of the generated SwiftPM package. CI passes the generated Swift bundle and the folder of the static libraries built from the C++ core.
let environment = Context.environment

guard let bundle = environment["POLYGLUE_SWIFT_BUNDLE"], let native = environment["POLYGLUE_NATIVE_LIBRARIES"] else {
    fatalError("Set POLYGLUE_SWIFT_BUNDLE to the generated Swift bundle and POLYGLUE_NATIVE_LIBRARIES to the folder of the C++ core libraries")
}

let package = Package(
    name: "GreetingsCheck",
    platforms: [.macOS(.v15)],
    dependencies: [
        .package(path: bundle),
    ],
    targets: [
        .executableTarget(
            name: "GreetingsCheck",
            dependencies: [.product(name: "GreetingsBindings", package: URL(fileURLWithPath: bundle).lastPathComponent)],
            path: ".",
            sources: ["GreetingsCheck.swift"],
            linkerSettings: [.unsafeFlags(["-L\(native)", "-lgreetings-core", "-lc++"])]
        ),
    ]
)
