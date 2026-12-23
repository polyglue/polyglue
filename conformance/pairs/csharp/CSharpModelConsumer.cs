using System;
using System.Collections.Generic;
using System.Linq;
using Conformance.Pairs;
using PolyGlue;

namespace Conformance.CSharp;

// Calls every operation of a model partner from C# and records each passed case. The C# partner computes the expected answers.
internal sealed class CSharpModelConsumer
{
    private const int LargeCount = 5000;

    private static readonly string[] OrderCases =
    [
        "collections.array.empty", "collections.array.large", "collections.list.empty", "collections.list.large", "collections.list.duplicates", "collections.list.nested",
        "collections.set.empty", "collections.set.duplicates", "collections.map.empty", "collections.map.keys", "collections.map.nested",
        "named-types.record.nested", "named-types.record.defaults", "named-types.variant.payload", "named-types.variant.payload-free", "named-types.constant.value", "named-types.generic.instantiation",
    ];

    private readonly ModelPartner partner;
    private readonly CSharpRecorder recorder;
    private readonly CSharpModelPartner rules = new();
    private readonly Order plain = PlainOrder();
    private readonly Order full = FullOrder();
    private readonly Order repeated = RepeatedOrder();

    internal CSharpModelConsumer(ModelPartner partner, string provider)
    {
        this.partner = partner;
        recorder = new CSharpRecorder(provider);
    }

    internal void Verify()
    {
        VerifyFields();
        VerifyVariantsAndConstant();
        VerifyOrders();
        VerifyOptionalsAndResults();
    }

    private void VerifyFields()
    {
        Run("collections.array.empty", plain.Counts, partner.NextCounts, rules.NextCounts, partner.EchoCounts);
        Run("collections.array.large", full.Counts, partner.NextCounts, rules.NextCounts, partner.EchoCounts);
        Run("collections.list.empty", plain.Names, partner.NextNames, rules.NextNames, partner.EchoNames);
        Run("collections.list.large", full.Names, partner.NextNames, rules.NextNames, partner.EchoNames);
        Run("collections.list.duplicates", repeated.Names, partner.NextNames, rules.NextNames, partner.EchoNames);
        Run("collections.list.nested", plain.Rows, partner.NextRows, rules.NextRows, partner.EchoRows);
        Run("collections.set.empty", plain.Tags, partner.NextTags, rules.NextTags, partner.EchoTags);
        Run("collections.set.duplicates", repeated.Tags, partner.NextTags, rules.NextTags, partner.EchoTags);
        Run("collections.map.empty", plain.Prices, partner.NextPrices, rules.NextPrices, partner.EchoPrices);
        Run("collections.map.keys", repeated.Prices, partner.NextPrices, rules.NextPrices, partner.EchoPrices);
        Run("collections.map.nested", plain.Groups, partner.NextGroups, rules.NextGroups, partner.EchoGroups);
        Run("named-types.record.defaults", plain, partner.NextOrder, rules.NextOrder, partner.EchoOrder);
        Run("named-types.record.nested", full, partner.NextOrder, rules.NextOrder, partner.EchoOrder);
        Run("", repeated, partner.NextOrder, rules.NextOrder, partner.EchoOrder);
        Run("", plain.Page, partner.NextPage, rules.NextPage, partner.EchoPage);
        Run("named-types.generic.instantiation", full.Page, partner.NextPage, rules.NextPage, partner.EchoPage);
    }

    private void VerifyVariantsAndConstant()
    {
        Run<Payment>("named-types.variant.payload-free", new Payment.Cash(), partner.NextPayment, rules.NextPayment, partner.EchoPayment);
        Run<Payment>("named-types.variant.payload", new Payment.Card("paid"), partner.NextPayment, rules.NextPayment, partner.EchoPayment);
        Run<Payment>("", new Payment.Card("blue"), partner.NextPayment, rules.NextPayment, partner.EchoPayment);
        recorder.Require(partner.AddLimit(1) == PairsConstants.Limit + 1, "named-types.constant.value", "input-output");
        recorder.Require(partner.AddLimit(-PairsConstants.Limit) == 0, "named-types.constant.value", "round-trip");
    }

