using System.Collections.Generic;
using System.Linq;
using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// The partner that C# implements for collections, records, variants, optional values and results.
internal sealed class CSharpModelPartner : ModelPartner
{
    public int[] NextCounts(int[] value) => [.. value.Reverse(), 9];

    public IReadOnlyList<string> NextNames(IReadOnlyList<string> value) => [.. value.Reverse(), "end"];

    public IReadOnlyList<int[]> NextRows(IReadOnlyList<int[]> value) => [.. value.Reverse(), [9]];

    public IReadOnlySet<string> NextTags(IReadOnlySet<string> value) => new HashSet<string>(value) { "new" };

    public IReadOnlyDictionary<string, int> NextPrices(IReadOnlyDictionary<string, int> value) => value.ToDictionary(entry => entry.Key, entry => entry.Value + 1);

    public IReadOnlyDictionary<string, int[]> NextGroups(IReadOnlyDictionary<string, int[]> value) => value.ToDictionary(entry => entry.Key, entry => NextCounts(entry.Value));

    public Payment NextPayment(Payment value) => value switch
    {
        Payment.Cash => new Payment.Card("paid"),
        Payment.Card { Value: "paid" } => new Payment.Cash(),
        _ => value,
    };

    public BuyerPage NextPage(BuyerPage value) => new([.. value.Items, new Buyer("last", Level.High)], value.Next + 1);

    public Order NextOrder(Order value) => new(value.Buyer, NextCounts(value.Counts), NextNames(value.Names), NextRows(value.Rows), NextTags(value.Tags), NextPrices(value.Prices), NextGroups(value.Groups), NextPayment(value.Payment), NextPage(value.Page));

    public IReadOnlyList<Order> ReversedOrders(IReadOnlyList<Order> value) => value.Reverse().ToArray();

    public int AddLimit(int value) => value + PairsConstants.Limit;

    public string? NextNote(string? value) => value switch
    {
        null => "found",
        "found" => null,
        _ => value,
    };

    public IReadOnlyList<Buyer?> NextBuyers(IReadOnlyList<Buyer?> value) => [.. value.Reverse(), null];

    public PolyGlueResult<string, Level> NextOutcome(PolyGlueResult<string, Level> value) => value switch
    {
        { IsSuccess: true, Value: "fine" } => PolyGlueResult<string, Level>.Failure(Level.High),
        { IsSuccess: false, Error: Level.High } => PolyGlueResult<string, Level>.Success("fine"),
        _ => value,
    };

    public PolyGlueResult<PolyGlueUnit, string> NextDone(PolyGlueResult<PolyGlueUnit, string> value) => value switch
    {
        { IsSuccess: true } => PolyGlueResult<PolyGlueUnit, string>.Failure("undone"),
        { Error: "undone" } => PolyGlueResult<PolyGlueUnit, string>.Success(PolyGlueUnit.Value),
        _ => value,
    };

    public PolyGlueResult<BuyerPage, string> NextPages(PolyGlueResult<BuyerPage, string> value) => value.IsSuccess ? PolyGlueResult<BuyerPage, string>.Success(NextPage(value.Value)) : value;

    public int[] EchoCounts(int[] value) => value;

    public IReadOnlyList<string> EchoNames(IReadOnlyList<string> value) => value;

    public IReadOnlyList<int[]> EchoRows(IReadOnlyList<int[]> value) => value;

    public IReadOnlySet<string> EchoTags(IReadOnlySet<string> value) => value;

    public IReadOnlyDictionary<string, int> EchoPrices(IReadOnlyDictionary<string, int> value) => value;

    public IReadOnlyDictionary<string, int[]> EchoGroups(IReadOnlyDictionary<string, int[]> value) => value;

    public Payment EchoPayment(Payment value) => value;

    public BuyerPage EchoPage(BuyerPage value) => value;

    public Order EchoOrder(Order value) => value;

    public string? EchoNote(string? value) => value;

    public IReadOnlyList<Buyer?> EchoBuyers(IReadOnlyList<Buyer?> value) => value;

    public PolyGlueResult<string, Level> EchoOutcome(PolyGlueResult<string, Level> value) => value;

    public PolyGlueResult<PolyGlueUnit, string> EchoDone(PolyGlueResult<PolyGlueUnit, string> value) => value;

    public PolyGlueResult<BuyerPage, string> EchoPages(PolyGlueResult<BuyerPage, string> value) => value;
}
