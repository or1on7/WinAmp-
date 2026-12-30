# WinAmp#

Lecteur audio multiplateforme **Windows et Linux**, avec une interface compacte originale inspirée des lecteurs WinAmp. Le projet utilise **C++20**, **Qt 6**, **libVLC** pour la lecture et **FFmpeg** pour l’analyse des médias. Les builds **Windows et Linux sont validés** ; macOS n’est pas une cible du projet.

> WinAmp# est un projet indépendant, non affilié à WinAmp. Son thème et son icône sont originaux.

## Fonctionnalités du MVP

- Lecture de fichiers locaux et de flux HTTP/HTTPS/RTSP/RTMP via libVLC.
- Bouton **Play / Pause** à deux états, boutons `<<` et `>>` pour changer de titre, stop et reprise en fin de liste.
- Barre de progression cliquable et glissable pour se déplacer directement dans la piste, y compris pendant l’ouverture et les seeks asynchrones, temps écoulé, durée et volume.
- Playlist avec ajout, suppression, double-clic pour lire et dédoublonnage des sources.
- Import et export M3U/M3U8.
- Bouton **URL** pour ajouter des flux HTTP, HTTPS, RTSP et RTMP.
- Combo box URL éditable avec les 20 derniers liens, dédoublonnés et conservés après redémarrage.
- Titres et artistes YouTube récupérés via le service public oEmbed, sans cookies, et affichés au-dessus de l’URL.
- Lecture YouTube avec yt-dlp officiel et Deno : le flux est résolu à chaque lecture avec le cookie fourni par l’utilisateur, puis lu par libVLC.
- Métadonnées titre/artiste/album, durée, fréquence et canaux analysées par FFmpeg dans des workers.
- Égaliseur libVLC à dix bandes, préamplification et dix presets : Plat, Rock, Pop, Jazz, Classique, Voix, Headphones, Hall, Live et Techno.
- Sauvegarde du volume, de l’égaliseur, du répertoire, de la géométrie et de l’historique URL dans `QSettings`.
- Thème sombre original, icône SVG et raccourcis clavier.

Limites assumées du MVP : pas de vidéo, de visualiseur FFT, de moteur de skins externes, de lecture sans transition ou de packages installateurs finalisés. La lecture YouTube nécessite yt-dlp, Deno et un cookie de session valide ; elle peut échouer si la session expire ou si YouTube bloque la requête. Aucun CAPTCHA ni mécanisme de contournement anti-robot n’est implémenté.

## Statut multiplateforme

| Plateforme | État actuel | Prochaine étape |
|---|---|---|
| Linux x86_64 | Builds GCC/Clang et tests CTest validés | Packaging natif et Wayland natif |
| Windows | Build MSYS2 et tests CTest validés | Packaging natif à finaliser |

Podman sous Windows produit uniquement un binaire Linux. Windows est compilé sur un runner natif. Les chemins `/src`, le lanceur X11/PulseAudio et les assets yt-dlp/Deno Linux x86_64 sont des éléments propres au conteneur, à isoler du cœur portable.

Les workflows Ubuntu et Windows installent les dépendances avant configuration : paquets `apt` sous Ubuntu, MSYS2 UCRT64 et SDK VLC 3.0.24 sous Windows, avec un module `FindLibVLC` dédié. Les runs Ubuntu et Windows sont validés. **La matrice CI est limitée à Ubuntu et Windows, conformément au périmètre du projet.**

La conception détaillée, les abstractions de plateforme et la feuille de route sont dans [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md).

## Prérequis

### Build conteneurisé sous Linux

- Podman 4 ou plus récent, configuré en mode rootless.
- Une connexion réseau pour télécharger l’image Ubuntu 24.04 et les paquets au premier build.

Sur Debian/Ubuntu/Linux Mint :

```bash
sudo apt-get update
sudo apt-get install -y podman
podman info
```

Sous Windows, Podman Desktop exécute des conteneurs **Linux**. Il permet donc de produire le build Linux, pas le binaire natif Windows. Windows utilise des builds natifs ou des runners CI dédiés.

## Compiler et tester avec Podman

Le chemin contient `#` : il faut le quoter dans le shell.

```bash
cd '/home/pierre/projets/WinAmp#'
./scripts/podman-build.sh
```

Le script :

1. construit l’image `winampsharp-dev:local` depuis `container/Containerfile` ;
2. monte le projet dans `/src` avec l’UID de l’utilisateur ;
3. configure CMake avec Ninja dans `build/` ;
4. compile l’application et les tests ;
5. exécute tous les tests avec affichage des échecs.

Pour un build Release :

```bash
BUILD_TYPE=Release ./scripts/podman-build.sh
```

Pour reconstruire sans recréer l’image après une première installation :

