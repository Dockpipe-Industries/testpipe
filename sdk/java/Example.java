import com.dockpipe.testpipe.Outcome;
import com.dockpipe.testpipe.Report;
import com.dockpipe.testpipe.TestPipeException;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;

public final class Example {
    public static void main(String[] args) {
        if (Arrays.equals(args, new String[]{"--test"})) {
            testContract();
            return;
        }

        String json;
        try (var report = new Report("Thermal Ω")) {
            report.context("os", "local");
            report.campaign("Smoke", "rev-1");
            report.result("cpu", "freeze", Outcome.PASSED);
            report.evidence("log", "0 °C");
            report.assertTrue("cold", true);
            report.result("cpu", "boil", Outcome.PASSED);
            report.assertEqual("degrees", "100", "99");
            json = report.finish();
        }

        System.out.writeBytes(json.getBytes(StandardCharsets.UTF_8));
        System.out.flush();
    }

    private static void testContract() {
        expect(IllegalArgumentException.class, () -> new Report("cut\0off").close());
        expect(IllegalArgumentException.class, () -> new Report("\uD800").close());
        expectStatus(TestPipeException.INVALID, () -> new Report("").close());
        expectStatus(TestPipeException.CAPACITY, () -> new Report("x".repeat(4097)).close());

        String json;
        var report = new Report("Independent");
        try (report) {
            expectStatus(TestPipeException.STATE, () -> report.evidence("early", "log"));
            expect(IllegalArgumentException.class, () -> report.context("key", "a\0b"));
            report.result("unit", "check", Outcome.PASSED);
            expectStatus(TestPipeException.DUPLICATE, () -> report.result("unit", "check", Outcome.PASSED));
            report.assertTrue("expected failure", false);
            json = report.finish();
            if (!json.equals(report.finish()))
                throw new AssertionError("Repeated finish changed the report");

            expectStatus(TestPipeException.STATE, () -> report.result("unit", "late", Outcome.PASSED));
        }

        report.close();
        expect(IllegalStateException.class, report::finish);
        if (!json.contains("\"failed\""))
            throw new AssertionError("Expected a failed result");
    }

    private static void expectStatus(int status, Runnable operation) {
        var error = expect(TestPipeException.class, operation);
        if (error.status() != status)
            throw new AssertionError("Expected status " + status, error);
    }

    private static <T extends RuntimeException> T expect(Class<T> type, Runnable operation) {
        try {
            operation.run();
        } catch (RuntimeException error) {
            if (!type.isInstance(error))
                throw error;

            return type.cast(error);
        }

        throw new AssertionError("Expected " + type.getSimpleName());
    }
}
