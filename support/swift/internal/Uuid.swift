import Foundation
import polyglue

extension Bridge {
    package enum Uuid: Codec {
        package static func read(_ native: polyglue_uuid) -> UUID {
            UUID(uuid: native.bytes)
        }

        package static func write(_ value: UUID, _ memory: Memory) -> polyglue_uuid {
            polyglue_uuid(bytes: value.uuid)
        }
    }
}
