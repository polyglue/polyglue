using System.Threading.Tasks;
using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// Lends and shares bytes with a partner from C# and records each passed case.
internal sealed class CSharpBufferConsumer
{
    private readonly BufferPartner partner;
    private readonly CSharpRecorder recorder;

    internal CSharpBufferConsumer(BufferPartner partner, string provider)
    {
        this.partner = partner;
        recorder = new CSharpRecorder(provider);
    }

    internal async Task VerifyAsync()
    {
        VerifyViews();
        await VerifyRetentionAsync();
        VerifyCopies();
        VerifyRelease();
    }

    private void VerifyViews()
    {
        var data = CSharpBytes.Create(3, 100);
        RequireBorrowed(partner.Checksum(data) == 5250, "data-view.scoped-view");
        RequireBorrowed(!partner.ReadsOldView(), "data-view.rejected-escape");
        partner.Advance(data);
        var advanced = CSharpBytes.Are(data, 4, 100);
        var slice = data.Slice(0, 4);
        var refused = CSharpRecorder.Failure(() => partner.Advance(data)) == PolyGlueStatus.InvalidState && CSharpBytes.Are(data, 4, 100);
        slice.Dispose();
        partner.Advance(data);
        RequireBorrowed(advanced && refused && CSharpBytes.Are(data, 5, 100), "mutable-data-view.mutation-exclusivity");
    }

    // The call starts at once and takes its own reference, so the caller releases the bytes while it runs.
    private async Task VerifyRetentionAsync()
    {
        var data = CSharpBytes.Create(3, 100);
        var sum = partner.SumWhenOpenAsync(data);
        data.Dispose();
        partner.Open();
        RequireOwned(await sum == 5250, "async-retention");
        var whole = CSharpBytes.Create(3, 100);
        partner.KeepSlice(whole, 10, 20);
        whole.Dispose();
        RequireOwned(CSharpBytes.Are(partner.Kept(), 13, 20), "retained-slice");
        partner.Drop();
    }

    private void VerifyCopies()
    {
        var data = CSharpBytes.Create(3, 100);
        var before = PolyGlueData.CopyCount().Copies;
        partner.Keep(data);
        var returned = partner.Kept();
        var shared = PolyGlueData.CopyCount().Copies;
        var copy = PolyGlueData.Copy(CSharpBytes.Range(7, 3));
        var after = PolyGlueData.CopyCount().Copies;
        RequireOwned(shared == before && after == before + 1 && CSharpBytes.Are(returned, 3, 100) && CSharpBytes.Are(copy, 7, 3), "copy-count");
        partner.Drop();
    }

    private void VerifyRelease()
    {
        var created = partner.Create(40, 16);
        var data = CSharpBytes.Create(3, 100);
        partner.Keep(data);
        var shared = CSharpRecorder.Failure(() => data.Write(CSharpBytes.Range(60, 100)));
        partner.Drop();
        data.Write(CSharpBytes.Range(60, 100));
        RequireOwned(CSharpBytes.Are(created, 40, 16) && shared == PolyGlueStatus.InvalidState && CSharpBytes.Are(data, 60, 100), "owner-release");
        var before = Roster.FreedCount();
        var tracked = Roster.TrackedData();
        partner.Keep(tracked);
        tracked.Dispose();
        var held = Roster.FreedCount() == before;
        partner.Drop();
        RequireOwned(held && Roster.FreedCount() == before + 1, "teardown");
    }

    private void RequireBorrowed(bool condition, string name) => recorder.Require(condition, $"buffers.{name}", "borrowed-data");

    private void RequireOwned(bool condition, string name) => recorder.Require(condition, $"buffers.data-ref.{name}", "owned-data");
}
