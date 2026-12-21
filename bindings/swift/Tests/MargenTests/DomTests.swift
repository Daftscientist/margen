// Tests of the Swift package against the C test double (bindings/testdouble). Run them with test/run.sh.

import Foundation
import XCTest
@testable import Margen

// The test double's own counters (the real library has none).
@_silgen_name("margen_testdouble_live_objects") func testdoubleLiveObjects() -> Int32
@_silgen_name("margen_testdouble_live_strings") func testdoubleLiveStrings() -> Int32
@_silgen_name("margen_testdouble_pending_releases") func testdoublePendingReleases() -> Int32
@_silgen_name("margen_testdouble_wrong_thread_calls") func testdoubleWrongThreadCalls() -> Int32

/// Every call into the library is made on one thread, as an application would do it.
final class DocumentThread {
    static let shared = DocumentThread()
    private let condition = NSCondition()
    private var queue: [() -> Void] = []

    private init() {
        let thread = Thread { [self] in
            while true {
                condition.lock()
                while queue.isEmpty { condition.wait() }
                let work = queue.removeFirst()
                condition.unlock()
                work()
            }
        }
        thread.name = "document thread"
        thread.start()
    }

    /// Runs `body` on the document thread and waits for it. Objects made inside it are gone when it returns.
    func run(_ body: @escaping () throws -> Void) throws {
        var failure: Error?
        let done = DispatchSemaphore(value: 0)
        condition.lock()
        queue.append {
            do { try body() } catch { failure = error }
            done.signal()
        }
        condition.signal()
        condition.unlock()
        done.wait()
        if let failure = failure { throw failure }
    }
}

class EngineTestCase: XCTestCase {
    override func setUpWithError() throws {
        try DocumentThread.shared.run { Library.initialize() }
        XCTAssertEqual(testdoubleLiveObjects(), 0, "objects left over from an earlier test")
    }

    override func tearDown() {
        XCTAssertEqual(testdoubleLiveObjects(), 0, "this test leaked objects")
        XCTAssertEqual(testdoubleLiveStrings(), 0, "this test leaked strings")
        XCTAssertEqual(testdoubleWrongThreadCalls(), 0)
    }

    func onDocumentThread(_ body: @escaping () throws -> Void) throws {
        try DocumentThread.shared.run(body)
    }
}

final class HandleTests: EngineTestCase {
    func testCreateAndNavigate() throws {
        try onDocumentThread {
            let document = try Document()
            let div = try document.createElement("div")
            XCTAssertEqual(div.tagName, "DIV")
            XCTAssertNil(div.firstChild)
            let same = try document.appendChild(div)
            XCTAssertEqual(div, same)
            XCTAssertTrue(try document.hasChildNodes())
            XCTAssertEqual(document.firstChild, div)
        }
    }

    func testObjectsAreReleasedWhenTheLastReferenceGoes() throws {
        try onDocumentThread {
            let document = try Document()
            // Swift may release a value as soon as it is last used, so the element is kept alive to the end of the check.
            let div = try document.createElement("div")
            XCTAssertEqual(testdoubleLiveObjects(), 2)
            withExtendedLifetime(div) {}
        }
        XCTAssertEqual(testdoubleLiveObjects(), 0)
    }

    func testTheTreeKeepsChildrenAlive() throws {
        var child: Node?
        try onDocumentThread {
            let document = try Document()
            try document.appendChild(try document.createElement("p"))
            child = document.firstChild
        }
        XCTAssertEqual(testdoubleLiveObjects(), 1)
        try onDocumentThread {
            XCTAssertEqual(child!.nodeName, "P")
            child = nil
        }
    }

    func testDowncast() throws {
        try onDocumentThread {
            let document = try Document()
            let node = try document.appendChild(try document.createElement("span"))
            let element = node.downcast(to: Element.self)
            XCTAssertEqual(element?.tagName, "SPAN")
            XCTAssertNil(document.downcast(to: Element.self))
            XCTAssertNotNil(document.downcast(to: Document.self))
        }
    }

    func testAnElementIsANodeAndAnEventTarget() throws {
        try onDocumentThread {
            let document = try Document()
            let element = try document.createElement("div")
            let node: Node = element
            let target: EventTarget = element
            XCTAssertEqual(node.nodeName, "DIV")
            XCTAssertEqual(target, element)
        }
    }
}

final class StringTests: EngineTestCase {
    func testAttributesRoundTripUtf8() throws {
        try onDocumentThread {
            let div = try Document().createElement("div")
            let text = "héllo 世界 😀"
            try div.setId(text)
            XCTAssertEqual(div.id, text)
            try div.setAttribute("data-x", "")
            XCTAssertEqual(try div.getAttribute("data-x"), "")
        }
    }

    func testNullString() throws {
        try onDocumentThread {
            XCTAssertNil(try Document().createElement("div").getAttribute("missing"))
        }
    }

    func testStringsArePassedWithTheirLength() throws {
        try onDocumentThread {
            let document = try Document()
            // The test double checks every byte of a name. If the binding stopped at the NUL ("a") this would succeed.
            XCTAssertThrowsError(try document.createElement("a\0b")) { error in
                XCTAssertEqual((error as? DOMException)?.kind, .invalidCharacter)
            }
        }
    }

