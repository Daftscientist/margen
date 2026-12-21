// Runs the shared conformance suite (bindings/conformance/cases.json) against the Swift package.
//
// The suite lists what every language binding must do; this file is Swift's half: it reads the cases and carries out
// each step with the Swift API. The vocabulary is described in bindings/conformance/README.md. The result of every case
// is written to the file named by MARGEN_CONFORMANCE_REPORT (default: .build/conformance.txt), which
// bindings/conformance/check.py reads.
//
// Every case runs on the document thread (DocumentThread in DomTests.swift), as an application would use the package.

import Foundation
import XCTest
@testable import Margen

// MARK: - The suite's JSON

/// JSON with its types kept apart (a number is never a Bool), which is what the expectations of the suite need.
indirect enum JSON: Decodable {
    case null
    case bool(Bool)
    case number(Double)
    case string(String)
    case array([JSON])
    case object([String: JSON])

    init(from decoder: Decoder) throws {
        let container = try decoder.singleValueContainer()
        if container.decodeNil() {
            self = .null
        } else if let value = try? container.decode(Bool.self) {
            self = .bool(value)
        } else if let value = try? container.decode(Double.self) {
            self = .number(value)
        } else if let value = try? container.decode(String.self) {
            self = .string(value)
        } else if let value = try? container.decode([JSON].self) {
            self = .array(value)
        } else {
            self = .object(try container.decode([String: JSON].self))
        }
    }

    subscript(key: String) -> JSON? {
        if case .object(let members) = self { return members[key] }
        return nil
    }

    var string: String? { if case .string(let value) = self { return value }; return nil }
    var number: Double? { if case .number(let value) = self { return value }; return nil }
    var elements: [JSON] { if case .array(let value) = self { return value }; return [] }

    /// The value as a plain Swift value: String, Bool, Double, [Any] or nil.
    var plain: Any? {
        switch self {
        case .null: return nil
        case .bool(let value): return value
        case .number(let value): return value
        case .string(let value): return value
        case .array(let value): return value.map { $0.plain as Any }
        case .object: return self
        }
    }

    /// For messages.
    var text: String {
        switch self {
        case .null: return "null"
        case .bool(let value): return "\(value)"
        case .number(let value): return "\(value)"
        case .string(let value): return "\"\(value)\""
        case .array(let value): return "[" + value.map { $0.text }.joined(separator: ", ") + "]"
        case .object(let members): return "{" + members.map { "\($0.key): \($0.value.text)" }.sorted().joined(separator: ", ") + "}"
        }
    }
}

struct ConformanceSuite: Decodable {
    let cases: [ConformanceCase]
}

struct ConformanceCase: Decodable {
    let id: String
    let notApplicable: [String: String]?
    let steps: [JSON]
}

struct ConformanceFailure: Error, CustomStringConvertible {
    let description: String
    init(_ description: String) { self.description = description }
}

// MARK: - A case's state

/// The state of one case: its variables, what its listeners logged, and the errors that were reported.
final class Scenario {
    var variables: [String: Any] = [:]
    var log: [Any] = []
    var errors: [Any] = []
    var liveCallbacks = 0
    let lock = NSLock()

    func countCallback(_ change: Int) {
        lock.lock()
        liveCallbacks += change
        lock.unlock()
    }

    var callbacks: Int {
        lock.lock()
        defer { lock.unlock() }
        return liveCallbacks
    }
}

/// Held only by a listener's function, so it is freed when the library has freed that function: this is how the suite
/// sees that the callback is gone.
final class CallbackProbe {
    let scenario: Scenario
    init(_ scenario: Scenario) {
        self.scenario = scenario
        scenario.countCallback(1)
    }
    deinit { scenario.countCallback(-1) }
}

/// Holds a reference so that it can be dropped on another thread.
final class Dropper {
    var object: Any?
}

// MARK: - The runner

final class ConformanceTests: EngineTestCase {
    static let language = "swift"

