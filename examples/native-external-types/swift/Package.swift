// swift-tools-version: 6.0
import PackageDescription

// An app package that builds the generated Geo module with the app's adapters. The generated bundle sits in the generated folder.
// The Geo target compiles the generated source and the adapters together, and depends on the app's Maps module, which declares the host types.
let bundle = "generated"
let package = Package(
    name: "GeoCheck",
    platforms: [.macOS(.v12)],
    targets: [
        .target(name: "PolyGlueRuntime", path: "\(bundle)/support", sources: ["core/src"], publicHeadersPath: "c/include", cxxSettings: [.headerSearchPath("cpp/include")]),
        .systemLibrary(name: "GeoNativeABI", path: "\(bundle)/native-abi"),
        .target(name: "PolyGlue", dependencies: ["PolyGlueRuntime"], path: "\(bundle)/support/swift"),
        .target(name: "Maps", path: "Maps"),
        .target(name: "Geo", dependencies: ["Maps", "PolyGlue", "PolyGlueRuntime", "GeoNativeABI"], path: ".", exclude: ["Check", "Maps", "\(bundle)/native-abi", "\(bundle)/polyglue-abi.json", "\(bundle)/polyglue-manifest.json", "\(bundle)/support"], sources: ["Adapters", "\(bundle)/geo.swift"]),
        .executableTarget(name: "GeoCheck", dependencies: ["Geo", "Maps"], path: "Check", linkerSettings: [.linkedLibrary("geo-core"), .linkedLibrary("c++")]),
    ],
    cxxLanguageStandard: .cxx20
)