    func testSequencesOfStrings() throws {
        try onDocumentThread {
            let div = try Document().createElement("div")
            let classes = div.classList
            try classes.add("a", "b", "a")
            XCTAssertEqual(classes.value, "a b")
            XCTAssertEqual(classes.length, 2)
            try classes.add()
            XCTAssertEqual(try div.getAttribute("class"), "a b")
        }
    }
}

final class ErrorTests: EngineTestCase {
    func testInvalidCharacter() throws {
        try onDocumentThread {
            let document = try Document()
            do {
                _ = try document.createElement("not a name")
                XCTFail("should have thrown")
            } catch let error as DOMException {
                XCTAssertEqual(error.kind, .invalidCharacter)
                XCTAssertEqual(error.code, 5)
                XCTAssertEqual(error.name, "InvalidCharacterError")
                XCTAssertEqual(error.message, "The string contains invalid characters.")
                XCTAssertEqual(error.description, "InvalidCharacterError: The string contains invalid characters.")
            }
        }
    }

    func testHierarchyRequest() throws {
        try onDocumentThread {
            let document = try Document()
            let parent = try document.createElement("div")
            let child = try document.createElement("div")
            try parent.appendChild(child)
            XCTAssertThrowsError(try child.appendChild(parent)) { error in
                XCTAssertEqual((error as? DOMException)?.kind, .hierarchyRequest)
            }
        }
    }

    func testAFailedCallChangesNothing() throws {
        try onDocumentThread {
            let classes = try Document().createElement("div").classList
            try classes.add("ok")
            XCTAssertThrowsError(try classes.add("fine", "has space"))
            XCTAssertEqual(classes.value, "ok")
        }
    }
}

final class DictionaryAndUnionTests: EngineTestCase {
    func testEventInitDictionary() throws {
        try onDocumentThread {
            let document = try Document()
            XCTAssertFalse(try Event(document, "click").bubbles)
            XCTAssertTrue(try Event(document, "click", EventInit(bubbles: true)).bubbles)
            XCTAssertFalse(try Event(document, "click", EventInit()).bubbles)
        }
    }

    func testAUnionTakesADictionaryABooleanOrNothing() throws {
        try onDocumentThread {
            let document = try Document()
            let div = try document.createElement("div")
            var calls: [String] = []
            let listener = EventListener { event in calls.append(event.type) }
            try div.addEventListener("a", listener, .addEventListenerOptions(AddEventListenerOptions(once: true)))
            try div.addEventListener("b", listener, .bool(true))
            try div.addEventListener("c", listener, nil)
            try div.addEventListener("d", listener)
            try div.addEventListener("e", nil)
            for name in ["a", "a", "b"] {
                try div.dispatchEvent(try Event(document, name))
            }
            XCTAssertEqual(calls, ["a", "b"])
        }
    }
}

final class CallbackTests: EngineTestCase {
    func testTheListenerReceivesTheEvent() throws {
        try onDocumentThread {
            let document = try Document()
            let div = try document.createElement("div")
            var seen: [String] = []
            // The closure must not hold div: the engine keeps it alive as long as div lives, so the pair would never be
            // freed (docs/BINDINGS.md, section 2). It gets the target from the event instead.
            try div.addEventListener("click", EventListener { event in
                seen.append("\(event.type) \(event.currentTarget != nil)")
            })
            XCTAssertTrue(try div.dispatchEvent(try Event(document, "click")))
            XCTAssertEqual(seen, ["click true"])
        }
    }

    func testAnEventMayBeKeptAfterTheCallback() throws {
        try onDocumentThread {
            let document = try Document()
            let div = try document.createElement("div")
            var kept: Event?
            try div.addEventListener("x", EventListener { event in kept = event })
            try div.dispatchEvent(try Event(document, "x"))
            XCTAssertEqual(kept?.type, "x")
            kept = nil
        }
    }

    func testAListenerMayChangeTheTree() throws {
        try onDocumentThread {
            let document = try Document()
            let div = try document.createElement("div")
            try div.addEventListener("x", EventListener { event in
                let target = event.currentTarget!.downcast(to: Node.self)!
                _ = try? target.appendChild(try! document.createElement("i"))
            })
            try div.dispatchEvent(try Event(document, "x"))
            XCTAssertTrue(try div.hasChildNodes())
        }
    }
}

final class ThreadTests: EngineTestCase {
    func testAReleaseOnAnotherThreadIsQueuedThenRunOnTheDocumentThread() throws {
        var object: Element?
        try onDocumentThread {
            object = try Document().createElement("div")
        }
        // Drop the last reference on a thread that is not the document thread: the release must be queued, not run.
        let done = DispatchSemaphore(value: 0)
        let thread = Thread {
            object = nil
            done.signal()
        }
        thread.start()
        done.wait()
        XCTAssertEqual(testdoublePendingReleases(), 1)
        try onDocumentThread { Library.drainReleaseQueue() }
        XCTAssertEqual(testdoublePendingReleases(), 0)
        XCTAssertEqual(testdoubleLiveObjects(), 0)
    }
}
