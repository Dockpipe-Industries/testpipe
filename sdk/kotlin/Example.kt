import com.dockpipe.testpipe.Report
import com.dockpipe.testpipe.TestPipeException
import com.dockpipe.testpipe.result
import com.dockpipe.testpipe.testPipeReport

fun main(args: Array<String>) {
    if (args.contentEquals(arrayOf("--test"))) {
        testContract()
        return
    }

    val json = testPipeReport("Thermal Ω") {
        context("os", "local")
        campaign("Smoke", "rev-1")
        result("cpu", "freeze") {
            evidence("log", "0 °C")
            assertTrue("cold", true)
        }
        result("cpu", "boil") {
            assertEqual("degrees", "100", "99")
        }
    }

    System.out.write(json.toByteArray(Charsets.UTF_8))
    System.out.flush()
}

private fun testContract() {
    val invalid = runCatching { testPipeReport("cut\u0000off") {} }.exceptionOrNull()
    check(invalid is IllegalArgumentException)

    lateinit var owned: Report
    val duplicate = runCatching {
        testPipeReport("Independent") {
            owned = this
            result("unit", "check") {}
            result("unit", "check") {}
        }
    }.exceptionOrNull()
    check(duplicate is TestPipeException && duplicate.status() == TestPipeException.DUPLICATE)
    check(runCatching { owned.finish() }.exceptionOrNull() is IllegalStateException)

    val json = testPipeReport("Independent") {
        result("unit", "check") {
            assertTrue("expected failure", false)
        }
    }
    check("\"failed\"" in json)
}