    typealias Operation = (Scenario, Any?, [Any?], JSON) throws -> Any?

    // MARK: values

    /// An optional that went through Any is unwrapped, so that "no object" is always nil.
    static func unwrap(_ value: Any?) -> Any? {
        guard let value = value else { return nil }
        let mirror = Mirror(reflecting: value)
        if mirror.displayStyle == .optional {
            return mirror.children.first.flatMap { unwrap($0.value) }
        }
        return value
    }

    static func resolve(_ scenario: Scenario, _ value: JSON) -> Any? {
        switch value {
        case .string(let text) where text.hasPrefix("$"):
            return scenario.variables[text]
        case .object:
            if let name = value["dict"]?.string { return makeDictionary(name, value) }
            if let text = value["repeat"]?.string, let times = value["times"]?.number {
                return String(repeating: text, count: Int(times))
            }
            if let units = value["utf16"] {
                return String(decoding: units.elements.map { UInt16($0.number ?? 0) }, as: UTF16.self)
            }
            return value
        default:
            return value.plain
        }
    }

    static func makeDictionary(_ name: String, _ fields: JSON) -> Any {
        func flag(_ key: String) -> Bool {
            if case .bool(let value)? = fields[key] { return value }
            return false
        }
        switch name {
        case "EventInit":
            return EventInit(bubbles: flag("bubbles"), cancelable: flag("cancelable"), composed: flag("composed"))
        case "AddEventListenerOptions":
            var passive: Bool?
            if case .bool(let value)? = fields["passive"] { passive = value }
            return AddEventListenerOptions(capture: flag("capture"), passive: passive, once: flag("once"))
        default:
            fatalError("unknown dictionary \(name)")
        }
    }

    static func text(_ value: Any?) -> String { return value as! String }

    static func unionArgument(_ args: [Any?], _ index: Int) -> AddEventListenerOptionsOrBool? {
        guard index < args.count, let value = args[index] else { return nil }
        if let flag = value as? Bool { return .bool(flag) }
        if let options = value as? AddEventListenerOptions { return .addEventListenerOptions(options) }
        fatalError("not a union member: \(value)")
    }

    static func isA(_ value: Any?, _ name: String) -> Bool {
        switch name {
        case "EventTarget": return value is EventTarget
        case "Node": return value is Node
        case "Element": return value is Element
        case "Document": return value is Document
        case "Event": return value is Event
        case "EventListener": return value is EventListener
        case "DOMTokenList": return value is DOMTokenList
        default: fatalError("unknown type \(name)")
        }
    }

    static func sameObject(_ left: Any?, _ right: Any?) -> Bool {
        if let a = left as? EventTarget, let b = right as? EventTarget { return a == b }
        if let a = left as? Event, let b = right as? Event { return a == b }
        if let a = left as? DOMTokenList, let b = right as? DOMTokenList { return a == b }
        return false
    }

    // MARK: listeners

    /// A listener whose function does what the actions say. In a function of its own so that nothing in the caller keeps
    /// the function reachable.
    static func makeListener(_ scenario: Scenario, _ actions: [JSON]) -> EventListener {
        let probe = CallbackProbe(scenario)
        return EventListener { event in
            withExtendedLifetime(probe) {}
            for action in actions {
                if let what = action["log"]?.string {
                    switch what {
                    case "type": scenario.log.append(event.type)
                    case "currentTargetIs":
                        let other = scenario.variables[action["var"]?.string ?? ""] as? EventTarget
                        scenario.log.append(other != nil && event.currentTarget == other)
                    case "eventClass": scenario.log.append(String(describing: type(of: event)))
                    case "text": scenario.log.append(action["text"]?.string ?? "")
                    default: break
                    }
                } else if let name = action["keep"]?.string {
                    scenario.variables[name] = event
                } else if let message = action["throw"]?.string {
                    // A Swift closure cannot throw into the engine: nothing to report. (The case lists Swift as not applicable.)
                    scenario.errors.append(message)
                } else if let tag = action["appendChild"]?.string {
                    do {
                        let target = event.currentTarget!.downcast(to: Node.self)!
                        let document = scenario.variables[action["document"]?.string ?? ""] as! Document
                        _ = try target.appendChild(try document.createElement(tag))
                    } catch {
                        scenario.errors.append("\(error)")
                    }
                }
            }
        }
    }

