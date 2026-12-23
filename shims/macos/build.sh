#!/bin/sh
# 构建 macOS 输入法壳：编译 Swift 壳 + Rust daemon/CLI，组装 ChaosetIME.app。
set -e
cd "$(dirname "$0")"

mkdir -p build
ROOT=$(cd ../.. && pwd)

# ---- 输出架构：默认 universal（arm64 + x86_64）----
# 背景：CI 的 macos-latest 是 Apple Silicon runner，裸 swiftc/cargo build 只产出
# arm64，Intel Mac 用户装上会直接提示「无法打开」。因此默认同时构建两种架构
# 并用 lipo 合并；设 ARCHS=arm64 可只出单架构（本地快速迭代用）。
ARCHS=${ARCHS:-"arm64 x86_64"}
MIN_MACOS=15.0

# 版本号单一真源：由 Makefile 通过 VERSION 环境变量注入（tag 触发的 CI 用 tag
# 号，其余一律用 commit hash，见 scripts/version.sh）。直接跑 build.sh 时
# 自己调同一个脚本，不再回退到「最近一次发布的 tag」。
# 此前这里写死 0.1.0，与 tag 长期不符（2026-10-26 修复）。
if [ -z "${VERSION:-}" ]; then
  VERSION=$(sh "$ROOT/scripts/version.sh")
fi
export VERSION
# Rust 产物的版本注入：build.rs 读 CHAOSET_BUILD_VERSION / CHAOSET_VERSION_QUAD
# （PE 资源与 version 输出用；macOS 也保持一致口径）。Makefile 已 export 同名变量，
# 直接跑 build.sh 时在这里补齐。
export CHAOSET_BUILD_VERSION="$VERSION"
if [ -z "${CHAOSET_VERSION_QUAD:-}" ]; then
  CHAOSET_VERSION_QUAD=$(sh "$ROOT/scripts/version.sh" --quad)
fi
export CHAOSET_VERSION_QUAD
# 交叉编译 Swift 需要独立的模块缓存目录：默认缓存在部分环境不可写
# （沙盒 / 只读 HOME），统一放到 build/（已 gitignore）下且可复用。
MODCACHE="$ROOT/shims/macos/build/modulecache"
mkdir -p "$MODCACHE"

# 候选窗 Slint C++ 运行时（Slint-cpp 1.19.0）：Swift 壳通过 CandidateSlintBridge
# 承载 shims/settings/ui/candidate.slint 生成的 C++ 组件，替换旧 AppKit 手绘。
# 官方仅提供 Darwin-arm64 静态库；x86_64 桥接源码同构编译，链接时按 ARCHS 选择。
SLINT_CPP_VERSION=1.19.0
SLINT_CPP_DIR=build/slint-cpp
if [ ! -f "$SLINT_CPP_DIR/include/slint/slint.h" ]; then
  mkdir -p "$SLINT_CPP_DIR"
  curl -fsSL --retry 2 \
    "https://github.com/slint-ui/slint/releases/download/v$SLINT_CPP_VERSION/Slint-cpp-$SLINT_CPP_VERSION-Darwin-arm64.tar.gz" \
    -o "$SLINT_CPP_DIR/slint-cpp.tar.gz"
  tar -xzf "$SLINT_CPP_DIR/slint-cpp.tar.gz" -C "$SLINT_CPP_DIR" --strip-components=1
fi
test -f "$SLINT_CPP_DIR/include/slint/slint.h" || { echo "错误：Slint-cpp 运行时头文件缺失" >&2; exit 1; }

# Slint 统一设置中心（chaoset-settings）**必带**：原生 AppKit 设置窗已删除，
# 候选栏齿轮是 macOS 壳唯一的设置入口（见 src/SettingsLauncher.swift），缺了它
# 用户点齿轮只会看到「未找到统一设置中心」报错，不能再产出「静默回退旧窗口」的
# 安装包。与 Linux dist / Windows 安装包口径一致（三端同一个设置中心）。
# 构建顺序：先 make build-settings（产出 bin/chaoset-settings），再跑本脚本。
# 在跑重活之前先解析/签名，缺失时立刻失败（不要等几分钟构建完才报错）。
SETTINGS_BUILT=build/chaoset-settings
SETTINGS_SRC=""
for cand in "$ROOT/bin/chaoset-settings" "$ROOT/shims/settings/target/release/chaoset-settings"; do
  if [ -x "$cand" ]; then SETTINGS_SRC="$cand"; break; fi
