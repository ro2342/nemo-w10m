# PROGRESS — nemo-w10m

## Estado atual

Interface nativa estilo Fenix **aprovada pelo Rod** ("tá muito melhor"). Rodada 2 publicada (não testada no
aparelho): página inicial do Fenix, Configurações e Extensões nativas, idioma do celular, motor enxuto.

## Próximos passos

Aparelho de teste: **Lumia 950 XL, com interop unlock**.

Estratégia de build decidida: **GitHub Actions, sem compilar o motor**. O CI baixa o
`Gecko_155.0.1.186_ARM.appx` do release do upstream, reaproveita o motor já compilado
(xul.dll + omni.ja) e só compila o shell XAML + reempacota com os arquivos de chrome/prefs nossos.
Compilar o Gecko de verdade só se precisar mexer em C++ do motor.

1. **Rod:** instalar a release nova e testar: página inicial, Configurações, Extensões (instalar uma,
   ex.: uBlock Origin, e tocar em "Abrir"), idioma (menus do Firefox em pt-BR depois de reabrir).
2. Ver onde o pop-up de extensão abre (âncora na nav-bar de 1px) — pode precisar de ajuste.
3. **MetroStore:** kit pronto em `docs/metrostore/` (`ISSUE.md` = texto da issue). Falta: Rod confirmar que a .23 instala e a busca funciona, e aprovar abrir a issue em `janex-sagu/MetroStore`.
4. Pendentes conscientes: abas privadas separadas (Firefox desktop só tem privado por janela; hoje há
   "Sempre usar navegação privada"), barra que some ao rolar (cada esconder = resize do Gecko, caro no Lumia).

## Diagnóstico (2026-12-01)

- Interface "de PC" e pesada = a **interface desktop do Firefox (XUL `browser.xhtml`)** roda
  dentro do Gecko com tema do postmarketOS, **além** da barra XAML do shell.
- Sites pesados **não** é user-agent: o UA padrão já é Firefox for Android e meta-viewport está ligado.
- Fonte pequena: issue #1 do upstream pede Segoe UI tamanho 18 como padrão.

## Entregas (índice)

- 2026-12-02 — Prints no README + seção "Access is denied"; kit MetroStore pronto em `docs/metrostore/` (listing, ícones, texto da issue). Detalhe: `ai/CHANGELOG.md`.
- 2026-12-02 — Fix real do mecanismo de pesquisa: `Ci.nsISearchService` não existe no Firefox 155 (usa `Services.search.CHANGE_REASON`); busca da barra usa o mecanismo escolhido direto. Detalhe: `ai/CHANGELOG.md`.
- 2026-12-02 — Interface em 6 idiomas (en, pt, es, ru, id, de) pelo idioma do celular, fallback inglês; `client/NemoStrings.h` + toasts no `nemo-ui.js`. Detalhe: `ai/CHANGELOG.md`.
- 2026-12-02 — README em inglês + seção de idiomas (interface do Nemo só pt-BR; páginas internas via langpack; sites via Accept-Language). Detalhe: `ai/CHANGELOG.md`.
- 2026-12-02 — README reescrito pro Nemo (download, recursos, arquitetura, build CI) + pesquisa MetroStore (curadoria manual do janex-sagu, sem envio aberto). Detalhe: `ai/CHANGELOG.md`.
- 2026-12-02 — Logo refeito: recorte apagava a sombra vermelha do anel e achatava o círculo embaixo; agora redondo inteiro. Detalhe: `ai/CHANGELOG.md`.
- 2026-12-02 — Ícone sem corte embaixo: logo menor e subido acima do nome do tile; margem nos ícones da lista. Detalhe: `ai/CHANGELOG.md`.
- 2026-12-02 — Ícone com fundo transparente: tile `BackgroundColor="transparent"` + ícones `targetsize-*_altform-unplated` na lista de apps. Detalhe: `ai/CHANGELOG.md`.
- 2026-12-02 — Logo novo (peixe-palhaço + globo, sem fundo) em todos os ícones/tiles/splash; fonte em `nemo/nemo-logo.png`. Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — Fix: trocar mecanismo de pesquisa (getEngineByName é síncrono). Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — Fix: extensões não buscavam/baixavam (sandbox do autoconfig sem `fetch`); agora usa o fetch da janela + mostra o erro real. Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — Rodada 2: home/Configurações/Extensões nativas, idioma do celular + langpack, prefs `10-slim.js`, nav-bar 1px. Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — Interface nativa XAML estilo Fenix (barra, menu, abas, favoritos/histórico, editor com sugestões), ícones Acorn, ponte `nemo.*`. Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — Fork `ro2342/nemo-w10m` criado, diagnóstico inicial, CLAUDE.md/PROGRESS.md. Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — Página de download (GitHub Pages, branch `gh-pages`): https://ro2342.github.io/nemo-w10m/ ; releases passam a ter `Nemo_ARM.appx` (nome fixo). Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — 1º release verde `v155.0.1.8` + tema Fenix (`nemo/chrome/fenix.css`). Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — CI do Nemo: identidade própria, `gecko_abi.h` (bootstrap sem headers do motor), cert em secrets, prefs de fonte (issue #1). Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — Decidido build via GitHub Actions reaproveitando o motor do appx upstream. Detalhe: `ai/CHANGELOG.md`.
