// Per-call overhead of the Swift package: what one crossing into the library costs. Run it with bench/bench.sh. Prints one
// line per case:
//
//     bench swift <case> <nanoseconds per operation>
//
// The cases are the same in every language (bindings/bench.py explains them). The test double does almost no work, so the
// numbers are the cost of the binding itself: argument conversion, the foreign call and wrapping the result.

import Foundation
import Margen

// A function of the library that does nothing, called the way the package calls the library.
@_silgen_name("margen_abi_version") func abiVersionNoOp() -> Int32

let targetMilliseconds = 250.0

func now() -> Double {
    var time = timespec()
    clock_gettime(CLOCK_MONOTONIC, &time)
    return Double(time.tv_sec) * 1e3 + Double(time.tv_nsec) / 1e6
}

func timeBatch(_ operation: (Int) -> Void, _ count: Int) -> Double {
    let started = now()
    operation(count)
    return now() - started
}

func measure(_ operation: (Int) -> Void) -> Double {
    var count = 20000
    var elapsed = timeBatch(operation, count)
    while elapsed < targetMilliseconds / 4 {
        count *= 4
        elapsed = timeBatch(operation, count)
    }
    var best = elapsed / Double(count)
    for _ in 0..<3 {
        best = min(best, timeBatch(operation, count) / Double(count))
    }
    return best * 1e6
}

Library.initialize()   // this thread is the document thread
let document = try Window().document   // an empty window; its document
let element = try document.createElement("div")
_ = try document.appendChild(element)
let target = try document.createElement("span")
try target.addEventListener("ping", EventListener { _ in })
let event = try Event("ping")

var sink: Int32 = 0
let cases: [(String, (Int) -> Void)] = [
    ("no-op call", { count in for _ in 0..<count { sink &+= abiVersionNoOp() } }),
    ("string round trip", { count in
        for _ in 0..<count {
            try! element.setId("hello, world")
            sink &+= Int32(truncatingIfNeeded: element.id.utf8.count)
        }
    }),
    ("handle retain and release", { count in
        for _ in 0..<count {
            if document.firstChild != nil { sink &+= 1 }
        }
    }),
    ("callback", { count in for _ in 0..<count { _ = try! target.dispatchEvent(event) } }),
]
for (name, operation) in cases {
    print("bench swift \(name) \(String(format: "%.0f", measure(operation)))")
}
withExtendedLifetime((document, element, target, event)) {}
if sink == 7 { print("") }   // keeps the loops' results observable, so the optimizer cannot remove them
