#!/bin/sh
# Build ANGLE (OpenGL ES over Metal) for iOS arm64 from Google's sources and copy libEGL / libGLESv2 into
# build-ios/angle/ for the app build. Run on a Mac with Xcode (and its command-line tools) installed.
# First run downloads depot_tools and the ANGLE checkout (a few GB; 20-60 min). Later runs rebuild only.
#
# usage: sh tools/ios/build_angle.sh [WORK_DIR]        (default WORK_DIR: ~/angle-ios)
#        ANGLE_REV=<git revision> sh tools/ios/build_angle.sh   (pin a revision; default: the checkout's HEAD)
set -e
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${1:-$HOME/angle-ios}"
OUT_NAME=ios-arm64-release
DEST="$REPO/build-ios/angle"

mkdir -p "$WORK"
cd "$WORK"
if [ ! -d depot_tools ]; then
  git clone https://chromium.googlesource.com/chromium/tools/depot_tools.git
fi
export PATH="$WORK/depot_tools:$PATH"
export DEPOT_TOOLS_UPDATE=0
# GitHub's Python is already installed; use it instead of requiring depot_tools' bootstrap.
export DEPOT_TOOLS_BOOTSTRAP_PYTHON3=0

if [ ! -d angle/.git ]; then
  mkdir -p angle
  (cd angle && fetch --nohooks angle)
fi
# make gclient fetch the iOS toolchain pieces as well
if ! grep -q "target_os" .gclient 2>/dev/null; then
  if [ -f angle/.gclient ]; then GCLIENT=angle/.gclient; else GCLIENT=.gclient; fi
  echo "target_os = ['ios', 'mac']" >> "$GCLIENT"
fi
cd angle
if [ -n "$ANGLE_REV" ]; then git fetch origin && git checkout "$ANGLE_REV"; fi
gclient sync -D

gn gen "out/$OUT_NAME" --args='
  target_os = "ios"
  target_cpu = "arm64"
  target_environment = "device"
  ios_deployment_target = "17.0"
  ios_enable_code_signing = false
  is_debug = false
  is_component_build = false
  symbol_level = 0
  angle_enable_metal = true
  angle_enable_gl = false
  angle_enable_vulkan = false
  angle_enable_swiftshader = false
  angle_enable_null = false
  angle_enable_d3d9 = false
  angle_enable_d3d11 = false
  angle_build_tests = false
  angle_enable_wgpu = false
'
ninja -C "out/$OUT_NAME" libEGL libGLESv2

mkdir -p "$DEST"
found=0
for lib in libEGL libGLESv2; do
  if [ -d "out/$OUT_NAME/$lib.framework" ]; then
    rm -rf "$DEST/$lib.framework"
    cp -R "out/$OUT_NAME/$lib.framework" "$DEST/"
    found=$((found + 1))
  fi
done
if [ "$found" -ne 2 ]; then
  echo "ANGLE did not produce libEGL.framework and libGLESv2.framework in out/$OUT_NAME."
  echo "Produced instead:"; ls "out/$OUT_NAME" | grep -E 'libEGL|libGLESv2' || true
  echo "See analysis/m14_ios.md (ANGLE section) for what to do."
  exit 1
fi
echo "ANGLE frameworks copied to $DEST:"
ls "$DEST"
lipo -info "$DEST/libGLESv2.framework/libGLESv2" || true