    // MARK: operations

    static let operations: [String: Operation] = [
        "Document.new": { _, _, _, _ in try Document() },
        "Document.createElement": { _, on, a, _ in try (on as! Document).createElement(text(a[0])) },
        "Node.nodeName": { _, on, _, _ in (on as! Node).nodeName },
        "Node.firstChild": { _, on, _, _ in (on as! Node).firstChild },
        "Node.hasChildNodes": { _, on, _, _ in try (on as! Node).hasChildNodes() },
        "Node.appendChild": { _, on, a, _ in try (on as! Node).appendChild(a[0] as! Node) },
        "Element.tagName": { _, on, _, _ in (on as! Element).tagName },
        "Element.id": { _, on, _, _ in (on as! Element).id },
        "Element.setId": { _, on, a, _ in try (on as! Element).setId(text(a[0])); return nil },
        "Element.getAttribute": { _, on, a, _ in try (on as! Element).getAttribute(text(a[0])) },
        "Element.setAttribute": { _, on, a, _ in try (on as! Element).setAttribute(text(a[0]), text(a[1])); return nil },
        "Element.classList": { _, on, _, _ in (on as! Element).classList },
        "DOMTokenList.add": { _, on, a, _ in
            let list = on as! DOMTokenList
            // `add` takes a variadic parameter, which cannot be given an array: the suite passes at most three tokens.
            let tokens = a.map { text($0) }
            switch tokens.count {
            case 0: try list.add()
            case 1: try list.add(tokens[0])
            case 2: try list.add(tokens[0], tokens[1])
            case 3: try list.add(tokens[0], tokens[1], tokens[2])
            default: throw ConformanceFailure("DOMTokenList.add: more tokens than the runner handles")
            }
            return nil
        },
        "DOMTokenList.value": { _, on, _, _ in (on as! DOMTokenList).value },
        "DOMTokenList.length": { _, on, _, _ in Double((on as! DOMTokenList).length) },
        "EventTarget.addEventListener": { _, on, a, _ in
            try (on as! EventTarget).addEventListener(text(a[0]), a[1] as? EventListener, unionArgument(a, 2))
            return nil
        },
        "EventTarget.dispatchEvent": { _, on, a, _ in try (on as! EventTarget).dispatchEvent(a[0] as! Event) },
        "Event.new": { _, _, a, _ in
            try Event(a[0] as! Document, text(a[1]), a.count > 2 ? a[2] as? EventInit : nil)
        },
        "Event.type": { _, on, _, _ in (on as! Event).type },
        "Event.bubbles": { _, on, _, _ in (on as! Event).bubbles },
        "Event.currentTarget": { _, on, _, _ in (on as! Event).currentTarget },
        // The listener's actions are read from the step itself, not resolved like other arguments.
        "EventListener.new": { scenario, _, _, step in makeListener(scenario, step["args"]?.elements.first?.elements ?? []) },
        "Node.downcast": { _, _, a, _ in (a[0] as! EventTarget).downcast(to: Node.self) },
        "Element.downcast": { _, _, a, _ in (a[0] as! EventTarget).downcast(to: Element.self) },
        "Document.downcast": { _, _, a, _ in (a[0] as! EventTarget).downcast(to: Document.self) },
        "sameObject": { _, on, a, _ in sameObject(on, a[0]) },
        "isA": { _, on, a, _ in isA(on, text(a[0])) },
        "liveObjects": { _, _, _, _ in Double(testdoubleLiveObjects()) },
        "liveStrings": { _, _, _, _ in Double(testdoubleLiveStrings()) },
        "liveCallbacks": { scenario, _, _, _ in Double(scenario.callbacks) },
        "pendingReleases": { _, _, _, _ in Double(testdoublePendingReleases()) },
        "wrongThreadCalls": { _, _, _, _ in Double(testdoubleWrongThreadCalls()) },
        "drainReleaseQueue": { _, _, _, _ in Library.drainReleaseQueue(); return nil },
        "collect": { _, _, _, _ in Library.drainReleaseQueue(); return nil },
        "abiVersion": { _, _, _, _ in Double(Library.abiVersion) },
        "log": { scenario, _, _, _ in scenario.log },
        "reportedErrors": { scenario, _, _, _ in scenario.errors },
        // These two take the name of a variable, not its value: see runStep.
        "release": { _, _, _, _ in nil },
        "dropOnOtherThread": { _, _, _, _ in nil },
    ]

