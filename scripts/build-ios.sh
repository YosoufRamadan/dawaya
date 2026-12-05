#!/bin/sh
# Builds the iPhone app on a Mac (Xcode needed) and packs it as an UNSIGNED .ipa.
# Install it with your Apple ID using Sideloadly or AltStore, or open build/ios/MedReminder.xcodeproj
# in Xcode, pick your team under Signing, and run it on the iPhone.
#
# Usage: scripts/build-ios.sh [Qt folder that holds macos/ and ios/]   (default ~/Qt/6.12.1)
set -e

QT=${1:-$HOME/Qt/6.12.1}
SRC=$(cd "$(dirname "$0")/.." && pwd)
BUILD="$SRC/build/ios"

cmake -S "$SRC" -B "$BUILD" -G Xcode \
    -DCMAKE_TOOLCHAIN_FILE="$QT/ios/lib/cmake/Qt6/qt.toolchain.cmake" \
    -DQT_HOST_PATH="$QT/macos" \
    -DQT_HOST_PATH_CMAKE_DIR="$QT/macos/lib/cmake" \
    -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED=NO

# -target (not -scheme): CMake doesn't always write Xcode schemes.
xcodebuild -project "$BUILD/MedReminder.xcodeproj" -target MedReminder -configuration Release \
    -sdk iphoneos \
    CODE_SIGNING_ALLOWED=NO CODE_SIGNING_REQUIRED=NO CODE_SIGN_IDENTITY="" build

APP=$(find "$BUILD" -maxdepth 4 -type d -path "*Release-iphoneos/MedReminder.app" | head -1)
rm -rf "$BUILD/Payload"
mkdir "$BUILD/Payload"
cp -R "$APP" "$BUILD/Payload/"
rm -f "$SRC/build/Dawaya-unsigned.ipa"
(cd "$BUILD" && zip -qry "$SRC/build/Dawaya-unsigned.ipa" Payload)
echo "Built: $SRC/build/Dawaya-unsigned.ipa"
