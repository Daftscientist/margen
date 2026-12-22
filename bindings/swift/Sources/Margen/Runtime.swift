// The runtime layer under the generated code: loading, strings, handles and errors.
// Nothing here is specific to one interface. It implements, for Swift, the rules of docs/BINDINGS.md:
//   - strings are UTF-8 with an explicit length, in both directions (section 3);
//   - every object owns one reference and releases it exactly once (section 2);
//   - a failing call returns a status, and the message is read right after it (section 9);
//   - a callback is a function pointer plus user data that the engine frees once (section 8);
//   - any thread may call anything: the library hands a call from another thread to the engine's thread and the caller
//     waits, so an object is released on whichever thread drops its last reference (section 18).

import CMargen
import Foundation

/// Facts about the library and the rules that go with it.
public enum Library {
    /// The version of the C ABI these bindings were written for.
    public static let abiVersion: Int32 = 1

    /// Checks the library's ABI version. Called for you on first use; call it yourself to find out early that the
    /// library is missing. Any thread may call anything afterwards: the engine runs on a thread of its own, a call from
    /// another thread is handed to it and the caller waits a few microseconds, and an object is released on whichever
    /// thread drops its last reference (docs/BINDINGS.md, section 18).
    public static func initialize() {
        Runtime.ensureInitialized()
    }

    /// Runs the releases that were queued with `margen_release_later`. These bindings never queue one, so a program has
    /// no need to call this; it is here for a program that mixes them with native code that does.
    public static func drainReleaseQueue() {
        margen_drain_release_queue()
    }
}

/// The actor that the `async` variants of every operation run on.
///
/// The engine is single threaded and takes calls from any thread, so the bindings do not need an actor to be correct.
/// The actor is for code that awaits: `try await element.setAttribute("id", "x")` runs the call on the actor, so the
/// caller's task is suspended and its thread is free for other work while the engine works, and the calls of everything
/// that goes through the actor run one at a time (the calls of one task, in the order it made them). A listener that such a call causes
/// runs on the actor's executor. Anything else that is more than one call can be run in one hop, the way `batch` is in
/// other languages: `try await Engine.shared.run { ... }`.
public actor Engine {
    public static let shared = Engine()

    /// Runs `body` on the actor and returns its result. `body` may make any number of calls, and an error it throws
    /// comes out of `run`.
    public func run<T>(_ body: @Sendable () throws -> T) rethrows -> T {
        return try body()
    }
}

internal enum Runtime {
    /// The type of the C release functions (`void (*)(void*)`).
    typealias ReleaseFunction = @convention(c) (UnsafeMutableRawPointer?) -> Void

    private static let lock = NSLock()
    private static var initialized = false

    static func ensureInitialized() {
        lock.lock()
        defer { lock.unlock() }
        if initialized { return }
        let version = margen_abi_version()
        precondition(version == Library.abiVersion,
                     "the Margen library has ABI version \(version), these Swift bindings need \(Library.abiVersion)")
        initialized = true
    }

    /// Drops one reference. `deinit` may run on any thread (the last reference may be dropped anywhere); the release is a
    /// call like any other, so the library hands it to the engine's thread when this is not it.
    static func release(_ handle: OpaquePointer, _ function: ReleaseFunction) {
        function(UnsafeMutableRawPointer(handle))
    }

    /// Converts an owned string to a Swift string and frees it. A null string is "".
    static func takeString(_ value: margen_string) -> String {
        guard let data = value.data else { return "" }
        defer { margen_string_free(value) }
        let bytes = UnsafeBufferPointer(start: UnsafeRawPointer(data).assumingMemoryBound(to: UInt8.self), count: value.len)
        return String(decoding: bytes, as: UTF8.self)
    }

    static func takeNullableString(_ value: margen_string) -> String? {
        return value.data == nil ? nil : takeString(value)
    }

    /// Throws the matching exception for a failed call. Call it straight after the call: the message is the last error of this thread.
    static func check(_ status: margen_status) throws {
        if status == 0 { return }
        let name = takeString(margen_last_error_name())
        let message = takeString(margen_last_error_message())
        throw DOMException(code: status, name: name, message: message)
    }

    /// Holds a Swift closure for the engine (as user data) until it calls the free function.
    final class Box<T> {
        let value: T
        init(_ value: T) { self.value = value }
    }
}

/// Memory that lives for one call: converted strings and the structs that point to them. `free()` it when the call has returned.
internal final class Arena {
    private var blocks: [UnsafeMutableRawPointer] = []

    init() {
        Runtime.ensureInitialized()
    }

    /// Zeroed memory.
    func allocateBytes(_ size: Int) -> UnsafeMutableRawPointer {
        let block = UnsafeMutableRawPointer.allocate(byteCount: max(size, 1), alignment: 16)
        memset(block, 0, max(size, 1))
        blocks.append(block)
        return block
    }

    func allocate<T>(_ type: T.Type) -> UnsafeMutablePointer<T> {
        return allocateBytes(MemoryLayout<T>.size).bindMemory(to: T.self, capacity: 1)
    }

    /// Copies a string as UTF-8. The copy is one byte longer than the text so that the empty string has an address,
    /// because a NULL address means null. Nil is null.
    func str(_ value: String?) -> margen_str {
        guard let value = value else { return margen_str(data: nil, len: 0) }
        let bytes = Array(value.utf8)
        let block = allocateBytes(bytes.count + 1)
        bytes.withUnsafeBytes { block.copyMemory(from: $0.baseAddress!, byteCount: bytes.count) }
        return margen_str(data: UnsafePointer(block.assumingMemoryBound(to: CChar.self)), len: bytes.count)
    }

    func strSlice(_ values: [String]) -> margen_str_slice {
        let items = allocateBytes(MemoryLayout<margen_str>.stride * values.count).bindMemory(to: margen_str.self, capacity: values.count)
        for (index, value) in values.enumerated() {
            items[index] = str(value)
        }
        return margen_str_slice(items: UnsafePointer(items), len: values.count)
    }

    func free() {
        for block in blocks { block.deallocate() }
        blocks.removeAll()
    }
}
