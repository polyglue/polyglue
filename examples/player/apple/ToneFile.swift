import Foundation

/// Writes half a second of a 440 Hz tone as a WAV file, so the example plays real audio without shipping a media file.
enum ToneFile {
    static func write() throws -> URL {
        let file = FileManager.default.temporaryDirectory.appendingPathComponent("polyglue-player-tone.wav")
        try wave().write(to: file)
        return file
    }

    private static func wave() -> Data {
        let sampleRate = 8_000
        let samples = sampleRate / 2
        let dataSize = samples * 2
        var data = Data()
        data.append(contentsOf: Array("RIFF".utf8))
        data.append(littleEndian: UInt32(36 + dataSize))
        data.append(contentsOf: Array("WAVEfmt ".utf8))
        data.append(littleEndian: UInt32(16))
        data.append(littleEndian: UInt16(1))
        data.append(littleEndian: UInt16(1))
        data.append(littleEndian: UInt32(sampleRate))
        data.append(littleEndian: UInt32(sampleRate * 2))
        data.append(littleEndian: UInt16(2))
        data.append(littleEndian: UInt16(16))
        data.append(contentsOf: Array("data".utf8))
        data.append(littleEndian: UInt32(dataSize))

        for index in 0..<samples {
            let phase = Double(index) * 440 * 2 * Double.pi / Double(sampleRate)
            data.append(littleEndian: Int16(sin(phase) * 8_000))
        }

        return data
    }
}

extension Data {
    fileprivate mutating func append<Value: FixedWidthInteger>(littleEndian value: Value) {
        Swift.withUnsafeBytes(of: value.littleEndian) { append(contentsOf: $0) }
    }
}
