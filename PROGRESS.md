# PROGRESS — nemo-w10m

## Estado atual

Pipeline de CI criado (`.github/workflows/build.yml` + `tools/ci-build-shell.sh`): compila só o shell,
reaproveita o motor do appx upstream, empacota como **Nemo** (CN=ro2342) e publica release.
Aguardando 1º build verde + teste no 950 XL.

## Próximos passos

Aparelho de teste: **Lumia 950 XL, com interop unlock**.

Estratégia de build decidida: **GitHub Actions, sem compilar o motor**. O CI baixa o
`Gecko_155.0.1.186_ARM.appx` do release do upstream, reaproveita o motor já compilado
(xul.dll + omni.ja) e só compila o shell XAML + reempacota com os arquivos de chrome/prefs nossos.
Compilar o Gecko de verdade só se precisar mexer em C++ do motor.

1. Workflow `.github/workflows/build.yml` (windows-2022): baixar appx upstream → extrair motor →
   compilar `app/GeckoW10m` ARM32 → empacotar com identidade própria ("Nemo", instala lado a lado) → assinar.
2. Certificado autoassinado próprio em secret do repo; publicar `.appx` + `.cer` como release.
3. Rod instala no 950 XL e confirma que abre (paridade com o upstream).
4. Começar a troca: janela chrome mínima (estilo `geckoview.xhtml`) + interface XAML estilo Fenix.

## Diagnóstico (2026-12-01)

- Interface "de PC" e pesada = a **interface desktop do Firefox (XUL `browser.xhtml`)** roda
  dentro do Gecko com tema do postmarketOS, **além** da barra XAML do shell.
- Sites pesados **não** é user-agent: o UA padrão já é Firefox for Android e meta-viewport está ligado.
- Fonte pequena: issue #1 do upstream pede Segoe UI tamanho 18 como padrão.

## Entregas (índice)

- 2026-12-01 — Fork `ro2342/nemo-w10m` criado, diagnóstico inicial, CLAUDE.md/PROGRESS.md. Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — CI do Nemo: identidade própria, `gecko_abi.h` (bootstrap sem headers do motor), cert em secrets, prefs de fonte (issue #1). Detalhe: `ai/CHANGELOG.md`.
- 2026-12-01 — Decidido build via GitHub Actions reaproveitando o motor do appx upstream. Detalhe: `ai/CHANGELOG.md`.
