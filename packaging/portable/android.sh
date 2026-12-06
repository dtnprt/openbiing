# Called by build.sh: an APK made with the SDK's own tools (no Gradle). Needs ANDROID_HOME with a platform and
# build-tools, an NDK, CMake, Ninja and a JDK. Signed with a debug key kept in extracted/portable.
SDK=${ANDROID_HOME:-$HOME/Android/Sdk}
[ -d "$SDK/platforms" ] || SDK=$HOME/Android/Sdk
NDK=${ANDROID_NDK_HOME:-$(ls -d "$SDK"/ndk/* | sort -V | tail -1)}
BT=$(ls -d "$SDK"/build-tools/* | sort -V | tail -1)
JAR=$(ls -d "$SDK"/platforms/android-* | sort -V | tail -1)/android.jar
ABIS=${BIING_ABIS:-arm64-v8a x86_64}
A=$WORK/android
SRC=$PWD/packaging/portable/android
rm -rf "$A" && mkdir -p "$A/aar" "$A/classes" "$A/dex" "$A/apk"
unzip -q "$DL/SDL3-devel-$SDL_VERSION-android.zip" "SDL3-$SDL_VERSION.aar" -d "$A"
unzip -q "$A/SDL3-$SDL_VERSION.aar" -d "$A/aar"
# the SDK layout that the AAR's own CMake package expects
R=$A/sdk
mkdir -p "$R/lib/cmake/SDL3" "$R/include" "$R/share/java/SDL3"
cp "$A"/aar/cmake/* "$R/lib/cmake/SDL3/"
cp -r "$A/aar/prefab/modules/SDL3-Headers/include/." "$R/include/"
cp "$A/aar/classes.jar" "$R/share/java/SDL3/SDL3-$SDL_VERSION.jar"
for abi in $ABIS; do
    mkdir -p "$R/lib/$abi"
    cp "$A/aar/prefab/modules/SDL3-shared/libs/android.$abi/libSDL3.so" "$R/lib/$abi/"
    cp "$A/aar/prefab/modules/SDL3_test/libs/android.$abi/libSDL3_test.a" "$R/lib/$abi/"
done
for abi in $ABIS; do
    cmake -S engine -B "$A/build-$abi" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
        -DANDROID_ABI="$abi" -DANDROID_PLATFORM=android-24 -DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON \
        -DCMAKE_BUILD_TYPE=Release -DBIING_TESTS=OFF -DSDL3_DIR="$R/lib/cmake/SDL3" \
        -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=BOTH >"$A/cmake-$abi.log" || { cat "$A/cmake-$abi.log"; exit 1; }
    cmake --build "$A/build-$abi" --target biing
    mkdir -p "$A/apk/lib/$abi"
    "$NDK"/toolchains/llvm/prebuilt/*/bin/llvm-strip -o "$A/apk/lib/$abi/libmain.so" "$A/build-$abi/libmain.so"
    cp "$A/aar/prefab/modules/SDL3-shared/libs/android.$abi/libSDL3.so" "$A/apk/lib/$abi/"
done
javac -Xlint:-options --release 11 -d "$A/classes" -classpath "$JAR:$A/aar/classes.jar" \
    $(find "$SRC/java" -name '*.java')
"$BT/d8" --release --min-api 24 --lib "$JAR" --output "$A/dex" "$A/aar/classes.jar" $(find "$A/classes" -name '*.class')
"$BT/aapt2" link -o "$A/base.apk" -I "$JAR" --manifest "$SRC/AndroidManifest.xml"
cp "$A/dex/classes.dex" "$A/apk/"
mkdir -p "$A/apk/assets" && cp LICENSE packaging/portable/PLAYING.txt "$A/apk/assets/" && cp "$DL/SDL-LICENSE.txt" "$A/apk/assets/" && cp engine/third_party/tinysoundfont/LICENSE "$A/apk/assets/TINYSOUNDFONT-LICENSE.txt"
# native libraries stay uncompressed so that Android maps them straight from the package
python3 - "$A/base.apk" "$A/apk" <<'PY'
import os, sys, zipfile
apk, root = sys.argv[1:]
with zipfile.ZipFile(apk, "a") as z:
    for top, _, files in os.walk(root):
        for f in sorted(files):
            path = os.path.join(top, f)
            name = os.path.relpath(path, root)
            z.write(path, name, zipfile.ZIP_STORED if name.startswith("lib/") else zipfile.ZIP_DEFLATED)
PY
"$BT/zipalign" -f -P 16 4 "$A/base.apk" "$A/aligned.apk"
KEY=$WORK/android-debug.keystore
[ -f "$KEY" ] || keytool -genkeypair -keystore "$KEY" -storepass android -keypass android -alias biing \
    -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Biing portable debug" 2>/dev/null
"$BT/apksigner" sign --ks "$KEY" --ks-pass pass:android --out "$OUT/Biing-$VERSION-android.apk" "$A/aligned.apk"
rm -f "$OUT/Biing-$VERSION-android.apk.idsig"
