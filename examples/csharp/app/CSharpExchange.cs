using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using Books;
using PolyGlue;

namespace LedgerChecks;

// An exchange that answers asynchronously, as an HTTP client would. Every caller reaches it through its service slot.
public sealed class CSharpExchange : Exchange
{
    private static int refreshes;

    // The envelope the last seal call kept, whose C++ caption works after that call.
    private Envelope? sealedEnvelope;

    // Completes when a caller cancels the quote this exchange is waiting on.
    public static TaskCompletionSource Stopped { get; } = new(TaskCreationOptions.RunContinuationsAsynchronously);

    public static int Refreshes => Volatile.Read(ref refreshes);

    public async Task<Amount> QuoteAsync(string currency, CancellationToken cancellationToken)
    {
        await Task.Yield();
        return new Amount(currency == "BRL" ? 520 : 100, currency);
    }

    public async Task RefreshAsync(CancellationToken cancellationToken)
    {
        await Task.Delay(1, cancellationToken);
        Interlocked.Increment(ref refreshes);
    }

    public async Task<Amount> WaitAsync(string currency, CancellationToken cancellationToken)
    {
        try
        {
            await Task.Delay(Timeout.Infinite, cancellationToken);
        }
        catch (OperationCanceledException)
        {
            Stopped.TrySetResult();
            throw;
        }

        return new Amount(0, currency);
    }

    public async Task<bool> HoldAsync(CancellationToken token)
    {
        await Task.Delay(Timeout.Infinite, token);
        return false;
    }

    // The last image this exchange answered with, which it keeps after handing native code its own owner.
    public static PolyGlueData? Scanned { get; private set; }

    // Answers later with a new image that holds the size of the scanned one, as an upload would.
    public async Task<PolyGlueData> ScanAsync(PolyGlueData image, CancellationToken cancellationToken)
    {
        await Task.Yield();
        Scanned = PolyGlueData.Copy([(byte)image.Size]);
        return Scanned;
    }

    // Answers later with a stream of ticks, as a price feed would after it connects.
    public async Task<IAsyncEnumerable<int>> TicksAsync(int count, CancellationToken cancellationToken)
    {
        await Task.Yield();
        return Ticks(count);
    }

    // The images the last clippings stream sent.
    public static IReadOnlyList<PolyGlueData> Clipped { get; private set; } = [];

    // Answers later with a stream of new attachments, and keeps their images so the checks can write each one once C++ dropped every item.
    public async Task<IAsyncEnumerable<Attachment>> ClippingsAsync(int count, CancellationToken cancellationToken)
    {
        await Task.Yield();

        // Half a surrogate pair is no text, so the reader learns that this item could not be sent.
        if (count < 0)
        {
            return Clippings([new Attachment("\ud800", PolyGlueData.Copy([1]))]);
        }

        var clippings = Enumerable.Range(0, count).Select(index => new Attachment($"clip {index}", PolyGlueData.Copy([(byte)index, 7]))).ToArray();
        Clipped = clippings.Select(clipping => clipping.Image).ToArray();
        return Clippings(clippings);
    }

    private static async IAsyncEnumerable<Attachment> Clippings(IReadOnlyList<Attachment> clippings)
    {
        foreach (var clipping in clippings)
        {
            await Task.Yield();
            yield return clipping;
        }
    }

    private static async IAsyncEnumerable<int> Ticks(int count)
    {
        for (var tick = 1; tick <= count; tick++)
        {
            await Task.Yield();
            yield return tick * 10;
        }
    }

    // The shared images the last mount call kept after it returned.
    public static IReadOnlyList<PolyGlueData> Mounted { get; private set; } = [];

    // The new image the last mount call returned, which only the exchange still owns once C++ drops the result.
    public static PolyGlueData? FreshPrint { get; private set; }

    // Keeps the shared images of the attachments C++ passed after the operation ends, and answers with the last attachment mounted.
    // Returns a caption that C++ owns after this call.
    public Caption Titler(string prefix)
    {
        return title => prefix + title;
    }

    // Captions the title with the optional C++ caption, or keeps it without one.
    public string Recaption(string title, Caption? caption)
    {
        return caption is null ? title : caption(title);
    }

    // Hands the C++ survey a C# progress delegate that accepts odd steps.
    public int Survey(int count, Survey survey)
    {
        return survey(count, (done, total) => done % 2 == 1);
    }

    // Asks the C++ brand for a caption and captions one title with it.
    public string Brand(Brand brand)
    {
        return brand("<")("x");
    }

