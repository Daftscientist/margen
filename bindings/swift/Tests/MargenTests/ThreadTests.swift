// Calls from many threads, and the `async` variants (docs/BINDINGS.md, section 18). None of these tests runs its body on
// a thread of its own making: Dispatch's threads, plain `Thread`s and the cooperative pool all call the library directly.
//
// Against the test double, which lets one thread in at a time, these show that the package holds no thread rule of its
// own: a failure reads its own error, a listener runs on the thread that caused it, and an object is released on the
// thread that drops it. The same file runs against the engine's own thread in the engine run.

import Foundation
import XCTest
@testable import Margen

private final class Counter: @unchecked Sendable {
    private let lock = NSLock()
    private var value = 0
    func add(_ amount: Int = 1) { lock.lock(); value += amount; lock.unlock() }
    var count: Int { lock.lock(); defer { lock.unlock() }; return value }
}

final class ThreadTests: EngineTestCase {
    func testManyThreadsUseOneDocument() throws {
        let wrong = Counter()
        let threads = 16
        do {
            let document = try Window().document
            let root = try document.createElement("div")
            let classes = root.classList
            DispatchQueue.concurrentPerform(iterations: threads) { g in
                for n in 0..<100 {
                    do {
                        let child = try document.createElement("span")
                        try child.setAttribute("data-from", "\(g)")
                        try root.appendChild(child)
                        try classes.add("g\(g)-n\(n)")
                        if try child.getAttribute("data-from") != "\(g)" { wrong.add() }
                    } catch {
                        wrong.add()
                    }
                }
            }
            XCTAssertEqual(classes.length, UInt32(threads * 100), "every class name was added once")
        }
        XCTAssertEqual(wrong.count, 0)
    }

    func testAFailureReadsItsOwnError() throws {
        let wrong = Counter()
        do {
            let document = try Window().document
            let classes = try document.createElement("div").classList
            DispatchQueue.concurrentPerform(iterations: 16) { g in
                for n in 0..<200 {
                    // Two different failures, so a message read from another call's error would show.
                    if (g + n) % 2 == 0 {
                        do { _ = try document.createElement("two words"); wrong.add() } catch let error as DOMException {
                            if error.name != "InvalidCharacterError" { wrong.add() }
                        } catch { wrong.add() }
                    } else {
                        do { try classes.add(""); wrong.add() } catch let error as DOMException {
                            if error.name != "SyntaxError" { wrong.add() }
                        } catch { wrong.add() }
                    }
                }
            }
        }
        XCTAssertEqual(wrong.count, 0, "calls that read another call's error")
    }

    func testAListenerRunsOnTheThreadThatCausedIt() throws {
        let wrong = Counter()
        let heard = Counter()
        do {
            let document = try Window().document
            DispatchQueue.concurrentPerform(iterations: 8) { g in
                do {
                    let caller = pthread_self()
                    let target = try document.createElement("p")
                    // The listener finds its target through the event: holding `target` would make a cycle that
                    // nothing frees (docs/BINDINGS.md, section 2).
                    try target.addEventListener("ping", EventListener { event in
                        heard.add()
                        if pthread_equal(pthread_self(), caller) == 0 { wrong.add() }
                        // A call from inside the listener goes through the same path and succeeds.
                        if let element = event.currentTarget?.downcast(to: Element.self) {
                            do { try element.setId("heard-\(g)") } catch { wrong.add() }
                        }
                    })
                    for _ in 0..<50 { _ = try target.dispatchEvent(try Event("ping")) }
                    if target.id != "heard-\(g)" { wrong.add() }
                } catch {
                    wrong.add()
                }
            }
        }
        XCTAssertEqual(wrong.count, 0)
        XCTAssertEqual(heard.count, 8 * 50)
    }

    func testAnObjectIsReleasedOnTheThreadThatDropsIt() throws {
        var object: Element? = try Window().document.createElement("div")
        XCTAssertEqual(testdoubleLiveObjects(), 1, "the element, whose document is already gone")
        XCTAssertEqual(object?.tagName, "DIV")
        let done = DispatchSemaphore(value: 0)
        let thread = Thread {
            object = nil
            done.signal()
        }
        thread.start()
        done.wait()
        // The release was a call like any other, made from the dropping thread: nothing waits in a queue.
        XCTAssertEqual(testdoublePendingReleases(), 0)
        XCTAssertEqual(testdoubleLiveObjects(), 0)
    }

    func testWhatACallCostsOnAThreadOfItsOwn() throws {
        let document = try Window().document
        let element = try document.createElement("div")
        let calls = 20000
        func timed(_ body: () -> Void) -> Double {
            var best = Double.infinity
            for _ in 0..<3 {
                let started = DispatchTime.now().uptimeNanoseconds
                body()
                best = min(best, Double(DispatchTime.now().uptimeNanoseconds - started) / Double(calls))
            }
            return best
        }
        let nanoseconds = timed { for _ in 0..<calls { _ = element.tagName } }
        print("cost swift element.tagName: \(Int(nanoseconds)) ns")
    }
}

final class AsyncTests: EngineTestCase {
    func testAnAsyncCallReturnsItsResult() async throws {
        let document = try Window().document
        let element = try await document.createElement("section")
        try await element.setAttribute("data-x", "héllo")
        let attribute = try await element.getAttribute("data-x")
        XCTAssertEqual(attribute, "héllo")
        let missing = try await element.getAttribute("missing")
        XCTAssertNil(missing)
        let node = try await document.appendChild(element)
        XCTAssertTrue(node == element)
        let hasChildren = try await document.hasChildNodes()
        XCTAssertTrue(hasChildren)
    }

    func testAFailedAsyncCallThrows() async throws {
        let document = try Window().document
        do {
            _ = try await document.createElement("two words")
            XCTFail("did not throw")
        } catch let error as DOMException {
            XCTAssertEqual(error.name, "InvalidCharacterError")
        }
        // The actor goes on after a failure.
        let div = try await document.createElement("div")
        XCTAssertEqual(div.tagName, "DIV")
    }

    func testManyTasksAtOnceAreAllRun() async throws {
        let document = try Window().document
        let root = try await document.createElement("div")
        let classes = root.classList
        try await withThrowingTaskGroup(of: Void.self) { group in
            for n in 0..<64 {
                group.addTask {
                    let element = try await document.createElement("em")
                    try await element.setAttribute("id", "e\(n)")
                    try classes.add("t\(n)")
                }
            }
            try await group.waitForAll()
        }
        XCTAssertEqual(classes.length, 64)
    }

    func testSeveralCallsInOneHop() async throws {
        let document = try Window().document
        let count = try await Engine.shared.run {
            let classes = try document.createElement("div").classList
            for n in 0..<100 { try classes.add("c\(n)") }
            return classes.length
        }
        XCTAssertEqual(count, 100)
    }

    func testAListenerRunsWhenTheCallIsAsync() async throws {
        let document = try Window().document
        let target = try await document.createElement("p")
        let heard = Counter()
        try await target.addEventListener("ping", EventListener { _ in heard.add() })
        let notCancelled = try await target.dispatchEvent(try Event("ping"))
        XCTAssertTrue(notCancelled)
        XCTAssertEqual(heard.count, 1)
    }
}
