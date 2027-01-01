// swift-tools-version: 6.0
import PackageDescription

// An SDK made of two generated modules, its own Swift code and its C++ core as a binary target. The file sits above the modules, because SwiftPM builds only what is inside the package folder.
let support = "generated/support"

let package = Package(
    name: "AccountsSdk",
    platforms: [.macOS(.v15), .iOS(.v15)],
    products: [
        .library(name: "AccountsSdk", targets: ["AccountsSdk"]),
    ],
    targets: [
        // The support folder, which every module shares.
        .target(name: "PolyGlueRuntime", path: support, sources: ["core/src"], publicHeadersPath: "c/include", cxxSettings: [.headerSearchPath("cpp/include")]),
        .target(name: "PolyGlue", dependencies: ["PolyGlueRuntime"], path: "\(support)/swift"),

        // Each module is one C target with its C API and one Swift target.
        .target(name: "AppDomainC", dependencies: ["PolyGlueRuntime"], path: "domain/generated/c", exclude: ["internal"], publicHeadersPath: "."),
        .target(name: "AppDomain", dependencies: ["AppDomainC", "PolyGlue"], path: "domain/generated/swift"),
        .target(name: "AppRepositoryC", dependencies: ["AppDomainC", "PolyGlueRuntime"], path: "repository/generated/c", exclude: ["internal"], publicHeadersPath: "."),
        .target(name: "AppRepository", dependencies: ["AppDomain", "AppRepositoryC", "PolyGlue"], path: "repository/generated/swift"),

        // The C++ core comes compiled, and the SDK adds its own code beside the modules.
        .binaryTarget(name: "AccountsCore", path: "sdk/AccountsCore.xcframework"),
        .target(name: "AccountsSdk", dependencies: ["AccountsCore", "AppDomain", "AppRepository"], path: "sdk/AccountsSdk", linkerSettings: [.linkedLibrary("c++")]),

        .executableTarget(name: "SdkCheck", dependencies: ["AccountsSdk"], path: "sdk/SdkCheck"),
        .executableTarget(name: "ModulesCheck", dependencies: ["AccountsSdk", "AppDomain", "AppRepository", "PolyGlue"], path: "sdk/ModulesCheck"),
    ],
    cxxLanguageStandard: .cxx20
)
