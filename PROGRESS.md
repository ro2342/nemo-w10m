# PROGRESS — nemo-w10m

## Estado atual

**Interface nativa estilo Firefox for Android (XAML)** — 1ª versão compilada, ainda não testada no 950 XL.
Rod confirmou que a versão só-CSS (v155.0.1.8/9) abre no aparelho e "melhorou muito", mas pediu a MESMA
interface do Android → escolheu **nativo em XAML** com tema **seguindo o celular**.

## Próximos passos

Aparelho de teste: **Lumia 950 XL, com interop unlock**.

Estratégia de build decidida: **GitHub Actions, sem compilar o motor**. O CI baixa o
`Gecko_155.0.1.186_ARM.appx` do release do upstream, reaproveita o motor já compilado
(xul.dll + omni.ja) e só compila o shell XAML + reempacota com os arquivos de chrome/prefs nossos.
Compilar o Gecko de verdade só se precisar mexer em C++ do motor.

1. **Rod:** instalar a release nova pela página (https://ro2342.github.io/nemo-w10m/) e mandar prints:
   barra de baixo, menu ⋮, abas, editar endereço. Se fechar: `gecko.log` da LocalState.
2. Corrigir o que aparecer na tela (medidas, cores, comportamento) — rodadas com print.
3. Depois: página inicial nativa do Fenix (atalhos/recentes), configurações nativas, abas privadas,
   esconder barra ao rolar, idioma do celular (issue #2).

## Diagnóstico (2026-12-01)

- Interface "de PC" e pesada = a **interface desktop do Firefox (XUL `browser.xhtml`)** roda
  dentro do Gecko com tema do postmarketOS, **além** da barra XAML do shell.
- Sites pesados **não** é user-agent: o UA padrão já é Firefox for Android e meta-viewport está ligado.
- Fonte pequena: issue #1 do upstream pede Segoe UI tamanho 18 como padrão.

## Entregas (índice)

- 2026-12-01 — Interface nativa XAML estilo Fenix (barra, menu, abas, favoritos/histórico, editor com sugestões), ícones Acorn, ponte `nemo.*`. Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — Fork `ro2342/nemo-w10m` criado, diagnóstico inicial, CLAUDE.md/PROGRESS.md. Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — Página de download (GitHub Pages, branch `gh-pages`): https://ro2342.github.io/nemo-w10m/ ; releases passam a ter `Nemo_ARM.appx` (nome fixo). Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — 1º release verde `v155.0.1.8` + tema Fenix (`nemo/chrome/fenix.css`). Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — CI do Nemo: identidade própria, `gecko_abi.h` (bootstrap sem headers do motor), cert em secrets, prefs de fonte (issue #1). Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — Decidido build via GitHub Actions reaproveitando o motor do appx upstream. Detalhe: `ai/CHANGELOG.md`.
