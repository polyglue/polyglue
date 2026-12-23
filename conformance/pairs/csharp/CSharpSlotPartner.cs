using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// The partner that C# implements for the service slot of Clerk.
internal sealed class CSharpSlotPartner : SlotPartner
{
    public void SetClerk(int number)
    {
        ServiceRegistry.Set<Clerk>(new CSharpClerk(number));
    }

    public void ClearClerk()
    {
        ServiceRegistry.Clear<Clerk>();
    }

    public void NotifyClerk()
    {
        ServiceRegistry.Notify<Clerk>();
    }
}