done
if [ -z "$SETTINGS_SRC" ]; then
  echo "错误：未找到统一设置中心二进制（chaoset-settings）。" >&2
  echo "请先运行：make build-settings（产出 bin/chaoset-settings），再重新运行本脚本。" >&2
  exit 1
fi
cp "$SETTINGS_SRC" "$SETTINGS_BUILT"
chmod 755 "$SETTINGS_BUILT"
codesign --force -s - "$SETTINGS_BUILT"

# swift_universal <输出> <framework...> -- <源文件...>
swift_universal() {
  out=$1; shift
  fws=""
  while [ "$1" != "--" ]; do fws="$fws -framework $1"; shift; done
  shift
  rm -f "$out"
  for arch in $ARCHS; do
    case "$arch" in
      arm64)  target="arm64-apple-macos$MIN_MACOS" ;;
      x86_64) target="x86_64-apple-macos$MIN_MACOS" ;;
      *) echo "未知架构: $arch" >&2; return 1 ;;
    esac
    # 链接 C++ 桥接对象时同时链接 libc++（Slint 生成头依赖 std::*）。
    local extra_ld=""
    for arg in "$@"; do
      case "$arg" in
        *.o) extra_ld="-lc++" ;;
      esac
    done
    swiftc -O -module-cache-path "$MODCACHE" -target "$target" $fws "$@" $extra_ld -o "$out.$arch" || return 1
  done
  if [ $(echo $ARCHS | wc -w) -gt 1 ]; then
    lipo -create "$out".* -output "$out"
    rm -f "$out".arm64 "$out".x86_64
  else
    mv "$out.$ARCHS" "$out"
  fi
}

# rust_universal <输出> <cargo bin 名>
# Rust 组件（daemon/CLI）：分别构建两种架构再 lipo 合并。
# rustup 目标缺失时自动补装（CI 的 macos runner 首次构建 x86_64 需要）。
rust_universal() {
  out=$1; bin=$2
  rm -f "$out"
  for arch in $ARCHS; do
    case "$arch" in
      arm64)  rtarget=aarch64-apple-darwin ;;
      x86_64) rtarget=x86_64-apple-darwin ;;
      *) echo "未知架构: $arch" >&2; return 1 ;;
    esac
    rustup target add "$rtarget" >/dev/null 2>&1 || true
    (cd "$ROOT" && cargo build --release --bin "$bin" --target "$rtarget" --manifest-path crates/Cargo.toml) || return 1
    cp "$ROOT/crates/target/$rtarget/release/$bin" "$out.$arch" || return 1
  done
  if [ $(echo $ARCHS | wc -w) -gt 1 ]; then
    lipo -create "$out".* -output "$out"
    rm -f "$out".arm64 "$out".x86_64
  else
    mv "$out.$ARCHS" "$out"
  fi
}

echo "[1/5] 编译 Rust daemon 与 chaosetctl（架构: ${ARCHS}）..."
rust_universal "$ROOT/shims/macos/build/chaosetd" chaosetd
# chaoset-import 必须随输入法 app 一起安装：统一设置中心/壳导入词库时调它。
# 发行链已全部 Rust——chaosetctl 是唯一 CLI 二进制（argv[0] 为 chaoset-import
# 时分发 import 子命令），这里复制出 app 内真实文件名 chaoset-import（不用软链：
# app 内资源要 codesign，软链会让签名/等价性检查失真）。两个副本后续都要签名。
rust_universal "$ROOT/shims/macos/build/chaosetctl" chaosetctl
cp build/chaosetctl build/chaoset-import

