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
        var transport = new CSharpHttpTransport();
        ServiceRegistry.Set<HttpTransport>(transport);
        var cases = await TransportFixture.VerifyAsync(port);

        // The call copies its arguments before it returns, so a later change of the array never reaches the transport.
        byte[] body = [1, 2, 3];
        var echoed = ServiceRegistry.Get<HttpTransport>().FetchAsync(new HttpRequest($"http://127.0.0.1:{port}/echo", "POST", []), body);
        Array.Fill(body, (byte)9);

        if (!(await echoed).Body.AsSpan().SequenceEqual<byte>([1, 2, 3]))
        {
            Console.Error.WriteLine("C# changed the body of a fetch that already started");
            return 1;
        }

        // The C++ transport that takes the slot answers while a C# fetch is in flight, and the fetch still ends with its reply.
        await TransportFixture.ReplaceDuringFetchAsync(port);
        var replaced = await TransportFixture.FetchTextAsync("replacement");
        await transport.FetchAsync(new HttpRequest($"http://127.0.0.1:{port}/release", "GET", []), null);
        var held = await TransportFixture.FinishFetchAsync();

        if (replaced != "replacement" || held != "held")
        {
            Console.Error.WriteLine($"C# transport replacement failed: {replaced}, {held}");
            return 1;
        }

        Console.WriteLine($"C# HTTP transport passed: {cases}");
        return 0;
    }
}
