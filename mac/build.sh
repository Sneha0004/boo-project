#!/bin/zsh
# Builds Boo.app next to this script. Needs only the Xcode command line tools.
set -euo pipefail
cd "${0:A:h}"

app=build/Boo.app
rm -rf "$app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"

# Some Command Line Tools updates leave an old module.modulemap behind that clashes
# with bridging.modulemap ("redefinition of module 'SwiftBridging'"). Hide it from
# the compiler rather than touching system files.
flags=()
stale=/Library/Developer/CommandLineTools/usr/include/swift
if [[ "$(xcode-select -p)" == */CommandLineTools && -f $stale/module.modulemap && -f $stale/bridging.modulemap ]]; then
  : > build/empty.modulemap
  cat > build/overlay.yaml <<YAML
{ "version": 0, "case-sensitive": "false", "roots": [
  { "type": "directory", "name": "$stale", "contents": [
    { "type": "file", "name": "module.modulemap", "external-contents": "$PWD/build/empty.modulemap" } ] } ] }
YAML
  flags=(-vfsoverlay build/overlay.yaml -Xcc -ivfsoverlay -Xcc build/overlay.yaml)
fi

# Boo himself, his clothes, his menu and his messages are the same code as on Windows.
shared=(Core/boo.cpp ../windows/src/{ghost,renderer,sprites,wardrobe,box,courier,mailbox,json,update}.cpp)
parts=()
for arch in ${=ARCHS:-$(uname -m)}; do
  mkdir -p "build/$arch"
  target="$arch-apple-macos13.0"
  objects=()
  for file in $shared; do
    object="build/$arch/${file:t:r}.o"
    clang++ -std=c++20 -O2 -Wall -fno-exceptions -fno-rtti -target "$target" -c "$file" -o "$object" &
    objects+=("$object")
  done
  wait
  swiftc -O -whole-module-optimization $flags -target "$target" -import-objc-header Core/boo.h \
    Sources/*.swift $objects -lc++ -o "build/$arch/Boo"
  parts+=("build/$arch/Boo")
done
lipo -create $parts -output "$app/Contents/MacOS/Boo"
cp Resources/Info.plist "$app/Contents/"
version=$(sed -n 's/^constexpr int booVersion = \([0-9]*\);.*/\1/p' ../windows/src/update.h)
/usr/libexec/PlistBuddy -c "Set :CFBundleVersion $version" -c "Set :CFBundleShortVersionString $version" "$app/Contents/Info.plist"
cp Resources/Boo.icns "$app/Contents/Resources/"
xattr -cr "$app"
codesign --force --sign - "$app"
echo "Built $app"
