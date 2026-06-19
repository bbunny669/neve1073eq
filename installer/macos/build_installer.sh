#!/bin/bash
set -e
PLUGIN_NAME="Neve 1073 EQ"
VERSION="1.0.0"
PROJECT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD_DIR="$PROJECT_DIR/build"
ARTIFACTS="$BUILD_DIR/Neve1073EQ_artefacts/Release"
OUTPUT="$PROJECT_DIR/installer/macos/output"
PKG_ROOT="$PROJECT_DIR/installer/macos/pkg_root"

echo "→ Building plugin..."
cd "$BUILD_DIR"
cmake --build . --config Release -j$(sysctl -n hw.logicalcpu)

echo "→ Preparing package..."
rm -rf "$PKG_ROOT" "$OUTPUT"
mkdir -p "$OUTPUT"
mkdir -p "$PKG_ROOT/Library/Audio/Plug-Ins/VST3"
mkdir -p "$PKG_ROOT/Library/Audio/Plug-Ins/Components"
cp -r "$ARTIFACTS/VST3/${PLUGIN_NAME}.vst3"    "$PKG_ROOT/Library/Audio/Plug-Ins/VST3/"
cp -r "$ARTIFACTS/AU/${PLUGIN_NAME}.component" "$PKG_ROOT/Library/Audio/Plug-Ins/Components/"

echo "→ Signing..."
codesign --force --deep --sign - "$PKG_ROOT/Library/Audio/Plug-Ins/VST3/${PLUGIN_NAME}.vst3" 2>/dev/null || true
codesign --force --deep --sign - "$PKG_ROOT/Library/Audio/Plug-Ins/Components/${PLUGIN_NAME}.component" 2>/dev/null || true

echo "→ Building .pkg..."
pkgbuild \
    --root "$PKG_ROOT" \
    --identifier "com.sorinaudio.neve1073eq" \
    --version "$VERSION" \
    --install-location "/" \
    "$OUTPUT/${PLUGIN_NAME// /_}_v${VERSION}_macOS.pkg"

echo ""
echo "=== Done! ==="
echo "→ $OUTPUT/${PLUGIN_NAME// /_}_v${VERSION}_macOS.pkg"
