const { chromium } = require("playwright");
const { spawn, execFileSync } = require("node:child_process");
const { once } = require("node:events");
const { join, resolve } = require("node:path");
const { mkdtempSync, rmSync } = require("node:fs");
const { tmpdir } = require("node:os");

async function check() {
    const work = mkdtempSync(join(tmpdir(), "explorer-ui-"));
    const project = join(work, "fixture");
    execFileSync(process.env.PYTHON || "python3", [join(__dirname, "../fixtures/configure.py"), project]);
    const server = spawn(resolve(process.argv[2]), ["serve-explorer", join(project, "project.json")]);
    let browser;
    try {
        const [address] = await once(server.stdout, "data");
        browser = await chromium.launch();
        const page = await browser.newPage();
        page.setDefaultTimeout(6000);
        page.on("dialog", dialog => dialog.accept(dialog.type() === "prompt" ? "Browser" : undefined));
        await page.goto(address.toString().trim());
        await page.getByRole("checkbox").check();
        await page.getByText("New campaign").click();
        await page.getByText(/0 attempts · ready/).waitFor();
        await page.getByText("Run remaining").click();
        await page.getByText(/1 attempts · complete/).waitFor();
        await page.locator("summary").click();
        await page.getByText("Freezing point verified").waitFor();
        await page.reload();
        await page.getByLabel("Campaign").selectOption("Browser");
        await page.getByText(/1 attempts · complete/).waitFor();
        console.log("Browser campaign persisted and showed evidence.");
    } finally {
        server.kill();
        if (browser)
            await browser.close();
        rmSync(work, {recursive:true, force:true});
    }
}
check().catch(error => {
    console.error(error);
    process.exitCode = 1;
});
