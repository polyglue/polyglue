using System;
using System.Text;
using System.Threading;
using Blocking;
using PolyGlue;

namespace BlockingChecks;

// Calls the blocking client from an application-owned Thread while the main thread keeps a heartbeat. The fixture delays its reply by 0.3 seconds, so the heartbeat proves the main thread never waited on the request.
public static class Program
{
    public static int Main(string[] arguments)
    {
        if (arguments.Length != 1)
        {
            Console.Error.WriteLine("usage: BlockingChecks <fixture port>");
            return 2;
        }

        var url = $"http://127.0.0.1:{arguments[0]}/delay";
        var client = BlockingHttpClient.Create();
        var mainThread = NativeThread.Current();
        BlockingReply? reply = null;
        ulong before = 0;
        ulong after = 0;

        var worker = new Thread(() =>
        {
            before = NativeThread.Current();
            reply = client.RequestBlocking(url);
            after = NativeThread.Current();
        });
        worker.Start();

        var heartbeats = 0;

        while (worker.IsAlive)
        {
            heartbeats += 1;
            Thread.Sleep(10);
        }

        worker.Join();
        var sameThread = reply is not null && reply.Thread == before && after == before && before != mainThread;

        if (reply is null || reply.Status != 200 || Encoding.UTF8.GetString(reply.Body) != "late" || !sameThread || heartbeats < 10)
        {
            Console.Error.WriteLine($"C# blocking worker failed: {reply}, {heartbeats} heartbeats");
            return 1;
        }

        try
        {
            client.RequestBlocking("http://127.0.0.1:1/delay");
            Console.Error.WriteLine("C# blocking worker failed: a refused connection returned");
            return 1;
        }
        catch (PolyGlueException error) when (error.Status == PolyGlueStatus.ProviderFailed && error.Message.EndsWith(": The connection was refused", StringComparison.Ordinal))
        {
            Console.WriteLine("C# blocking worker passed");
            return 0;
        }
    }
}
