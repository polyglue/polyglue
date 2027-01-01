// swift-tools-version: 6.0
import PackageDescription

// An app that builds everything from source: the support folder, the generated Swift and C++ of one module, and its own Swift and C++ code. The file sits above the generated folder, because SwiftPM builds only what is inside the package folder.
let support = "generated/support"

let package = Package(
    name: "GreetingsCheck",
    platforms: [.macOS(.v15)],
    targets: [
        .target(name: "PolyGlueRuntime", path: support, sources: ["core/src"], publicHeadersPath: "c/include", cxxSettings: [.headerSearchPath("cpp/include")]),
        .target(name: "PolyGlue", dependencies: ["PolyGlueRuntime"], path: "\(support)/swift"),
        .target(name: "GreetingsC", dependencies: ["PolyGlueRuntime"], path: "generated/c", exclude: ["internal"], publicHeadersPath: "."),
        .target(name: "Greetings", dependencies: ["GreetingsC", "PolyGlue"], path: "generated/swift"),
        .target(name: "GreetingsCore", dependencies: ["PolyGlueRuntime"], path: ".", sources: ["cpp/greeter.cpp", "generated/bridge/common", "generated/c/internal"], publicHeadersPath: "generated/cpp", cxxSettings: [.headerSearchPath("generated"), .headerSearchPath("generated/c"), .headerSearchPath("\(support)/cpp/include")]),
        .executableTarget(name: "GreetingsCheck", dependencies: ["Greetings", "GreetingsCore", "PolyGlue"], path: "swift"),
    ],
    cxxLanguageStandard: .cxx20
)