    /// Operations whose result is a count that settles after objects are released.
    static let settles: Set<String> = ["liveObjects", "liveCallbacks"]

    // MARK: comparing

    static func same(_ actual: Any?, _ expected: Any?) -> Bool {
        switch (unwrap(actual), unwrap(expected)) {
        case (nil, nil): return true
        case (let a as Bool, let b as Bool): return a == b
        case (let a as Double, let b as Double): return a == b
        case (let a as String, let b as String): return a == b
        case (let a as [Any], let b as [Any]):
            return a.count == b.count && zip(a, b).allSatisfy { same($0, $1) }
        default: return false
        }
    }

    static func describe(_ value: Any?) -> String {
        guard let value = unwrap(value) else { return "nil" }
        if let text = value as? String { return "\"\(text)\"" }
        if let list = value as? [Any] { return "[" + list.map { describe($0) }.joined(separator: ", ") + "]" }
        return "\(value)"
    }

    static func matches(_ scenario: Scenario, _ actual: Any?, _ expected: JSON) -> Bool {
        if case .object = expected, expected["startsWith"] != nil || expected["endsWith"] != nil {
            guard let text = unwrap(actual) as? String else { return false }
            return text.hasPrefix(expected["startsWith"]?.string ?? "") && text.hasSuffix(expected["endsWith"]?.string ?? "")
        }
        return same(actual, resolve(scenario, expected))
    }

    static func checkThrown(_ op: String, _ expected: JSON, _ error: Error) throws {
        guard let exception = error as? DOMException else {
            throw ConformanceFailure("\(op) failed with \(error), which is not a DOMException")
        }
        guard case .object(let fields) = expected else { return }
        for (key, want) in fields {
            let actual: Any?
            switch key {
            case "kind": actual = "DomException"
            case "name": actual = exception.name
            case "code": actual = Double(exception.code)
            case "message": actual = exception.message
            default: throw ConformanceFailure("unknown error field \(key)")
            }
            if !same(actual, want.plain) {
                throw ConformanceFailure("\(op): the error's \(key) is \(describe(actual)), expected \(want.text)")
            }
        }
    }

    // MARK: running