    // The orders hold every collection and model as a field, and here they are the elements of a list.
    private void VerifyOrders()
    {
        var same = CSharpModelEquality.Same(partner.ReversedOrders([plain, full, repeated]), new[] { repeated, full, plain });

        foreach (var id in OrderCases)
        {
            recorder.Require(same, id, "record-and-collection");
        }
    }

    private void VerifyOptionalsAndResults()
    {
        Run<string?>("optional-result.optional.missing", null, partner.NextNote, rules.NextNote, partner.EchoNote);
        Run<string?>("", "", partner.NextNote, rules.NextNote, partner.EchoNote);
        Run<string?>("optional-result.optional.present", "found", partner.NextNote, rules.NextNote, partner.EchoNote);
        Run<IReadOnlyList<Buyer?>>("optional-result.optional.nested", [null, plain.Buyer], partner.NextBuyers, rules.NextBuyers, partner.EchoBuyers);
        Run("optional-result.result.success", PolyGlueResult<string, Level>.Success("fine"), partner.NextOutcome, rules.NextOutcome, partner.EchoOutcome);
        Run("", PolyGlueResult<string, Level>.Failure(Level.Low), partner.NextOutcome, rules.NextOutcome, partner.EchoOutcome);
        Run("optional-result.result.error", PolyGlueResult<string, Level>.Failure(Level.High), partner.NextOutcome, rules.NextOutcome, partner.EchoOutcome);
        Run("", PolyGlueResult<PolyGlueUnit, string>.Failure("undone"), partner.NextDone, rules.NextDone, partner.EchoDone);
        Run("optional-result.result.void-success", PolyGlueResult<PolyGlueUnit, string>.Success(PolyGlueUnit.Value), partner.NextDone, rules.NextDone, partner.EchoDone);
        Run("", PolyGlueResult<BuyerPage, string>.Failure("closed"), partner.NextPages, rules.NextPages, partner.EchoPages);
        Run("optional-result.result.nested", PolyGlueResult<BuyerPage, string>.Success(full.Page), partner.NextPages, rules.NextPages, partner.EchoPages);
    }

    private void Run<T>(string id, T value, Func<T, T> next, Func<T, T> rule, Func<T, T> echo)
    {
        recorder.Require(CSharpModelEquality.Same(next(value), rule(value)), id, "input-output");
        recorder.Require(CSharpModelEquality.Same(echo(value), value), id, "round-trip");
    }

    private static Order PlainOrder()
    {
        var groups = new Dictionary<string, int[]> { ["first"] = [1, 2], ["none"] = [] };
        return new Order(new Buyer("Ana", Level.Low), [], [], [[1, 2], [], [3]], new HashSet<string>(), new Dictionary<string, int>(), groups, new Payment.Cash(), new BuyerPage([], 0));
    }

    private static Order FullOrder()
    {
        var order = PlainOrder();
        var counts = Enumerable.Range(0, LargeCount).Select(index => index * -3).ToArray();
        var names = Enumerable.Range(0, LargeCount).Select(index => $"name {index}").ToArray();
        var page = new BuyerPage([order.Buyer, new Buyer("", Level.High)], 41);
        return new Order(order.Buyer, counts, names, order.Rows, order.Tags, order.Prices, order.Groups, order.Payment, page);
    }

    private static Order RepeatedOrder()
    {
        var order = PlainOrder();
        var prices = new Dictionary<string, int> { [""] = 1, ["a b"] = -2, ["caf\u00e9"] = 3 };
        return new Order(order.Buyer, order.Counts, ["a", "b", "a"], order.Rows, new HashSet<string> { "new", "old" }, prices, order.Groups, new Payment.Card("paid"), order.Page, 3, "", -PairsConstants.Limit);
    }
}
