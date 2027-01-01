import CTestPipe

public enum Outcome: String {
    case passed
    case failed
    case skipped
    case blocked
    case timeout
    case unknown
}

public enum TestPipeError: Error, Equatable {
    case invalidInput
    case invalidState
    case duplicate
    case capacity
    case internalError
    case unsupportedVersion(UInt32)
    case unknownStatus(Int32)
}

private func check(_ status: Int32) throws {
    switch status {
    case 0:
        return
    case 1:
        throw TestPipeError.invalidInput
    case 2:
        throw TestPipeError.invalidState
    case 3:
        throw TestPipeError.duplicate
    case 4:
        throw TestPipeError.capacity
    case 5:
        throw TestPipeError.internalError
    default:
        throw TestPipeError.unknownStatus(status)
    }
}

private func validate(_ values: String...) throws {
    for value in values where value.utf8.contains(0) {
        throw TestPipeError.invalidInput
    }
}

/// Owns one SDK handle. Keep each instance on one thread or actor.
/// A false assertion records a failure. Only API errors throw.
public final class Report {
    private let handle: OpaquePointer

    public init(project: String) throws {
        let version = tp_v1_version()
        guard version == 1 else {
            throw TestPipeError.unsupportedVersion(version)
        }

        try validate(project)
        var created: OpaquePointer?
        try check(tp_v1_create(project, &created))
        guard let created else {
            throw TestPipeError.internalError
        }
        handle = created
    }

    deinit {
        tp_v1_destroy(handle)
    }

    public func context(key: String, value: String) throws {
        try validate(key, value)
        try check(tp_v1_context(handle, key, value))
    }

    public func campaign(name: String, revision: String) throws {
        try validate(name, revision)
        try check(tp_v1_campaign(handle, name, revision))
    }

    /// Subsequent evidence and assertions apply to this result.
    public func result(target: String, test: String, outcome: Outcome, detail: String = "") throws {
        try validate(target, test, detail)
        try check(tp_v1_result(handle, target, test, outcome.rawValue, detail))
    }

    public func evidence(label: String, text: String) throws {
        try validate(label, text)
        try check(tp_v1_evidence(handle, label, text))
    }

    public func assertTrue(_ condition: Bool, label: String) throws {
        try validate(label)
        try check(tp_v1_assert_true(handle, label, condition ? 1 : 0))
    }

    public func assertEqual(expected: String, actual: String, label: String) throws {
        try validate(label, expected, actual)
        try check(tp_v1_assert_equal(handle, label, expected, actual))
    }

    /// Seal the report and copy its JSON before releasing the borrowed pointer.
    public func finish() throws -> String {
        var json: UnsafePointer<CChar>?
        try check(tp_v1_finish(handle, &json))
        return try withExtendedLifetime(self) {
            guard let json, let text = String(validatingUTF8: json) else {
                throw TestPipeError.internalError
            }
            return text
        }
    }
}
