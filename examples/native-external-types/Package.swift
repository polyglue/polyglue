// swift-tools-version: 6.0
import PackageDescription

// An app package that builds the generated Geo module with the app's adapters. The file sits above every folder it builds, because SwiftPM builds only what is inside the package folder.
// The Geo target compiles the generated source and the adapters together, and depends on the app's Maps module, which declares the host types.
let support = "generated/support"

let package = Package(
    name: "GeoCheck",
    platforms: [.macOS(.v12)],
    targets: [
        .target(name: "PolyGlueRuntime", path: support, sources: ["core/src"], publicHeadersPath: "c/include", cxxSettings: [.headerSearchPath("cpp/include")]),
        .target(name: "PolyGlue", dependencies: ["PolyGlueRuntime"], path: "\(support)/swift"),
        .target(name: "GeoC", dependencies: ["PolyGlueRuntime"], path: "swift/generated/c", exclude: ["internal"], publicHeadersPath: "."),
        .target(name: "Maps", path: "swift/Maps"),
        .target(name: "Geo", dependencies: ["GeoC", "Maps", "PolyGlue"], path: "swift", exclude: ["Check", "Maps", "generated/bridge", "generated/c", "generated/cpp"]),
        .target(name: "GeoCore", dependencies: ["PolyGlueRuntime"], path: ".", sources: ["swift/generated/bridge/common", "swift/generated/c/internal", "src/location-service.cpp"], publicHeadersPath: "include", cxxSettings: [.headerSearchPath("swift/generated"), .headerSearchPath("swift/generated/c"), .headerSearchPath("swift/generated/cpp"), .headerSearchPath("src"), .headerSearchPath("\(support)/cpp/include")]),
        .executableTarget(name: "GeoCheck", dependencies: ["Geo", "GeoCore", "Maps", "PolyGlue"], path: "swift/Check"),
    ],
    cxxLanguageStandard: .cxx20
)
