#!/bin/bash
# Construit le modèle d'export Android de MEX : « mex-jeu.apk », un paquet Android non signé
# qui contient le moteur (libmain.so), SDL2 (libSDL2.so) et l'activité Java de SDL. À l'export,
# l'éditeur y ajoute le jeu (assets/jeu.pck), son nom, son icône, sa version, puis le signe :
# aucun outil Android n'est nécessaire sur l'ordinateur de la personne qui exporte.
#
# Aucun Gradle ici : CMake + NDK pour le code natif, javac + d8 pour le Java, aapt2 pour le paquet.
#
# Il faut : un JDK (11 ou 17), CMake, Ninja, zip, et
#   ANDROID_HOME      le SDK Android, avec « platforms;android-34 » et « build-tools;34.0.0 »
#   ANDROID_NDK_HOME  le NDK (r25 ou plus récent)
#
# Le compilateur Java peut être choisi avec MEX_JAVAC (chemin de javac). À savoir : les classes
# produites par le javac du JDK 21 font échouer l'outil d8 des build-tools 34.0.0 ; prenez le
# javac d'un JDK 11 ou 17, ou des build-tools plus récents (MEX_ANDROID_BUILD_TOOLS=35.0.0).
#
# Emploi :  platform/android/construire_modele.sh [dossier de travail] [ABI...]
#           (par défaut : build/android, arm64-v8a armeabi-v7a x86_64)
# Résultat : <dossier de travail>/mex-jeu.apk
set -e
RACINE="$(cd "$(dirname "$0")/../.." && pwd)"
TRAVAIL="${1:-$RACINE/build/android}"
shift || true
ABIS="${*:-arm64-v8a armeabi-v7a x86_64}"
: "${ANDROID_HOME:?Indiquez ANDROID_HOME (dossier du SDK Android)}"
: "${ANDROID_NDK_HOME:?Indiquez ANDROID_NDK_HOME (dossier du NDK)}"
PLATEFORME="${MEX_ANDROID_PLATFORM:-android-34}"
OUTILS="$ANDROID_HOME/build-tools/${MEX_ANDROID_BUILD_TOOLS:-34.0.0}"
JAR="$ANDROID_HOME/platforms/$PLATEFORME/android.jar"
[ -f "$JAR" ] || { echo "android.jar introuvable : $JAR"; exit 1; }
[ -x "$OUTILS/aapt2" ] || { echo "aapt2 introuvable dans : $OUTILS"; exit 1; }
VERSION="${MEX_VERSION:-$(sed -n 's/^project(mex VERSION \([0-9.]*\).*/\1/p' "$RACINE/CMakeLists.txt" | head -1)}"
mkdir -p "$TRAVAIL"
PAQUET="$TRAVAIL/paquet"
rm -rf "$PAQUET" "$TRAVAIL/classes" "$TRAVAIL/res.zip" "$TRAVAIL/base.apk"
mkdir -p "$PAQUET/assets" "$TRAVAIL/classes"

# 1. Code natif : une compilation par architecture.
SDL_SRC=""
for ABI in $ABIS; do
	echo "=== Moteur pour $ABI ==="
	cmake -S "$RACINE" -B "$TRAVAIL/$ABI" -G Ninja \
		-DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
		-DANDROID_ABI="$ABI" -DANDROID_PLATFORM=android-24 -DANDROID_STL=c++_static \
		-DCMAKE_BUILD_TYPE=Release -DMEX_VERSION="$VERSION" > "$TRAVAIL/cmake-$ABI.log"
	cmake --build "$TRAVAIL/$ABI" --target mex
	mkdir -p "$PAQUET/lib/$ABI"
	cp "$(find "$TRAVAIL/$ABI" -name libmain.so | head -1)" "$PAQUET/lib/$ABI/libmain.so"
	cp "$(find "$TRAVAIL/$ABI" -name libSDL2.so | head -1)" "$PAQUET/lib/$ABI/libSDL2.so"
	"$ANDROID_NDK_HOME"/toolchains/llvm/prebuilt/*/bin/llvm-strip --strip-unneeded "$PAQUET/lib/$ABI/"*.so
	SDL_SRC="$TRAVAIL/$ABI/_deps/mex_sdl2-src"
done

# 2. Java : l'activité de SDL (livrée avec ses sources) et celle de MEX.
echo "=== Java ==="
"${MEX_JAVAC:-javac}" -encoding UTF-8 -nowarn -source 8 -target 8 -Xlint:-options -cp "$JAR" -d "$TRAVAIL/classes" \
	"$SDL_SRC"/android-project/app/src/main/java/org/libsdl/app/*.java \
	"$RACINE"/platform/android/java/org/metoushela/mex/*.java
"$OUTILS/d8" --release --min-api 24 --lib "$JAR" --output "$PAQUET" $(find "$TRAVAIL/classes" -name '*.class')

# 3. Ressources : icône de MEX (platform/android/res/mipmap-*, remplacée à l'export par celle
#    du jeu) et manifeste.
echo "=== Paquet ==="
RES="$TRAVAIL/res"
rm -rf "$RES"
cp -r "$RACINE/platform/android/res" "$RES"
"$OUTILS/aapt2" compile --dir "$RES" -o "$TRAVAIL/res.zip"
"$OUTILS/aapt2" link -o "$TRAVAIL/base.apk" -I "$JAR" --manifest "$RACINE/platform/android/AndroidManifest.xml" \
	--min-sdk-version 24 --target-sdk-version 34 --version-code 1 "$TRAVAIL/res.zip"

# 4. Assemblage. Le repère de version est rangé sans compression : l'éditeur le lit pour
#    refuser un modèle d'une autre version de MEX.
printf 'MEX-MODELE-VERSION:%s;\n' "$VERSION" > "$PAQUET/assets/mex-modele.txt"

# 4b. Jeu démo embarqué. Le modèle Android doit être une app installable qui lance le moteur
#     au démarrage : il embarque donc un jeu démo (assets/jeu.pck) généré par
#     « mex --pack platform/android/demo jeu.pck ». Sans archive, le moteur afficherait une
#     erreur et quitterait ; avec ce démo, l'app démarre et joue immédiatement.
#     Ce jeu.pck est livré pré-généré avec le moteur ; il est recopié ici tel quel.
DEMO="$RACINE/platform/android/demo/jeu.pck"
if [ -f "$DEMO" ]; then
	cp "$DEMO" "$PAQUET/assets/jeu.pck"
	echo "Jeu démo embarqué : assets/jeu.pck ($(du -h "$DEMO" | cut -f1))"
else
	echo "ATTENTION : jeu démo absent ($DEMO). Le moteur démarrera mais affichera"
	echo "  « Archive du jeu absente du paquet (assets/jeu.pck) » et quittera."
	echo "  Générez-le : mex --pack platform/android/demo platform/android/demo/jeu.pck"
fi

cp "$TRAVAIL/base.apk" "$TRAVAIL/mex-jeu.apk"
(cd "$PAQUET" && zip -q -0 "$TRAVAIL/mex-jeu.apk" assets/mex-modele.txt && zip -q -9 -r "$TRAVAIL/mex-jeu.apk" classes.dex lib assets/jeu.pck)
echo "Modèle Android de MEX $VERSION : $TRAVAIL/mex-jeu.apk ($(du -h "$TRAVAIL/mex-jeu.apk" | cut -f1))"