# 发布用二进制词库（CSDB）：构建期把仓库 TSV 编译成二进制随包分发，daemon 启动
# 直接加载（比 TSV 快 1.4–1.7x）；用户导入词库后按 mtime 自动重建缓存。
echo "[1.5/5] 编译发布词库（TSV → CSDB 二进制）..."
(cd "$ROOT" && cargo build --release --bin dictc --manifest-path crates/Cargo.toml) || exit 1
"$ROOT/crates/target/release/dictc" "$ROOT/data/dict_common.tsv" "$ROOT/shims/macos/build/dict_common.bin"
# 统一设置中心（chaoset-settings）的读写全部经 multicall CLI chaosetctl：
# bridge 的 find_chaoset_bin 优先看设置中心可执行文件同目录，两者必须一起随包，
# 否则设置中心每个控件都会报「执行 chaosetctl 失败」（Windows/Linux 发行包同口径）。
# chaosetctl 已在上面与 daemon 一起构建；chaoset-import 是它的副本。
# 先给 build 产物做 ad-hoc 签名，再拷进 app；这样“build/ 与 app 内资源逐字节
# 相同”的等价性测试仍有意义（app 签名只签主程序，不再改嵌套资源）。
codesign --force -s - build/chaosetd build/chaoset-import build/chaosetctl
echo "[2/5] 编译 Swift 输入法壳与验证工具..."
APP=build/ChaosetIME.app
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS"
# 候选窗 Slint-cpp 桥接（candidate.h 由 shims/settings/build.rs 随仓库生成）。
for arch in $ARCHS; do
  case "$arch" in
    arm64)  carch="arm64" ;;
    x86_64) carch="x86_64" ;;
    *) echo "未知架构: $arch" >&2; exit 1 ;;
  esac
  if [ "$arch" = "arm64" ]; then
    clang++ -O2 -std=c++20 -arch "$carch" -mmacosx-version-min=$MIN_MACOS \
      -I"$SLINT_CPP_DIR/include/slint" -I"$SLINT_CPP_DIR/include" -I../settings/generated \
      -c src/CandidateSlintBridge.cpp -o "build/CandidateSlintBridge.$arch.o"
  else
    clang++ -O2 -std=c++20 -arch "$carch" -mmacosx-version-min=$MIN_MACOS \
      -c src/CandidateSlintStub.cpp -o "build/CandidateSlintBridge.$arch.o"
  fi
