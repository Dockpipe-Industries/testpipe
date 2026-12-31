using System.Runtime.InteropServices;
using System.Text;

namespace TestPipe;

/// <summary>Owns one native report. Use one caller at a time and dispose after finishing.</summary>
public sealed class Report : IDisposable
{
    private static readonly UTF8Encoding StrictUtf8 = new(false, throwOnInvalidBytes: true);
    private readonly ReportHandle handle;

    public Report(string project)
    {
        if (Native.Version() != 1)
            throw new NotSupportedException("TestPipe requires SDK ABI v1.");

        Check(Native.Create(Text(project), out handle));
        if (handle.IsInvalid)
            throw new TestPipeException(ErrorCode.Internal);
    }

    public void Context(string key, string value)
    {
        Check(Native.Context(handle, Text(key), Text(value)));
    }

    public void Campaign(string name, string revision)
    {
        Check(Native.Campaign(handle, Text(name), Text(revision)));
    }

    public void Result(string target, string test, Outcome outcome, string detail = "")
    {
        if (!Enum.IsDefined(outcome))
            throw new ArgumentOutOfRangeException(nameof(outcome));

        Check(Native.Result(handle, Text(target), Text(test), outcome.ToString().ToLowerInvariant(), Text(detail)));
    }

    public void Evidence(string label, string text)
    {
        Check(Native.Evidence(handle, Text(label), Text(text)));
    }

    public void AssertEqual(string label, string expected, string actual)
    {
        Check(Native.AssertEqual(handle, Text(label), Text(expected), Text(actual)));
    }

    public void AssertTrue(string label, bool condition)
    {
        Check(Native.AssertTrue(handle, Text(label), condition ? 1 : 0));
    }

    public string Finish()
    {
        // The native JSON is borrowed. Keep the handle alive through the entire copy.
        lock (handle)
        {
            Check(Native.Finish(handle, out var json));
            return Marshal.PtrToStringUTF8(json) ?? throw new TestPipeException(ErrorCode.Internal);
        }
    }

    public void Dispose()
    {
        lock (handle)
            handle.Dispose();
    }

    private static string Text(string value)
    {
        ArgumentNullException.ThrowIfNull(value);
        if (value.Contains('\0'))
            throw new ArgumentException("TestPipe strings cannot contain NUL.");

        StrictUtf8.GetByteCount(value);
        return value;
    }

    private static void Check(int status)
    {
        if (status != 0)
            throw new TestPipeException((ErrorCode)status);
    }
}
