# CHANGELOG — nemo-w10m (narrativa completa)

## 2026-12-02 — Prints, erro de instalação e kit MetroStore

**Pedido:** colocar 2 prints (store.taylorswift.com e Instagram no 950 XL) no README, deixar tudo pronto pra MetroStore e corrigir o "Access is denied" ao instalar a v155.0.1.23.

**Erro de instalação:** comparei os appx da .22 e da .23. Os mesmos arquivos estão nos dois; mudaram só Gecko.exe, 0-nemo.js, nemo-ui.js, os shims (timestamp), o manifest (versão) e a assinatura. A versão anterior instalava, e o tile do erro já mostra o fundo transparente. Então o problema não está no pacote. Hipóteses: (1) o Nemo estava aberto ou suspenso e o Windows não conseguiu trocar os arquivos; (2) o appx foi aberto de dentro do Nemo (lista de downloads, Downloads/Nemo via DownloadsFolder), e o próprio app que vai ser atualizado segura o arquivo. Ainda não confirmado com o Rod. Contorno documentado no README: fechar o Nemo, abrir o appx pelo app Arquivos e, se precisar, reiniciar.

**README:** `docs/screenshots/store.jpg` e `instagram.jpg` (720x1280) lado a lado no topo, mais a seção "Access is denied when updating".

**MetroStore:** `docs/metrostore/README.md` (tabela do listing, descrições curta e longa, checklist), `ISSUE.md` (texto da issue em inglês com links fixos do latest, ícone e prints via raw.githubusercontent) e `icon-300.png`/`icon-150.png` transparentes. Min OS do manifest: 10.0.10586 (1511). A issue não foi aberta: espera o OK do Rod.

## 2026-12-02 — Mecanismo de pesquisa (fix real)

**Pedido:** "o mecanismo de pesquisa ainda não funciona" (v155.0.1.22).

**Causa:** o fix de 2026-12-01 corrigiu o `getEngineByName`, mas a linha seguinte usava `Ci.nsISearchService.CHANGE_REASON_USER`. No Firefox 155 o `nsISearchService.idl` não existe mais (o raw do arquivo na tag FIREFOX_155_0_1_RELEASE dá 404), e as razões ficam em `Services.search.CHANGE_REASON` (`USER: "user"`, conferido em `SearchService.sys.mjs`). `Ci.nsISearchService` é undefined, então dava TypeError e a troca nunca acontecia. O toast de erro mostrava isso.

**Feito (`nemo/chrome/nemo-ui.js`):**
- `nemo.set engine`: razão = `Services.search.CHANGE_REASON.USER` (ou "user"). Procura também em `getVisibleEngines()` e confere com `getDefault()` depois de trocar; se não pegou, mostra no toast qual ficou.
- `nemo.go`: texto que não parece endereço (tem espaço, ou não tem esquema, domínio com TLD, localhost ou IP) vai direto para `getDefault().getSubmission(text)`, sem depender do keyword fixup. Endereços continuam no `fixupAndLoadURIString`.
- Conferidos contra o fonte do 155: os `Ci.nsIClearDataService.CLEAR_*` usados existem.

**Também:** o build v155.0.1.21 falhou porque `NemoStrings.h` estava em `namespace client` em vez de `gecko_w10m::client`. Corrigido na .22.

## 2026-12-02 — Interface em 6 idiomas

**Pedido:** escolha do Rod: inglês + português, espanhol, russo, indonésio e alemão.

**Feito:**
- `app/GeckoW10m/client/NemoStrings.h` (novo): `Tr(L"texto pt")` busca numa tabela (chave = texto em pt-BR; colunas en, es, ru, id, de). O idioma vem do 1º de `GlobalizationPreferences::Languages()` e fica em cache; pt devolve a própria chave; idioma fora da lista cai no inglês; chave ausente devolve o pt.
- `FenixUi.cpp`: 93 literais visíveis passaram por `Tr()` (script que só embrulha os textos que são chave da tabela). O hello agora manda `uiLang`.
- `nemo/chrome/nemo-ui.js`: tabela `TOASTS` + `t(key)`, e `uiLang` vem do hello. 7 toasts traduzidos.
- README (seção Languages) e CLAUDE.md atualizados.

**Limite:** a ordem das palavras em "Adicionar X?" ficou como prefixo ("Hinzufügen: X?" em alemão).

## 2026-12-02 — README em inglês + idiomas

**Pedido:** "precisamos saber quais idiomas o Nemo oferece? a readme deveria ser em inglês."

