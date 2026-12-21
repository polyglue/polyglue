using System;

namespace VaultChecks;

internal static class Program
{
    public static int Main(string[] arguments)
    {
        if (arguments.Length == 1 && arguments[0] == "sweep")
        {
            new Sweep().Run();
            return 0;
        }

        if (arguments.Length == 2 && arguments[0] == "bench")
        {
            new Bench().Run(arguments[1]);
            return 0;
        }

        Console.Error.WriteLine("Usage: VaultChecks sweep | VaultChecks bench <output path>");
        return 2;
    }
}
