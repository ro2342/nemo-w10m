#!/bin/bash
# nemo-w10m: build the package in CI WITHOUT building Gecko.
#
# The upstream release appx (Computershik73/gecko-w10m) already carries the
# ported engine -- xul.dll, mozglue.dll, omni.ja, the CRT, the api-set shims,
# all binary patches applied. This script takes that payload as is, compiles
# only the shell (Gecko.exe: the XAML UI + the bootstrap), lays our manifest,
# assets, mobile-config-firefox files and prefs over it, packs and signs.
#
# The bootstrap is built against app/GeckoW10m/engine/gecko_abi.h instead of
# the engine's dist/include (GECKO_W10M_NO_ENGINE_HEADERS), and links against
# an import library for mozglue.dll made here from the one symbol it needs.
#
# Inputs (env):
#   UPSTREAM_TAG        upstream release to take the engine from (default below)
#   NEMO_BUILD          4th version field (CI run number)
#   NEMO_PFX_BASE64     signing certificate (pfx, base64)
#   NEMO_PFX_PASSWORD   its password
#   GH_TOKEN            for gh release download
# Output: out/Nemo_<version>_ARM.appx, out/Nemo.cer, out/INSTALL.txt
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
APP="$ROOT/app/GeckoW10m"
OUT="$ROOT/out"
STAGE="$OUT/stage"
OBJ="$OUT/obj"
UPSTREAM_TAG="${UPSTREAM_TAG:-v155.0.1.186}"
ENGINE_VERSION="${UPSTREAM_TAG#v}"
ENGINE_VERSION="${ENGINE_VERSION%.*}"         # 155.0.1
VERSION="$ENGINE_VERSION.${NEMO_BUILD:-1}"
export MSYS2_ARG_CONV_EXCL="*"
w() { cygpath -w "$1"; }

