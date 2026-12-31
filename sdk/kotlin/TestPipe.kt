package com.dockpipe.testpipe

@DslMarker
@Target(AnnotationTarget.CLASS, AnnotationTarget.TYPE)
annotation class TestPipeDsl

/** Build and copy a schema 1 report. The native handle is closed even if the block throws. */
fun testPipeReport(project: String, build: @TestPipeDsl Report.() -> Unit): String {
    return Report(project).use { report ->
        report.build()
        report.finish()
    }
}

/** Attach assertions and evidence to this result before starting the next one. */
fun Report.result(
    target: String,
    test: String,
    outcome: Outcome = Outcome.PASSED,
    detail: String = "",
    check: ResultScope.() -> Unit
) {
    result(target, test, outcome, detail)
    ResultScope(this).check()
}

@TestPipeDsl
class ResultScope internal constructor(private val report: Report) {
    fun evidence(label: String, text: String) {
        report.evidence(label, text)
    }

    fun assertTrue(label: String, condition: Boolean) {
        report.assertTrue(label, condition)
    }

    fun assertEqual(label: String, expected: String, actual: String) {
        report.assertEqual(label, expected, actual)
    }
}
