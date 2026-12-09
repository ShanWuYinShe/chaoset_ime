#!/bin/sh
# chaoset Linux 安装脚本（ibus engine）。
#
# 设置界面唯一实现是 Slint 统一设置中心 chaoset-settings（安装到 /usr/bin）；
# ibus-setup 的 <setup> 入口 /usr/share/chaoset/chaoset-setup 只是它的启动器。
#
# 用法：解包后在本目录执行
#   sudo ./install.sh            # 安装（词库装到 /usr/share/chaoset）
#   sudo ./install.sh --uninstall  # 卸载
#
# 装完需要重启 ibus-daemon（脚本会尝试自动做），再在
# 「设置 → 键盘 → 输入源」里添加 Chaoset Pinyin。
set -e
cd "$(dirname "$0")"

PREFIX_BIN=/usr/bin
PREFIX_SHARE=/usr/share/chaoset
COMPONENT_DIR=/usr/share/ibus/component
ICON_ROOT=/usr/share/icons
APPLICATIONS_DIR=/usr/share/applications

uninstall() {
  echo "==> 卸载 chaoset"
  rm -f "$PREFIX_BIN/chaosetctl" "$PREFIX_BIN/chaoset" "$PREFIX_BIN/chaosetd" \
        "$PREFIX_BIN/chaoset-cli" "$PREFIX_BIN/chaoset-import" \
        "$PREFIX_BIN/chaoset-userdict" "$PREFIX_BIN/chaoset-engine" \
        "$PREFIX_BIN/chaoset-settings"
  # 清理旧版遗留的 /usr/local/bin 符号链接；新版只装 /usr/bin，避免两份 PATH 命中。
  rm -f /usr/local/bin/chaosetctl /usr/local/bin/chaoset /usr/local/bin/chaosetd \
        /usr/local/bin/chaoset-cli /usr/local/bin/chaoset-import \
        /usr/local/bin/chaoset-userdict /usr/local/bin/chaoset-engine
  rm -f "$COMPONENT_DIR/chaoset.xml"
  rm -f "$APPLICATIONS_DIR/chaoset-settings.desktop"
  rm -rf "$PREFIX_SHARE"
  # 设置启动器随 PREFIX_SHARE 目录一起删除（chaoset-setup 在其下；
  # 统一设置中心 chaoset-settings 在 /usr/bin，上面已单独删除）
  # 图标按 hicolor 目录逐个删（不整目录删，避免误删系统图标）
  find "$ICON_ROOT/hicolor" -path '*apps/chaoset.*' -delete 2>/dev/null || true
  echo "==> 已卸载。重启 ibus-daemon 生效：ibus restart"
}

restart_ibus() {
  # ibus 在用户会话里；root 下 ibus 命令通常不可用，给出明确提示即可。
  if command -v ibus >/dev/null 2>&1; then
    ibus restart >/dev/null 2>&1 && echo "==> 已重启 ibus-daemon" || true
  fi
}

if [ "$1" = "--uninstall" ]; then
  uninstall
  exit 0
fi

if [ "$(id -u)" -ne 0 ]; then
  echo "需要 root 权限安装到系统目录，请用 sudo 运行：sudo ./install.sh" >&2
  exit 1
fi

# 设置唯一实现是 Slint 统一设置中心（chaoset-settings）：随包缺失时设置入口
# 直接不可用，必须视为安装包不完整（安装器不做任何「找不到就开旧窗」的回退）。
if [ ! -x bin/chaoset-settings ]; then
  echo "错误：包内缺少统一设置中心 bin/chaoset-settings，安装包不完整" >&2
  exit 1
fi

# 词库是必需的：缺了引擎会在启动时直接退出（ibus 里表现为打不出字）。
if [ ! -f data/dict.tsv ]; then
  echo "错误：包内缺少词库 data/dict.tsv，安装包不完整" >&2
  exit 1
fi

# 设置启动器（ibus-setup 的 <setup> 入口）：只 exec chaoset-settings，不含 UI、
# 不链接 GTK。缺失时「首选项」按约定报错退出，而不是静默无响应。
if [ ! -x setup/chaoset-setup ]; then
  echo "错误：包内缺少设置启动器 setup/chaoset-setup，安装包不完整" >&2
  exit 1
