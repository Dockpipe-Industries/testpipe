// swift-tools-version: 5.7
import PackageDescription

let package = Package(
    name: "TestPipe",
    products: [
        .library(name: "TestPipe", targets: ["TestPipe"])
    ],
    targets: [
        .systemLibrary(name: "CTestPipe", path: "CTestPipe"),
        .target(name: "TestPipe", dependencies: ["CTestPipe"], path: "TestPipe")
    ]
)
