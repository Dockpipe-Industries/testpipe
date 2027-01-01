# TestPipe for Java

Use JDK 22 or newer. The binding uses the final Foreign Function & Memory
API and the native SDK matching the JVM architecture. Set `SDK` to its
absolute install directory and choose the matching command.

| Host | Command |
| --- | --- |
| Linux | `export TESTPIPE_SDK_LIBRARY="$SDK/lib/libtestpipe_sdk.so"` |
| macOS | `export TESTPIPE_SDK_LIBRARY="$SDK/lib/libtestpipe_sdk.dylib"` |
| Windows PowerShell | `$env:TESTPIPE_SDK_LIBRARY = "$env:SDK\bin\testpipe_sdk.dll"` |

If the variable is unset, Java uses `System.loadLibrary("testpipe_sdk")`.
Use only a trusted library. Run from the repository root on any of the three
systems. The first run checks ownership and errors. The second writes JSON.

```sh
javac --release 22 -encoding UTF-8 -d build/java --source-path sdk/java/src sdk/java/Example.java
java --enable-native-access=ALL-UNNAMED -cp build/java Example --test
java --enable-native-access=ALL-UNNAMED -cp build/java Example
```

To use the classes on another application's class path, run
`jar --create --file build/testpipe.jar -C build/java com`. Keep the JVM native
access option when launching the application.

[Example.java](Example.java) uses try-with-resources. A report owns its native
handle until `close()`. Use one caller per report. `finish()` seals the report
and copies the borrowed UTF-8 JSON to a Java string. A failed assertion
records a failed test. Native API errors throw `TestPipeException`. Compare
`status()` with its named constants. Embedded NULs and malformed Unicode
throw `IllegalArgumentException`. A closed report throws `IllegalStateException`.
