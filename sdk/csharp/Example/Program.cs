using System.Text;
using TestPipe;

if (args is ["--test"])
{
    ContractTests.Run();
    return;
}

string json;
using (var report = new Report("Thermal Ω"))
{
    report.Context("os", "local");
    report.Campaign("Smoke", "rev-1");
    report.Result("cpu", "freeze", Outcome.Passed);
    report.Evidence("log", "0 °C");
    report.AssertTrue("cold", true);
    report.Result("cpu", "boil", Outcome.Passed);
    report.AssertEqual("degrees", "100", "99");
    json = report.Finish();
}

Console.OpenStandardOutput().Write(Encoding.UTF8.GetBytes(json));
