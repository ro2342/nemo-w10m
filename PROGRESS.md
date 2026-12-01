# PROGRESS — nemo-w10m

## Estado atual

**1º build verde:** release `v155.0.1.8` (https://github.com/ro2342/nemo-w10m/releases/tag/v155.0.1.8),
com tema estilo Fenix (`nemo/chrome/fenix.css`) e Segoe UI 18. **Ainda não testado no aparelho.**
O bootstrap usa `gecko_abi.h` (ABI declarada à mão) — o 1º teste no 950 XL é o que valida isso.

## Próximos passos

Aparelho de teste: **Lumia 950 XL, com interop unlock**.

Estratégia de build decidida: **GitHub Actions, sem compilar o motor**. O CI baixa o
`Gecko_155.0.1.186_ARM.appx` do release do upstream, reaproveita o motor já compilado
(xul.dll + omni.ja) e só compila o shell XAML + reempacota com os arquivos de chrome/prefs nossos.
Compilar o Gecko de verdade só se precisar mexer em C++ do motor.

1. **Rod:** instalar `Nemo.cer` + `Nemo_155.0.1.8_ARM.appx` no 950 XL e dizer: abre? como ficou o tamanho?
   Se fechar sozinho: mandar `gecko.log` da pasta LocalState do app (Interop Tools / Device Portal).
2. Ajustar `nemo/chrome/fenix.css` conforme o que aparecer na tela.
3. Issue #2 upstream: idioma do celular como padrão.
4. Fase grande: trocar: janela chrome mínima (estilo `geckoview.xhtml`) + interface XAML estilo Fenix.

## Diagnóstico (2026-12-01)

- Interface "de PC" e pesada = a **interface desktop do Firefox (XUL `browser.xhtml`)** roda
  dentro do Gecko com tema do postmarketOS, **além** da barra XAML do shell.
- Sites pesados **não** é user-agent: o UA padrão já é Firefox for Android e meta-viewport está ligado.
- Fonte pequena: issue #1 do upstream pede Segoe UI tamanho 18 como padrão.

## Entregas (índice)

- 2026-12-01 — Fork `ro2342/nemo-w10m` criado, diagnóstico inicial, CLAUDE.md/PROGRESS.md. Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — Página de download (GitHub Pages, branch `gh-pages`): https://ro2342.github.io/nemo-w10m/ ; releases passam a ter `Nemo_ARM.appx` (nome fixo). Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — 1º release verde `v155.0.1.8` + tema Fenix (`nemo/chrome/fenix.css`). Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — CI do Nemo: identidade própria, `gecko_abi.h` (bootstrap sem headers do motor), cert em secrets, prefs de fonte (issue #1). Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — Decidido build via GitHub Actions reaproveitando o motor do appx upstream. Detalhe: `ai/CHANGELOG.md`.
