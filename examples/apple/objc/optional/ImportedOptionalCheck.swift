import Foundation
import Options
import PolyGlueObjC

@main
struct ImportedOptionalCheck {
    static func main() throws {
        try autoreleasepool {
            try OptionsFixture.setService()
            let api = try ObjcServiceRegistry.get(OptionsStore.self as Protocol) as! any OptionsStore

            var text: NSString?
            try api.text("", result: &text)
            precondition(text == "")
            try api.text(nil, result: &text)
            precondition(text == nil)

            var selected: Options?
            try api.missing(result: &selected)
            precondition(selected == nil)

            let defaults = Options()
            precondition(defaults.label == "New user\0💡" && defaults.enabled?.boolValue == false)
            let cleared = Options(label: nil, payload: nil, enabled: false, limit: 0, ratio: nil, availability: nil)
            try api.select(cleared, result: &selected)
            precondition(selected?.label == nil && selected?.limit == 0)

            let settings = Settings(accountId: 7)
            precondition(settings.accountId == 7 && settings.maximum == UInt64.max && settings.availability == .active)
            precondition(settings.switches.map(\.boolValue) == [true, false])
            precondition(settings.maxima.map(\.uint64Value) == [UInt64.max] && settings.samples == nil)
            let values: [UInt64] = [UInt64.max, 9_007_199_254_740_993]
            let echoed = try api.exact(values.map(NSNumber.init(value:)))
            precondition(echoed.map(\.uint64Value) == values)

            let names: [String] = ["\u{feff}e\u{301}\0💡", "", "\u{feff}e\u{301}\0💡"]
            let blobs: [Data] = [Data([0, 255]), Data(), Data([0, 255])]
            let echoedNames = try api.texts(names)
            precondition(echoedNames.map { Array($0.utf8) } == names.map { Array($0.utf8) })
            let batch = try api.batch(Batch(names: names, blobs: blobs))
            precondition(batch.names == names && batch.blobs == blobs)
            precondition(Batch().names == ["New user\0💡", "", "New user\0💡"])

            let boxes: [NSNumber] = [NSNumber(value: UInt64.max), NSNumber(value: UInt64(9_007_199_254_740_993))]
            let numbers = try api.boxes(boxes)
            precondition(numbers.map(\.uint64Value) == boxes.map(\.uint64Value))
            let bits = try api.bits([NSNumber(value: true), NSNumber(value: false)])
            precondition(bits.map(\.boolValue) == [true, false])
            let numeric = NumericLists(switches: [], int8Values: [], uint8Values: [], int16Values: [], uint16Values: [], int32Values: [], uint32Values: [], int64Values: [], uint64Values: [], samples: [NSNumber(value: -Float.zero), NSNumber(value: Float.infinity), NSNumber(value: Float.nan)], measurements: [])
            let numericResult = try api.numbers(numeric)
            guard let samples = numericResult.samples else {
                preconditionFailure("The returned scalar list is absent")
            }
            precondition(samples[0].floatValue.sign == .minus && samples[1].floatValue.isInfinite && samples[2].floatValue.isNaN)

            do {
                try api.text("fail", result: &text)
                preconditionFailure("Runtime failure must throw")
            } catch let error as ObjcStatus {
                precondition(error.code == .providerFailed)
            }

            try ObjcServiceRegistry.clear(OptionsStore.self as Protocol)
        }

        print("Swift imported Objective-C optional values passed")
    }
}