done
cp "build/CandidateSlintBridge.arm64.o" build/CandidateSlintBridge.o
# Slint C++ 官方 Darwin 1.19.0 运行时只有 arm64；因此主壳分步构建：
#   - arm64：完整 Swift + Slint C++ 桥接 + libslint_cpp.dylib
#   - x86_64：相同 Swift 壳但不含 Slint C++ 桥接对象/库
# 两片 lipo 合成 universal，满足架构自检；Intel Mac 的候选窗由原生回退渲染。
SLINT_CPP_LIB="$SLINT_CPP_DIR/lib/libslint_cpp.dylib"
rm -f "$APP/Contents/MacOS/ChaosetIME"
swiftc -O -module-cache-path "$MODCACHE" -target "arm64-apple-macos$MIN_MACOS" \
  -framework InputMethodKit -framework AppKit \
  src/*.swift build/CandidateSlintBridge.o "$SLINT_CPP_LIB" -lc++ \
  -o "$APP/Contents/MacOS/ChaosetIME.arm64"
swiftc -O -module-cache-path "$MODCACHE" -target "x86_64-apple-macos$MIN_MACOS" \
  -framework InputMethodKit -framework AppKit src/*.swift build/CandidateSlintBridge.x86_64.o \
  -o "$APP/Contents/MacOS/ChaosetIME.x86_64"
lipo -create "$APP/Contents/MacOS/ChaosetIME.arm64" "$APP/Contents/MacOS/ChaosetIME.x86_64" \
  -output "$APP/Contents/MacOS/ChaosetIME"
rm -f "$APP/Contents/MacOS/ChaosetIME.arm64" "$APP/Contents/MacOS/ChaosetIME.x86_64"
# Slint C++ 动态库随 ChaosetIME.app 安装并 ad-hoc 签名，确保 arm64 IMK 进程能 dlopen。
mkdir -p "$APP/Contents/Frameworks"
cp "$SLINT_CPP_LIB" "$APP/Contents/Frameworks/"
install_name_tool -change "@rpath/libslint_cpp.dylib" \
  "@executable_path/../Frameworks/libslint_cpp.dylib" "$APP/Contents/MacOS/ChaosetIME" || true
codesign --force -s - "$APP/Contents/Frameworks/libslint_cpp.dylib"
# README 的两步核验都用这两个工具，随构建一起产出：
#   tis   —— 注册/枚举 TIS 输入源（判断系统是否收录本输入法）
#   smoke —— 与 daemon 的 IPC 全链路自检（需要先跑起 daemon）
swift_universal build/tis Carbon -- tools/tis.swift
# 2026-11-06 架构拆分：EngineClient 的 socket 传输已移到 DaemonTransport.swift，
# smoke 只编这两个文件即覆盖「IPC 全链路」（不依赖 UI）。
swift_universal build/smoke InputMethodKit AppKit -- smoke/main.swift src/EngineClient.swift src/DaemonTransport.swift
#   icon-size —— 对比系统设置/菜单栏**实际渲染**的输入源图标尺寸是否与系统原生一致
#                （icon.tiff 的像素尺寸 ≠ 系统显示尺寸；见 README「图标要求」）
rm -f build/icon-size
for arch in $ARCHS; do
  case "$arch" in
    arm64)  carch="arm64" ;;
    x86_64) carch="x86_64" ;;
    *) echo "未知架构: $arch" >&2; exit 1 ;;
  esac
  clang -O2 -arch "$carch" -framework Foundation -framework AppKit tools/icon-size.m -o "build/icon-size.$arch"
done
if [ $(echo $ARCHS | wc -w) -gt 1 ]; then
  lipo -create build/icon-size.* -output build/icon-size && rm -f build/icon-size.arm64 build/icon-size.x86_64
else
  mv "build/icon-size.$ARCHS" build/icon-size
fi

echo "[3/5] 生成图标（本家徽标，不复用第三方素材）..."
mkdir -p build/Resources
# 清掉上一版遗留的资源：旧版曾生成 menu/palette/icon2/pdf 等文件，
# 残留在目录里会让人误以为仍是当前图标（也避免被打进 setup.app）。
rm -rf build/Resources/ChaosetIME.iconset build/Resources/ChaosetIME-menu.tiff \
       build/Resources/ChaosetIME-input.tiff build/Resources/ChaosetIME-hud.tiff \
       build/Resources/ChaosetIME-palette.tiff build/Resources/ChaosetIME-icon2.tiff \
       build/Resources/ChaosetIME.pdf
swift tools/make-icon.swift build/Resources
iconutil -c icns build/Resources/ChaosetIME.iconset -o build/Resources/ChaosetIME.icns

echo "[4/5] 组装 app bundle..."
mkdir -p "$APP/Contents/Resources"
cp build/Resources/ChaosetIME.icns \
   build/Resources/ChaosetIME-input.tiff "$APP/Contents/Resources/"

# Info.plist 必须声明 ComponentInputModeDict（输入模式），TIS 才会把本壳
# 枚举为可添加的输入源。除该字典外，以下三组键对齐同目录下可正常枚举的
# 第三方输入法（2026-10-06 以官方 Squirrel 1.1.2 为对照取证）：
#   ① **CFBundleIdentifier 必须含内层 ".inputmethod." 段**——即 inputmethod
#      前后都还有别的段（如 im.rime.inputmethod.Squirrel），仅以 inputmethod
#      结尾不生效。2026-10-21 本机（macOS 15.8.1）登录复验：以
#      "…chaoset.inputmethod" 结尾的 bundle 重启登录后仍不被 TIS 收录；
#      同目录 ad-hoc 签名的 Squirrel 1.1.2 可正常收录。依据：
#      TextInputSources.h 的 InputSourceID 推导规则（"ends in .inputmethod."）、
#      rdar://21376022（结尾写法实测无效）、SO 8960016。
#   ② 输入源 ID 与 CFBundleIdentifier 一致（bundle 与顶层 TISInputSourceID
#      相同，输入模式为其加 .Hans 后缀）；
#   ③ 图标键与 Xcode 样板键（CFBundleIconFile/…、LSMinimumSystemVersion、
#      CFBundleSupportedPlatforms、CFBundleSignature、LSBackgroundOnly、
#      TICapsLockLanguageSwitchCapable、InputMethodServerDelegateClass）。
cat > "$APP/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleDevelopmentRegion</key>
	<string>en</string>
	<key>CFBundleExecutable</key>
	<string>ChaosetIME</string>
	<key>CFBundleIconFile</key>
	<string>ChaosetIME.icns</string>
	<key>CFBundleIconName</key>
	<string>ChaosetIME</string>
	<key>CFBundleIdentifier</key>
	<string>ime.chaoset.inputmethod.ChaosetIME</string>
	<key>CFBundleInfoDictionaryVersion</key>
	<string>6.0</string>
	<key>CFBundleName</key>
	<string>ChaosetIME</string>
	<key>CFBundlePackageType</key>
	<string>APPL</string>
	<key>CFBundleShortVersionString</key>
	<string>$VERSION</string>
	<key>CFBundleSignature</key>
	<string>????</string>
	<key>CFBundleSupportedPlatforms</key>
	<array>
		<string>MacOSX</string>
	</array>
	<key>CFBundleVersion</key>
	<string>1</string>
	<key>LSBackgroundOnly</key>
	<false/>
	<key>LSMinimumSystemVersion</key>
	<string>15.0</string>
	<key>LSUIElement</key>
	<true/>
	<key>NSPrincipalClass</key>
	<string>NSApplication</string>
	<key>InputMethodConnectionName</key>
	<string>ime.chaoset.inputmethod.ChaosetIME_Connection</string>
	<key>InputMethodServerControllerClass</key>
	<string>ChaosetController</string>
	<key>InputMethodServerDelegateClass</key>
	<string>ChaosetController</string>
	<key>TICapsLockLanguageSwitchCapable</key>
	<true/>
	<key>TISParticipatesInTouchBar</key>
	<true/>
	<key>TISIconIsTemplate</key>
	<true/>
	<key>TISIconLabels</key>
	<dict>
		<key>Primary</key>
		<string>C</string>
	</dict>
	<key>tsInputMethodIconFileKey</key>
	<string>ChaosetIME-input.tiff</string>
	<key>tsInputMethodAlternateIconFileKey</key>
	<string>ChaosetIME-input.tiff</string>
	<key>TISInputSourceID</key>
	<string>ime.chaoset.inputmethod.ChaosetIME</string>
	<key>ComponentInputModeDict</key>
	<dict>
		<key>tsInputModeListKey</key>
		<dict>
			<key>ime.chaoset.inputmethod.ChaosetIME.Pinyin</key>
			<dict>
				<key>TISIconIsTemplate</key>
				<true/>
				<key>TISIconLabels</key>
				<dict>
					<key>Primary</key>
					<string>C</string>
				</dict>
				<key>TISInputSourceID</key>
				<string>ime.chaoset.inputmethod.ChaosetIME.Pinyin</string>
				<key>TISIntendedLanguage</key>
				<string>zh-Hans</string>
				<key>tsInputModeCharacterRepertoireKey</key>
				<array>
					<string>Hans</string>
				</array>
				<key>tsInputModeDefaultStateKey</key>
				<true/>
				<key>tsInputModeIsVisibleKey</key>
				<true/>
				<key>tsInputModeKeyEquivalentModifiersKey</key>
				<integer>4608</integer>
				<key>tsInputModeMenuIconFileKey</key>
				<string>ChaosetIME-input.tiff</string>
				<key>tsInputModeAlternateMenuIconFileKey</key>
				<string>ChaosetIME-input.tiff</string>
				<key>tsInputModePaletteIconFileKey</key>
				<string>ChaosetIME-input.tiff</string>
				<key>tsInputModePrimaryInScriptKey</key>
				<true/>
				<key>tsInputModeScriptKey</key>
				<string>smUnicodeScript</string>
			</dict>
		</dict>
		<key>tsVisibleInputModeOrderedArrayKey</key>
		<array>
			<string>ime.chaoset.inputmethod.ChaosetIME.Pinyin</string>
		</array>
	</dict>
</dict>
</plist>
PLIST
printf 'APPL????' > "$APP/Contents/PkgInfo"

# 输入源显示名走 bundle 的本地化 InfoPlist.strings（对照 Squirrel 的
# InfoPlist.xcstrings：除 CFBundleDisplayName 外，还按输入源 ID 逐模式
# 命名）。
# 定名「Chaoset」：项目名是 chaos + set（混沌 + 集合），不是 chao + set，
# 故中英文统一用专名 Chaoset，不做「超集」这类音译（2026-10-22 用户确认）。
NAME_ZH="Chaoset"
NAME_EN="Chaoset"
for spec in "en:$NAME_EN" "zh-Hans:$NAME_ZH" "zh_CN:$NAME_ZH"; do
  lang="${spec%%:*}"
  name="${spec#*:}"
  dir="$APP/Contents/Resources/$lang.lproj"
  mkdir -p "$dir"
  cat > "$dir/InfoPlist.strings" <<STR
"CFBundleDisplayName" = "$name";
"CFBundleName" = "$name";
"ime.chaoset.inputmethod.ChaosetIME" = "$name";
"ime.chaoset.inputmethod.ChaosetIME.Hans" = "$name";
"ime.chaoset.inputmethod.ChaosetIME.Pinyin" = "$name";
STR
done
plutil -lint "$APP/Contents/Resources/"*/InfoPlist.strings

