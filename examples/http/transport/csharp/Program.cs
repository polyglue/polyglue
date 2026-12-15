using System;
using System.Globalization;
using System.Threading.Tasks;
using PolyGlue;
using Transport;

namespace TransportChecks;

// C++ drives the fixture cases through the C# transport in the service slot, awaiting each fetch on HttpClient.
public static class Program
{
    public static async Task<int> Main(string[] arguments)
    {
        if (arguments.Length != 1)
        {
            Console.Error.WriteLine("usage: TransportChecks <fixture port>");
            return 2;
        }

        var port = int.Parse(arguments[0], CultureInfo.InvariantCulture);
        ServiceRegistry.Set<HttpTransport>(new CSharpHttpTransport());
        var cases = await TransportFixture.VerifyAsync(port);
        ServiceRegistry.Clear<HttpTransport>();
        Console.WriteLine($"C# HTTP transport passed: {cases}");
        return 0;
    }
}
