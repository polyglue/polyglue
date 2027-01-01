using VaultKit;

namespace VaultChecks;

// The object an audit delegate captures, so the sweep can prove the bridge drops the delegate it rooted once the call ends.
internal sealed class AuditSentinel
{
    public string Line(Entry entry) => $"audited {entry.Label} {entry.Tags.Count}";
}