plutil -lint "$APP/Contents/Info.plist"

# 输入法的运行组件全部装进 ChaosetIME.app 自身：daemon、导入工具、设置中心
# 依赖的 CLI、种子词库。此前 daemon 被单独拷到 Application Support，导致 app
# 版本与 daemon 版本可能漂移，也给用户留下“输入法为什么散落好几处”的困惑。
cp build/chaosetd build/chaoset-import build/chaosetctl ../../data/dict_common.tsv \
   build/dict_common.bin \
   "$APP/Contents/Resources/"
chmod 755 "$APP/Contents/Resources/chaosetd" "$APP/Contents/Resources/chaoset-import" \
          "$APP/Contents/Resources/chaosetctl"

# 数据许可链：词库数据 CC BY-SA 4.0 / 方案 B Apache-2.0 / Unihan；
# 随 app 携带 NOTICE 与许可正文，用户无需回仓库查看。
cp ../../LICENSE ../../data/NOTICE.md "$APP/Contents/Resources/"
rm -rf "$APP/Contents/Resources/licenses"
cp -R ../../data/licenses "$APP/Contents/Resources/licenses"

# 统一设置中心打包为独立的 ChaosetSettings.app：它是 GUI app，必须有
# Info.plist 与品牌图标，否则 Finder/Dock 只会显示通用可执行文件图标。
# 直接 exec 其 Contents/MacOS/chaoset-settings 时 NSBundle 会自动识别外层
# app bundle（拿 Info.plist / 图标 / CFBundleName），所以启动器不需要改启动方式。
SETTINGS_APP="$APP/Contents/Resources/ChaosetSettings.app"
rm -rf "$SETTINGS_APP"
mkdir -p "$SETTINGS_APP/Contents/MacOS" "$SETTINGS_APP/Contents/Resources"
cp "$SETTINGS_BUILT" "$SETTINGS_APP/Contents/MacOS/chaoset-settings"
chmod 755 "$SETTINGS_APP/Contents/MacOS/chaoset-settings"
cp build/Resources/ChaosetIME.icns "$SETTINGS_APP/Contents/Resources/ChaosetSettings.icns"
cat > "$SETTINGS_APP/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleDevelopmentRegion</key>
	<string>zh-Hans</string>
	<key>CFBundleDisplayName</key>
	<string>Chaoset 设置</string>
	<key>CFBundleExecutable</key>
	<string>chaoset-settings</string>
	<key>CFBundleIconFile</key>
	<string>ChaosetSettings</string>
	<key>CFBundleIdentifier</key>
	<string>ime.chaoset.settings</string>
	<key>CFBundleInfoDictionaryVersion</key>
	<string>6.0</string>
	<key>CFBundleName</key>
	<string>ChaosetSettings</string>
	<key>CFBundlePackageType</key>
	<string>APPL</string>
	<key>CFBundleShortVersionString</key>
	<string>$VERSION</string>
	<key>CFBundleVersion</key>
	<string>$VERSION</string>
	<key>LSMinimumSystemVersion</key>
	<string>11.0</string>
	<key>NSHighResolutionCapable</key>
	<true/>
	<key>NSPrincipalClass</key>
	<string>NSApplication</string>
