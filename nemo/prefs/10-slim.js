// nemo-w10m: the desktop Firefox pieces a phone browser does not need, off.
// The browser window itself (browser.xhtml) stays: tabs and extensions are
// built on it. What goes is what it would otherwise load, run or fetch.

// Home and new tab: blank (the native Fenix home is drawn over it), so
// Firefox's activity-stream page -- React, feeds, telemetry -- never loads.
pref("browser.startup.homepage", "about:blank");
pref("browser.newtabpage.enabled", false);
pref("browser.newtab.preload", false);
pref("browser.newtabpage.activity-stream.feeds.topsites", false);
pref("browser.newtabpage.activity-stream.feeds.section.topstories", false);
pref("browser.newtabpage.activity-stream.feeds.snippets", false);
pref("browser.newtabpage.activity-stream.telemetry", false);
pref("browser.newtabpage.activity-stream.showSponsored", false);
pref("browser.newtabpage.activity-stream.showSponsoredTopSites", false);

// Desktop-only features.
pref("extensions.pocket.enabled", false);
pref("browser.tabs.firefox-view", false);
pref("browser.tabs.hoverPreview.enabled", false);
pref("browser.ml.enable", false);
pref("browser.ml.chat.enabled", false);
pref("browser.shopping.experience2023.enabled", false);
pref("browser.translations.automaticallyPopup", false);
pref("browser.uitour.enabled", false);
pref("browser.discovery.enabled", false);
pref("extensions.htmlaboutaddons.recommendations.enabled", false);
pref("browser.urlbar.quicksuggest.enabled", false);
pref("browser.urlbar.suggest.trending", false);
// Search suggestions in Nemo's bar: Firefox gives up after 500 ms, which the
// phone's connection often misses.
pref("browser.search.suggest.enabled", true);
pref("browser.search.suggest.timeout", 3000);
// Downloads: no desktop panel popping up (Nemo shows a snackbar), and no
// "this is an executable" question when opening .cer/.appx, which is how apps
// get installed on the phone.
pref("browser.download.alwaysOpenPanel", false);
pref("browser.download.panel.shown", true);
pref("browser.download.manager.alertOnEXEOpen", false);
// Ask where to save each download (the system's Save As); Settings turns it off.
pref("browser.download.useDownloadDir", false);
pref("identity.fxaccounts.enabled", false);
pref("browser.preferences.moreFromMozilla", false);

// Telemetry and studies.
pref("toolkit.telemetry.enabled", false);
pref("toolkit.telemetry.unified", false);
pref("toolkit.telemetry.archive.enabled", false);
pref("datareporting.healthreport.uploadEnabled", false);
pref("datareporting.policy.dataSubmissionEnabled", false);
pref("app.shield.optoutstudies.enabled", false);
pref("app.normandy.enabled", false);
pref("browser.ping-centre.telemetry", false);

// Fewer background writes and connections.
pref("browser.sessionstore.interval", 60000);
pref("browser.places.speculativeConnect.enabled", false);
pref("network.http.speculative-parallel-limit", 0);

// Video flicker/shake on Lumias (feature level 9_3, report from a user).
// The engine's own fixes ship in upstream v155.0.1.186; these are the safe
// A/B-kit switches on top (docs/w10m-ab-kit.md), applied together because the
// reporter cannot A/B them one by one:
// - 720p at 30 fps ceiling on every phone (upstream only applies it on <=1.5 GB
//   phones; the software-composited 9_3 path drops frames above it).
pref("gecko.video.max-height", 720);
pref("gecko.video.max-framerate", 30);
// - H.264 decoder without low-latency mode, which can put frames out in the
//   wrong order (the "old frame" flash). Costs nothing for playback.
pref("media.wmf.low-latency.enabled", false);

// Background tabs: keep this many tabs loaded (the selected one included), discard
// the older ones (they reload when opened). 0 = never discard. Added for a
// report of the app closing after 2-3 news articles in new tabs.
pref("nemo.tabs.maxLoaded", 3);
