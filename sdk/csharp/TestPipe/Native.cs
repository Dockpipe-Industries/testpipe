using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace TestPipe;

internal static partial class Native
{
    private const string Library = "testpipe_sdk";

    static Native()
    {
        string? path = Environment.GetEnvironmentVariable("TESTPIPE_SDK_LIBRARY");
        if (string.IsNullOrEmpty(path))
            return;
        if (!Path.IsPathFullyQualified(path))
            throw new ArgumentException("TESTPIPE_SDK_LIBRARY requires an absolute path.");

        nint library = NativeLibrary.Load(path);
        NativeLibrary.SetDllImportResolver(typeof(Native).Assembly,
            (name, assembly, searchPath) => name == Library ? library : IntPtr.Zero);
    }

    [LibraryImport(Library, EntryPoint = "tp_v1_version")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    internal static partial uint Version();

    [LibraryImport(Library, EntryPoint = "tp_v1_create", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    internal static partial int Create(string project, out ReportHandle report);

    [LibraryImport(Library, EntryPoint = "tp_v1_context", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    internal static partial int Context(ReportHandle report, string key, string value);

    [LibraryImport(Library, EntryPoint = "tp_v1_campaign", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    internal static partial int Campaign(ReportHandle report, string name, string revision);

    [LibraryImport(Library, EntryPoint = "tp_v1_result", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    internal static partial int Result(
        ReportHandle report, string target, string test, string outcome, string detail);

    [LibraryImport(Library, EntryPoint = "tp_v1_evidence", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    internal static partial int Evidence(ReportHandle report, string label, string text);

    [LibraryImport(Library, EntryPoint = "tp_v1_assert_equal", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    internal static partial int AssertEqual(
        ReportHandle report, string label, string expected, string actual);

    [LibraryImport(Library, EntryPoint = "tp_v1_assert_true", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    internal static partial int AssertTrue(ReportHandle report, string label, int condition);

    [LibraryImport(Library, EntryPoint = "tp_v1_finish")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    internal static partial int Finish(ReportHandle report, out nint json);

    [LibraryImport(Library, EntryPoint = "tp_v1_destroy")]
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    internal static partial void Destroy(nint report);
}