**Levantamento:** os ~267 textos da interface nativa (`FenixUi.cpp`) e os toasts de `nemo-ui.js` estão fixos em pt-BR. As páginas internas do Firefox seguem o 1º idioma do celular por langpack do AMO (`applyLanguages`), e os sites recebem `intl.accept_languages` com a lista do celular.

**Feito:** README traduzido pro inglês, com uma seção "Languages" que diz isso com clareza. Traduzir a interface (en + pt-BR seguindo o celular) fica como proposta pro Rod.

## 2026-12-02 — README do Nemo + MetroStore

**Pedido:** "atualize o readme do projeto atualizando tudo o que fizemos" e "verifique no metrostore como posso publicar esse app lá".

**README:** reescrito em pt-BR com logo, download (GitHub Pages), requisitos/instalação, tabela de recursos, diagrama da ponte `nemo.*`, pastas, build via CI e créditos. O build completo do motor agora aponta pro README do upstream.

**MetroStore (pesquisa):**
- Site https://metrostore.github.io (org `MetroStore`). É uma loja independente de fãs pra W10M. Requisitos: modo dev, 1511+, interop unlock, CMD Injector, AppInstaller. O público já tem interop unlock, então o Nemo serve pra ele.
- O app (`MetroStoreUWP_1.6.0.0_ARM.appx`) e o catálogo ficam em `janex-sagu/metro-store-files`. Os apps são assets de releases subidos pelo mantenedor `janex-sagu`, e o `update.json` só traz a versão da própria loja.
- Não existe formulário, API nem processo público de envio. O caminho é pedir ao mantenedor por issue em `janex-sagu/MetroStore` (issues habilitadas, nenhuma aberta até hoje), com o link da release, o `.cer` e o aviso de que o app precisa de interop unlock + `codeGeneration`.
- Nada foi enviado: abrir a issue é ação pública e espera o OK do Rod.

## 2026-12-02 — Logo: círculo cortado embaixo

**Pedido:** "a partezinha de baixo está cortada, deveria ser totalmente redonda" (v155.0.1.19).

**Causa (2):** (1) a chave de cor do rosa (matiz 328°±40°) pegava a sombra vermelho-escura do anel laranja embaixo e apagava parte dele; (2) o recorte pela caixa de pixels fortes, com uma faixa de 40px ignorada nas bordas, achatava o fundo e a direita do anel.

**Feito:** chave nova = matiz 270–356° E azul > verde (magenta), o que deixa o vermelho/laranja intacto; recorte com tudo fora do quadrado arredondado zerado, caixa pelas linhas/colunas com logo de verdade e margem de 12px. `nemo/nemo-logo.png` (1545x1545) e todos os Assets regerados com as mesmas proporções.

## 2026-12-02 — Ícone cortado embaixo

**Pedido:** "o ícone está com a parte de baixo cortada" (v155.0.1.18).

**Causa:** os PNGs estavam inteiros; no tile o nome "Nemo" fica sobre a faixa de baixo, e os ícones da lista ocupavam 100% sem margem.

**Feito:** tiles 150/wide com logo a 56%/62% centralizado nos 80% de cima (310: 85%); 44/targetsize a 84%, store 90%, 71 a 72%. Splash igual.

## 2026-12-02 — Ícone com fundo transparente

**Pedido:** "o ícone precisa ter fundo transparente" (na v155.0.1.17 o tile ainda saía com o fundo grafite `#1C1B22`).

**Feito:**
- `Package.appxmanifest`: `VisualElements BackgroundColor` `#1C1B22` → `transparent` (tile segue a cor de destaque/tiles transparentes do sistema). Splash continua `#1C1B22`.
- Novos `Square44x44Logo.targetsize-{16,24,32,48,256}.png` e `_altform-unplated` (sem placa colorida na lista de apps); makepri indexa sozinho.

## 2026-12-02 — Logo novo

**Pedido:** "mude o logo, tire o fundo desse e use esse logo" (imagem 2000x2000: peixe-palhaço em volta de um globo, fundo rosa com cantos arredondados).

**Feito:**
- Fundo rosa removido por chave de cor (matiz ~328°, saturação alta) + cantos brancos fora do quadrado arredondado; borda suavizada (min 3px + blur 1px) e despill do rosa na borda.
- Recorte quadrado transparente 1483x1483 salvo em `nemo/nemo-logo.png` (fonte pra regerar ícones).
- `app/GeckoW10m/Assets/*.png` regerados com o logo: 44/50 ocupando 100%, 71 a 80%, tiles 150/310/wide a 62% (fundo do tile continua `#1C1B22` do manifest), splash a 75%. Todos nos mesmos tamanhos/scale-200 de antes.
- `Assets/README.md` atualizado.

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

