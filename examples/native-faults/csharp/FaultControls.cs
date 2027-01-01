using System.Runtime.InteropServices;

namespace VaultChecks;

// The fault injector, the allocation counter and the vault's service slot, which the app binary the generated C# loads also exports.
internal static partial class FaultControls
{
    [LibraryImport("strongbox", EntryPoint = "vault_faults_install")]
    internal static partial void Install();

    [LibraryImport("strongbox", EntryPoint = "vault_faults_arm")]
    internal static partial void Arm(long point);

    [LibraryImport("strongbox", EntryPoint = "vault_faults_disarm")]
    internal static partial int Disarm();

    [LibraryImport("strongbox", EntryPoint = "vault_faults_live")]
    internal static partial long Live();

    [LibraryImport("strongbox", EntryPoint = "vault_faults_total")]
    internal static partial long Total();

    [LibraryImport("strongbox", EntryPoint = "vault_faults_clear")]
    internal static partial void Clear();
}
