#!/bin/zsh
# CastMeter macOS dmg 打包脚本
# 用法：packaging/macos/make_dmg.sh [版本号，默认 0.6.0]
# 前置：先完成 Release 构建（build/CastMeter_artefacts/Release/ 下有产物）
# 产物：dist/CastMeter-<版本>-macos.dmg（含 CastMeter.app 与 CastMeter.vst3，
#       拖拽安装链接指向 /Applications）
set -euo pipefail

VERSION="${1:-0.6.0}"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
RELEASE="$ROOT/build/CastMeter_artefacts/Release"
STAGING="$ROOT/dist/staging"
DMG="$ROOT/dist/CastMeter-$VERSION-macos.dmg"

APP="$RELEASE/Standalone/CastMeter.app"
VST3="$RELEASE/VST3/CastMeter.vst3"

[ -d "$APP" ] || { echo "缺少 $APP，请先构建 Release"; exit 1; }
[ -d "$VST3" ] || { echo "缺少 $VST3，请先构建 Release"; exit 1; }

rm -rf "$STAGING" "$DMG"
mkdir -p "$STAGING"

cp -R "$APP" "$STAGING/"
mkdir -p "$STAGING/VST3"
cp -R "$VST3" "$STAGING/VST3/"
ln -s /Applications "$STAGING/Applications"

hdiutil create -volname "CastMeter $VERSION" \
    -srcfolder "$STAGING" \
    -ov -format UDZO \
    "$DMG"

rm -rf "$STAGING"

# ad-hoc 签名：无 Apple Developer 账号时的替代方案。带 quarantine 的未签名 dmg
# 在 macOS 12.3+ 会被 Gatekeeper 拒绝挂载（提示“不支持”）；ad-hoc 签名可免部分
# 提示，但对外分发仍需 Developer ID + 公证才能彻底免检（见 docs/BUILD.md）。
codesign --sign - "$DMG"
echo "打包完成：$DMG"
echo "提示：对外分发前需 Developer ID 签名 + 公证（见 docs/BUILD.md 签名章节）"
