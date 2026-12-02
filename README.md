<p align="center"><img src="nemo/nemo-logo.png" width="160" alt="Nemo"></p>

# Nemo

O **Nemo** é um navegador para **Windows 10 Mobile** (Lumia, ARM32). Usa o motor **Gecko do Firefox 155.0.1**, com JIT ligado,
e tem a interface do Firefox for Android (Fenix) refeita em XAML nativo.

É um fork de [`Computershik73/gecko-w10m`](https://github.com/Computershik73/gecko-w10m), que fez o port do motor.
O Nemo mantém esse motor e troca a interface "de PC" por uma feita para celular, com tela e toque de celular.

> O Nemo não é afiliado à Mozilla. "Firefox" é marca registrada da Mozilla Foundation.

## Download

**https://ro2342.github.io/nemo-w10m/**

A página tem o certificado (`Nemo.cer`) e o pacote (`Nemo_ARM.appx`). Cada versão também fica em
[Releases](https://github.com/ro2342/nemo-w10m/releases).

### Requisitos
- Windows 10 Mobile com **modo de desenvolvedor** e **interop unlock**. O app pede capabilities restritas (`codeGeneration`, que o JIT usa).
- Celular ARM32. Testado num Lumia 950 XL.

### Instalar
1. Instale o `Nemo.cer` (Armazenamento: *Computador local → Pessoas Confiáveis*).
2. Instale o `Nemo_ARM.appx`.
3. O Nemo tem identidade própria (`Nemo` / `CN=ro2342`), então instala **ao lado** do app Gecko original sem substituir.

## O que o Nemo tem

| Área | O que faz |
|---|---|
| **Barra** | Barra de endereço embaixo, igual ao Fenix: cadeado, contador de abas, menu ⋮. Some em tela cheia. |
| **Editor de endereço** | Sugestões do histórico e dos favoritos enquanto você digita, e pesquisa com o mecanismo padrão. |
| **Página inicial** | Sites mais visitados e recentes, com ícone. |
| **Abas** | Grade com miniaturas, nova aba e fechar. |
| **Menu ⋮** | Voltar, avançar, recarregar, favoritar, nova aba, favoritos, histórico, downloads, extensões, localizar na página, site para computador, configurações. |
| **Configurações** | Mecanismo de pesquisa, proteção contra rastreamento (padrão/rígida), tamanho da fonte, sempre navegar no modo privado, apagar dados, tema (sistema/claro/escuro). |
| **Extensões** | Busca e instala do addons.mozilla.org (API v5), mostra as permissões antes de instalar, liga/desliga, remove, abre as opções e o botão da extensão. |
| **Idioma** | Usa os idiomas do celular nos sites (`Accept-Language`) e instala sozinho o pacote de idioma do Firefox. |
| **Tema** | Segue o claro/escuro do celular, com as cores Acorn do Fenix. |
| **Leveza** | Desliga Pocket, telemetria, Normandy, ML, shopping e activity-stream. Fonte padrão Segoe UI 18px. |
| **Ícone** | Peixe-palhaço com globo, fundo transparente no tile e na lista de apps. |

## Como funciona

```
┌──────────────── Gecko.exe (shell UWP, C++/WinRT) ─────────────────┐
│  FenixUi.cpp  →  interface XAML (barra, menu, abas, telas)        │
│        │  JSON "nemo.*"                ▲                           │
│        ▼  observer gecko-w10m-bridge-reply   observer gecko-w10m-bridge
│  ┌──────────────────── motor Gecko (xul.dll) ─────────────────┐   │
│  │  nemo-ui.js (chrome)  ↔  gBrowser, Places, Search, Add-ons  │   │
│  │  browser.xhtml escondido ([nemo-native]), só o conteúdo     │   │
│  └─────────────────────────────────────────────────────────────┘   │
└───────────────────────────────────────────────────────────────────┘
```

- **Interface nativa:** `app/GeckoW10m/client/FenixUi.cpp`. Os ícones Acorn (MPL-2.0) ficam em `client/AcornIcons.h`.
- **Ponte:** reaproveita a ponte JSON que já existia no upstream (`DrmBridge`). Mensagens `nemo.*` vão para
  `nemo/chrome/nemo-ui.js`, que roda no chrome do Gecko. O protocolo está documentado no topo desse arquivo.
- **`browser.xhtml` continua carregado,** porque as abas e as WebExtensions dependem dele, mas fica invisível
  (`nemo/chrome/fenix.css`).
- **Prefs:** `nemo/prefs/*.js` são juntadas em `browser/defaults/preferences/0-nemo.js`.

### Pastas
```
app/GeckoW10m/        shell UWP (C++/WinRT): MainPage, client/FenixUi, engine/gecko_bootstrap
  └─ engine/gecko_abi.h   ABI do Gecko declarada à mão (compila o shell sem os headers do motor)
nemo/                 o que é do Nemo: chrome (nemo-ui.js, fenix.css), prefs, logo, INSTALL.txt
vendor/               mobile-config-firefox (tema do postmarketOS + autoconfig)
tools/ci-build-shell.sh   build do CI
docs/, mozconfig/, patches/, engine/   herdados do upstream (port do motor)
```

## Build

### Pelo GitHub Actions (como o Nemo é feito)
O CI **não compila o motor**. Ele faz assim:
1. Baixa o appx do upstream `v155.0.1.186`, que já tem o motor compilado (`xul.dll`, `omni.ja`).
2. Compila só o shell com MSVC ARM32 e clang-cl.
3. Junta os arquivos do Nemo.
4. Gera o `resources.pri`, empacota e assina.

Cada push em `master` publica uma release (`v155.0.1.<run>`). Branches `dev/**` compilam sem publicar.
O build leva uns 6 minutos.

Secrets necessários: `NEMO_PFX_BASE64` e `NEMO_PFX_PASSWORD` (certificado de assinatura `CN=ro2342`).

### Motor completo (local)
Para mexer em C++ do motor, siga o processo do upstream: VS 2022 17.14 com ARM32, SDK 10.0.22621, LLVM, MozillaBuild,
Rust nightly e `bash tools/build-all.sh`. Os detalhes estão no [README do gecko-w10m](https://github.com/Computershik73/gecko-w10m#build)
e em [`docs/PORTING-W10M.md`](docs/PORTING-W10M.md).

## Créditos e licença

- Port do Gecko para UWP/W10M: [Computershik73/gecko-w10m](https://github.com/Computershik73/gecko-w10m).
- Tema e autoconfig: [mobile-config-firefox](https://gitlab.postmarketos.org/postmarketOS/mobile-config-firefox) (postmarketOS).
- Ícones Acorn: Mozilla, MPL-2.0.

Código do shell: GPL-3.0. Modificações no Gecko (`patches/`, branch do motor): MPL-2.0.