    // Returns an envelope of C# captions that C++ owns after this call.
    public Envelope Envelope(string prefix)
    {
        return new Envelope("csharp", title => prefix + title, title => title + "?");
    }

    // Keeps the envelope, so its C++ caption works after this call.
    public string Seal(Envelope envelope)
    {
        sealedEnvelope = envelope;
        return envelope.Caption("w");
    }

    public string Reseal(string title)
    {
        return sealedEnvelope is null ? "" : sealedEnvelope.Caption(title);
    }

    public IReadOnlyList<Caption> Captions(IReadOnlyList<string> prefixes)
    {
        return prefixes.Select(Titler).ToArray();
    }

    public PolyGlueResult<Caption, Refusal> Attempt(string prefix)
    {
        return prefix.Length > 0 ? PolyGlueResult<Caption, Refusal>.Success(Titler(prefix)) : PolyGlueResult<Caption, Refusal>.Failure(Refusal.Frozen);
    }

    // Returns a seal of a C# caption that C++ owns after this call.
    public Seal SealOf(string prefix)
    {
        return new Seal.Captioned(Titler(prefix));
    }

    public string Stamp(Seal seal)
    {
        return seal is Seal.Captioned captioned ? captioned.Value("t") : "";
    }

    public IReadOnlyDictionary<string, Caption> Boards(IReadOnlyList<string> prefixes)
    {
        return prefixes.ToDictionary(prefix => prefix, Titler);
    }

    public string Board(IReadOnlyDictionary<string, Caption> captions)
    {
        return string.Concat(captions.OrderBy(entry => entry.Key, StringComparer.Ordinal).Select(entry => entry.Value("k")));
    }

    // Asks the C++ function for a stamp and reads its mark.
    public string StampWith(Carve carve)
    {
        return carve("late").Mark();
    }

    // Completes with a C# progress callback that C++ owns.
    public async Task<Progress> PacingAsync(int step, CancellationToken cancellationToken)
    {
        await Task.Yield();
        return (done, total) => done + step <= total;
    }

    // The one-shot C++ caption works once until this operation completes, so the second call reports InvalidState.
    public async Task<string> TitleAsync(Caption caption, string letter, CancellationToken cancellationToken)
    {
        await Task.Yield();
        var first = caption(letter);

        try
        {
            caption(letter);
            return "invoked twice";
        }
        catch (PolyGlueException failure)
        {
            return failure.Status == PolyGlueStatus.InvalidState ? first : "unexpected status";
        }
    }

    public async Task<int> ProbeAsync(int legs, Progress? progress, CancellationToken cancellationToken)
    {
        await Task.Yield();
        return progress is null ? -1 : Enumerable.Range(1, legs).Count(done => progress(done, legs));
    }

    // The caption the last lineup with an empty prefix prepared, which nothing holds once that lineup failed.
    public static WeakReference<Caption>? Torn { get; private set; }

    public async Task<IReadOnlyList<Caption>> LineupAsync(IReadOnlyList<string> prefixes, CancellationToken cancellationToken)
    {
        await Task.Yield();

        // A missing caption fails the result after its first caption was already prepared.
        if (prefixes.Contains(""))
        {
            var caption = Titler("torn");
            Torn = new WeakReference<Caption>(caption);
            return [caption, null!];
        }

        return Captions(prefixes);
    }

    // Reports each leg to the C++ callback on another thread. The callback stays valid until this operation completes.
    public async Task<int> TrackAsync(int legs, Progress progress, CancellationToken cancellationToken)
    {
        var done = 0;

        while (done < legs && progress(done + 1, legs))
        {
            await Task.Yield();
            done++;
        }

        return done;
    }

    public async Task<Attachment?> MountAsync(IReadOnlyList<Attachment> attachments, CancellationToken cancellationToken)
    {
        Mounted = attachments.Select(attachment => attachment.Image).ToArray();
        await Task.Yield();

        if (attachments.Count == 0)
        {
            return null;
        }

        FreshPrint = PolyGlueData.Copy(attachments[^1].Image.ToArray());
        return new Attachment(attachments[^1].Title + " mounted", FreshPrint);
    }

    // Answers with the teller of the booth and a counter teller.
    public async Task<IReadOnlyList<Teller>> StaffAsync(Booth booth, CancellationToken cancellationToken)
    {
        await Task.Yield();
        return [booth.Teller, new CounterTeller()];
    }

    public async Task<long> ConvertAsync(long cents, CancellationToken cancellationToken)
    {
        await Task.Yield();

        if (cents < 0)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidArgument, "The exchange cannot convert a negative amount");
        }

        return cents * 2;
    }
}
