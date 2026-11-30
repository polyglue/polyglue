import Foundation
import OptionalFixture
import OptionsBindings

@main
struct ImportedOptionalCheck {
    static func main() throws {
        var context = polyglue_token()
        precondition(polyglue_context_open(&context) == POLYGLUE_OK)

        try autoreleasepool {
            var token = polyglue_token()
            precondition(polyglue_fixture_bind_options(context, &token) == POLYGLUE_OK)
            let owner = try ObjcProvider(retainingNativeOwner: token)
            precondition(polyglue_provider_release(token) == POLYGLUE_OK)

            var error: NSError?
            guard let api = connectOptionsStore(owner, error: &error) else {
                preconditionFailure("Missing imported store")
            }

            var text: NSString?
            try api.text("", result: &text)
            precondition(text == "")
            try api.text(nil, result: &text)
            precondition(text == nil)

            var selected: Options?
            try api.missing(result: &selected)
            precondition(selected == nil)

            let defaults = Options.make(configure: nil)
            precondition(defaults.label == "New user\0💡" && defaults.enabled?.boolValue == false)
            let cleared = Options.make { fields in
                fields.label = nil
                fields.limit = 0
            }
            try api.select(cleared, result: &selected)
            precondition(selected?.label == nil && selected?.limit == 0)

            let settings = Settings.make(accountId: 7, configure: nil)
            precondition(settings.accountId == 7 && settings.maximum == UInt64.max && settings.mode == .Active)
            precondition(settings.switches.count == 2 && settings.switches.value(at: 0) && !settings.switches.value(at: 1))
            precondition(settings.maxima.value(at: 0) == UInt64.max && settings.samples == nil)
            let values: [UInt64] = [UInt64.max, 9_007_199_254_740_993]
            let array = try values.withUnsafeBufferPointer { values in
                try UInt64Array(values: values.baseAddress, count: UInt(values.count))
            }
            let echoed = try api.exact(array)
            precondition(echoed.count == 2 && echoed.value(at: 0) == UInt64.max && echoed.value(at: 1) == values[1])

            let names: [String] = ["\u{feff}e\u{301}\0💡", "", "\u{feff}e\u{301}\0💡"]
            let blobs: [Data] = [Data([0, 255]), Data(), Data([0, 255])]
            let echoedNames = try api.texts(names)
            precondition(echoedNames.map { Array($0.utf8) } == names.map { Array($0.utf8) })
            let batch = try api.batch(Batch(names: names, blobs: blobs))
            precondition(batch.names == names && batch.blobs == blobs)
            precondition(Batch.make(configure: nil).names == ["New user\0💡", "", "New user\0💡"])

            let boxes: [NSNumber] = [NSNumber(value: UInt64.max), NSNumber(value: UInt64(9_007_199_254_740_993))]
            let numbers = try api.boxes(boxes)
            precondition(numbers.map(\.uint64Value) == boxes.map(\.uint64Value))
            let bits = try api.bits([NSNumber(value: true), NSNumber(value: false)])
            precondition(bits.map(\.boolValue) == [true, false])
            let numeric = NumericLists.make { fields in
                fields.samples = [NSNumber(value: -Float.zero), NSNumber(value: Float.infinity), NSNumber(value: Float.nan)]
            }
            let numericResult = try api.numbers(numeric)
            guard let samples = numericResult.samples else {
                preconditionFailure("The returned scalar list is absent")
            }
            precondition(samples[0].floatValue.sign == .minus && samples[1].floatValue.isInfinite && samples[2].floatValue.isNaN)

            do {
                try api.text("fail", result: &text)
                preconditionFailure("Runtime failure must throw")
            } catch let error as NSError {
                precondition(error.domain == PolyGlueObjcErrorDomain && error.code == Int(POLYGLUE_PROVIDER_FAILED))
            }

            try owner.close()
        }

        precondition(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK)
        print("Swift imported Objective-C optional values passed")
    }
}
