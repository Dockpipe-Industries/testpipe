using System.Text.Json;
using TestPipe;

internal static class ContractTests
{
    internal static void Run()
    {
        Expect<ArgumentException>(() => new Report("cut\0off").Dispose());
        Expect<ArgumentException>(() => new Report("\uD800").Dispose());
        ExpectStatus(ErrorCode.Invalid, () => new Report("").Dispose());
        ExpectStatus(ErrorCode.Capacity, () => new Report(new string('x', 4097)).Dispose());

        string json;
        var report = new Report("Independent");
        using (report)
        {
            ExpectStatus(ErrorCode.State, () => report.Evidence("early", "log"));
            Expect<ArgumentException>(() => report.Context("key", "a\0b"));
            report.Result("unit", "check", Outcome.Passed);
            ExpectStatus(ErrorCode.Duplicate, () => report.Result("unit", "check", Outcome.Passed));
            report.AssertTrue("expected failure", false);
            json = report.Finish();
            if (json != report.Finish())
                throw new Exception("Repeated finish changed the report.");

            ExpectStatus(ErrorCode.State, () => report.Result("unit", "late", Outcome.Passed));
        }

        report.Dispose();
        Expect<ObjectDisposedException>(() => report.Finish());
        using var document = JsonDocument.Parse(json);
        if (document.RootElement.GetProperty("results")[0].GetProperty("outcome").GetString() != "failed")
            throw new Exception("False assertion should mark the result failed.");
    }

    private static void ExpectStatus(ErrorCode code, Action operation)
    {
        var error = Expect<TestPipeException>(operation);
        if (error.Code != code)
            throw new Exception($"Expected {code}, received {error.Code}.");
    }

    private static T Expect<T>(Action operation) where T : Exception
    {
        try
        {
            operation();
        }
        catch (T error)
        {
            return error;
        }

        throw new Exception($"Expected {typeof(T).Name}.");
    }
}
