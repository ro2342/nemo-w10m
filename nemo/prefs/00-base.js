// nemo-w10m preferences. Staged as browser/defaults/preferences/0-nemo.js,
// which Gecko applies after upstream's 00-gecko.js, so these win.
// See tools/ci-build-shell.sh.

pref("gecko.port.version", "@NEMO_VERSION@ (Nemo)");

// Upstream issue #1: page text defaults to Segoe UI, the phone's own face,
// at a size readable on a phone instead of the desktop's 16px.
pref("font.name.sans-serif.x-western", "Segoe UI");
pref("font.name.serif.x-western", "Segoe UI");
pref("font.default.x-western", "sans-serif");
pref("font.size.variable.x-western", 18);
