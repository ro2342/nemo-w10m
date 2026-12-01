// nemo-ui.js -- nemo-w10m: the chrome half of the native (XAML) Fenix UI.
//
// Loaded by mobile-config-autoconfig.js (loadSubScript, after the
// mobileconfigfirefox chrome package is registered), so it runs privileged,
// in the autoconfig sandbox. It talks to the shell over the same observer
// bridge upstream uses for DRM and the back button:
//
//   shell -> chrome: topic "gecko-w10m-bridge-reply", data = JSON {op:"nemo.*"}
//   chrome -> shell: topic "gecko-w10m-bridge",       data = JSON {op:"nemo.*"}
//
// Ops from the shell:
//   nemo.hello {dark}      the native UI is up: hide Firefox's own toolbars
//   nemo.theme {dark}      pages' prefers-color-scheme follows the phone
//   nemo.go {text}         address-bar entry: URL or search terms
//   nemo.back / nemo.forward / nemo.reload / nemo.stop / nemo.home
//   nemo.newtab {url?}     nemo.select {id}     nemo.close {id}
//   nemo.tabs              ask for the tab list (with thumbnails)
//   nemo.bookmark          toggle the current page's bookmark
//   nemo.find              Firefox's find bar
//   nemo.open {url}        open an internal page (about:preferences, ...)
//   nemo.history / nemo.bookmarks   ask for the lists
//   nemo.suggest {text}    history/bookmark matches for the address bar
//   nemo.desktop           toggle the desktop site for the current host
//
// Ops to the shell:
//   nemo.state {url,title,host,loading,progress,back,forward,secure,tabs,bookmarked,desktop}
//   nemo.tablist {tabs:[{id,title,url,selected,thumb}]}
//   nemo.list {kind:"history"|"bookmarks", items:[{title,url}]}
//   nemo.suggestions {text, items:[{title,url}]}