```bash
SKIP_IMAGE_BUILD=1 ./scripts/podman-build.sh
```

L’exécutable est produit dans `build/winampsharp`. Les fichiers de build restent dans le projet et sont exclus par `.gitignore`.

### Shell de développement

```bash
./scripts/podman-shell.sh
```

Le conteneur contient le compilateur C++20, CMake, Ninja, GDB, Git, ccache, Qt 6, libVLC, les plugins VLC de base avec leur cache généré par `vlc-cache-gen`, les bibliothèques FFmpeg, ainsi que les binaires officiels yt-dlp 2026.12.12 et Deno 2.9.10 pour Linux x86_64, vérifiés par SHA-256. L’image utilise le compte non root `ubuntu` fourni par Ubuntu 24.04 ; `--userns=keep-id` conserve l’UID de l’utilisateur et évite de créer des fichiers appartenant à root sur l’hôte.

## Lancer le MVP sous Linux

Après le build, depuis la racine du projet :

```bash
./run.sh

# Commande équivalente :
./scripts/podman-run.sh
```

**Ne lancez pas `build/winampsharp` directement sur l’hôte** : ce binaire dynamique attend les bibliothèques Qt 6, libVLC et FFmpeg installées dans le conteneur. `run.sh` démarre précisément ce conteneur avec les bibliothèques et les montages graphique/audio nécessaires.

Ce lanceur attend une session **X11 ou XWayland** (`DISPLAY`). Il transmet l’affichage, le socket PulseAudio/PipeWire-Pulse lorsqu’il est disponible et `/dev/snd`. Il utilise `--security-opt label=disable` pour les sockets graphiques ; à n’utiliser que pour ce conteneur de développement local.

### Accès aux fichiers de l’hôte

Par défaut, `run.sh` monte `$HOME` **au même chemin dans le conteneur et en lecture seule**. Les boutons **Ajouter** et **Ouvrir M3U** peuvent donc parcourir les fichiers de l’hôte, et les chemins restent identiques pour libVLC, FFmpeg et les playlists M3U.

Pour exposer un autre dossier, par exemple un disque amovible :

```bash
WINAMPSHARP_HOST_DIRECTORY=/media/pierre/MonDisque ./run.sh
```

L’export M3U utilise `/src` (le projet sur l’hôte) lorsque le montage hôte est en lecture seule. Pour autoriser également l’écriture dans le dossier exposé :

```bash
WINAMPSHARP_ALLOW_HOST_WRITE=1 ./run.sh
```

**Sécurité :** le mode écriture donne à l’application conteneurisée accès à tous les fichiers du dossier monté. Ne l’activer que pour un conteneur de développement de confiance.

### Lecture YouTube avec une session utilisateur

Pour utiliser un cookie exporté depuis ton navigateur :

```bash
chmod 600 /chemin/vers/cookies.txt
WINAMPSHARP_YOUTUBE_COOKIES=/chemin/vers/cookies.txt ./run.sh
```

Si le fichier s’appelle `build/youtube-cookies.txt` ou `youtube-cookies.txt` à la racine du projet, il est détecté automatiquement et un simple `./run.sh` suffit. La variable `WINAMPSHARP_YOUTUBE_COOKIES` reste nécessaire pour tout autre emplacement.

Le fichier original n’est pas modifié. `run.sh` en crée une copie temporaire avec des permissions `600` dans le répertoire d’exécution du conteneur, nécessaire car yt-dlp réécrit les cookies à la fermeture. Cette copie est supprimée à la fin de la session et n’est jamais incluse dans l’image. Le fichier original doit rester personnel et ne jamais être commité ; les noms de fichiers de cookies courants sont exclus par `.gitignore`. L’URL YouTube d’origine est conservée dans la playlist et dans les exports M3U, tandis qu’un nouveau flux temporaire est résolu à chaque lecture.

Sans cookie configuré, les URL directes fonctionnent toujours, mais la résolution YouTube affiche une demande de configuration. Une session expirée ou un blocage YouTube peut également empêcher la lecture ; l’application ne tente pas de contourner ces protections.

Si le son ou l’affichage est refusé par la configuration de la machine, lancer le binaire dans un environnement natif contenant les mêmes dépendances est préférable. Le conteneur de build ne cherche pas à virtualiser une session desktop complète.

## Build natif

Avec Qt 6, CMake, Ninja, pkg-config, libVLC et les développeurs FFmpeg installés, sous Linux. `FindLibVLC` est désormais disponible pour Linux et le SDK Windows ; un module `FindFFmpeg` natif reste à ajouter pour les environnements sans `pkg-config`, notamment certains builds MSVC, selon [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) :

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

Sous Linux Debian/Ubuntu, les paquets principaux sont :

