.pragma library
// Wave Culture Media palette, same as the TV app (device/cm5-os/app/qml/Theme.js on the
// Wave Culture branch): navy and blue with a yellow highlight.
var bg = "#04122a"
var panel = "#0c2244"
var panelHi = "#15355f"
var edge = "#1f4a80"
var cyan = "#29e8f2"
var blue = "#3d9bff"
var yellow = "#ffd23f"
var text = "#ffffff"
var muted = "#9fb8d9"
var danger = "#ff8a9a"
var ok = "#3fdc7c"
var warn = "#ffb347"

function stateColor(state, health) {
    if (state === "running" && health !== "down") return ok
    if (state === "running") return warn
    if (state === "starting" || state === "stopping") return yellow
    if (state === "stopped" || state === "missing") return danger
    return health === "healthy" ? ok : muted
}

function stateLabel(state, health) {
    var s = {running: "Running", stopped: "Stopped", starting: "Starting…", stopping: "Stopping…",
             missing: "Not found", unknown: "Unknown"}[state] || state
    if (state === "running" && health === "down") s += " · not answering"
    if (state === "unknown" && health === "healthy") s = "Answering"
    return s
}
