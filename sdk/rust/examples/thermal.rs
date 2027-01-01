use testpipe::{Error, Outcome, Report};

fn main() -> Result<(), Error> {
    let mut report = Report::new("Thermal Ω")?;
    report.context("os", "local")?;
    report.campaign("Smoke", "rev-1")?;
    report.result("cpu", "freeze", Outcome::Passed, "")?;
    report.evidence("log", "0 °C")?;
    report.assert_true("cold", true)?;
    report.result("cpu", "boil", Outcome::Passed, "")?;
    report.assert_equal("degrees", "100", "99")?;
    print!("{}", report.finish()?);
    Ok(())
}
