using Conformance.Pairs;

namespace Conformance.CSharp;

// The partner that C# implements.
internal sealed class CSharpPartner : Partner
{
    public bool NextBool(bool value) => CSharpCases.Follow(CSharpCases.Booleans, value);

    public sbyte NextInt8(sbyte value) => CSharpCases.Follow(CSharpCases.Int8, value);

    public short NextInt16(short value) => CSharpCases.Follow(CSharpCases.Int16, value);

    public int NextInt32(int value) => CSharpCases.Follow(CSharpCases.Int32, value);

    public long NextInt64(long value) => CSharpCases.Follow(CSharpCases.Int64, value);

    public byte NextUint8(byte value) => CSharpCases.Follow(CSharpCases.Uint8, value);

    public ushort NextUint16(ushort value) => CSharpCases.Follow(CSharpCases.Uint16, value);

    public uint NextUint32(uint value) => CSharpCases.Follow(CSharpCases.Uint32, value);

    public ulong NextUint64(ulong value) => CSharpCases.Follow(CSharpCases.Uint64, value);

    public float NextFloat32(float value) => CSharpCases.Follow(CSharpCases.Float32, value);

    public double NextFloat64(double value) => CSharpCases.Follow(CSharpCases.Float64, value);

    public string NextText(string value) => CSharpCases.Follow(CSharpCases.Texts, value);

    public byte[] NextBytes(byte[] value) => CSharpCases.Follow(CSharpCases.Bytes, value);

    public bool EchoBool(bool value) => value;

    public sbyte EchoInt8(sbyte value) => value;

    public short EchoInt16(short value) => value;

    public int EchoInt32(int value) => value;

    public long EchoInt64(long value) => value;

    public byte EchoUint8(byte value) => value;

    public ushort EchoUint16(ushort value) => value;

    public uint EchoUint32(uint value) => value;

    public ulong EchoUint64(ulong value) => value;

    public float EchoFloat32(float value) => value;

    public double EchoFloat64(double value) => value;

    public string EchoText(string value) => value;

    public byte[] EchoBytes(byte[] value) => value;

    public string MalformedText() => CSharpCases.MalformedText;
}
