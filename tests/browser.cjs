const { chromium } = require("playwright");
const { spawn, execFileSync } = require("node:child_process");
const { once } = require("node:events");
const { resolve } = require("node:path");
const { mkdtempSync, writeFileSync, rmSync } = require("node:fs");
const { tmpdir } = require("node:os");
const { pathToFileURL } = require("node:url");

async function verify() {
    const binary = resolve(process.argv[2]);
    const configure = resolve(__dirname, "../fixtures/configure.py");
    const directory = mkdtempSync(resolve(tmpdir(), "dashboard-browser-"));
    const project = resolve(directory, "example");
    const fixture = resolve(project, "project.json");
    execFileSync(process.env.PYTHON || "python3", [configure, project]);
    const server = spawn(binary, ["serve-local", fixture]);
    let browser;
    try {
        const [address] = await once(server.stdout, "data");
        browser = await chromium.launch();
        const page = await browser.newPage();
        page.setDefaultTimeout(5000);
        await page.goto(address.toString().trim());
        await page.getByText("failed · 1").click();
        await page.getByText("negative-input").click();
        await page.getByText("Expected −40, got 40").waitFor();
        page.on("dialog", dialog => dialog.accept());
        await page.getByText("Run locally").click();
        await page.locator("article strong").filter({ hasText: "freezing-point" }).click();
        await page.getByText("Freezing point verified").waitFor();

        const offline = resolve(directory, "report.html");
        writeFileSync(offline, execFileSync(binary, ["export", fixture]));
        await page.context().setOffline(true);
        await page.goto(pathToFileURL(offline).href);
        await page.getByRole("searchbox").fill("sea level");
        await page.getByText("1 of 2 results").waitFor();
        if (await page.locator("#run").count())
            throw Error("Export exposed local execution");
        console.log("Browser filters, evidence, local execution and offline export passed");
    } finally {
        server.kill();
        if (browser)
            await browser.close();
        rmSync(directory, { recursive: true, force: true });
    }
}
verify();
