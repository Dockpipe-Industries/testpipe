#pragma once
namespace dashboard {
constexpr auto view = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Test results</title>
<style>
* { box-sizing:border-box }
body { margin:0 auto; max-width:1160px; padding:5vw 4vw; font:16px/1.55 system-ui; background:#f4f6fa; color:#172545 }
header,section,nav { display:flex; align-items:center; gap:12px; flex-wrap:wrap }
header { justify-content:space-between }
h1 { margin:0 0 20px; letter-spacing:-.04em }
small { color:#48607f; font-weight:650; letter-spacing:.09em }
button,select,input { font:inherit; color:inherit; background:white; padding:9px 15px; border:1px solid #cdd6e6; border-radius:8px }
button { cursor:pointer }
button[aria-pressed=true],#run { background:#173761; color:white }
button:disabled { opacity:.55 }
nav { margin:24px 0 14px }
input { flex:1; min-width:150px }
article { border-radius:12px; background:white; padding:0 20px }
details { padding:14px 0; border-bottom:1px solid #e3e8ef; overflow-wrap:anywhere }
summary { cursor:pointer }
span { display:inline-block; min-width:88px; margin-right:14px; font-size:.88rem; text-align:center; border-radius:5px; background:#edf1f7 }
.passed { background:#d6f6e8; color:#07533e }
.failed,.timeout { background:#ffe3e3; color:#921934 }
.blocked { background:#fff0cc; color:#734200 }
pre { white-space:pre-wrap; padding:16px; background:#f4f6fa }
</style>
<header><div><small>TEST RESULTS</small><h1></h1></div><section id="actions"></section></header>
<div id="context"></div>
<section id="counts"></section>
<nav><input type="search" placeholder="Search tests, details or evidence" aria-label="Search">
<select aria-label="Target"></select><button id="save">Save JSON</button></nav>
<p role="status"></p><article></article>
<script type="application/json" id="report">@REPORT@</script>
<script>
const data = JSON.parse(document.getElementById("report").textContent);
const find = selector => document.querySelector(selector);
const target = find("select");
const search = find("input");
let selected = "";
find("h1").textContent = data.project;
function add(parent, tag, text) {
    const node = document.createElement(tag);
    node.textContent = text;
    parent.append(node);
    return node;
}
if (Object.keys(data.context).length) {
    const context = add(find("#context"), "details", "");
    add(context, "summary", "Report information");
    for (const [label, value] of Object.entries(data.context)) {
        add(context, "b", label);
        add(context, "pre", value);
    }
}
function render() {
    const previous = target.value;
    target.replaceChildren(new Option("All targets", ""));
    for (const value of new Set(data.results.map(row => row.target)))
        target.add(new Option(value, value));
    target.value = previous;
    const counts = find("#counts");
    const list = find("article");
    counts.replaceChildren();
    list.replaceChildren();
    const rows = data.results.filter(row => (!target.value || row.target === target.value) &&
        JSON.stringify(row).toLowerCase().includes(search.value.toLowerCase()));
    for (const status of ["", "passed", "failed", "blocked", "timeout", "skipped", "unknown"]) {
        const count = rows.filter(row => !status || row.outcome === status).length;
        if (!count && status && selected !== status)
            continue;
        const button = add(counts, "button", (status || "All") + " · " + count);
        button.setAttribute("aria-pressed", selected === status);
        button.onclick = () => {
            selected = status;
            render();
        };
    }
    for (const row of rows) {
        if (selected && selected !== row.outcome)
            continue;
        const panel = add(list, "details", "");
        const title = add(panel, "summary", "");
        add(title, "span", row.outcome).className = row.outcome;
        add(title, "strong", row.test);
        title.append("  /  " + row.target);
        add(panel, "p", row.detail);
        for (const item of row.evidence) {
            add(panel, "b", item.label);
            add(panel, "pre", item.text);
        }
    }
    find("[role=status]").textContent = list.childElementCount + " of " + data.results.length + " results";
}
search.oninput = target.onchange = render;
find("#save").onclick = () => {
    const {tests, ...report} = data;
    const link = document.createElement("a");
    link.href = URL.createObjectURL(new Blob([JSON.stringify(report, null, 2)]));
    link.download = "results.json";
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 1000);
};
if (data.tests.length) {
    const actions = find("#actions");
    const picker = add(actions, "select", "");
    picker.setAttribute("aria-label", "Local test");
    for (const id of data.tests)
        picker.add(new Option(id, id));
    const run = add(actions, "button", "Run locally");
    run.id = "run";
    run.onclick = async () => {
        if (!confirm("Run " + picker.value + " on this host?"))
            return;
        run.disabled = true;
        find("[role=status]").textContent = "Running " + picker.value;
        try {
            const response = await fetch("/run", {
                method:"POST", headers:{"X-Dashboard":"run"}, body:picker.value
            });
            if (!response.ok)
                throw Error("Run rejected");
            data.results = (await response.json()).results;
            selected = search.value = target.value = "";
            render();
        } catch {
            find("[role=status]").textContent = "Unable to run test. Check the server log.";
        } finally {
            run.disabled = false;
        }
    };
}
render();
</script></html>)HTML";
}