(function () {
    "use strict";
    const log = m => Services.console.logStringMessage("nemo: " + m);
    const send = obj => {
        try {
            Services.obs.notifyObservers(null, "gecko-w10m-bridge", JSON.stringify(obj));
        } catch (e) {
            log("send failed: " + e);
        }
    };
    const browserWindow = () => {
        const win = Services.wm.getMostRecentWindow("navigator:browser");
        return win && win.gBrowser ? win : null;
    };
    const system = () => Services.scriptSecurityManager.getSystemPrincipal();
    let PlacesUtils = null;
    const places = () => {
        if (!PlacesUtils) {
            PlacesUtils = ChromeUtils.importESModule(
                "resource://gre/modules/PlacesUtils.sys.mjs").PlacesUtils;
        }
        return PlacesUtils;
    };

    let native = false;            // the shell's native UI said hello
    const thumbs = new Map();      // linkedPanel -> data URL
    let progress = 0;
    let bookmarked = false;

    // ---- the native UI owns the screen: Firefox's toolbars go ----------
    const applyNative = win => {
        if (!native || !win) return;
        win.document.documentElement.setAttribute("nemo-native", "true");
    };

    // ---- state ----------------------------------------------------------
    const tabId = tab => tab.linkedPanel || "";
    const desktopHosts = () => Services.prefs.getStringPref("gecko.desktop.hosts",
                                                           "web.whatsapp.com,discord.com")
        .split(",").map(h => h.trim().toLowerCase()).filter(h => h.length);

    let lastState = "";
    const pushState = () => {
        const win = browserWindow();
        if (!win || !native) return;
        const browser = win.gBrowser.selectedBrowser;
        let url = "", host = "";
        try {
            url = browser.currentURI.displaySpec;
            host = browser.currentURI.displayHost || "";
        } catch (e) {}
        let secure = "none";
        try {
            const st = browser.securityUI ? browser.securityUI.state : 0;
            if (st & Ci.nsIWebProgressListener.STATE_IS_SECURE) secure = "secure";
            else if (st & Ci.nsIWebProgressListener.STATE_IS_INSECURE) secure = "insecure";
        } catch (e) {}
        const tab = win.gBrowser.selectedTab;
        const state = {
            op: "nemo.state",
            url: url,
            host: host,
            title: tab.label || "",
            loading: !!tab.hasAttribute("busy"),
            progress: progress,
            back: !!win.gBrowser.canGoBack,
            forward: !!win.gBrowser.canGoForward,
            secure: secure,
            tabs: win.gBrowser.tabs.length,
            bookmarked: bookmarked,
            desktop: !!host && desktopHosts().includes(host.toLowerCase()),
        };
        const msg = JSON.stringify(state);
        if (msg === lastState) return;
        lastState = msg;
        send(state);
    };
    let queued = false;
    const later = () => {
        if (queued) return;
        queued = true;
        Services.tm.dispatchToMainThread(() => { queued = false; pushState(); });
    };

    const refreshBookmark = () => {
        const win = browserWindow();
        if (!win) return;
        const url = win.gBrowser.currentURI.spec;
        places().bookmarks.fetch({ url }).then(b => {
            const now = !!b;
            if (now !== bookmarked) { bookmarked = now; later(); }
        }, () => {});
    };

    // ---- thumbnails -------------------------------------------------------
    const captureThumb = tab => {
        try {
            const browser = tab.linkedBrowser;
            const wg = browser && browser.browsingContext &&
                       browser.browsingContext.currentWindowGlobal;
            if (!wg) return Promise.resolve();
            const w = browser.clientWidth || 360, h = browser.clientHeight || 600;
            const scale = 240 / w;
            return wg.drawSnapshot(new browser.ownerGlobal.DOMRect(0, 0, w, Math.min(h, w * 1.2)),
                                   scale, "white").then(bitmap => {
                const doc = browser.ownerDocument;
                const canvas = doc.createElementNS("http://www.w3.org/1999/xhtml", "canvas");
                canvas.width = bitmap.width;
                canvas.height = bitmap.height;
                canvas.getContext("2d").drawImage(bitmap, 0, 0);
                bitmap.close();
                thumbs.set(tabId(tab), canvas.toDataURL("image/jpeg", 0.6));
            }, () => {});
        } catch (e) {
            return Promise.resolve();
        }
    };

    const sendTabs = async () => {
        const win = browserWindow();
        if (!win) return;
        await captureThumb(win.gBrowser.selectedTab);
        const tabs = win.gBrowser.tabs.map(t => {
            let url = "";
            try { url = t.linkedBrowser.currentURI.displaySpec; } catch (e) {}
            return {
                id: tabId(t),
                title: t.label || url,
                url: url,
                selected: t.selected,
                thumb: thumbs.get(tabId(t)) || "",
            };
        });
        send({ op: "nemo.tablist", tabs });
    };

    const findTab = (win, id) => win.gBrowser.tabs.find(t => tabId(t) === id);

    // ---- lists ------------------------------------------------------------
    const query = async (sql, params) => {
        const db = await places().promiseDBConnection();
        const rows = await db.executeCached(sql, params || {});
        return rows.map(r => ({ title: r.getResultByName("title") || "",
                                url: r.getResultByName("url") }));
    };
    const sendList = async kind => {
        try {
            const items = kind === "history"
                ? await query(`SELECT p.title AS title, p.url AS url FROM moz_places p
                               WHERE p.last_visit_date NOT NULL AND p.hidden = 0
                               ORDER BY p.last_visit_date DESC LIMIT 150`)
                : await query(`SELECT b.title AS title, p.url AS url FROM moz_bookmarks b
                               JOIN moz_places p ON b.fk = p.id
                               WHERE b.type = 1 ORDER BY b.dateAdded DESC LIMIT 300`);
            send({ op: "nemo.list", kind, items });
        } catch (e) {
            log("list " + kind + " failed: " + e);
            send({ op: "nemo.list", kind, items: [] });
        }
    };
    const sendSuggestions = async text => {
        try {
            const like = "%" + text.replace(/[%_\\]/g, "\\$&") + "%";
            const items = await query(`SELECT p.title AS title, p.url AS url FROM moz_places p
                                       WHERE p.hidden = 0 AND (p.url LIKE :q ESCAPE '\\' OR p.title LIKE :q ESCAPE '\\')
                                       ORDER BY p.frecency DESC LIMIT 6`, { q: like });
            send({ op: "nemo.suggestions", text, items });
        } catch (e) {
            log("suggest failed: " + e);
        }
    };

    // ---- commands ---------------------------------------------------------
    const commands = {
        "nemo.hello"(msg, win) {
            native = true;
            applyNative(win);
            commands["nemo.theme"](msg, win);
            lastState = "";
            refreshBookmark();
            later();
            log("native UI is up");
        },
        "nemo.theme"(msg) {
            // 0 dark, 1 light: pages that follow prefers-color-scheme follow the phone.
            Services.prefs.setIntPref("layout.css.prefers-color-scheme.content-override",
                                      msg.dark ? 0 : 1);
        },
        "nemo.go"(msg, win) {
            const text = (msg.text || "").trim();
            if (!text) return;
            try {
                win.gBrowser.fixupAndLoadURIString(text, { triggeringPrincipal: system() });
            } catch (e) {
                log("fixupAndLoadURIString failed (" + e + "), using uriFixup");
                const info = Services.uriFixup.getFixupURIInfo(text,
                    Ci.nsIURIFixup.FIXUP_FLAG_ALLOW_KEYWORD_LOOKUP);
                win.openTrustedLinkIn(info.preferredURI.spec, "current");
            }
            win.gBrowser.selectedBrowser.focus();
        },
        "nemo.back"(msg, win) { if (win.gBrowser.canGoBack) win.gBrowser.goBack(); },
        "nemo.forward"(msg, win) { if (win.gBrowser.canGoForward) win.gBrowser.goForward(); },
        "nemo.reload"(msg, win) { win.gBrowser.reload(); },
        "nemo.stop"(msg, win) { win.gBrowser.stop(); },
        "nemo.home"(msg, win) {
            const home = Services.prefs.getStringPref("browser.startup.homepage", "about:home")
                .split("|")[0];
            win.openTrustedLinkIn(home, "current");
        },
        "nemo.newtab"(msg, win) {
            const home = Services.prefs.getStringPref("browser.startup.homepage", "about:home")
                .split("|")[0];
            const tab = win.gBrowser.addTrustedTab(msg.url || home);
            win.gBrowser.selectedTab = tab;
        },
        "nemo.select"(msg, win) {
            const tab = findTab(win, msg.id);
            if (tab) {
                captureThumb(win.gBrowser.selectedTab);
                win.gBrowser.selectedTab = tab;
            }
        },
        "nemo.close"(msg, win) {
            const tab = findTab(win, msg.id);
            if (!tab) return;
            thumbs.delete(msg.id);
            win.gBrowser.removeTab(tab, { animate: false });
            sendTabs();
        },
        "nemo.tabs"() { sendTabs(); },
        "nemo.bookmark"(msg, win) {
            const url = win.gBrowser.currentURI.spec;
            const title = win.gBrowser.selectedTab.label || url;
            const pu = places();
            pu.bookmarks.fetch({ url }).then(b => {
                if (b) {
                    return pu.bookmarks.remove(b).then(() => { bookmarked = false; later(); });
                }
                return pu.bookmarks.insert({
                    parentGuid: pu.bookmarks.mobileGuid || pu.bookmarks.unfiledGuid,
                    url, title,
                }).then(() => { bookmarked = true; later(); });
            }).catch(e => log("bookmark failed: " + e));
        },
        "nemo.find"(msg, win) {
            win.gBrowser.getFindBar().then(bar => bar.onFindCommand(), e => log("find: " + e));
        },
        "nemo.open"(msg, win) {
            if (msg.url) {
                win.gBrowser.selectedTab = win.gBrowser.addTrustedTab(msg.url);
            }
        },
        "nemo.history"() { sendList("history"); },
        "nemo.bookmarks"() { sendList("bookmarks"); },
        "nemo.suggest"(msg) { if (msg.text) sendSuggestions(msg.text); },
        "nemo.desktop"(msg, win) {
            let host = "";
            try { host = win.gBrowser.currentURI.host.toLowerCase(); } catch (e) { return; }
            let hosts = desktopHosts();
            if (hosts.includes(host)) hosts = hosts.filter(h => h !== host);
            else hosts.push(host);
            Services.prefs.setStringPref("gecko.desktop.hosts", hosts.join(","));
            win.gBrowser.reload();
            lastState = "";
            later();
        },
    };

    Services.obs.addObserver({
        observe(subject, topic, data) {
            let msg;
            try { msg = JSON.parse(data); } catch (e) { return; }
            const run = msg && commands[msg.op];
            if (!run) return;
            const win = browserWindow();
            if (!win && msg.op !== "nemo.theme") {
                log(msg.op + ": no browser window yet");
                return;
            }
            try {
                run(msg, win);
            } catch (e) {
                log(msg.op + " failed: " + e);
            }
        }
    }, "gecko-w10m-bridge-reply");

    // ---- watching the browser window -------------------------------------
    const progressListener = {
        QueryInterface: ChromeUtils.generateQI(["nsIWebProgressListener",
                                                "nsISupportsWeakReference"]),
        onStateChange(webProgress, request, flags) {
            if (!webProgress.isTopLevel) return;
            if (flags & Ci.nsIWebProgressListener.STATE_START) progress = 0.05;
            if (flags & Ci.nsIWebProgressListener.STATE_STOP) progress = 1;
            later();
        },
        onProgressChange(webProgress, request, curSelf, maxSelf, curTotal, maxTotal) {
            if (!webProgress.isTopLevel || maxTotal <= 0) return;
            progress = Math.max(0.05, Math.min(1, curTotal / maxTotal));
            later();
        },
        onLocationChange(webProgress) {
            if (!webProgress.isTopLevel) return;
            refreshBookmark();
            later();
        },
        onSecurityChange() { later(); },
        onStatusChange() {},
        onContentBlockingEvent() {},
    };

    const watch = win => {
        if (win.document.location.href !== "chrome://browser/content/browser.xhtml") return;
        applyNative(win);
        win.gBrowser.addProgressListener(progressListener);
        const tc = win.gBrowser.tabContainer;
        for (const name of ["TabSelect", "TabOpen", "TabClose", "TabAttrModified"]) {
            tc.addEventListener(name, () => { refreshBookmark(); later(); });
        }
        tc.addEventListener("TabClose", e => thumbs.delete(tabId(e.target)));
        // A page that finished loading gets a fresh thumbnail.
        win.gBrowser.addTabsProgressListener({
            onStateChange(browser, webProgress, request, flags) {
                if (webProgress.isTopLevel && (flags & Ci.nsIWebProgressListener.STATE_STOP)) {
                    const tab = win.gBrowser.getTabForBrowser(browser);
                    if (tab) win.setTimeout(() => captureThumb(tab), 800);
                }
            },
        });
        later();
    };
    Services.obs.addObserver({
        observe(subject, topic) {
            if (topic !== "domwindowopened") return;
            subject.addEventListener("load", () => {
                try { watch(subject); } catch (e) { log("watch failed: " + e); }
            }, { once: true });
        }
    }, "domwindowopened");
    // In case the window is already there (a late load of this script).
    const existing = browserWindow();
    if (existing) {
        try { watch(existing); } catch (e) { log("watch failed: " + e); }
    }
    log("loaded");
})();
