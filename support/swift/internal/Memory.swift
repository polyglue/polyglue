import Foundation
import polyglue

extension Bridge {
    /// What the C values of one call borrow from. It frees everything when the call ends.
    package final class Memory {
        private var blocks: [UnsafeMutableRawPointer] = []
        private var kept: [AnyObject] = []
        private var endings: [() -> Void] = []
        private var refusals: [() -> Void] = []

        deinit {
            for run in endings + refusals {
                run()
            }

            for block in blocks {
                block.deallocate()
            }
        }

        /// A place for one C value, filled with zeros.
        func slot<Native>(_ type: Native.Type) -> UnsafeMutablePointer<Native> {
            let block = allocate(MemoryLayout<Native>.stride, MemoryLayout<Native>.alignment)
            block.initializeMemory(as: UInt8.self, repeating: 0, count: MemoryLayout<Native>.stride)
            return block.assumingMemoryBound(to: Native.self)
        }

        func copy<Native>(_ values: some Collection<Native>) -> UnsafePointer<Native>? {
            guard !values.isEmpty else {
                return nil
            }

            let block = allocate(MemoryLayout<Native>.stride * values.count, MemoryLayout<Native>.alignment)
            let items = block.bindMemory(to: Native.self, capacity: values.count)
            _ = UnsafeMutableBufferPointer(start: items, count: values.count).initialize(from: values)
            return UnsafePointer(items)
        }

        func keep(_ object: AnyObject) {
            kept.append(object)
        }

        func atEnd(_ run: @escaping () -> Void) {
            endings.append(run)
        }

        /// Runs unless the other side takes what the call gives it.
        func whenRefused(_ run: @escaping () -> Void) {
            refusals.append(run)
        }

        func accepted() {
            refusals.removeAll()
        }

        private func allocate(_ size: Int, _ alignment: Int) -> UnsafeMutableRawPointer {
            let block = UnsafeMutableRawPointer.allocate(byteCount: size, alignment: alignment)
            blocks.append(block)
            return block
        }
    }
}
