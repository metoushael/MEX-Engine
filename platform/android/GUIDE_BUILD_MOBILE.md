# Guide de build mobile — MEX (APK Android)

Ce guide explique comment transformer **MEX, le moteur de jeu multiplateforme**, en une
**application Android installable sur téléphone** : une vraie **version moteur mobile (APK)**.

Le résultat est `mex-jeu.apk` : un paquet Android qui contient
- le **moteur MEX** compilé pour Android (`libmain.so`, via CMake + NDK),
- **SDL2** Android (`libSDL2.so`),
- l'**activité SDL** Java (`MexActivity`),
- **un jeu démo embarqué** (`assets/jeu.pck`) qui démarre au lancement,
- les ressources (icône, manifeste).

Une fois installé, l'app **ouvre le moteur et joue immédiatement** (le démo embarqué),
ce qui prouve que MEX est une application mobile fonctionnelle — pas seulement un éditeur PC.

> Le build n'utilise **pas Gradle**. Il s'appuie sur **CMake + Android NDK** pour le code natif,
> **javac + d8** pour le Java, et **aapt2** pour le paquet. C'est plus direct et plus léger.

---

## 1. Prérequis

Vous avez besoin des éléments suivants sur votre machine de build.

### 1.1 Outils de base
| Outil | Pour quoi | Notes |
|---|---|---|
| **JDK 11 ou 17** | `javac` (Java de l'activité SDL) | **Évitez le JDK 21** : son `javac` produit des classes que l'outil `d8` des build-tools 34.0.0 refuse. Utilisez un JDK 11/17, ou des build-tools plus récents. |
| **CMake** (3.20+) | Build du code natif MEX | Le `cmake` du système suffit. |
| **Ninja** | Générateur de build CMake | `cmake -G Ninja`. |
| **zip** | Assemblage final du APK | Dans les outils de base. |

### 1.2 SDK Android (`ANDROID_HOME`)
Téléchargez la **Android Command-line Tools** puis installez :
- **Plateforme** : `platforms;android-34`
- **Build-tools** : `build-tools;34.0.0` (ou `35.0.0`)

Vérification :
```bash
ls "$ANDROID_HOME/platforms/android-34/android.jar"
ls "$ANDROID_HOME/build-tools/34.0.0/aapt2"
```

### 1.3 NDK Android (`ANDROID_NDK_HOME`)
Installez le **Android NDK r25 ou plus récent** (LTS recommandé : r25c ou r26).
Il fournit le `android.toolchain.cmake` utilisé par CMake.

Vérification :
```bash
ls "$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake"
```

### 1.4 Variables d'environnement
```bash
export ANDROID_HOME=/chemin/du/sdk-android
export ANDROID_NDK_HOME=/chemin/du/ndk
# Optionnel : compilateur Java personnalisé
# export MEX_JAVAC=/chemin/javac-jdk17/bin/javac
```

> Ces variables sont **obligatoires** : le script de build les réclame et s'arrête sinon.

---

## 2. Structure du code Android

```
platform/android/
├── AndroidManifest.xml      # Manifeste : package org.metoushela.mex.modele, activité MEX
├── java/org/metoushela/mex/
│   └── MexActivity.java     # extends SDLActivity ; charge SDL2 + main
├── res/                     # Icône (mipmap-*), styles
├── construire_modele.sh     # Le script de build (voir §3)
└── demo/                    # Jeu démo embarqué dans le APK
    ├── project.mex          # Projet MEX du démo
    ├── scene.scn            # Scène racine
    ├── scene.mx             # Script du démo (fond, titre, bouton, balle animée)
    └── jeu.pck              # Archive du démo (générée par « mex --pack »)
```

**Point d'entrée Android** : `MexActivity.java` (`extends SDLActivity`) charge `libSDL2.so`
puis `libmain.so`. C'est SDL qui appelle `SDL_main()`, qui lance `Main::run({"mex-jeu"})`.

---

## 3. Build du APK (méthode 1 — script complet)

Le script `platform/android/construire_modele.sh` fait tout :

```bash
# Variables d'environnement
export ANDROID_HOME=/chemin/sdk-android
export ANDROID_NDK_HOME=/chemin/ndk

# Lancer le build
./platform/android/construire_modele.sh

# Résultat :
#   <dossier>/mex-jeu.apk
```

**Emploi complet** :
```bash
platform/android/construire_modele.sh [dossier de travail] [ABI...]
# Par défaut : dossier = build/android, ABIs = arm64-v8a armeabi-v7a x86_64
```

Ce que le script fait :
1. **Code natif** : pour chaque ABI (`arm64-v8a`, `armeabi-v7a`, `x86_64`), CMake + NDK
   compile `libmain.so` (le moteur) et `libSDL2.so` (SDL).
2. **Java** : `javac` compile l'activité SDL + `MexActivity` ; `d8` les transforme en
   `classes.dex` (min API 24).
3. **Ressources** : `aapt2` lie le manifeste + les ressources → `base.apk`.
4. **Assemblage** : le repère de version (`assets/mex-modele.txt`) est ajouté **sans
   compression** ; le **jeu démo** (`assets/jeu.pck`) et les librairies sont ajoutés.
5. Résultat : **`mex-jeu.apk`**.

### Choix des ABIs
- **`arm64-v8a`** : téléphones modernes (la majorité). **À garder en priorité.**
- **`armeabi-v7a`** : anciens appareils 32-bit.
- **`x86_64`** : émulateurs.

Pour un build plus rapide (seulement les téléphones récents) :
```bash
./platform/android/construire_modele.sh build/android arm64-v8a
```

---

## 4. Regénération du jeu démo (`jeu.pck`)

Le `jeu.pck` (archive du démo embarqué) est **livré pré-généré** dans
`platform/android/demo/jeu.pck`. Si vous modifiez le démo, regénérez-le :

```bash
# Avec le moteur PC déjà build (build/bin/mex)
./build/bin/mex --pack platform/android/demo platform/android/demo/jeu.pck
```

Le moteur affiche :
```
Archive du jeu : platform/android/demo/jeu.pck (3 fichiers, 4 Ko).
```

Le script de build **recopie automatiquement** ce `jeu.pck` dans `assets/jeu.pck` du APK.

> **Pourquoi un jeu démo ?** Sans `assets/jeu.pck`, le moteur Android affiche
> « Archive du jeu absente du paquet (assets/jeu.pck) » et quitte. Avec le démo embarqué,
> l'app démarre le moteur et joue immédiatement — MEX est donc une app mobile fonctionnelle
> dès l'installation.

---

## 5. Signage du APK (obligatoire pour l'installation)

Un APK **non signé** ne s'installe pas sur un appareil (erreur d'installation). Signez-le.