## 2026-12-01 — Interface nativa XAML estilo Fenix (1ª versão)

**Contexto:** Rod testou a v155.0.1.8/9 no 950 XL: abre (valida o `gecko_abi.h`) e "melhorou muito",
mas quer a MESMA interface do Firefox for Android. Escolheu (AskUserQuestion) nativo em XAML em vez de
recriar dentro do Gecko, e tema seguindo o celular.

**Descoberta-chave:** já existia uma ponte JSON bidirecional shell↔chrome (`gecko_w10m_set_bridge_sink` /
`gecko_w10m_bridge_reply`, observers `gecko-w10m-bridge` e `gecko-w10m-bridge-reply`), usada pelo DRM e pelo
botão Voltar. A interface nativa usa essa mesma ponte com ops `nemo.*` → **sem recompilar o motor**.

**Shell (C++/WinRT, código, sem XAML markup):**
- `client/FenixUi.{h,cpp}`: barra inferior 56px (pílula de endereço 40px com cadeado, contador de abas
  quadrado arredondado, menu ⋮), barra de progresso em gradiente violeta→rosa→laranja; editor de endereço
  em tela cheia acima do teclado, sugestões do histórico + linha de pesquisa; menu ⋮ em bottom sheet
  (voltar/avançar/favoritar/compartilhar/recarregar + Nova aba, Favoritos, Histórico, Downloads,
  Extensões, Localizar na página, Site para computador, Configurações); bandeja de abas em grade 2 colunas
  com miniaturas + FAB "+"; telas de Favoritos/Histórico. Compartilhar usa o DataTransferManager do Windows.
- Tema: `UISettings` (fundo claro/escuro do sistema) → paletas Acorn dark/light; também manda
  `nemo.theme` pro Gecko (`layout.css.prefers-color-scheme.content-override`). Status bar acompanha.
- `client/AcornIcons.h`: 23 ícones `mozac_ic_*_24` do repo mozilla-firefox/firefox (MPL-2.0) convertidos
  de VectorDrawable pra path XAML (F0/F1 conforme fillType). Ícone = `Path` via `XamlReader::Load`, Stretch None.
- Toques: `Tap()` próprio (Grid + Tapped + estado pressionado) em vez do template de Button do W10M.
- `DrmBridge`: `SetNemoSink` (ops `nemo.` vão pro FenixUi, marshalled pro UI thread) e `SendRaw`.
- `EngineView`: `SetNativeFieldFocused` (teclado do campo nativo não encolhe a área do Gecko nem deixa o
  text sink roubar o foco) e `SetBackInterceptor` (Voltar fecha editor/menu/listas/abas antes do Gecko).
- Hello: o shell manda `nemo.hello` a cada 1,5 s até chegar o primeiro `nemo.state`. Só aí o Gecko esconde
  as próprias barras (`[nemo-native]` + CSS em `nemo/chrome/fenix.css`) → se algo falhar, a interface
  antiga continua lá. Em tela cheia (vídeo) a barra nativa some.

**Chrome (JS):** `nemo/chrome/nemo-ui.js`, carregado por `loadSubScript` no fim do autoconfig depois do
`autoRegister`. Implementa go/back/forward/reload/stop/home/newtab/select/close/tabs/bookmark/find/open/
history/bookmarks/suggest/desktop/theme; manda `nemo.state` (url, host, título, loading, progress,
back/forward, secure, tabs, bookmarked, desktop). Miniaturas via `WindowGlobalParent.drawSnapshot` →
canvas → JPEG data URL (240px). Listas via SQL no `places.sqlite` (`PlacesUtils.promiseDBConnection`).
`gecko_desktop_sites()` do autoconfig agora relê `gecko.desktop.hosts` a cada requisição (toggle ao vivo).

**CI:** branches `dev/**` compilam sem publicar release (release só em master). Compilou de primeira.

## 2026-12-01 — Rodada 2: home, configurações, extensões, idioma, motor enxuto

**Pedido do Rod:** "tá muito melhor! podemos fazer o que falta agora e conseguir instalar extensões tbm. e
tirar o negócio do pc que você falou que existe ainda."

