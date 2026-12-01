# CHANGELOG — nemo-w10m (narrativa completa)

## 2026-12-01 — Fork criado + diagnóstico inicial

**Pedido:** criar fork `nemo-w10m` do `Computershik73/gecko-w10m` pra transformar a
interface em algo no estilo Firefox for Android: a atual é "muito PC", tudo pequeno,
problemas de fonte (issues) e sites pesados de abrir.

**Feito:**
- `gh repo fork Computershik73/gecko-w10m --fork-name nemo-w10m` → https://github.com/ro2342/nemo-w10m
- Clone em `C:\Users\Rod\Dev\nemo-w10m` **sem** o submódulo `engine/firefox` (motor é grande; só quando for compilar).
  Remote `upstream` = gecko-w10m original.

**Issues do upstream lidas (todas abertas):**
1. #1 Standard Font Setting — pedir Segoe UI tamanho 18 como padrão (Lumia 950 XL).
2. #2 Usar idioma do celular como padrão (hoje sempre inglês).
3. #3 Fonte quebrada no Continuum (parece sem ClearType).
4. #4 IME (japonês/chinês/coreano) sem candidatos de conversão.

**Diagnóstico do código:**
- `vendor/mobile-config-firefox/` é o tema do postmarketOS sobre a **interface desktop do Firefox**
  (`browser.xhtml`, XUL). O shell XAML (`MainPage.cpp`, linhas ~715-760) também desenha sua própria
  barra (voltar/avançar/recarregar/nova aba/log + TextBox). Ou seja: duas interfaces, a de dentro sendo
  a desktop inteira → é isso que deixa "cara de PC" e pesa na memória/abertura.
- User-agent: `UserAgentManager.sys.mjs` já define Firefox for Android como padrão
  (`general.useragent.override`), com regras por site; `tools/build-appx.sh` já liga
  `dom.meta-viewport.enabled`, touch events, `apz.allow_zooming` e font inflation.
  → A hipótese "o Android é mais rápido porque recebe versão mobile" **não** explica a lentidão aqui.
- Escala: `gecko_bootstrap.cpp` escreve `layout.css.devPixelsPerPx` = escala do Windows a cada boot.

**Ambiente verificado:**
- VS 2022 BuildTools 17.14.23 instalado, mas `VC/Tools/MSVC/*/bin/Hostx64/` só tem `x64` e `x86`
  → **faltam as ferramentas ARM32**.
- Windows SDK 10.0.22621.0 presente. MozillaBuild não instalado (`C:\mozilla-build` não existe).

## 2026-12-01 — Estratégia de build via GitHub Actions

Rod confirmou Lumia 950 XL com interop unlock e perguntou se dá pra fazer tudo pelo GitHub.
O release upstream v155.0.1.186 traz `Gecko_155.0.1.186_ARM.appx` (105 MB) + `Gecko.cer` + `INSTALL.txt`.
Como o appx já contém o motor compilado, o plano é o CI reaproveitar o motor e compilar só o shell,
evitando instalar ferramentas ARM32/MozillaBuild/LLVM/Rust localmente e evitando build de horas do Gecko.

## 2026-12-01 — Pipeline de CI do Nemo

- `app/GeckoW10m/engine/gecko_abi.h`: declara só o pedaço da ABI do Gecko que o bootstrap usa
  (vtable de `mozilla::Bootstrap`, `BootstrapConfig` sem sandbox, `TimeStamp` = 1 uint64 com
  `Now(bool)` privado importado do mozglue, `UniquePtr` = 1 ponteiro, `START = 1`). Copiado do
  Firefox 155.0.1 branch `w10m-port`. `gecko_bootstrap.cpp` usa isso quando
  `GECKO_W10M_NO_ENGINE_HEADERS` está definido; senão continua com os headers do motor (upstream intacto).
- `tools/ci-build-shell.sh`: baixa o appx do release upstream, extrai o motor, compila o shell
  (cl ARM) + bootstrap (clang-cl), gera `mozglue.lib` só com os símbolos importados (conferidos contra
  os exports reais do mozglue.dll), linka, aplica manifest/assets/mobile-config/prefs nossos,
  makepri, shims de api-set, makeappx, assina.
- `.github/workflows/build.yml`: windows-2022; instala componente ARM32 do MSVC se faltar; release `v<versão>`
  a cada push em master (ignora .md/ai/docs).
- Manifest: Identity `Nemo` / `CN=ro2342`, PhoneProductId novo → instala ao lado do Gecko original.
- Certificado autoassinado `CN=ro2342` (20 anos): pfx+senha em secrets `NEMO_PFX_BASE64`/`NEMO_PFX_PASSWORD`,
  cópia local em `.signing/` (ignorado no git).
- `nemo/prefs/00-base.js` → `0-nemo.js` (ganha do `00-gecko.js` upstream): Segoe UI 18px como fonte padrão (issue #1).

## 2026-12-01 — 1º release verde + tema Fenix

- CI passou depois de 4 correções: caminho Windows no `gh release download` e nos `llvm-nm`/`llvm-readobj`
  (o script usa `MSYS2_ARG_CONV_EXCL=*`, então todo caminho pra .exe do Windows passa por `w()`/cygpath);
  filtro de imports do mozglue só `mozilla@@` (o resto é Win32); secrets do certificado regravados via bash
  (pelo pipe do PowerShell o base64 chegava corrompido) + limpeza de CR/LF.
- Runner windows-2022 já tem MSVC 14.44 com ARM32, clang 20.1.8 e SDK 10.0.22621 (com um/arm).
- Único símbolo do mozglue usado: `?Now@TimeStamp@mozilla@@CA?AV12@_N@Z` (conferido nos exports reais).
- `nemo/chrome/fenix.css`, importado no fim de `vendor/mobile-config-firefox/themes/release/main.css`:
  nav-bar 56px, campo de endereço 40px raio 8, texto 16px, ícones 24px, linhas de menu 48px, paleta escura do Fenix.
  Tudo com escopo `:root[windowtype="navigator:browser"]` porque USER_SHEET também atinge páginas web.
- Descoberta: a barra XAML do shell (MainPage.cpp) é construída mas NÃO é mostrada; o que aparece na tela é
  só a interface XUL do Firefox desktop (com tema postmarketOS). Por isso o caminho rápido pro visual Fenix é CSS.
- Release: https://github.com/ro2342/nemo-w10m/releases/tag/v155.0.1.8 (appx 106 MB, Nemo.cer, INSTALL.txt).

## 2026-12-01 — Página de download (GitHub Pages)

- Branch órfã `gh-pages` com `index.html` (tema escuro Fenix, botões grandes pro celular, sem emojis)
  + `.nojekyll`. Pages ativado via API. URL: https://ro2342.github.io/nemo-w10m/
- Links fixos: `releases/latest/download/Nemo.cer` e `releases/latest/download/Nemo_ARM.appx`.
  Pra isso o workflow agora copia o appx versionado pra `Nemo_ARM.appx` e sobe os dois.
- Versão mostrada via XMLHttpRequest na API do GitHub (EdgeHTML do W10M aceita), com fallback "a mais recente".
- A pedido do Rod, status/porcentagem do projeto NÃO vai na página.
