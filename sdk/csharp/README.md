# TestPipe for .NET 8

Add a project reference to [TestPipe.csproj](TestPipe/TestPipe.csproj). The
binding uses source-generated UTF-8 interop and a SafeHandle. It has no NuGet
dependencies. Install the native SDK for the architecture of the .NET process.
Set `SDK` to its absolute install directory, then select the matching library.

| Host | Command |
| --- | --- |
| Linux | `export TESTPIPE_SDK_LIBRARY="$SDK/lib/libtestpipe_sdk.so"` |
| macOS | `export TESTPIPE_SDK_LIBRARY="$SDK/lib/libtestpipe_sdk.dylib"` |
| Windows PowerShell | `$env:TESTPIPE_SDK_LIBRARY = "$env:SDK\bin\testpipe_sdk.dll"` |

Alternatively deploy the library next to the application and leave
`TESTPIPE_SDK_LIBRARY` unset for normal .NET native resolution.
Run these commands from the repository root on any of the three systems.

```sh
dotnet build sdk/csharp/Example -c Release -o build/csharp
dotnet build/csharp/Example.dll --test
dotnet build/csharp/Example.dll
```

[The example](Example/Program.cs) writes UTF-8 schema 1 JSON. Use a
`using` block and one caller per report. `Finish()` seals the report and
copies its JSON to a string that survives disposal. A failed assertion marks
the current test failed. Native API errors throw `TestPipeException` with
a typed `Code`. Embedded NULs and malformed Unicode throw `ArgumentException`.
[Contract tests](Example/ContractTests.cs) also exercise repeat finish,
duplicate results, capacity, idempotent disposal and use after disposal.
