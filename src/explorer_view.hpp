#pragma once
namespace dashboard {
constexpr auto explorerView = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Test Explorer</title>
<style>
* { box-sizing:border-box }
body { margin:0 auto; padding:3vw; max-width:1440px; background:#10151e; color:#e7edf7; font:15px/1.5 system-ui }
header,nav,main { display:flex; align-items:center; gap:12px; flex-wrap:wrap }
h1 { margin:0 auto 0 0; font-size:26px }
nav { margin-top:24px }
main { align-items:stretch }
section,aside { padding:18px; background:#181f2a; border:1px solid #2c3747; border-radius:12px; min-width:0 }
section { flex:2 1 480px }
aside { flex:1 1 310px }
button,select,input { font:inherit; background:#202a39; color:inherit; padding:8px 12px; border:1px solid #374559; border-radius:7px }
button { cursor:pointer }
button:hover { border-color:#84baff }
button:disabled { opacity:.55 }
#run { background:#85baff; color:#08182d }
input[type=search] { flex:1 }
label { display:flex; align-items:center; gap:10px; border-bottom:1px solid #2c3747; padding:8px 0 }
label button { text-align:left; flex:1; background:none; border:none; overflow-wrap:anywhere }
small,p { color:#a0afc4 }
pre { background:#111822; padding:12px; white-space:pre-wrap; overflow-wrap:anywhere }
.failed,.timeout { color:#ff7885 }
.passed { color:#46d5ab }
</style>
<header><h1>Test Explorer</h1><button id="discover">Discover</button>
<button id="create">New campaign</button><button id="run">Run selected</button></header>
<nav><select aria-label="Campaign"></select><input type="search" placeholder="Search cases or sources">
<button id="remaining">Run remaining</button><button id="retry">Retry failed</button>
<button id="pause" disabled>Pause</button><button id="cancel">Cancel campaign</button></nav>
<p role="status"></p><main><section></section><aside>Choose a case to see its run history.</aside></main>
<script>
const find = selector => document.querySelector(selector);
const campaign = find("select");
const search = find("input");
const statusLine = find("p");
let data;
let paused = false;
let busy = false;
let active = "";
const selected = new Set();
const entry = () => data.campaigns[data.campaign];
function add(parent, tag, text) {
    const element = document.createElement(tag);
    element.textContent = text;
    parent.append(element);
    return element;
}
function inspect(id) {
    active = id;
    const panel = find("aside");
    panel.replaceChildren();
    add(panel, "strong", id);
    for (const attempt of [...data.history].reverse()) {
        const result = attempt.result;
        if (result.test !== id)
            continue;
        const row = add(panel, "details", "");
        add(row, "summary", result.outcome + " · " + attempt.durationMs + " ms · " + attempt.revision);
        add(row, "p", result.detail);
        for (const item of result.evidence) {
            add(row, "b", item.label);
            add(row, "pre", item.text);
        }
    }
}
function render() {
    if (!data)
        return;
    find("h1").textContent = "Test Explorer / " + data.project;
    campaign.replaceChildren(new Option("All tests", ""));
    for (const name of Object.keys(data.campaigns))
        campaign.add(new Option(name, name));
    campaign.value = data.campaign;
    const list = find("section");
    list.replaceChildren();
    const catalog = new Map(data.catalog.map(test => [test.id, test]));
    const outcomes = new Map(data.results.map(result => [result.test, result.outcome]));
    const ids = data.campaign ? entry().tests : [...catalog.keys()];
    for (const id of ids) {
        const test = catalog.get(id);
        if (!(id + " " + (test?.source || "")).toLowerCase().includes(search.value.toLowerCase()))
            continue;
        const row = add(list, "label", "");
        const check = add(row, "input", "");
        check.type = "checkbox";
        check.value = id;
        check.checked = selected.has(id);
        check.onchange = () => check.checked ? selected.add(id) : selected.delete(id);
        add(row, "button", id).onclick = () => inspect(id);
        add(row, "small", test?.adapter || "Discover");
        const outcome = outcomes.get(id) || "pending";
        add(row, "span", outcome).className = outcome;
    }
    if (active)
        inspect(active);
    statusLine.textContent = list.childElementCount + " cases · " + data.history.length + " attempts · " +
        (data.campaign ? entry().status + " / " + entry().revision : "Discover to collect native suites");
}
async function request(action, fields = {}) {
    const response = await fetch("/explore", {method:"POST", headers:{"X-Dashboard":"explore"},
        body:JSON.stringify({action, campaign:campaign.value, ...fields})});
    const reply = await response.json();
    if (!response.ok || reply.error)
        throw Error(reply.error || "Request rejected");
    data = reply;
    render();
}
async function perform(task) {
    if (busy)
        return;
    busy = true;
    paused = false;
    for (const button of document.querySelectorAll("header button, nav button, select"))
        button.disabled = true;
    try {
        await task();
    } catch (error) {
        statusLine.textContent = error.message;
        if (data)
            campaign.value = data.campaign;
    } finally {
        busy = false;
        for (const button of document.querySelectorAll("header button, nav button, select"))
            button.disabled = false;
        find("#pause").disabled = true;
    }
}
function selection() {
    return [...document.querySelectorAll("section input:checked")].map(input => input.value);
}
function run(action, ids) {
    if (!ids.length || !confirm("Run " + ids.length + " tests locally?"))
        return;
    perform(async () => {
        find("#pause").disabled = false;
        for (const id of ids) {
            if (paused)
                break;
            active = id;
            statusLine.textContent = "Running " + id;
            await request(action, {id});
        }
    });
}
campaign.onchange = () => perform(async () => {
    selected.clear();
    await request("view");
});
search.oninput = render;
find("#discover").onclick = () => {
    if (confirm("Collect tests? Discovery can execute project code."))
        perform(() => request("discover"));
};
find("#create").onclick = () => {
    const name = prompt("Campaign name for the selected tests")?.trim();
    if (name)
        perform(() => request("create", {campaign:name, tests:selection()}));
};
find("#run").onclick = () => run("run", selection());
find("#remaining").onclick = () => {
    if (data.campaign)
        run("next", entry().tests.filter(id => !data.results.some(row => row.test === id)));
};
find("#retry").onclick = () => {
    if (data.campaign)
        run("retry", data.results.filter(row => !["passed","skipped"].includes(row.outcome)).map(row => row.test));
};
find("#pause").onclick = () => { paused = true; };
find("#cancel").onclick = () => {
    if (data.campaign && confirm("Cancel this campaign and keep its history?"))
        perform(() => request("cancel"));
};
perform(() => request("view"));
</script></html>)HTML";
}