```text
build-essential cmake ninja-build pkg-config qt6-base-dev
libvlc-bin libvlc-dev libvlccore-dev vlc-plugin-base
libavformat-dev libavcodec-dev libavutil-dev
libswresample-dev libswscale-dev
```

## Artefacts GitHub Actions

Après les tests, le workflow multiplateforme produit et publie :

| Cible | Artefact | Contenu |
|---|---|---|
| Linux x86_64 GCC | `WinAmpSharp-Linux-x86_64.AppImage` | `AppRun`, exécutable, bibliothèques, plugins Qt/VLC et outils yt-dlp/Deno |
| Windows x86_64 | `WinAmpSharp-Windows-x86_64.zip` | Exécutable, DLL, plugins Qt/VLC, `WinAmpSharp.bat` et outils yt-dlp/Deno |

Les scripts `packaging/linux/build-appimage.sh` et `packaging/windows/build-zip.sh` assemblent les dépendances par fermeture `ldd` et vérifient les outils officiels par SHA-256. `AppRun` et `WinAmpSharp.bat` isolent aussi `QT_QPA_PLATFORM_PLUGIN_PATH` pour éviter les conflits avec les plugins Qt de l’hôte ; le paquet Linux inclut les plugins xcb et Wayland, la configuration Fontconfig et les pilotes EGL/DRI avec leurs dépendances. Les artefacts sont publiés avec `actions/upload-artifact@v7.0.2` pour sept jours. L’AppImage n’est produite que par le job GCC pour éviter les doublons. macOS reste hors du périmètre.

## Utilisation

- **Ctrl+O** : ajouter des fichiers.
- **Double-clic** sur une ligne : lire le titre.
- **Espace** : lecture/pause ; la reprise conserve la position atteinte dans le morceau.
- **Del** : retirer la sélection.
- **Ctrl+Shift+O** : importer une playlist M3U.
- **Ctrl+S** : exporter la playlist M3U.
- **Ctrl+Q** : quitter.

Le bouton **URL**, placé après **Supprimer**, et le menu **Fichier → Ajouter un flux…** acceptent les URL HTTP, HTTPS, RTSP et RTMP. Le bouton ouvre une combo box éditable contenant les 20 derniers liens, du plus récent au plus ancien. Sous Podman, `WINAMPSHARP_SETTINGS_DIR=/src/build` place les paramètres dans le `build/` de l’hôte : l’historique est donc proposé au prochain démarrage. Ce répertoire est ignoré par Git et peut contenir des URL privées.

Pour YouTube, le titre officiel et l’artiste sont récupérés via oEmbed puis affichés dans **Lecture en cours**, au-dessus de l’URL. Avec `WINAMPSHARP_YOUTUBE_COOKIES` ou la détection automatique du fichier de cookies, yt-dlp et Deno résolvent le flux audio avant sa lecture par libVLC.

## Tests

- `PlaylistModelTest` : insertion, lecture, mise à jour, suppression, signaux et limites.
- `TimeFormatTest` : formats `mm:ss`, `h:mm:ss` et durées inconnues.
- `MediaProbeTest` : analyse d’un WAV PCM généré pendant le test et rejet d’un fichier invalide.
- `VlcEngineTest` : initialisation libVLC, état initial, fréquences et bornage de l’égaliseur.
- `YoutubeResolverTest` : analyse de la réponse yt-dlp, chemins avec espaces, erreurs et validation des hôtes YouTube.

Les tests de lecture sonore réelle et d’affichage restent à effectuer sur une session desktop, car un conteneur de build n’a pas accès par défaut aux périphériques multimédias.

## Structure

```text
container/Containerfile       Environnement de build reproductible
cmake/                       Modules de découverte des dépendances
scripts/                     Build, tests, shell et lancement Podman
packaging/                   Scripts AppImage et ZIP Windows
src/app/                     Fenêtre principale Qt
src/playback/                Encapsulation libVLC et égaliseur
src/media/                   Analyse FFmpeg et résolution YouTube asynchrones
src/playlist/                Modèle de playlist Qt
src/util/                    Formatage des durées
resources/                   Thème QSS et icône SVG originaux
tests/                       Tests Qt Test
packaging/linux/             Fichier desktop
```

## Contrôle de version

Le projet utilise Git avec `main` comme branche principale. Les répertoires `build/`, `build-*/` et `cmake-build-*/` sont exclus. Le fichier `.gitattributes` impose des fins de ligne LF pour les sources et préserve les futurs médias binaires.

Workflow courant :

```bash
git status
git add .
git commit -m "Description du changement"
```

Voir [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) pour la conception multiplateforme et l’architecture interne, et `THIRD_PARTY_NOTICES.md` pour les dépendances.
