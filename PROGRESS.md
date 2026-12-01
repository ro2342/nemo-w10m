# PROGRESS — nemo-w10m

## Estado atual

Fork criado e analisado. Nada compilado ainda. Nenhuma mudança de código.

## Próximos passos

1. **Rod:** dizer qual Lumia vai usar pra testar (modelo + se já tem interop unlock).
2. **Máquina:** instalar ferramentas ARM32 no VS 2022 BuildTools 17.14 (hoje só tem x64/x86),
   MozillaBuild 4.2, LLVM 22.1, Rust nightly-2026-03-11, cbindgen, Node 24.
3. Fork do motor (`Computershik73/firefox`, branch `w10m-port`) pra `ro2342` e apontar `.gitmodules` pra ele.
4. Primeiro build igual ao upstream (prova que a máquina compila) e instalar no Lumia.
5. Começar a troca: janela chrome mínima (estilo `geckoview.xhtml`) + interface XAML estilo Fenix.

## Diagnóstico (2026-12-01)

- Interface "de PC" e pesada = a **interface desktop do Firefox (XUL `browser.xhtml`)** roda
  dentro do Gecko com tema do postmarketOS, **além** da barra XAML do shell.
- Sites pesados **não** é user-agent: o UA padrão já é Firefox for Android e meta-viewport está ligado.
- Fonte pequena: issue #1 do upstream pede Segoe UI tamanho 18 como padrão.

## Entregas (índice)

- 2026-12-01 — Fork `ro2342/nemo-w10m` criado, diagnóstico inicial, CLAUDE.md/PROGRESS.md. Detalhe: `ai/CHANGELOG.md`.