    static func runStep(_ scenario: Scenario, _ step: JSON) throws {
        guard let op = step["op"]?.string else { throw ConformanceFailure("a step without an op") }
        switch op {
        case "release":
            scenario.variables.removeValue(forKey: step["var"]?.string ?? "")
            Library.drainReleaseQueue()
            return
        case "dropOnOtherThread":
            // The last reference goes on a thread of its own, so the release must be queued, not made there.
            let dropper = Dropper()
            dropper.object = scenario.variables.removeValue(forKey: step["var"]?.string ?? "")
            let done = DispatchSemaphore(value: 0)
            let thread = Thread {
                dropper.object = nil
                done.signal()
            }
            thread.start()
            done.wait()
            return
        default:
            break
        }
        guard let operation = operations[op] else { throw ConformanceFailure("unknown operation \(op)") }
        var receiver: Any?
        if let name = step["on"]?.string { receiver = scenario.variables[name] }
        var args: [Any?] = []
        if op != "EventListener.new" {
            args = (step["args"]?.elements ?? []).map { resolve(scenario, $0) }
        }
        if let expectedError = step["throws"] {
            do {
                _ = try operation(scenario, receiver, args, step)
            } catch {
                try checkThrown(op, expectedError, error)
                return
            }
            throw ConformanceFailure("\(op) did not fail")
        }
        var result = unwrap(try operation(scenario, receiver, args, step))
        if let expected = step["is"] {
            if settles.contains(op) {
                let wanted = resolve(scenario, expected)
                var attempt = 0
                while attempt < 200 && !same(result, wanted) {
                    Library.drainReleaseQueue()
                    Thread.sleep(forTimeInterval: 0.002)
                    result = unwrap(try operation(scenario, receiver, args, step))
                    attempt += 1
                }
            }
            if !matches(scenario, result, expected) {
                throw ConformanceFailure("\(op): got \(describe(result)), expected \(expected.text)")
            }
        }
        if let name = step["as"]?.string, let value = result {
            scenario.variables[name] = value
        }
    }

    /// Runs one case on the document thread. Returns nil on success, or what went wrong.
    static func runCase(_ testCase: ConformanceCase) throws -> String? {
        var failure: String?
        try DocumentThread.shared.run {
            let scenario = Scenario()
            let live = testdoubleLiveObjects()
            if live != 0 {
                failure = "\(live) objects left over from an earlier case"
                return
            }
            for (index, step) in testCase.steps.enumerated() {
                do {
                    try runStep(scenario, step)
                } catch {
                    failure = "step \(index + 1) (\(step.text)): \(error)"
                    return
                }
            }
            scenario.variables.removeAll()
            Library.drainReleaseQueue()
            if testdoubleLiveObjects() != 0 {
                failure = "\(testdoubleLiveObjects()) engine objects leaked"
            } else if testdoubleLiveStrings() != 0 {
                failure = "strings leaked"
            } else if testdoubleWrongThreadCalls() != 0 {
                failure = "calls were made off the document thread"
            }
        }
        return failure
    }

    func testTheSharedConformanceSuite() throws {
        // .../bindings/swift/Tests/MargenTests/ConformanceTests.swift -> .../bindings
        var bindings = URL(fileURLWithPath: #filePath)
        for _ in 0..<4 { bindings.deleteLastPathComponent() }
        let data = try Data(contentsOf: bindings.appendingPathComponent("conformance/cases.json"))
        let suite = try JSONDecoder().decode(ConformanceSuite.self, from: data)
        var lines: [String] = []
        var failed: [String] = []
        for testCase in suite.cases {
            if let reason = testCase.notApplicable?[ConformanceTests.language] {
                lines.append("na \(testCase.id) \(reason)")
                continue
            }
            if let failure = try ConformanceTests.runCase(testCase) {
                let firstLine = failure.split(separator: "\n", omittingEmptySubsequences: false).first.map(String.init) ?? failure
                lines.append("not ok \(testCase.id) \(firstLine)")
                failed.append("\(testCase.id): \(failure)")
            } else {
                lines.append("ok \(testCase.id)")
            }
        }
        let report = ProcessInfo.processInfo.environment["MARGEN_CONFORMANCE_REPORT"]
            ?? bindings.appendingPathComponent("swift/.build/conformance.txt").path
        try FileManager.default.createDirectory(
            at: URL(fileURLWithPath: report).deletingLastPathComponent(), withIntermediateDirectories: true)
        try (lines.joined(separator: "\n") + "\n").write(toFile: report, atomically: true, encoding: .utf8)
        XCTAssertTrue(failed.isEmpty, failed.joined(separator: "\n"))
    }
}
