// swift-tools-version: 6.0
import PackageDescription

// The Swift host of the pairs, as one library that the process of the other hosts opens. The generated bundles sit in the generated folder, one per module.
// The functions of the modules come from the app binary that is already in the process, whose folder the build passes to the linker. The library borrows the PolyGlue core of that binary, so it compiles the forwarders and no core.
let bundles = "generated"

let adapters = ["Adapters/DistanceAdapter.swift", "Adapters/MarkAdapter.swift"]
let folders = ["units", "roads", "rails", "pairs"]
let headers = ["pairs/support/c/include"] + folders.map { "\($0)/native-abi" }
let search: [SwiftSetting] = [.unsafeFlags(headers.flatMap { ["-Xcc", "-I\(Context.packageDirectory)/\(bundles)/\($0)"] })]

// A generated module compiles with the adapter of its external type, so its target starts at this folder and leaves every other file out.
func module(_ name: String, folder: String, dependencies: [Target.Dependency] = [], adapter: String? = nil) -> [Target] {
    let abi = "\(name)NativeABI"
    let bundle = "\(bundles)/\(folder)"
    let others = folders.filter { $0 != folder }.map { "\(bundles)/\($0)" }
    let excluded = ["Host", "Hosts", "\(bundle)/native-abi", "\(bundle)/support", "\(bundle)/polyglue-abi.json", "\(bundle)/polyglue-manifest.json"] + others + adapters.filter { $0 != adapter }

    return [
        .systemLibrary(name: abi, path: "\(bundle)/native-abi"),
        .target(name: name, dependencies: ["polyglue", "PolyGlue", "Hosts", .target(name: abi)] + dependencies, path: ".", exclude: excluded, sources: ["\(bundle)/\(folder).swift"] + adapters.filter { $0 == adapter }, swiftSettings: search),
    ]
}

let support: [Target] = [
    .systemLibrary(name: "polyglue", path: "\(bundles)/pairs/support/c/include"),
    .target(name: "BorrowedCore", path: "\(bundles)/pairs/support", exclude: ["CMakeLists.txt", "cmake", "c", "core/src", "cpp", "swift"], sources: ["core/borrowed"], publicHeadersPath: "core/borrowed", cxxSettings: [.headerSearchPath("c/include")]),
    .target(name: "PolyGlue", dependencies: ["polyglue", "BorrowedCore"], path: "\(bundles)/pairs/support/swift", swiftSettings: search),
    .target(name: "Hosts", path: "Hosts"),
]
let units = module("Units", folder: "units", adapter: "Adapters/DistanceAdapter.swift")
let roads = module("Roads", folder: "roads", dependencies: ["Units"])
let rails = module("Rails", folder: "rails", dependencies: ["Units"])
let pairs = module("Pairs", folder: "pairs", dependencies: ["Units", "Roads", "Rails"], adapter: "Adapters/MarkAdapter.swift")
let host: Target = .target(name: "PairsHost", dependencies: ["Pairs", "Units", "Roads", "Rails", "Hosts"], path: "Host", swiftSettings: search, linkerSettings: [.linkedLibrary("pairs_native")])

let package = Package(
    name: "PairsHost",
    platforms: [.macOS(.v15), .iOS(.v18), .tvOS(.v18), .watchOS(.v11), .visionOS(.v2), .macCatalyst(.v18)],
    products: [
        .library(name: "PairsHost", type: .dynamic, targets: ["PairsHost"])
    ],
    targets: support + units + roads + rails + pairs + [host],
    cxxLanguageStandard: .cxx20
)
