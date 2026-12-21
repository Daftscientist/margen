// swift-tools-version:5.7
//
// Swift bindings for Margen's web APIs. See README.md.
//
// The package needs Margen's C headers and shared library. It does not bring them: tell the compiler where they are,
//
//     swift build -Xcc -I/path/to/include -Xlinker -L/path/to/lib
//
// (the include directory is the one that holds margen/dom.h; the lib directory the one with libmargen).

import PackageDescription

let package = Package(
    name: "Margen",
    products: [
        .library(name: "Margen", targets: ["Margen"]),
    ],
    targets: [
        // The C headers, as a module Swift can import.
        .systemLibrary(name: "CMargen", path: "Sources/CMargen"),
        .target(name: "Margen", dependencies: ["CMargen"]),
        .testTarget(name: "MargenTests", dependencies: ["Margen"]),
        // Measures what one call into the library costs: bench/bench.sh. Not part of the library.
        .executableTarget(name: "MargenBench", dependencies: ["Margen"]),
    ]
)
