// swift-tools-version: 5.9
import PackageDescription

let package = Package(
    name: "GoPractice",
    platforms: [.macOS(.v12), .iOS(.v15)],
    products: [
        .library(name: "Practice", targets: ["Practice"]),
        .executable(name: "practice-gtp", targets: ["gtp"])
    ],
    targets: [
        .target(name: "Practice", publicHeadersPath: "include"),
        .executableTarget(name: "gtp", dependencies: ["Practice"]),
        .testTarget(name: "PracticeTests", dependencies: ["Practice"], path: "tests/Swift")
    ],
    cxxLanguageStandard: .cxx17
)
