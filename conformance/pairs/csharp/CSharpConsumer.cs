using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// Calls every operation of a partner from C# and records each passed case.
internal sealed class CSharpConsumer
{
    private readonly Partner partner;
    private readonly CSharpRecorder recorder;

    internal CSharpConsumer(Partner partner, string provider)
    {
        this.partner = partner;
        recorder = new CSharpRecorder(provider);
    }

    internal void Verify()
    {
        recorder.Run(CSharpCases.Booleans, partner.NextBool, partner.EchoBool);
        recorder.Run(CSharpCases.Int8, partner.NextInt8, partner.EchoInt8);
        recorder.Run(CSharpCases.Int16, partner.NextInt16, partner.EchoInt16);
        recorder.Run(CSharpCases.Int32, partner.NextInt32, partner.EchoInt32);
        recorder.Run(CSharpCases.Int64, partner.NextInt64, partner.EchoInt64);
        recorder.Run(CSharpCases.Uint8, partner.NextUint8, partner.EchoUint8);
        recorder.Run(CSharpCases.Uint16, partner.NextUint16, partner.EchoUint16);
        recorder.Run(CSharpCases.Uint32, partner.NextUint32, partner.EchoUint32);
        recorder.Run(CSharpCases.Uint64, partner.NextUint64, partner.EchoUint64);
        recorder.Run(CSharpCases.Float32, partner.NextFloat32, partner.EchoFloat32);
        recorder.Run(CSharpCases.Float64, partner.NextFloat64, partner.EchoFloat64);
        recorder.Run(CSharpCases.Texts, partner.NextText, partner.EchoText);
        recorder.Run(CSharpCases.Bytes, partner.NextBytes, partner.EchoBytes);
        VerifyMalformedText();
    }

    // Text without a UTF-8 form never reaches the provider, and a provider that returns it fails its call.
    private void VerifyMalformedText()
    {
        var sent = CSharpRecorder.Failure(() => partner.EchoText(CSharpCases.MalformedText));
        var received = CSharpRecorder.Failure(() => partner.MalformedText());
        recorder.Require(sent == PolyGlueStatus.InvalidArgument && received != PolyGlueStatus.Ok, "strings.string.invalid-encoding", "invalid-values");
    }
}
