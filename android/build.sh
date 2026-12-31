#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail
cd "$(dirname "$0")/.."
tools="${ANDROID_HOME:?Set ANDROID_HOME}/build-tools/36.0.0"
jar="$ANDROID_HOME/platforms/android-36/android.jar"
code=${VERSION_CODE:-2}
repo=${GITHUB_REPOSITORY:-yggdrAI/aether-browser}
[[ -z $repo || $repo =~ ^[A-Za-z0-9-]+/[A-Za-z0-9_.-]+$ ]] || exit 2
[[ $code =~ ^[1-9][0-9]{0,8}$ ]] || exit 2
mkdir -p build/android dist
out=$(mktemp -d "$PWD/build/android/tmp.XXXXXXXX")
trap 'rm -rf "$out"' EXIT
mkdir -p "$out"/{res/drawable-xxxhdpi,assets,classes}
cp -r android/res/* "$out/res/"
cp LICENSE resources/LUCIDE-LICENSE "$out/assets/"
printf '%s' "$repo" > "$out/assets/repository"
icons="$out/res/drawable-xxxhdpi"
rsvg-convert -w 192 resources/aether-browser.svg > "$icons/aether.png"
for name in arrow-left arrow-right plus ellipsis shield-check shield-off rotate-cw search; do
    sed 's/currentColor/#e6e1fa/g' "resources/icons/$name.svg" | rsvg-convert -w 96 > "$icons/${name//-/_}.png"
done
"$tools/aapt2" compile --dir "$out/res" -o "$out/res.zip"
"$tools/aapt2" link -I "$jar" --manifest android/AndroidManifest.xml --java "$out" \
    --version-code "$code" --version-name "0.3.$code" -A "$out/assets" -o "$out/base.apk" "$out/res.zip"
javac --release 11 -d "$out/tests" android/src/Queries.java android/tests/Checks.java
java -ea -cp "$out/tests" org.aether.browser.Checks
javac -encoding UTF-8 --release 11 -classpath "$jar" -d "$out/classes" "$out/org/aether/browser/R.java" android/src/*.java
"$tools/d8" --min-api 28 --lib "$jar" --output "$out" "$out"/classes/org/aether/browser/*.class
(cd "$out" && jar uf base.apk classes.dex)
"$tools/zipalign" -f 4 "$out/base.apk" "$out/aligned.apk"
if [[ ${1:-} == --check ]]; then
    "$tools/zipalign" -c 4 "$out/aligned.apk"
    "$tools/aapt" dump badging "$out/aligned.apk" > "$out/badging"
    grep -F "package: name='org.aether.browser' versionCode='$code'" "$out/badging"
    exit 0
fi
if [[ -z ${KEYSTORE:-} ]]; then
    [[ -z ${CI:-} ]] || exit 1
    umask 077
    KEYSTORE=android/.signing/aether.p12
    if [[ ! -e $KEYSTORE && ! -e android/.signing/password ]]; then
        mkdir -p android/.signing
        openssl rand -hex 32 > android/.signing/password
        keytool -genkeypair -keystore "$KEYSTORE" -storepass:file android/.signing/password \
            -alias aether -keyalg RSA -keysize 3072 -validity 12000 -dname 'CN=AETHER Android'
    fi
    export STORE_PASSWORD=$(cat android/.signing/password)
fi
apk="dist/AETHER-$code.apk"
"$tools/apksigner" sign --ks "$KEYSTORE" --ks-pass env:STORE_PASSWORD --out "$apk" "$out/aligned.apk"
"$tools/apksigner" verify --verbose --print-certs "$apk"
echo "$apk"
