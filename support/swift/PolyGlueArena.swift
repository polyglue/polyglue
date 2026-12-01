import Foundation
import polyglue

extension PolyGlueSupport {
    // A list with structured elements copies the bytes behind every element view here, and keeps every lent provider alive, until the native call that reads the list returns. Releasing the arena frees them even when converting a later element fails.
    package final class Arena {
        private var allocations: [Swift.UnsafeMutableRawPointer] = []
        private var releases: [() -> Swift.Void] = []
        private var providers: [PolyGlueSupport.Provider] = []

        package init() {}

        deinit {
            for release in releases {
                release()
            }

            for allocation in allocations {
                allocation.deallocate()
            }
        }

        package func text(_ value: Swift.String) -> polyglue_bytes_view {
            view(of: value.utf8)
        }

        package func bytes(_ value: Foundation.Data) -> polyglue_bytes_view {
            view(of: value)
        }

        package func array<Element: Swift.BitwiseCopyable>(_ values: some Swift.Collection<Element>) -> polyglue_array_view {
            let items = copy(Swift.Array(values))
            return polyglue_array_view(data: items.map { Swift.UnsafeRawPointer($0) }, count: Swift.UInt64(values.count))
        }

        package func list(_ values: [Swift.String]) -> polyglue_list_view {
            list(values.map(text))
        }

        package func list(_ values: [Foundation.Data]) -> polyglue_list_view {
            list(values.map(bytes))
        }

        // Swift does not treat an imported C struct with a union, such as a variant, as BitwiseCopyable, so element buffers are initialized and deinitialized as typed memory.
        package func buffer<Element>(_ values: [Element]) -> Swift.UnsafePointer<Element>? {
            guard !values.isEmpty else {
                return nil
            }

            let count = values.count
            let pointer = Swift.UnsafeMutablePointer<Element>.allocate(capacity: count)
            pointer.initialize(from: values, count: count)

            releases.append {
                pointer.deinitialize(count: count)
                pointer.deallocate()
            }

            return Swift.UnsafePointer(pointer)
        }

        package func lend(_ provider: PolyGlueSupport.Provider) -> polyglue_token {
            providers.append(provider)
            return provider.borrow()
        }

        private func list(_ views: [polyglue_bytes_view]) -> polyglue_list_view {
            polyglue_list_view(elements: copy(views), count: Swift.UInt64(views.count))
        }

        private func view<Bytes: Swift.Collection>(of value: Bytes) -> polyglue_bytes_view where Bytes.Element == Swift.UInt8 {
            polyglue_bytes_view(data: copy(Swift.Array(value)), size: Swift.UInt64(value.count))
        }

        private func copy<Element: Swift.BitwiseCopyable>(_ values: [Element]) -> Swift.UnsafePointer<Element>? {
            guard !values.isEmpty else {
                return nil
            }

            let pointer = Swift.UnsafeMutablePointer<Element>.allocate(capacity: values.count)
            pointer.initialize(from: values, count: values.count)
            allocations.append(Swift.UnsafeMutableRawPointer(pointer))
            return Swift.UnsafePointer(pointer)
        }
    }
}
