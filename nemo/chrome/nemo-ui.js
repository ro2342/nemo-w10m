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
//   nemo.openDownload {id} open a finished download (from nemo.downloaded)
//   nemo.desktop           toggle the desktop site for the current host
//   nemo.pinInfo           pin the current site to Start (answers nemo.pin)
//   nemo.openApp {url}     a pinned site's tile: its own tab, shown as an app
//   nemo.leaveApp          the app's own tile: back to the browser's tabs
//
// Ops to the shell:
//   nemo.state {url,title,host,loading,progress,back,forward,secure,tabs,bookmarked,desktop}
//   nemo.tablist {tabs:[{id,title,url,selected,thumb}]}
//   nemo.list {kind:"history"|"bookmarks", items:[{title,url}]}
//   nemo.suggestions {text, items:[{title,url}]}
//   nemo.downloaded {id, text}  a download finished: snackbar with "Open"
//   nemo.pin {id,name,url,image} make the Start tile (image: ms-appdata:///local/tiles/..)
//   nemo.state also carries app: the selected tab is a pinned site (no toolbar)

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

    // ---- pinned sites ---------------------------------------------------
    // A site pinned to Start has its own tab, kept out of the tab tray, so
    // switching between pinned sites and the browser never loses a page.
    // The mark survives restarts in the session (SessionStore custom value).
    const appOf = tab => {
        if (!tab) return "";
        if (tab._nemoApp !== undefined) return tab._nemoApp;
        let v = "";
        try {
            const win = tab.ownerGlobal;
            v = (win.SessionStore && win.SessionStore.getCustomTabValue(tab, "nemoApp")) || "";
        } catch (e) {}
        tab._nemoApp = v;
        return v;
    };
    const markApp = (tab, url) => {
        tab._nemoApp = url;
        try { tab.ownerGlobal.SessionStore.setCustomTabValue(tab, "nemoApp", url); } catch (e) {
            log("pin: could not keep the mark: " + e);
        }
    };
    let lastBrowserTab = null;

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
            tabs: win.gBrowser.tabs.filter(t => !appOf(t)).length || 1,
            app: !!appOf(tab),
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
        const tabs = win.gBrowser.tabs.filter(t => !appOf(t)).map(t => {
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
    // The search engine's own suggestions ("receita de b" -> "receita de bolo"),
    // the same ones Firefox's bar shows. Off with browser.search.suggest.enabled.
    let suggester = null;
    const searchSuggestions = async text => {
        try {
            if (!Services.prefs.getBoolPref("browser.search.suggest.enabled", true)) return [];
            await Services.search.init();
            const engine = await Services.search.getDefault();
            if (!engine) return [];
            if (!suggester) {
                const { SearchSuggestionController } = ChromeUtils.importESModule(
                    "resource://gre/modules/SearchSuggestionController.sys.mjs");
                suggester = new SearchSuggestionController();
            }
            const res = await suggester.fetch({ searchString: text, inPrivateBrowsing: false,
                                                engine, maxLocalResults: 0, maxRemoteResults: 6 });
            log("search suggestions from " + engine.name + ": " +
                ((res && res.remote) ? res.remote.length : "none"));
            return ((res && res.remote) || [])
                .map(r => (typeof r === "string" ? r : r.value))
                .filter(v => v && v !== text)
                .slice(0, 5)
                .map(v => ({ kind: "search", title: v, url: "" }));
        } catch (e) {
            log("search suggestions failed: " + e);
            return [];
        }
    };
    const sendSuggestions = async text => {
        let history = [];
        try {
            const like = "%" + text.replace(/[%_\\]/g, "\\$&") + "%";
            history = await query(`SELECT p.title AS title, p.url AS url FROM moz_places p
                                   WHERE p.hidden = 0 AND (p.url LIKE :q ESCAPE '\\' OR p.title LIKE :q ESCAPE '\\')
                                   ORDER BY p.frecency DESC LIMIT 4`, { q: like });
        } catch (e) {
            log("suggest failed: " + e);
        }
        // History shows at once; the engine's list follows when it arrives.
        send({ op: "nemo.suggestions", text, items: history });
        const remote = await searchSuggestions(text);
        if (remote.length) send({ op: "nemo.suggestions", text, items: history.concat(remote) });
    };

    // Toast text in the interface language the shell picked (hello.uiLang).
    let uiLang = "en";
    const TOASTS = {
        engineSet:   { pt: "Pesquisa padrão: ", en: "Default search: ", es: "Búsqueda predeterminada: ", ru: "Поиск по умолчанию: ", id: "Pencarian bawaan: ", de: "Standardsuche: ", tr: "Varsayılan arama: " },
        engineFail:  { pt: "Não deu pra trocar: ", en: "Couldn't change it: ", es: "No se pudo cambiar: ", ru: "Не удалось изменить: ", id: "Gagal mengubah: ", de: "Konnte nicht geändert werden: ", tr: "Değiştirilemedi: " },
        dataCleared: { pt: "Dados apagados", en: "Data deleted", es: "Datos eliminados", ru: "Данные удалены", id: "Data dihapus", de: "Daten gelöscht", tr: "Veriler silindi" },
        fetchFail:   { pt: "Não deu pra buscar a extensão: ", en: "Couldn't get the extension: ", es: "No se pudo obtener la extensión: ", ru: "Не удалось получить расширение: ", id: "Gagal mengambil ekstensi: ", de: "Erweiterung konnte nicht geladen werden: ", tr: "Uzantı alınamadı: " },
        installing:  { pt: "Instalando ", en: "Installing ", es: "Instalando ", ru: "Установка: ", id: "Memasang ", de: "Wird installiert: ", tr: "Yükleniyor: " },
        extension:   { pt: "Extensão", en: "Extension", es: "Extensión", ru: "Расширение", id: "Ekstensi", de: "Erweiterung", tr: "Uzantı" },
        installed:   { pt: " instalada", en: " installed", es: " instalada", ru: " установлено", id: " terpasang", de: " installiert", tr: " yüklendi" },
        installFail: { pt: "Falha ao instalar: ", en: "Install failed: ", es: "Error al instalar: ", ru: "Ошибка установки: ", id: "Gagal memasang: ", de: "Installation fehlgeschlagen: ", tr: "Yükleme başarısız: " },
        downloading: { pt: "Baixando ", en: "Downloading ", es: "Descargando ", ru: "Загрузка: ", id: "Mengunduh ", de: "Wird heruntergeladen: ", tr: "İndiriliyor: " },
        downloaded:  { pt: "Download concluído: ", en: "Download complete: ", es: "Descarga completada: ", ru: "Загружено: ", id: "Unduhan selesai: ", de: "Download abgeschlossen: ", tr: "İndirme tamamlandı: " },
        pinFail:     { pt: "Não deu para fixar esta página", en: "Couldn't pin this page", es: "No se pudo anclar esta página", ru: "Не удалось закрепить страницу", id: "Gagal menyematkan halaman ini", de: "Seite konnte nicht angeheftet werden", tr: "Bu sayfa sabitlenemedi" },
        downloadFail:{ pt: "Falha no download: ", en: "Download failed: ", es: "Error en la descarga: ", ru: "Ошибка загрузки: ", id: "Unduhan gagal: ", de: "Download fehlgeschlagen: ", tr: "İndirme başarısız: " },
    };
    const t = key => TOASTS[key][uiLang] || TOASTS[key].en;

    // ---- downloads, Fenix style ---------------------------------------------
    // Firefox's desktop downloads panel is off (browser.download.alwaysOpenPanel);
    // instead the native bar shows a snackbar when a download starts and when it
    // ends, with "Open" on the finished one.
    const downloads = new Map();   // id -> Download
    let downloadSeq = 0;
    let watchingDownloads = false;
    const watchDownloads = async () => {
        if (watchingDownloads) return;
        watchingDownloads = true;
        try {
            const { Downloads } = ChromeUtils.importESModule("resource://gre/modules/Downloads.sys.mjs");
            const list = await Downloads.getList(Downloads.ALL);
            const done = new WeakSet();
            const name = d => {
                try { return PathUtils.filename(d.target.path); } catch (e) { return d.source.url; }
            };
            await list.addView({
                onDownloadAdded(d) {
                    // Old downloads replayed from the session are already finished.
                    if (d.succeeded || d.stopped) { done.add(d); return; }
                    send({ op: "nemo.toast", text: t("downloading") + name(d) });
                },
                onDownloadChanged(d) {
                    if (done.has(d)) return;
                    if (d.succeeded) {
                        done.add(d);
                        const id = String(++downloadSeq);
                        downloads.set(id, d);
                        send({ op: "nemo.downloaded", id, text: t("downloaded") + name(d) });
                    } else if (d.error) {
                        done.add(d);
                        send({ op: "nemo.toast", text: t("downloadFail") + name(d) });
                    }
                },
            });
            log("watching downloads");
        } catch (e) {
            log("downloads: " + e);
        }
    };

    // ---- pin to Start -------------------------------------------------------
    // The site's own app details when it has a web app manifest (name, start
    // URL, icon, colour), else its title and touch icon / favicon. The icon is
    // drawn onto a square in the site's colour and written as a PNG where the
    // shell can name it for the tile (LocalState\tiles).
    const tileKey = url => {
        let h = 0x811c9dc5;
        for (let i = 0; i < url.length; i++) {
            h ^= url.charCodeAt(i);
            h = Math.imul(h, 0x01000193) >>> 0;
        }
        return "site" + h.toString(16);
    };
    const sizeOf = s => {
        let best = 0;
        for (const part of String(s || "").split(/\s+/)) {
            if (part === "any") return 1024;
            const m = /^(\d+)x(\d+)$/i.exec(part);
            if (m) best = Math.max(best, Math.min(+m[1], +m[2]));
        }
        return best;
    };
    const pinSite = async win => {
        const browser = win.gBrowser.selectedBrowser;
        const page = browser.currentURI;
        if (!/^https?$/.test(page.scheme)) {
            send({ op: "nemo.toast", text: t("pinFail") });
            return;
        }
        let doc = null;
        try { doc = browser.contentDocument; } catch (e) {}
        let name = win.gBrowser.selectedTab.label || page.host;
        let start = page.spec;
        let background = "";
        const icons = [];   // {url, size, maskable}
        try {
            const link = doc && doc.querySelector('link[rel~="manifest"]');
            if (link && link.href) {
                const res = await win.fetch(link.href, { credentials: "include" });
                const m = await res.json();
                name = m.short_name || m.name || name;
                if (m.start_url) {
                    const s = new win.URL(m.start_url, link.href);
                    if (s.origin === new win.URL(page.spec).origin) start = s.href;
                }
                background = m.background_color || m.theme_color || "";
                for (const i of m.icons || []) {
                    const purpose = String(i.purpose || "any");
                    if (!i.src || !/any|maskable/.test(purpose)) continue;
                    icons.push({ url: new win.URL(i.src, link.href).href,
                                 size: sizeOf(i.sizes), maskable: !/any/.test(purpose) });
                }
            }
        } catch (e) {
            log("pin: manifest: " + e);
        }
        try {
            if (doc) {
                for (const l of doc.querySelectorAll('link[rel~="apple-touch-icon"], link[rel~="icon"]')) {
                    if (!l.href) continue;
                    const touch = /apple-touch-icon/.test(l.rel);
                    icons.push({ url: l.href, size: sizeOf(l.sizes && l.sizes.value) || (touch ? 180 : 32),
                                 maskable: false });
                }
            }
        } catch (e) {}
        icons.push({ url: page.prePath + "/favicon.ico", size: 16, maskable: false });
        // Biggest first; at the same size an "any" icon over a maskable one.
        icons.sort((a, b) => (b.size - a.size) || (a.maskable - b.maskable));

        // Whatever goes wrong with the icon, the tile is still made: the
        // shell falls back to Nemo's own logo when no image comes.
        const id = tileKey(start);
        let png = "";
        try {
            png = await drawTile(win, icons, background, name);
        } catch (e) {
            log("pin: no tile image: " + e);
        }
        log("pin: " + start + " as " + name + (png ? " (" + png.length + " chars)" : " (no image)"));
        send({ op: "nemo.pin", id, name: String(name).slice(0, 40), url: start, png });
    };

    // An icon fetched as bytes and decoded from a blob: drawing it never
    // taints the canvas (an <img> straight from another site can, and then
    // the PNG cannot be read back). SVG has no ImageBitmap; it goes through
    // an <img> on a blob: URL, which is ours.
    const loadIcon = async (win, url) => {
        const res = await win.fetch(url, { credentials: "include" });
        if (!res.ok) throw new Error("HTTP " + res.status);
        const blob = await res.blob();
        try {
            return { img: await win.createImageBitmap(blob), done() {} };
        } catch (e) {
            const u = win.URL.createObjectURL(blob);
            const img = new win.Image();
            img.src = u;
            try {
                await img.decode();
            } catch (err) {
                win.URL.revokeObjectURL(u);
                throw err;
            }
            return { img, done() { win.URL.revokeObjectURL(u); } };
        }
    };

    const drawTile = async (win, icons, background, name) => {
        const S = 300;
        const canvas = win.document.createElementNS("http://www.w3.org/1999/xhtml", "canvas");
        canvas.width = S; canvas.height = S;
        const ctx = canvas.getContext("2d");
        let drawn = false;
        for (const icon of icons) {
            let got = null;
            try {
                got = await loadIcon(win, icon.url);
                ctx.clearRect(0, 0, S, S);
                ctx.fillStyle = background || "#ffffff";
                ctx.fillRect(0, 0, S, S);
                ctx.imageSmoothingQuality = "high";
                // A maskable icon is made to fill the square; any other sits
                // in the middle with room around it, like Start's own tiles.
                const box = icon.maskable ? S : Math.round(S * (icon.size >= 96 ? 0.62 : 0.4));
                const off = Math.round((S - box) / 2);
                ctx.drawImage(got.img, off, off, box, box);
                drawn = true;
            } catch (e) {
                log("pin: icon " + icon.url + ": " + e);
            } finally {
                if (got) got.done();
            }
            if (drawn) break;
        }
        if (!drawn) {
            ctx.fillStyle = background || "#592acb";
            ctx.fillRect(0, 0, S, S);
            ctx.fillStyle = "#ffffff";
            ctx.font = "bold 150px sans-serif";
            ctx.textAlign = "center";
            ctx.textBaseline = "middle";
            ctx.fillText((name || "?").trim().charAt(0).toUpperCase(), S / 2, S / 2);
        }
        return canvas.toDataURL("image/png");
    };

    // ---- commands ---------------------------------------------------------
    const commands = {
        "nemo.hello"(msg, win) {
            if (msg.uiLang) uiLang = String(msg.uiLang);
            native = true;
            applyNative(win);
            watchDownloads();
            commands["nemo.theme"](msg, win);
            lastState = "";
            refreshBookmark();
            later();
            log("native UI is up");
        },
        "nemo.pinInfo"(msg, win) { pinSite(win); },
        "nemo.openApp"(msg, win) {
            const url = String(msg.url || "");
            if (!url) return;
            const g = win.gBrowser;
            let tab = g.tabs.find(t => appOf(t) === url);
            if (!tab) {
                tab = g.addTrustedTab(url);
                markApp(tab, url);
            }
            if (!appOf(g.selectedTab)) lastBrowserTab = g.selectedTab;
            g.selectedTab = tab;
            lastState = "";
            later();
            log("app: " + url);
        },
        "nemo.leaveApp"(msg, win) {
            const g = win.gBrowser;
            if (!appOf(g.selectedTab)) return;
            let tab = lastBrowserTab && g.tabs.includes(lastBrowserTab) ? lastBrowserTab
                : g.tabs.find(t => !appOf(t));
            if (!tab) {
                const home = Services.prefs.getStringPref("browser.startup.homepage", "about:home")
                    .split("|")[0];
                tab = g.addTrustedTab(home);
            }
            g.selectedTab = tab;
            lastState = "";
            later();
        },
        "nemo.openDownload"(msg) {
            const d = downloads.get(String(msg.id));
            if (d) d.launch().catch(e => send({ op: "nemo.toast", text: t("downloadFail") + e }));
        },
        "nemo.theme"(msg) {
            // 0 dark, 1 light: pages that follow prefers-color-scheme follow the phone.
            Services.prefs.setIntPref("layout.css.prefers-color-scheme.content-override",
                                      msg.dark ? 0 : 1);
        },
        "nemo.go"(msg, win) {
            const text = (msg.text || "").trim();
            if (!text) return;
            // Firefox's own address bar (gURLBar) is still in the window, hidden.
            // Typed into directly it searches and opens addresses fine on the
            // phone, so hand the text to it: same code path as typing there.
            try {
                const bar = win.gURLBar;
                if (bar && typeof bar.handleNavigation === "function") {
                    log("go (urlbar): " + text);
                    bar.value = text;
                    bar.handleNavigation({});
                    win.gBrowser.selectedBrowser.focus();
                    later();
                    return;
                }
            } catch (e) {
                log("urlbar failed: " + e + ", using openTrustedLinkIn");
            }
            const open = url => {
                log("go: " + url);
                win.openTrustedLinkIn(url, "current");
                win.gBrowser.selectedBrowser.focus();
                later();
            };
            const openAddress = () => {
                try {
                    const info = Services.uriFixup.getFixupURIInfo(text,
                        Ci.nsIURIFixup.FIXUP_FLAG_ALLOW_KEYWORD_LOOKUP |
                        Ci.nsIURIFixup.FIXUP_FLAG_FIX_SCHEME_TYPOS);
                    open(info.preferredURI.spec);
                } catch (e) {
                    log("fixup failed: " + e);
                    open("https://" + text);
                }
            };
            const looksLikeAddress = !/\s/.test(text) &&
                (/^[a-z][\w+.-]*:/i.test(text) || /^[^/?#]+\.[^/?#.]{2,}([/?#:]|$)/.test(text) ||
                 /^localhost([/:]|$)/i.test(text) || /^\d{1,3}(\.\d{1,3}){3}([/?#:]|$)/.test(text));
            if (looksLikeAddress) { openAddress(); return; }
            Services.search.getDefault().then(engine => {
                const sub = engine && engine.getSubmission(text);
                if (sub) open(sub.uri.spec);
                else openAddress();
            }).catch(e => { log("search: " + e); openAddress(); });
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

    // ---- home, settings, add-ons, language (round 2) ----------------------
    let AddonManager = null;
    const addons = () => {
        if (!AddonManager) {
            AddonManager = ChromeUtils.importESModule(
                "resource://gre/modules/AddonManager.sys.mjs").AddonManager;
        }
        return AddonManager;
    };
    const AMO = "https://addons.mozilla.org/api/v5";
    const amoLang = () => (Services.locale.appLocaleAsBCP47 || "en-US");
    // The autoconfig sandbox has no fetch of its own (v155.0.1.14 failed every
    // AMO request with "fetch is not defined"). The browser window's fetch runs
    // with the system principal, so cross-origin requests are allowed.
    try { Cu.importGlobalProperties(["fetch"]); } catch (e) {}
    const doFetch = (url, options) => {
        const w = browserWindow();
        if (w && typeof w.fetch === "function") return w.fetch(url, options);
        if (typeof fetch === "function") return fetch(url, options);
        return Promise.reject(new Error("fetch indisponível"));
    };
    const getJSON = url => doFetch(url, { credentials: "omit" }).then(r => {
        if (!r.ok) throw new Error("HTTP " + r.status);
        return r.json();
    });
    const pickText = (v, fallback) => {
        if (typeof v === "string") return v;
        if (v && typeof v === "object") return v[amoLang()] || Object.values(v)[0] || fallback;
        return fallback;
    };
    // A moz-extension:/jar:/chrome: image, as a data URL the shell can show.
    const toDataURL = (win, url) => {
        if (!url) return Promise.resolve("");
        if (/^(https?|data):/.test(url)) return Promise.resolve(url);
        return doFetch(url).then(r => r.blob()).then(blob => new Promise(resolve => {
            const reader = new win.FileReader();
            reader.onload = () => resolve(reader.result || "");
            reader.onerror = () => resolve("");
            reader.readAsDataURL(blob);
        })).catch(() => "");
    };
    const favicon = url => {
        try {
            return places().favicons.getFaviconForPage(Services.io.newURI(url))
                .then(f => (f && f.dataURI ? f.dataURI.spec : ""), () => "");
        } catch (e) {
            return Promise.resolve("");
        }
    };

    const sendHome = async () => {
        try {
            const top = await query(`SELECT p.title AS title, p.url AS url FROM moz_places p
                                     WHERE p.hidden = 0 AND p.frecency > 0
                                       AND p.url LIKE 'http%'
                                     ORDER BY p.frecency DESC LIMIT 8`);
            const recent = await query(`SELECT p.title AS title, p.url AS url FROM moz_places p
                                        WHERE p.last_visit_date NOT NULL AND p.hidden = 0
                                          AND p.url LIKE 'http%'
                                        ORDER BY p.last_visit_date DESC LIMIT 5`);
            for (const item of top.concat(recent)) {
                item.icon = await favicon(item.url);
            }
            send({ op: "nemo.homedata", top, recent });
        } catch (e) {
            log("home failed: " + e);
            send({ op: "nemo.homedata", top: [], recent: [] });
        }
    };

    const sendSettings = async () => {
        let engines = [], engine = "", engineError = "";
        // Each step on its own: one failure (e.g. getDefault) must not wipe the list.
        // Reported case: list came back empty and Settings > Search engine opened blank.
        try {
            await Services.search.init();
        } catch (e) {
            engineError = String(e);
            log("search init: " + e);
        }
        for (const getter of ["getVisibleEngines", "getAppProvidedEngines", "getEngines"]) {
            if (engines.length) break;
            try {
                engines = (await Services.search[getter]()).map(e => e.name);
            } catch (e) {
                engineError = engineError || String(e);
                log("search " + getter + ": " + e);
            }
        }
        try {
            engine = (await Services.search.getDefault()).name;
        } catch (e) {
            log("search default: " + e);
        }
        if (!engines.length) log("search engines: none found (" + engineError + ")");
        send({
            op: "nemo.settingsdata",
            engines, engine, engineError,
            tracking: Services.prefs.getStringPref("browser.contentblocking.category", "standard"),
            fontScale: Services.prefs.getIntPref("font.size.systemFontScale", 100),
            alwaysPrivate: Services.prefs.getBoolPref("browser.privatebrowsing.autostart", false),
            askSave: !Services.prefs.getBoolPref("browser.download.useDownloadDir", true),
            languages: Services.prefs.getStringPref("intl.accept_languages", ""),
            appLocale: Services.locale.appLocaleAsBCP47,
            version: Services.prefs.getStringPref("gecko.port.version", ""),
            engineVersion: Services.appinfo.version,
        });
    };

    // Phone languages -> pages' Accept-Language, and Firefox's own UI language
    // (menus, dialogs, about: pages) through the matching language pack.
    const applyLanguages = langs => {
        if (!Array.isArray(langs) || !langs.length) return;
        if (!Services.prefs.getBoolPref("nemo.lang.custom", false)) {
            const list = [];
            for (const l of langs) {
                if (!list.includes(l)) list.push(l);
                const base = l.split("-")[0];
                if (!list.includes(base)) list.push(base);
            }
            Services.prefs.setStringPref("intl.accept_languages", list.join(", "));
        }
        const want = langs[0];
        if (/^en(-|$)/i.test(want)) return;
        const version = Services.appinfo.version;
        if (Services.prefs.getStringPref("nemo.langpack.done", "") === want + "@" + version) return;
        getJSON(`${AMO}/addons/language-tools/?app=firefox&type=language&appversion=${version}`)
            .then(data => {
                const results = data.results || [];
                const base = want.split("-")[0].toLowerCase();
                const loc = r => (r.target_locale || "").toLowerCase();
                const pick = results.find(r => loc(r) === want.toLowerCase()) ||
                             results.find(r => loc(r).split("-")[0] === base);
                const file = pick && pick.current_compatible_version &&
                             pick.current_compatible_version.file;
                if (!file || !file.url) throw new Error("no language pack for " + want);
                log("installing language pack " + pick.target_locale);
                return addons().getInstallForURL(file.url, { telemetryInfo: { source: "nemo" } })
                    .then(install => install.install())
                    .then(() => {
                        Services.locale.requestedLocales = [pick.target_locale];
                        Services.prefs.setStringPref("nemo.langpack.done", want + "@" + version);
                        log("language pack " + pick.target_locale + " installed");
                    });
            })
            .catch(e => log("language pack: " + e));
    };

    // Add-ons ----------------------------------------------------------------
    const installedAddons = async win => {
        const list = await addons().getAddonsByTypes(["extension"]);
        const out = [];
        for (const a of list) {
            if (a.isSystem || a.hidden || a.isBuiltin) continue;
            let action = false;
            try {
                const policy = WebExtensionPolicy.getByID(a.id);
                const m = policy && policy.extension && policy.extension.manifest;
                action = !!(m && (m.browser_action || m.action || m.page_action));
            } catch (e) {}
            const icons = a.icons || {};
            out.push({
                id: a.id,
                name: a.name,
                summary: a.description || "",
                enabled: a.isActive,
                icon: await toDataURL(win, a.iconURL || icons[64] || icons[48] || icons[32] || ""),
                action,
                options: !!a.optionsURL,
            });
        }
        return out;
    };
    const sendAddons = async (win, q) => {
        let installed = [], found = [], error = "";
        try { installed = await installedAddons(win); } catch (e) { log("installed: " + e); }
        try {
            const url = q
                ? `${AMO}/addons/search/?app=firefox&type=extension&q=${encodeURIComponent(q)}&page_size=25&lang=${amoLang()}`
                : `${AMO}/addons/search/?app=firefox&type=extension&promoted=recommended&sort=users&page_size=25&lang=${amoLang()}`;
            const data = await getJSON(url);
            const have = new Set(installed.map(a => a.id));
            found = (data.results || []).map(r => ({
                guid: r.guid,
                name: pickText(r.name, r.guid),
                summary: pickText(r.summary, ""),
                icon: r.icon_url || "",
                users: r.average_daily_users || 0,
                rating: r.ratings ? r.ratings.average : 0,
                installed: have.has(r.guid),
            }));
        } catch (e) {
            log("AMO: " + e);
            error = String(e);
        }
        send({ op: "nemo.addonsdata", q: q || "", installed, found, error });
    };
    const addonById = id => addons().getAddonByID(id);

    Object.assign(commands, {
        "nemo.homedata"() { sendHome(); },
        "nemo.settings"() { sendSettings(); },
        "nemo.set"(msg, win) {
            const v = msg.value;
            switch (msg.key) {
                case "engine":
                    // Firefox 155 has no Ci.nsISearchService any more: the change
                    // reasons live on the service (Services.search.CHANGE_REASON).
                    // Reading Ci.nsISearchService.CHANGE_REASON_USER threw, so
                    // v155.0.1.16-22 never changed the engine.
                    (async () => {
                        await Services.search.init();
                        const engine = Services.search.getEngineByName(v) ||
                            (await Services.search.getVisibleEngines()).find(e => e.name === v);
                        if (!engine) throw new Error(v + "?");
                        const reason = (Services.search.CHANGE_REASON && Services.search.CHANGE_REASON.USER) || "user";
                        await Services.search.setDefault(engine, reason);
                        const now = await Services.search.getDefault();
                        if (!now || now.name !== engine.name) throw new Error((now && now.name) || "?");
                        send({ op: "nemo.toast", text: t("engineSet") + engine.name });
                    })().catch(e => {
                        log("engine: " + e);
                        send({ op: "nemo.toast", text: t("engineFail") + e });
                    }).then(sendSettings);
                    return;
                case "tracking":
                    Services.prefs.setStringPref("browser.contentblocking.category",
                                                 v === "strict" ? "strict" : "standard");
                    break;
                case "fontScale":
                    Services.prefs.setIntPref("font.size.systemFontScale", Math.max(50, Math.min(200, v | 0)));
                    break;
                case "alwaysPrivate":
                    Services.prefs.setBoolPref("browser.privatebrowsing.autostart", !!v);
                    break;
                case "askSave":
                    // Off: Firefox asks with the system's Save As (FileSavePicker,
                    // client/FileBridge.cpp), which picks the folder and the name.
                    Services.prefs.setBoolPref("browser.download.useDownloadDir", !v);
                    break;
                case "clear": {
                    const cd = Ci.nsIClearDataService;
                    let flags = 0;
                    if (v && v.history) flags |= cd.CLEAR_HISTORY | cd.CLEAR_DOWNLOADS;
                    if (v && v.cookies) flags |= cd.CLEAR_COOKIES | cd.CLEAR_DOM_STORAGES;
                    if (v && v.cache) flags |= cd.CLEAR_ALL_CACHES;
                    if (flags) {
                        Services.clearData.deleteData(flags, {
                            onDataDeleted() { send({ op: "nemo.toast", text: t("dataCleared") }); },
                        });
                    }
                    return;
                }
                default:
                    log("set: unknown key " + msg.key);
                    return;
            }
            sendSettings();
        },
        "nemo.addons"(msg, win) { sendAddons(win, msg.q || ""); },
        "nemo.addons.prepare"(msg) {
            // What the user is about to grant, from AMO, before anything installs.
            getJSON(`${AMO}/addons/addon/${encodeURIComponent(msg.guid)}/?app=firefox&lang=${amoLang()}`)
                .then(r => {
                    const file = r.current_version && r.current_version.file;
                    send({
                        op: "nemo.addons.confirm",
                        guid: msg.guid,
                        name: pickText(r.name, msg.guid),
                        url: file ? file.url : "",
                        permissions: file ? (file.permissions || []).concat(file.host_permissions || []) : [],
                    });
                })
                .catch(e => send({ op: "nemo.toast", text: t("fetchFail") + e }));
        },
        "nemo.addons.install"(msg, win) {
            if (!msg.url) return;
            send({ op: "nemo.toast", text: t("installing") + (msg.name || t("extension")) + "..." });
            addons().getInstallForURL(msg.url, { telemetryInfo: { source: "nemo" } })
                .then(install => install.install())
                .then(addon => {
                    send({ op: "nemo.toast", text: (addon && addon.name ? addon.name : t("extension")) + t("installed") });
                    sendAddons(win, "");
                })
                .catch(e => send({ op: "nemo.toast", text: t("installFail") + e }));
        },
        "nemo.addons.toggle"(msg, win) {
            addonById(msg.id).then(a => a && (msg.enabled ? a.enable() : a.disable()))
                .then(() => sendAddons(win, ""), e => log("toggle: " + e));
        },
        "nemo.addons.remove"(msg, win) {
            addonById(msg.id).then(a => a && a.uninstall())
                .then(() => sendAddons(win, ""), e => log("remove: " + e));
        },
        "nemo.addons.options"(msg, win) {
            addonById(msg.id).then(a => {
                if (a && a.optionsURL) {
                    win.gBrowser.selectedTab = win.gBrowser.addTrustedTab(a.optionsURL);
                }
            });
        },
        "nemo.addons.action"(msg, win) {
            // The extension's toolbar button, pressed: its popup opens over the
            // page, anchored at the bottom edge where the (1px) nav-bar is.
            try {
                const policy = WebExtensionPolicy.getByID(msg.id);
                const ext = policy && policy.extension;
                const { ExtensionParent } = ChromeUtils.importESModule(
                    "resource://gre/modules/ExtensionParent.sys.mjs");
                const g = ExtensionParent.apiManager.global;
                const action = g.browserActionFor ? g.browserActionFor(ext) : null;
                if (action && action.triggerAction) {
                    action.triggerAction(win);
                    return;
                }
                const m = ext.manifest;
                const popup = (m.action || m.browser_action || {}).default_popup;
                if (popup) {
                    win.gBrowser.selectedTab = win.gBrowser.addTrustedTab(policy.getURL(popup));
                }
            } catch (e) {
                log("action: " + e);
            }
        },
    });

    // hello also carries the phone's languages.
    const helloBase = commands["nemo.hello"];
    commands["nemo.hello"] = (msg, win) => {
        helloBase(msg, win);
        try { applyLanguages(msg.langs); } catch (e) { log("languages: " + e); }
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

    // ---- background tabs: free memory before the phone kills the app ----------
    // Single process, so Firefox never unloads a tab on its own (the engine
    // notes say so) and three news pages with ads are enough to pass the phone's
    // limit. Nemo discards the tabs nobody is looking at, like Fenix: the tab
    // stays in the tray and reloads when it is opened again.
    //  * pref nemo.tabs.maxLoaded (default 3, 0 = never): that many tabs stay loaded, the selected one
    //    and the most recently used others; older ones are discarded;
    //  * a memory-pressure notice from the phone discards one more, oldest first.
    // Tabs that play sound and sites pinned to Start are left alone.
    const discardable = (win, tab) => {
        try {
            return !tab.selected && !appOf(tab) && !tab.hasAttribute("pending") &&
                !tab.soundPlaying && !!tab.linkedBrowser && !!tab.linkedBrowser.currentURI &&
                tab.linkedBrowser.currentURI.spec !== "about:blank";
        } catch (e) { return false; }
    };
    const discardOldest = (win, keep) => {
        const live = win.gBrowser.tabs.filter(t => !appOf(t) && !t.hasAttribute("pending"));
        const cands = live.filter(t => discardable(win, t))
            .sort((a, b) => (a.lastAccessed || 0) - (b.lastAccessed || 0));
        let dropped = 0;
        while (cands.length && live.length - dropped > keep) {
            const t = cands.shift();
            let ok = false;
            try { ok = win.gBrowser.discardBrowser(t, true); } catch (e) { log("discard: " + e); }
            log("discard tab " + (ok ? "ok" : "refused") + ": " + (t.label || ""));
            if (!ok) continue;
            dropped++;
        }
        return dropped;
    };
    const capLoadedTabs = win => {
        const max = Services.prefs.getIntPref("nemo.tabs.maxLoaded", 3);
        if (max > 0) discardOldest(win, max);
    };
    Services.obs.addObserver({
        observe(subject, topic, data) {
            const win = browserWindow();
            if (!win || !/^low-memory/.test(data || "")) return;
            if (!Services.prefs.getIntPref("nemo.tabs.maxLoaded", 3)) return;
            // One per notice (they repeat every 30 s while memory stays critical);
            // the selected tab is never touched, so one tab always stays.
            const live = win.gBrowser.tabs.filter(t => !appOf(t) && !t.hasAttribute("pending")).length;
            discardOldest(win, Math.max(1, live - 1));
        }
    }, "memory-pressure");

    const watch = win => {
        if (win.document.location.href !== "chrome://browser/content/browser.xhtml") return;
        applyNative(win);
        win.gBrowser.addProgressListener(progressListener);
        const tc = win.gBrowser.tabContainer;
        for (const name of ["TabSelect", "TabOpen", "TabClose", "TabAttrModified"]) {
            tc.addEventListener(name, () => { refreshBookmark(); later(); });
        }
        tc.addEventListener("TabClose", e => thumbs.delete(tabId(e.target)));
        for (const name of ["TabSelect", "TabOpen"]) {
            tc.addEventListener(name, () => win.setTimeout(() => { try { capLoadedTabs(win); } catch (e) { log("cap tabs: " + e); } }, 1500));
        }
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
