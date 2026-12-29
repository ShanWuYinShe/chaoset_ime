#!/usr/bin/env bash
# 在 Windows（MSYS/Git Bash + MSVC）原生编译并运行候选窗集成测试。
# 用法：bash shims/windows/tests/run_candidate_window_test.sh
# 说明：对 candidate_d2d.cpp 单文件预包含 ulw_hook.h 以捕获 UpdateLayeredWindow 提交的位图，
#       用于像素级断言（齿轮位置/间隙干净/外角透明）与 --dump 导出。
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
OUT="$ROOT/.workwork/win-candidate-test"
mkdir -p "$OUT"

cat > "$OUT/ulw_hook.h" <<'HOOKEOF'
#pragma once
#include <windows.h>
extern "C" BOOL __stdcall testCaptureULW(
    HWND hwnd, HDC hdcDst, POINT* pptDst, SIZE* psize, HDC hdcSrc, POINT* pptSrc,
    COLORREF crKey, BLENDFUNCTION* pblend, DWORD dwFlags);
#define UpdateLayeredWindow testCaptureULW
HOOKEOF

export MSYS2_ARG_CONV_EXCL="*"

COMMON_FLAGS="/nologo /std:c++17 /O2 /W4 /EHsc /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS"
INCLUDES="/Ishims/windows/src /Ishims/common/ipc"
LIBS="ole32.lib oleaut32.lib uuid.lib user32.lib kernel32.lib advapi32.lib gdi32.lib shell32.lib imm32.lib"
OTHER_SRCS="shims/windows/src/candidate_window.cpp shims/windows/src/candidate_window_gdi.cpp shims/windows/src/candidate_window_d2d.cpp shims/windows/src/theme.cpp shims/windows/src/winutil.cpp"

VCVARS=""
VSWHERE=""
if command -v vswhere.exe >/dev/null 2>&1; then
  VSWHERE="vswhere.exe"
elif [ -x "/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe" ]; then
  VSWHERE="/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe"
fi
if [ -n "$VSWHERE" ]; then
  VCVARS=$("$VSWHERE" -latest -products '*' -find "VC\\Auxiliary\\Build\\vcvars64.bat" | head -n 1 | tr -d '\r')
fi

if [ -z "$VCVARS" ] && command -v cl.exe >/dev/null 2>&1; then
  cd "$ROOT"
  cl.exe ${COMMON_FLAGS} ${INCLUDES} /c /Fo:"$OUT/candidate_d2d.obj" /FI"$OUT/ulw_hook.h" shims/windows/src/candidate_d2d.cpp
  cl.exe ${COMMON_FLAGS} ${INCLUDES} /Fo:"$OUT/" /Fe:"$OUT/candidate_window_test.exe" \
    shims/windows/tests/candidate_window_test.cpp ${OTHER_SRCS} "$OUT/candidate_d2d.obj" \
    /link ${LIBS}
else
  [ -n "$VCVARS" ] || { echo "错误：未找到 MSVC vcvars64.bat" >&2; exit 1; }
  VCVARS_WIN=$(cygpath -w "$VCVARS")
  OUT_WIN=$(cygpath -w "$OUT")
  ROOT_WIN=$(cygpath -w "$ROOT")
  BAT="$OUT/run_test.bat"
  cat > "$BAT" <<BATEOF
@echo off
call "${VCVARS_WIN}" >nul
if errorlevel 1 exit /b 1
cd /d "${ROOT_WIN}"
cl.exe ${COMMON_FLAGS} ${INCLUDES} /c /Fo:"${OUT_WIN}/candidate_d2d.obj" /FI"${OUT_WIN}\\ulw_hook.h" shims/windows/src/candidate_d2d.cpp
if errorlevel 1 exit /b 1
cl.exe ${COMMON_FLAGS} ${INCLUDES} /Fo:"${OUT_WIN}/" /Fe:"${OUT_WIN}/candidate_window_test.exe" shims/windows/tests/candidate_window_test.cpp ${OTHER_SRCS} "${OUT_WIN}/candidate_d2d.obj" /link ${LIBS}
if errorlevel 1 exit /b 1
BATEOF
  sed -i 's/$/\r/' "$BAT"
  cmd.exe /c "$(cygpath -w "$BAT")"
fi

"$OUT/candidate_window_test.exe"
