// swift-tools-version: 6.0
import Foundation
import PackageDescription

// The Swift host of the pairs, as one library that the process of the other hosts opens. The file sits above every folder it builds, because SwiftPM builds only what is inside the package folder.
// The functions of the modules come from the app binary that is already in the process, whose folder the build passes to the linker. The library borrows the PolyGlue core of that binary, so it compiles the forwarders and no core.
let support = "generated/support"

// SwiftPM warns about each file of a target folder that it does not build, so a target leaves out everything in this folder except its sources.
func others(in folder: String = "", sources: [String]) throws -> [String] {
    let names = try FileManager.default.contentsOfDirectory(atPath: "\(Context.packageDirectory)/\(folder)")

    return try names.sorted().flatMap { name in
        let path = "\(folder)\(name)"

        if sources.contains(path) {
            return [String]()
        }

        return sources.contains { $0.hasPrefix("\(path)/") } ? try others(in: "\(path)/", sources: sources) : [path]
    }
}

// A generated module compiles with the adapter of its external type.
func module(_ name: String, generated: String, dependencies: [String] = [], adapters: [String] = []) throws -> [Target] {
    let headers = dependencies.map { Target.Dependency.target(name: "\($0)C") }
    let sources = ["\(generated)/swift"] + adapters

    return [
        .target(name: "\(name)C", dependencies: ["BorrowedCore"] + headers, path: "\(generated)/c", exclude: ["internal"], publicHeadersPath: "."),
        .target(name: name, dependencies: ["Hosts", "PolyGlue", .target(name: "\(name)C")] + dependencies.map { .target(name: $0) }, path: ".", exclude: try others(sources: sources), sources: sources),
    ]
}

let runtime: [Target] = [
    .target(name: "BorrowedCore", path: support, sources: ["core/borrowed"], publicHeadersPath: "c/include"),
    .target(name: "PolyGlue", dependencies: ["BorrowedCore"], path: "\(support)/swift"),
    .target(name: "Hosts", path: "swift/Hosts"),
]
let units = try module("Units", generated: "modules/units/generated", adapters: ["swift/Adapters/DistanceAdapter.swift"])
let roads = try module("Roads", generated: "modules/roads/generated", dependencies: ["Units"])
let rails = try module("Rails", generated: "modules/rails/generated", dependencies: ["Units"])
let pairs = try module("Pairs", generated: "generated", dependencies: ["Units", "Roads", "Rails"], adapters: ["swift/Adapters/MarkAdapter.swift"])
let host: Target = .target(name: "PairsHost", dependencies: ["Pairs", "Units", "Roads", "Rails", "Hosts", "PolyGlue"], path: "swift/Host", linkerSettings: [.linkedLibrary("pairs")])

let package = Package(
    name: "PairsHost",
    platforms: [.macOS(.v15), .iOS(.v18), .tvOS(.v18), .watchOS(.v11), .visionOS(.v2), .macCatalyst(.v18)],
    products: [
        .library(name: "PairsHost", type: .dynamic, targets: ["PairsHost"])
    ],
    targets: runtime + units + roads + rails + pairs + [host],
    cxxLanguageStandard: .cxx20
)