fi

# 必须先建目录再 install：deb 安装时 dpkg 会创建 /usr/share/chaoset，但
# tar.gz 安装（sudo ./install.sh）没有任何东西保证该目录存在。历史上本段
# 排在 install -d 之前，导致**所有 tar.gz 用户安装即失败**（v0.2.15/v0.2.16
# 两次 release 都挂在这里），保留此注释防止回归。
echo "==> 安装设置启动器到 $PREFIX_SHARE"
install -d "$PREFIX_SHARE"
install -m755 setup/chaoset-setup "$PREFIX_SHARE/chaoset-setup"

echo "==> 安装二进制到 $PREFIX_BIN"
install -d "$PREFIX_BIN"
install -d "$PREFIX_SHARE"
cp -d bin/* "$PREFIX_BIN/"

echo "==> 安装词库到 $PREFIX_SHARE"
install -d "$PREFIX_SHARE"
install -m 0644 data/dict.tsv "$PREFIX_SHARE/dict.tsv"
install -m 0644 data/dict.bin "$PREFIX_SHARE/dict.bin"  # 发布用二进制词库（daemon 缓存）

# 数据许可链：词库数据 CC BY-SA 4.0 / 方案 B Apache-2.0 / Unihan；缺一份都算
# 安装包不完整（发行包必须能脱离仓库读到 NOTICE 与许可正文）。
echo "==> 安装数据许可与署名到 $PREFIX_SHARE"
for f in NOTICE.md CC-BY-SA-4.0.txt UNICODE.txt APACHE-2.0.txt; do
  if [ ! -f "$f" ]; then
    echo "错误：包内缺少数据许可文件 ${f}，安装包不完整" >&2
    exit 1
  fi
  install -m 0644 "$f" "$PREFIX_SHARE/$f"
done

echo "==> 安装 ibus 组件描述到 $COMPONENT_DIR"
install -d "$COMPONENT_DIR"
install -m 0644 component/chaoset.xml "$COMPONENT_DIR/chaoset.xml"

if [ -d icons/hicolor ]; then
  echo "==> 安装图标"
  cp -r icons/hicolor "$ICON_ROOT/" 2>/dev/null || true
  command -v gtk-update-icon-cache >/dev/null 2>&1 && \
    gtk-update-icon-cache -f -t "$ICON_ROOT/hicolor" >/dev/null 2>&1 || true
fi
# 桌面入口：应用菜单/启动器里以品牌图标显示「Chaoset 设置」（此前只能从
# ibus-setup 首选项进入，应用菜单里没有入口也没有图标）。
if [ -f chaoset-settings.desktop ]; then
  echo "==> 安装桌面入口"
  install -d "$APPLICATIONS_DIR"
  install -m644 chaoset-settings.desktop "$APPLICATIONS_DIR/chaoset-settings.desktop"
  command -v update-desktop-database >/dev/null 2>&1 && \
    update-desktop-database "$APPLICATIONS_DIR" >/dev/null 2>&1 || true
fi

# 冒烟自检：按 ibus 的方式（无 cwd 依赖）拉起引擎一次，确认词库能找到。
# 这一步是必须的——2026-10-25 的发行缺陷正是「装完引擎起不来」，
# 若只装不验，用户会在 ibus 里看到输入法却打不出任何字。
echo "==> 自检：确认引擎能找到词库"
if ! ( cd / && timeout 5 chaoset-engine --ibus >/tmp/chaoset-selfcheck.log 2>&1 || true ); then
  : # timeout 杀掉后台常驻进程属正常
fi
if grep -q '打开词库.*失败' /tmp/chaoset-selfcheck.log 2>/dev/null; then
  echo "错误：引擎找不到词库，安装不完整。日志：" >&2
  cat /tmp/chaoset-selfcheck.log >&2
  exit 1
fi
echo "    引擎自检通过"

restart_ibus
echo
echo "==> 安装完成。请在「设置 → 键盘 → 输入源」里添加 Chaoset Pinyin。"
echo "    如列表里没有，请注销重登或执行：ibus restart"
echo "    卸载：sudo ./install.sh --uninstall"
