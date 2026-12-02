# nemo-w10m — CLAUDE.md

> Antes de qualquer trabalho, ler `PROGRESS.md` (estado atual + próximos passos).
> Detalhe histórico de cada entrega fica em `ai/CHANGELOG.md` (abrir só sob demanda).

@PROGRESS.md

## O que é

Fork pessoal do Rod (`ro2342/nemo-w10m`) do
[`Computershik73/gecko-w10m`](https://github.com/Computershik73/gecko-w10m)
(remote `upstream`): navegador com motor **Gecko / Firefox 155.0.1** rodando
como app **UWP ARM32 no Windows 10 Mobile** (Lumia), com JIT.

**Objetivo do fork:** deixar o navegador com cara, tamanho e leveza do
**Firefox for Android (Fenix)** — interface pensada pra celular, fonte/toque
grandes, e sem o peso da interface desktop do Firefox.

## Arquitetura herdada (upstream)

| Peça | Onde | Observação |
|---|---|---|
| Shell UWP (C++/WinRT, XAML montado em código) | `app/GeckoW10m/` | `MainPage.cpp` cria barra com botões + `TextBox` de endereço |
| Ponte shell ↔ motor | `app/GeckoW10m/engine/` (`gecko_capi`, `gecko_bootstrap.cpp`) | escreve `user.js` (`layout.css.devPixelsPerPx`) e `xulstore.json` a cada boot |
| Motor | `engine/firefox/` (submódulo → `Computershik73/firefox`, branch `w10m-port`) | single-process (`MOZ_FORCE_DISABLE_E10S=1`) |
| Interface dentro do Gecko | `vendor/mobile-config-firefox/` (tema do postmarketOS) | é a **interface DESKTOP do Firefox (browser.xhtml/XUL)** reestilizada pra celular |
| User-agent | `vendor/mobile-config-firefox/modules/UserAgentManager.sys.mjs` | padrão já é Firefox for Android; regras por site |
| Prefs de celular | `tools/build-appx.sh` (~linha 528) | meta-viewport, touch, apz zoom, font inflation |

## Interface nativa (desde 2026-12-01)

- `app/GeckoW10m/client/FenixUi.cpp` desenha a interface do Fenix em XAML (código). Tema segue o celular.
- Conversa com o motor pela ponte JSON existente: shell→chrome `DrmBridge::SendRaw` (observer
  `gecko-w10m-bridge-reply`), chrome→shell observer `gecko-w10m-bridge` → `DrmBridge::SetNemoSink`.
  Protocolo `nemo.*` documentado no topo de `nemo/chrome/nemo-ui.js`.
- Ícones: `client/AcornIcons.h` (Acorn do Fenix, MPL-2.0). Pra adicionar ícone: baixar
  `mozac_ic_<nome>_24.xml` do repo mozilla-firefox/firefox e converter `pathData` (prefixo F0 se evenOdd).
- Textos da interface: chave em pt-BR no código, traduzida por `Tr()` (`client/NemoStrings.h`: en, es, ru, id, de; idioma = 1º do celular, fallback inglês). Toasts do chrome: tabela `TOASTS` em `nemo-ui.js` (`uiLang` vem no hello). Texto novo = linha nova nas duas tabelas.
- Telas nativas: barra, editor de endereço, menu ⋮, abas, favoritos/histórico, home, Configurações,
  Extensões (AMO API v5), diálogo/toast. Prefs do Nemo em `nemo/prefs/*.js` (concatenadas em `0-nemo.js`).
- `browser.xhtml` NÃO pode ser removido: abas e WebExtensions dependem dele. Ele fica escondido
  (`[nemo-native]` em `nemo/chrome/fenix.css`), com a `#nav-bar` em 1px como âncora de pop-ups.
- Branches `dev/**` compilam no CI sem release; release só em `master`.

## Diretriz principal do fork

O Fenix é rápido porque o GeckoView **não carrega a interface desktop do
Firefox**: abre uma janela mínima (`geckoview.xhtml`, só um `<browser>`) e a
interface é nativa. Caminho do nemo-w10m:

1. Interface 100% nativa em XAML (C++/WinRT), copiando layout/medidas/comportamento do Fenix
   (`mozilla-firefox/firefox` → `mobile/android/fenix`), ícones Acorn (MPL) e strings/traduções.
2. Motor carregando uma janela chrome mínima no estilo `geckoview.xhtml`, sem `browser.xhtml` desktop.
3. Prefs de celular do GeckoView copiadas pro Gecko.

Visual: seguir o Fenix (barra de endereço embaixo, tela de abas em grade, menu ⋮,
fonte padrão Segoe UI). **Não usar nome "Firefox" nem logo da Mozilla** (marca registrada) —
o app se chama **Nemo**.

## Build (herdado do upstream)

- Host: Windows x64. Entrada: `bash tools/build-all.sh`.
- VS 2022 **17.14** com **ferramentas ARM32 MSVC v143** (última versão com ARM32),
  Windows SDK 10.0.22621.0, VCLibs ARM 14.00, LLVM 22.1, MozillaBuild 4.2,
  Rust nightly-2026-03-11, cbindgen 0.29, Node.js 24. ~25 GB livres.
- Aparelho precisa de **interop unlock** (capabilities restritas: `codeGeneration` pro JIT).
- Regras globais do Rod pra UWP/Lumia valem aqui (ver CLAUDE.md global).

## Convenções

- Commits com autor `Rod <ro2342@gmail.com>`; push logo depois do commit.
- Toda mudança: registrar no `PROGRESS.md` (índice curto) + `ai/CHANGELOG.md` (narrativa) no mesmo commit.
- Sincronizar com upstream via `git fetch upstream` + merge; não reescrever histórico.