### 5.1 Créer une clé de signature
```bash
keytool -genkeypair -v \
  -keystore mex-mobile.keystore \
  -alias mex \
  -keyalg RSA -keysize 2048 \
  -validity 10000 \
  -storepass motdepasse -keypass motdepasse \
  -dname "CN=MEX, OU=MEX, O=MEX, L=, ST=, C=FR"
```

### 5.2 Signer avec `apksigner` (build-tools)
```bash
"$ANDROID_HOME/build-tools/34.0.0/apksigner" \
  sign \
  --ks mex-mobile.keystore \
  --ks-pass pass:motdepasse \
  --key-pass pass:motdepasse \
  --out mex-jeu-signed.apk \
  mex-jeu.apk
```

### 5.3 Vérifier la signature
```bash
"$ANDROID_HOME/build-tools/34.0.0/apksigner" verify --verbose mex-jeu-signed.apk
```

> **Pour publier sur le Play Store**, utilisez une clé de publication dédiée et
> gardez-en une sauvegarde sécurisée.

---

## 6. Installation sur un téléphone

### 6.1 Activer les sources non connues
Sur le téléphone : **Paramètres → Security → Installer des applications inconnues** →
autoriser le navigateur de fichiers utilisé.

### 6.2 Transférer et installer
```bash
# Transférer le APK signé sur le téléphone (USB, réseau, etc.)
adb push mex-jeu-signed.apk /sdcard/
# Ou, sans adb : ouvrir le APK sur le téléphone

# Installer via adb
adb install mex-jeu-signed.apk
```

### 6.3 Lancer l'app
L'icône **MEX** apparaît dans le lanceur. En cliquant :
- l'activité SDL démarre,
- `SDL_main()` appelle le moteur,
- `Main::run` extrait `assets/jeu.pck` vers le stockage interne,
- **le jeu démo démarre** (fond, titre « MEX », bouton, balle animée).

> L'app lance le moteur **proprement** : plus d'erreur « Archive du jeu absente ».

---

## 7. Vérification du APK

Inspectez le contenu du APK pour confirmer la présence des éléments essentiels :

```bash
unzip -l mex-jeu.apk
```

Vous devriez y voir :
- `classes.dex` — code Java (activité SDL + MexActivity),
- `lib/arm64-v8a/libmain.so` — **le moteur MEX**,
- `lib/arm64-v8a/libSDL2.so` — SDL2,
- `assets/jeu.pck` — **le jeu démo**,
- `AndroidManifest.xml`, ressources (icône).

---

## 8. Dépannage

| Symptôme | Cause / Solution |
|---|---|
| `ANDROID_HOME`/`ANDROID_NDK_HOME` non reconnu | Variables non exportées. Relancer le shell puis les définir. |
| `android.jar introuvable` | Plateforme `android-34` non installée : `sdkmanager "platforms;android-34"`. |
| `aapt2 introuvable` | Build-tools non installés : `sdkmanager "build-tools;34.0.0"`. |
| `d8` échoue sur les classes Java | JDK 21 trop récent. Utiliser un JDK 11/17 (`MEX_JAVAC`). |
| `non-fast-forward` / erreur git | Hors contexte (le build n'utilise pas git). |
| L'app affiche « Archive du jeu absente » | `assets/jeu.pck` absent du APK. Vérifier que `platform/android/demo/jeu.pck` existe et relancer le script. |
| L'app installe mais ne s'ouvre pas | APK **non signé**. Signer (§5) avant d'installer. |
| Crash au lancement sur un ABI | L'ABI n'a pas été compilé. Ajouter l'ABI au script (§3). |

---

## 9. Résumé des commandes clés

```bash
# 0. Variables
export ANDROID_HOME=/chemin/sdk-android
export ANDROID_NDK_HOME=/chemin/ndk

# 1. (si vous modifiez le démo) regénération du jeu démo
./build/bin/mex --pack platform/android/demo platform/android/demo/jeu.pck

# 2. Build du APK
./platform/android/construire_modele.sh

# 3. Signage
keytool -genkeypair -v -keystore mex-mobile.keystore -alias mex \
  -keyalg RSA -keysize 2048 -validity 10000 -storepass *** -keypass *** \
  -dname "CN=MEX, OU=MEX, O=MEX, L=, ST=, C=FR"
"$ANDROID_HOME/build-tools/34.0.0/apksigner" sign --ks mex-mobile.keystore \
  --ks-pass pass:*** --key-pass pass:*** --out mex-jeu-signed.apk mex-jeu.apk

# 4. Installation
adb install mex-jeu-signed.apk
```

---

*MEX — moteur de jeu multiplateforme : PC, et désormais mobile (APK).*
