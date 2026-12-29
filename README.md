# WinAmp#

Lecteur audio multiplateforme au MVP, avec une interface compacte originale inspirée des lecteurs WinAmp. Le projet utilise **C++20**, **Qt 6**, **libVLC** pour la lecture et **FFmpeg** pour l’analyse des médias.

> WinAmp# est un projet indépendant, non affilié à WinAmp. Son thème et son icône sont originaux.

## Fonctionnalités du MVP

- Lecture de fichiers locaux et de flux HTTP/HTTPS/RTSP/RTMP via libVLC.
- Lecture, pause, stop, titre précédent/suivant et reprise en fin de liste.
- Barre de progression, temps écoulé, durée et volume.
- Playlist avec ajout, suppression, double-clic pour lire et dédoublonnage des sources.
- Import et export M3U/M3U8.
- Bouton **URL** pour ajouter des flux HTTP, HTTPS, RTSP et RTMP.
- Titres et artistes YouTube récupérés via le service public oEmbed, sans cookies, et affichés au-dessus de l’URL.
- Métadonnées titre/artiste/album, durée, fréquence et canaux analysées par FFmpeg dans des workers.
- Égaliseur libVLC à dix bandes, préamplification et dix presets : Plat, Rock, Pop, Jazz, Classique, Voix, Headphones, Hall, Live et Techno.
- Sauvegarde du volume, de l’égaliseur, du répertoire et de la géométrie dans `QSettings`.
- Thème sombre original, icône SVG et raccourcis clavier.

Limites assumées du MVP : pas de vidéo, de visualiseur FFT, de moteur de skins externes, de lecture sans transition ou de packages installateurs finalisés. Le script YouTube de VLC 3.0.20 ne sait plus extraire les flux des pages YouTube actuelles ; leur lecture nécessite un resolveur externe à jour et peut aussi être bloquée par les protections anti-robot de YouTube. Aucun contournement de ces protections n’est implémenté.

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

Sous Windows et macOS, Podman Desktop exécute des conteneurs **Linux**. Il permet donc de produire le build Linux, pas les binaires natifs Windows/macOS. Ces deux cibles utiliseront des builds natifs ou des runners CI dédiés.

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

Le conteneur contient le compilateur C++20, CMake, Ninja, GDB, Git, ccache, Qt 6, libVLC, les plugins VLC de base avec leur cache généré par `vlc-cache-gen`, et les bibliothèques FFmpeg. L’image utilise le compte non root `ubuntu` fourni par Ubuntu 24.04 ; `--userns=keep-id` conserve l’UID de l’utilisateur et évite de créer des fichiers appartenant à root sur l’hôte.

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

Si le son ou l’affichage est refusé par la configuration de la machine, lancer le binaire dans un environnement natif contenant les mêmes dépendances est préférable. Le conteneur de build ne cherche pas à virtualiser une session desktop complète.

## Build natif

Avec Qt 6, CMake, Ninja, pkg-config, libVLC et les développeurs FFmpeg installés :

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

## Utilisation

- **Ctrl+O** : ajouter des fichiers.
- **Double-clic** sur une ligne : lire le titre.
- **Espace** : lecture/pause ; la reprise conserve la position atteinte dans le morceau.
- **Del** : retirer la sélection.
- **Ctrl+Shift+O** : importer une playlist M3U.
- **Ctrl+S** : exporter la playlist M3U.
- **Ctrl+Q** : quitter.

Le bouton **URL**, placé après **Retirer**, et le menu **Fichier → Ajouter un flux…** acceptent les URL HTTP, HTTPS, RTSP et RTMP. Pour YouTube, le titre officiel et l’artiste sont récupérés via oEmbed puis affichés dans **Lecture en cours**, au-dessus de l’URL. La lecture de la page dépend toujours des limitations documentées ci-dessus.

## Tests

- `PlaylistModelTest` : insertion, lecture, mise à jour, suppression, signaux et limites.
- `TimeFormatTest` : formats `mm:ss`, `h:mm:ss` et durées inconnues.
- `MediaProbeTest` : analyse d’un WAV PCM généré pendant le test et rejet d’un fichier invalide.
- `VlcEngineTest` : initialisation libVLC, état initial, fréquences et bornage de l’égaliseur.

Les tests de lecture sonore réelle et d’affichage restent à effectuer sur une session desktop, car un conteneur de build n’a pas accès par défaut aux périphériques multimédias.

## Structure

```text
container/Containerfile       Environnement de build reproductible
scripts/                     Build, tests, shell et lancement Podman
src/app/                     Fenêtre principale Qt
src/playback/                Encapsulation libVLC et égaliseur
src/media/                   Analyse FFmpeg asynchrone côté UI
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

Voir `docs/ARCHITECTURE.md` pour le fonctionnement interne et `THIRD_PARTY_NOTICES.md` pour les dépendances.
