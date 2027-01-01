use testpipe::{Error, Outcome, Report};

#[test]
fn rejects_invalid_strings_and_supports_recovery() -> Result<(), Error> {
    assert!(matches!(Report::new("bad\0name"), Err(Error::InvalidInput)));
    assert!(matches!(Report::new(""), Err(Error::InvalidInput)));

    let mut report = Report::new("Thermal")?;
    assert_eq!(report.context("os", "a\0b"), Err(Error::InvalidInput));
    assert_eq!(report.evidence("log", "early"), Err(Error::InvalidState));
    report.result("cpu", "freeze", Outcome::Passed, "")?;
    assert_eq!(
        report.result("cpu", "freeze", Outcome::Skipped, ""),
        Err(Error::Duplicate)
    );
    report.assert_true("cold", false)?;
    let json = report.finish()?;
    assert!(json.contains("\"failed\""));
    assert_eq!(report.finish()?, json);
    assert_eq!(report.evidence("log", "late"), Err(Error::InvalidState));
    Ok(())
}

#[test]
fn owns_json_after_drop() -> Result<(), Error> {
    let first = {
        let mut report = Report::new("First")?;
        report.result("cpu", "freeze", Outcome::Passed, "")?;
        report.finish()?
    };

    let mut second = Report::new("Second")?;
    second.result("cpu", "freeze", Outcome::Blocked, "")?;
    assert!(second.finish()?.contains("\"Second\""));
    assert!(first.contains("\"First\""));
    Ok(())
}
