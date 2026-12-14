// swift-tools-version: 5.9
import PackageDescription

// The journal grammar as a C library, for Swift apps that hand it to a
// tree-sitter runtime (Runestone, SwiftTreeSitter).
let package = Package(
    name: "TreeSitterHledger",
    products: [
        .library(name: "TreeSitterHledger", targets: ["TreeSitterHledger"]),
    ],
    targets: [
        .target(
            name: "TreeSitterHledger",
            path: "journal",
            exclude: ["grammar.js", "test", "src/grammar.json", "src/node-types.json"],
            sources: ["src/parser.c", "src/scanner.c"],
            publicHeadersPath: "bindings/swift",
            cSettings: [.headerSearchPath("src")]
        ),
    ],
    cLanguageStandard: .c11
)
