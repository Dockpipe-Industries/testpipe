# TestPipe for Kotlin/JVM

Use the [Java binding](../java/README.md) with JDK 22 or newer and a
compatible Kotlin compiler. The example uses Kotlin 2.3 and JDK 25.
Set `TESTPIPE_SDK_LIBRARY` to the absolute path of the native library as
shown in the Java instructions. The two commands below compile the Java
binding and Kotlin consumer from the repository root on all three hosts.

```sh
javac --release 22 -encoding UTF-8 -d build/java --source-path sdk/java/src sdk/java/Example.java
kotlinc sdk/kotlin/TestPipe.kt sdk/kotlin/Example.kt -cp build/java -include-runtime -d build/kotlin.jar
```

Run the ownership checks and print the example report on Linux or macOS.

```sh
java --enable-native-access=ALL-UNNAMED -cp "build/kotlin.jar:build/java" ExampleKt --test
java --enable-native-access=ALL-UNNAMED -cp "build/kotlin.jar:build/java" ExampleKt
```

On Windows use a semicolon in the quoted class path.

```powershell
java --enable-native-access=ALL-UNNAMED -cp "build/kotlin.jar;build/java" ExampleKt --test
java --enable-native-access=ALL-UNNAMED -cp "build/kotlin.jar;build/java" ExampleKt
```

Add [TestPipe.kt](TestPipe.kt) to your project with the Java binding on
its class path. In [Example.kt](Example.kt), `testPipeReport` returns a
schema 1 string and closes the native report even when the block throws.
Each `result` block starts as passed by default. Supply an explicit `Outcome`
or a `detail` when needed. Keep evidence and assertions inside that block.
A failed assertion records failure. Native errors propagate as Java
`TestPipeException` with the ABI status available via `status()`.