echo "=== toolchain ==="
VS=""
for cl in "/c/Program Files/Microsoft Visual Studio/2022/"*/VC/Tools/MSVC/*/bin/Hostx64/arm/cl.exe \
          "/c/Program Files (x86)/Microsoft Visual Studio/2022/"*/VC/Tools/MSVC/*/bin/Hostx64/arm/cl.exe; do
  [ -f "$cl" ] && VS="${cl%/bin/Hostx64/arm/cl.exe}"
done
[ -n "$VS" ] || { echo "no MSVC toolset with ARM32 tools" >&2; exit 1; }
CL="$VS/bin/Hostx64/arm/cl.exe"
LLVM="/c/Program Files/LLVM/bin"
[ -f "$LLVM/clang-cl.exe" ] || { echo "no LLVM at $LLVM" >&2; exit 1; }
SDK="/c/Program Files (x86)/Windows Kits/10"
SDKV="${NEMO_SDK_VERSION:-10.0.22621.0}"
[ -d "$SDK/Include/$SDKV/cppwinrt" ] && [ -d "$SDK/Lib/$SDKV/um/arm" ] ||
  { echo "SDK $SDKV lacks cppwinrt or um/arm libs" >&2; ls "$SDK/Lib" >&2; exit 1; }
BIN="$SDK/bin/$SDKV/x64"
echo "    MSVC  $VS"
echo "    clang $("$LLVM/clang-cl.exe" --version | head -1)"
echo "    SDK   $SDKV"
echo "    version $VERSION (engine from upstream $UPSTREAM_TAG)"

export INCLUDE="$(w "$VS/include");$(w "$SDK/Include/$SDKV/ucrt");$(w "$SDK/Include/$SDKV/shared");$(w "$SDK/Include/$SDKV/um");$(w "$SDK/Include/$SDKV/winrt");$(w "$SDK/Include/$SDKV/cppwinrt")"
export LIB="$(w "$VS/lib/arm/store");$(w "$VS/lib/arm");$(w "$SDK/Lib/$SDKV/ucrt/arm");$(w "$SDK/Lib/$SDKV/um/arm")"
export PATH="$VS/bin/Hostx64/x64:$PATH"

rm -rf "$OUT"
mkdir -p "$STAGE" "$OBJ" "$OUT/upstream"

echo "=== engine payload from upstream $UPSTREAM_TAG ==="
gh release download "$UPSTREAM_TAG" -R Computershik73/gecko-w10m -p '*.appx' -D "$(w "$OUT/upstream")"
UPAPPX="$(ls "$OUT/upstream/"*.appx | head -1)"
python - "$(w "$UPAPPX")" "$(w "$STAGE")" <<'PY'
import os, sys, zipfile, urllib.parse
src, dst = sys.argv[1], sys.argv[2]
skip_top = {"AppxManifest.xml", "AppxBlockMap.xml", "AppxSignature.p7x",
            "[Content_Types].xml", "Gecko.exe", "resources.pri"}
n = 0
with zipfile.ZipFile(src) as z:
    for info in z.infolist():
        name = urllib.parse.unquote(info.filename)
        if name.endswith("/"):
            continue
        top = name.split("/")[0]
        if name in skip_top or top in ("AppxMetadata", "Assets"):
            continue
        out = os.path.join(dst, *name.split("/"))
        os.makedirs(os.path.dirname(out), exist_ok=True)
        with z.open(info) as f, open(out, "wb") as o:
            o.write(f.read())
        n += 1
print("    %d engine files extracted" % n)
PY
[ -f "$STAGE/xul.dll" ] && [ -f "$STAGE/mozglue.dll" ] || { echo "upstream appx has no xul.dll/mozglue.dll" >&2; exit 1; }

echo "=== compile the shell (cl.exe, ARM, C++/WinRT) ==="
cd "$APP"
SRCS="pch.cpp App.cpp MainPage.cpp client/BrowserPreferences.cpp client/CaptureConsent.cpp client/ClipboardBridge.cpp client/DrmBridge.cpp client/EngineView.cpp client/FenixUi.cpp client/FileBridge.cpp client/Log.cpp client/SearchEngines.cpp client/TabManager.cpp engine/CrashProbe.cpp engine/OverlayProbe.cpp engine/GeckoEngine.cpp engine/GeckoRuntimeHost.cpp engine/gecko_capi_stub.cpp"
OBJS=()
for s in $SRCS; do
  name="$(echo "$s" | tr '/' '_' | sed 's/\.cpp$/.obj/')"
  "$CL" /nologo /c "$(w "$APP/$s")" "/Fo:$(w "$OBJ")\\$name" \
        /std:c++20 /EHsc /GR- /O2 /utf-8 \
        /DGECKO_W10M_USE_ENGINE_STUB /D_ARM_ /DWIN32 /D_WIN32 /DNOMINMAX \
        /DUNICODE /D_UNICODE /DWINAPI_FAMILY=WINAPI_FAMILY_APP \
        "/I$(w "$APP")" "/I$(w "$SDK/Include/$SDKV/cppwinrt")"
  OBJS+=("$(w "$OBJ")\\$name")
done

echo "=== compile the Gecko bootstrap (clang-cl, ARM, no engine headers) ==="
"$LLVM/clang-cl.exe" --target=thumbv7-windows-msvc /nologo /c \
  "$(w "$APP/engine/gecko_bootstrap.cpp")" \
  "/Fo:$(w "$OBJ")\\engine_gecko_bootstrap.obj" \
  /std:c++20 /EHs-c- /GR- /O2 /utf-8 -FIgecko_w10m_arm_intrin.h \
  /DWIN32 /D_WIN32 /DNOMINMAX /DUNICODE /D_UNICODE \
  /DWINAPI_FAMILY=WINAPI_FAMILY_DESKTOP_APP /DXP_WIN /DGECKO_W10M=1 \
  /DGECKO_W10M_NO_ENGINE_HEADERS \
  "/I$(w "$ROOT/mozconfig")" "/I$(w "$APP/engine")"
OBJS+=("$(w "$OBJ")\\engine_gecko_bootstrap.obj")

echo "=== mozglue import library ==="
# Every mozglue symbol the bootstrap imports, as the compiler mangled it --
# each must be exported by the mozglue.dll we ship, or the link would bind to
# nothing and the phone would refuse the executable.
"$LLVM/llvm-nm.exe" -u "$(w "$OBJ/engine_gecko_bootstrap.obj")" | awk '{print $NF}' \
  | grep '^__imp_' | sed 's/^__imp_//' | grep 'mozilla@@' | sort -u > "$OBJ/mozglue-imports.txt"
cat "$OBJ/mozglue-imports.txt" | sed 's/^/    import /'
"$LLVM/llvm-readobj.exe" --coff-exports "$(w "$STAGE/mozglue.dll")" \
  | sed -n 's/^ *Name: //p' | sort -u > "$OBJ/mozglue-exports.txt"
{ echo "LIBRARY mozglue.dll"; echo "EXPORTS"; } > "$OBJ/mozglue.def"
while read -r sym; do
  if grep -qxF "$sym" "$OBJ/mozglue-exports.txt"; then
    echo "    $sym" >> "$OBJ/mozglue.def"
  else
    echo "mozglue.dll does not export $sym" >&2; exit 1
  fi
done < "$OBJ/mozglue-imports.txt"
"$LLVM/llvm-dlltool.exe" -m arm -d "$(w "$OBJ/mozglue.def")" -l "$(w "$OBJ/mozglue.lib")"

echo "=== link Gecko.exe ==="
"$LLVM/lld-link.exe" "${OBJS[@]}" "/OUT:$(w "$STAGE")\\Gecko.exe" /APPCONTAINER \
  /SUBSYSTEM:WINDOWS,10.0 /ENTRY:wWinMainCRTStartup /MACHINE:ARM \
  "/MAP:$(w "$OBJ")\\Gecko.map" \
  "/LIBPATH:$(w "$OBJ")" mozglue.lib \
  WindowsApp.lib OneCoreUap.lib /DELAYLOAD:oleaut32.dll /DELAYLOAD:mozglue.dll delayimp.lib
echo "    $(stat -c%s "$STAGE/Gecko.exe") bytes"

echo "=== stage our files over the engine ==="
python - "$(w "$APP/Package.appxmanifest")" "$(w "$STAGE/AppxManifest.xml")" "$VERSION" <<'PY'
import re, sys
src, dst, version = sys.argv[1:]
text = open(src, encoding="utf-8").read()
text = re.sub(r'(<Identity[^>]*?Version=")[0-9.]+(")',
              lambda m: m.group(1) + version + m.group(2), text, count=1, flags=re.S)
open(dst, "w", encoding="utf-8").write(text)
PY
mkdir -p "$STAGE/Assets"
cp "$APP/Assets/"*.png "$STAGE/Assets/"
MCF="$ROOT/vendor/mobile-config-firefox"
cp "$MCF/mobile-config-autoconfig.js" "$STAGE/mobile-config-autoconfig.js"
mkdir -p "$STAGE/mobile-config-firefox/themes" "$STAGE/browser/distribution"
cp -r "$MCF/modules/." "$STAGE/mobile-config-firefox/"
cp -r "$MCF/themes/." "$STAGE/mobile-config-firefox/themes/"
cp "$MCF/policies.json" "$STAGE/browser/distribution/policies.json"
# Our preferences. Gecko applies this directory reverse-alphabetically, so the
# alphabetically first file wins: "0-nemo.js" sorts before upstream's
# "00-gecko.js" ('-' < '0') and overrides it.
if [ -d "$ROOT/nemo/prefs" ]; then
  mkdir -p "$STAGE/browser/defaults/preferences"
  cat "$ROOT/nemo/prefs/"*.js > "$STAGE/browser/defaults/preferences/0-nemo.js"
  sed -i "s/@NEMO_VERSION@/$VERSION/g" "$STAGE/browser/defaults/preferences/0-nemo.js"
  echo "    nemo prefs staged"
fi
# Our chrome overrides (CSS/JS loaded by mobile-config-firefox), if any.
if [ -d "$ROOT/nemo/chrome" ]; then
  mkdir -p "$STAGE/mobile-config-firefox/nemo"
  cp -r "$ROOT/nemo/chrome/." "$STAGE/mobile-config-firefox/nemo/"
  echo "    nemo chrome staged"
fi

echo "=== resources.pri ==="
PRI="$OUT/pri"
mkdir -p "$PRI/Assets"
cp "$STAGE/AppxManifest.xml" "$PRI/" && cp "$STAGE/Assets/"* "$PRI/Assets/"
"$BIN/makepri.exe" createconfig /cf "$(w "$PRI/priconfig.xml")" /dq en-US /pv 10.0.0 /o > /dev/null
"$BIN/makepri.exe" new /pr "$(w "$PRI")" /cf "$(w "$PRI/priconfig.xml")" \
  /mn "$(w "$PRI/AppxManifest.xml")" /of "$(w "$STAGE/resources.pri")" /o > /dev/null
rm -rf "$PRI"

echo "=== api-set shims for the new Gecko.exe ==="
python "$(w "$ROOT/tools/gen-apiset-shims.py")" "$(w "$STAGE")" "$(w "$OUT/shims")" \
  "$(w "$CL")" "$(w "$LLVM/lld-link.exe")" "$(w "$SDK/Lib/$SDKV/um/arm")"

echo "=== pack ==="
PKG="$OUT/Nemo_${VERSION}_ARM.appx"
"$BIN/makeappx.exe" pack /d "$(w "$STAGE")" /p "$(w "$PKG")" /o /nv

echo "=== sign ==="
# Secrets set from PowerShell can carry CR/LF; strip them.
NEMO_PFX_PASSWORD="$(printf %s "$NEMO_PFX_PASSWORD" | tr -d '\r\n')"
printf %s "$NEMO_PFX_BASE64" | tr -d '\r\n ' | base64 -d > "$OUT/Nemo.pfx"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(w "$ROOT/tools/sign-appx.ps1")" \
  -Package "$(w "$PKG")" -Certificate "$(w "$OUT/Nemo.pfx")" \
  -Password "$NEMO_PFX_PASSWORD" -SdkBin "$(w "$BIN")"
powershell.exe -NoProfile -Command "
  \$c = New-Object System.Security.Cryptography.X509Certificates.X509Certificate2('$(w "$OUT/Nemo.pfx")', '$NEMO_PFX_PASSWORD');
  [IO.File]::WriteAllBytes('$(w "$OUT/Nemo.cer")', \$c.Export('Cert'))"
rm -f "$OUT/Nemo.pfx"
cp "$ROOT/nemo/INSTALL.txt" "$OUT/INSTALL.txt"
echo "$VERSION" > "$OUT/version.txt"
echo
echo "PACKAGE: $PKG ($(du -m "$PKG" | cut -f1) MB)"
