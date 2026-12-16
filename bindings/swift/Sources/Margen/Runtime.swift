// The runtime layer under the generated code: loading, strings, handles and errors.
// Nothing here is specific to one interface. It implements, for Swift, the rules of docs/BINDINGS.md:
//   - strings are UTF-8 with an explicit length, in both directions (section 3);
//   - every object owns one reference and releases it exactly once (section 2);
//   - a failing call returns a status, and the message is read right after it (section 9);
//   - a callback is a function pointer plus user data that the engine frees once (section 8);
//   - objects dropped on another thread are released later, on the document thread (section 18).

import CMargen
import Foundation

/// Facts about the library and the rules that go with it.
public enum Library {
    /// The version of the C ABI these bindings were written for.
    public static let abiVersion: Int32 = 1

    /// Checks the library's ABI version and makes the calling thread the document thread: every web API call has to be
    /// made from it (docs/BINDINGS.md, section 18). Called for you on first use. Dropping an object on another thread
    /// is allowed: the release is queued, see `drainReleaseQueue()`.
    public static func initialize() {
        Runtime.ensureInitialized()
    }

    /// Runs the releases that other threads queued. Call it from the document thread's loop.
    public static func drainReleaseQueue() {
        margen_drain_release_queue()
    }
}

internal enum Runtime {
    /// The type of the C release functions (`void (*)(void*)`).
    typealias ReleaseFunction = @convention(c) (UnsafeMutableRawPointer?) -> Void

    private static let lock = NSLock()
    private static var initialized = false
    private static var documentThread: pthread_t?

    static func ensureInitialized() {
        lock.lock()
        defer { lock.unlock() }
        if initialized { return }
        let version = margen_abi_version()
        precondition(version == Library.abiVersion,
                     "the Margen library has ABI version \(version), these Swift bindings need \(Library.abiVersion)")
        documentThread = pthread_self()
        initialized = true
    }

    static var onDocumentThread: Bool {
        lock.lock()
        defer { lock.unlock() }
        guard let thread = documentThread else { return false }
        return pthread_equal(thread, pthread_self()) != 0
    }

    /// Drops one reference. `deinit` may run on any thread (the last reference may be dropped anywhere), so off the
    /// document thread the release is queued.
    static func release(_ handle: OpaquePointer, _ function: ReleaseFunction) {
        let raw = UnsafeMutableRawPointer(handle)
        if onDocumentThread {
            function(raw)
        } else {
            margen_release_later(raw, function)
        }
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