**Decisão sobre "tirar a interface de PC":** remover o `browser.xhtml` de vez quebraria abas e extensões
(WebExtensions dependem do tabbrowser desktop; o GeckoView reimplementa tudo isso em Java). Feito o
possível sem quebrar: tudo que ele carregaria e não serve (activity-stream da nova aba, Pocket, Firefox View,
IA/ML, shopping, UITour, telemetria/estudos, pré-carregamentos e conexões especulativas) desligado em
`nemo/prefs/10-slim.js`. Página inicial e nova aba = `about:blank` com a home nativa por cima.

**Shell (FenixUi.cpp):**
- Home do Fenix (só na linha do conteúdo, z 5, aparece quando a aba está em about:blank/home/newtab e
  não está carregando): marca "Nemo" com bolinha em gradiente (sem logo Firefox — marca registrada), grade
  4×N de atalhos (top sites por frecency, favicon sobre letra), "Visitados recentemente".
- Configurações: Mecanismo de pesquisa, Tema (Seguir o celular/Claro/Escuro, salvo em LocalSettings
  `nemo.theme`), Tamanho do texto (`font.size.systemFontScale` 80–200%), Proteção contra rastreamento
  (Padrão/Rigorosa), Sempre usar navegação privada, Apagar dados (histórico/cookies/cache via
  `Services.clearData`), Extensões, Configurações completas (about:preferences), Sobre.
- Extensões: instaladas (liga/desliga, toque → Abrir/Opções/Remover), recomendadas do AMO ou busca,
  "+" → busca detalhes no AMO → diálogo com permissões traduzidas → instala via `AddonManager.getInstallForURL`.
  "Abrir" chama `browserActionFor(ext).triggerAction(win)` (popup real), fallback abre o popup numa aba.
- Diálogo e toast nativos; switch desenhado.
- Hello agora manda os idiomas do celular (`GlobalizationPreferences.Languages`).

**Chrome (nemo-ui.js):** `nemo.homedata`, `nemo.settings`, `nemo.set` (whitelist), `nemo.addons*`,
`nemo.toast`; idiomas → `intl.accept_languages` (se o usuário não personalizou) e, se o 1º idioma não for
inglês, baixa o language pack compatível do AMO (`/addons/language-tools/`), instala e pede o locale.
Marca `nemo.langpack.done = <lang>@<versão>` pra não repetir.

**CSS:** `#nav-bar` não é mais colapsada: fica com 1px, invisível, no rodapé — âncora pros pop-ups de
extensão e prompts de permissão abrirem de baixo pra cima.

**Pendentes conscientes:** abas privadas separadas (Firefox desktop só tem privado por janela e o port
mostra uma janela só), barra que some ao rolar (cada esconder/mostrar redimensiona o Gecko; caro no Lumia).

CI: 1 erro de tipo (SetPref recebia JsonValue, passou a IJsonValue) e verde.

## 2026-12-01 — Fix: extensões não buscavam nem instalavam

**Sintoma (Rod, v155.0.1.14):** "não consegui procurar ou baixar nenhuma extensão, deu erro de conexão".
**Causa provável:** o `nemo-ui.js` roda no sandbox do autoconfig, que não tem `fetch` global; toda chamada à
API do AMO (busca, recomendadas, detalhes, language pack) lançava ReferenceError, e a tela mostrava a
mensagem genérica de conexão. **Fix:** `doFetch()` usa o `fetch` da janela do navegador (principal de
sistema, sem CORS), com `Cu.importGlobalProperties(["fetch"])` de reserva; a tela de Extensões agora mostra o
erro real quando houver. O language pack automático usava o mesmo caminho, então também deve passar a funcionar.

## 2026-12-01 — Fix: trocar mecanismo de pesquisa

**Sintoma (Rod, v155.0.1.15):** "não tem como mudar mecanismo de busca".
**Causa:** em `nemo.set` key `engine`, o código fazia `Services.search.getEngineByName(v).then(...)`, mas
`getEngineByName` é síncrono nesse Firefox → TypeError engolido pelo try do observer → nada mudava.
**Fix:** função async: `init()`, `getEngineByName`, `await setDefault(engine, CHANGE_REASON_USER)`, toast de
sucesso ou erro, e reenvia as configurações.
Obs.: a `policies.json` do mobile-config (upstream) fixa DuckDuckGo como padrão inicial e esconde ~96
mecanismos (inclui Bing, Ecosia, Qwant). Google, DuckDuckGo, Wikipedia etc. continuam disponíveis.