</dict>
</plist>
PLIST
plutil -lint "$SETTINGS_APP/Contents/Info.plist" >/dev/null
codesign --force -s - "$SETTINGS_APP/Contents/MacOS/chaoset-settings"
codesign --force -s - "$SETTINGS_APP"
codesign --force -s - "$APP"

echo "[5/5] 组装图形化安装/设置 app（Chaoset.app）..."
# 面向不用命令行的用户：双击即可安装/更新、导入词库、看状态。
# 随包携带输入法壳、daemon、导入工具与内置常用词库，全部操作在 app 内完成。
SETUP=build/ChaosetSetup.app
rm -rf "$SETUP"
mkdir -p "$SETUP/Contents/MacOS" "$SETUP/Contents/Resources/zh-Hans.lproj"
swift_universal "$SETUP/Contents/MacOS/ChaosetSetup" AppKit Carbon UniformTypeIdentifiers -- setup/main.swift
# Setup.app 只负责安装/导入/状态；输入法运行组件与种子词库全部在
# ChaosetIME.embedded 里，不再在 Setup.app 顶层重复一份 daemon/导入工具。
cp -R "$APP" "$SETUP/Contents/Resources/ChaosetIME.embedded"
# 验证工具仍随安装器携带，供 --verify / 状态自检使用（不是输入法运行时组件）。
cp build/tis build/smoke "$SETUP/Contents/Resources/"
cp build/Resources/ChaosetIME.icns "$SETUP/Contents/Resources/"
cat > "$SETUP/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleDevelopmentRegion</key>
	<string>zh-Hans</string>
	<key>CFBundleDisplayName</key>
	<string>Chaoset</string>
	<key>CFBundleExecutable</key>
	<string>ChaosetSetup</string>
	<key>CFBundleIconFile</key>
	<string>ChaosetIME</string>
	<key>CFBundleIdentifier</key>
	<string>ime.chaoset.setup</string>
	<key>CFBundleInfoDictionaryVersion</key>
	<string>6.0</string>
	<key>CFBundleName</key>
	<string>ChaosetSetup</string>
	<key>CFBundlePackageType</key>
	<string>APPL</string>
	<key>CFBundleShortVersionString</key>
	<string>$VERSION</string>
	<key>CFBundleVersion</key>
	<string>1</string>
	<key>LSMinimumSystemVersion</key>
	<string>15.0</string>
	<key>NSHighResolutionCapable</key>
	<true/>
	<key>NSPrincipalClass</key>
	<string>NSApplication</string>
</dict>
</plist>
PLIST
cat > "$SETUP/Contents/Resources/zh-Hans.lproj/InfoPlist.strings" <<'STR'
"CFBundleDisplayName" = "Chaoset 安装与设置";
"CFBundleName" = "Chaoset";
STR
printf 'APPL????' > "$SETUP/Contents/PkgInfo"
plutil -lint "$SETUP/Contents/Info.plist" "$SETUP/Contents/Resources/zh-Hans.lproj/InfoPlist.strings"
codesign --force -s - "$SETUP"

echo "已生成 $(pwd)/${APP}（自带 daemon/导入工具/设置中心与 chaosetctl/种子词库）与 $(pwd)/${SETUP}"
