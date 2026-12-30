# Conception et architecture de WinAmp#

## 1. Vision et objectifs

WinAmp# est un lecteur audio de bureau compact, à l’apparence originale inspirée des anciens lecteurs WinAmp. Il utilise **C++20**, **Qt 6 Widgets**, **libVLC** pour la lecture et **FFmpeg** pour l’analyse des médias.

L’objectif produit est de fournir la même expérience sur **Windows et Linux**. macOS n’est pas une cible du projet :

- lecture de fichiers locaux et de flux distants ;
- playlist M3U/M3U8 et historique d’URL persistant ;
- contrôle du volume, de la progression et de l’égaliseur ;
- métadonnées et pochette à terme ;
- interface compacte, clavier complet et thèmes déclaratifs à terme ;
- installation et mise à jour adaptées à chaque système.

### État réel du projet

| Plateforme | État actuel | Travail restant |
|---|---|---|
| Linux x86_64 | Builds GCC/Clang et tests CTest validés | Packaging natif et Wayland natif |
| Windows | Build MSYS2 et tests CTest validés | Packaging natif à finaliser |

> **Périmètre du projet : Windows et Linux uniquement.** macOS n’est pas une cible et aucun build macOS n’est planifié.

**Podman sous Windows produit un exécutable Linux, pas un exécutable natif.** Windows est compilé sur un runner natif.

## 2. Principes de conception multiplateforme

1. **Garder le cœur indépendant du système.** La playlist, les états de lecture, le formatage et la résolution de médias ne doivent pas dépendre de chemins Windows ou Unix.
2. **Utiliser les abstractions Qt.** `QString`, `QUrl`, `QFileInfo`, `QStandardPaths`, `QSettings`, `QProcess`, `QtConcurrent` et `QNetworkAccessManager` évitent les API système directes.
3. **Déléguer le multimédia à libVLC.** Les sorties WASAPI, PulseAudio/PipeWire et ALSA sont choisies par libVLC plutôt que par du code spécifique dans l’application.
4. **Isoler les différences inévitables.** Chemins de configuration, découverte des outils, dépendances CMake et packaging doivent être regroupés dans des modules de plateforme.
5. **Ne jamais intégrer de secrets.** Les cookies et URL signées ne sont ni copiés dans l’image, ni journalisés, ni versionnés.
6. **Tester sur chaque système cible.** Une compilation Linux ne suffit pas à déclarer une fonctionnalité compatible Windows.

## 3. Architecture logique actuelle

```text
MainWindow / widgets Qt
   ├── PlaylistModel ───────────────► playlist et export M3U
   ├── VlcEngine ───────────────────► libVLC ─► sortie audio du système
   ├── QTimer de position ──────────► temps et progression
   ├── MediaProbe ── QtConcurrent ──► FFmpeg ─► métadonnées locales
   ├── YoutubeResolver ─ worker ────► yt-dlp + Deno ─► flux temporaire
   ├── QNetworkAccessManager ───────► YouTube oEmbed ─► titre/artiste
   ├── historique URL ──────────────► QSettings ─► 20 derniers liens
   └── widgets égaliseur ───────────► VlcEngine
```

`winampsharp_core` contient les modules sans widgets : lecture, analyse, résolution, playlist et utilitaires. L’exécutable `winampsharp` ajoute l’interface, les ressources Qt et la coordination asynchrone.

### Responsabilités des modules

| Module | Responsabilité | Portabilité |
|---|---|---|
| `app/MainWindow` | Écrans, dialogues, actions et coordination | Qt Widgets, mais quelques chemins `/src` à isoler |
| `playback/VlcEngine` | États, média, pause/reprise, volume et égaliseur | libVLC multiplateforme |
| `media/MediaProbe` | Analyse FFmpeg dans un worker | Bibliothèques FFmpeg à fournir par OS |
| `media/YoutubeResolver` | Exécution de yt-dlp et lecture du JSON | QProcess portable ; binaires à adapter par OS |
| `playlist/PlaylistModel` | Modèle tableau titre/artiste/durée | Qt Core |
| `util/TimeFormat` | Formatage des durées | C++/Qt pur |
| `resources/` | QSS, icône SVG et ressources Qt | Multiplateforme |

## 4. Fonctionnement de la lecture

### Fichier local ou URL directe

1. L’utilisateur ajoute un fichier ou une URL.
2. La source est dédoublonnée et ajoutée au modèle.
3. Pour un fichier local, `MediaProbe` analyse les métadonnées dans un worker.
4. Au double-clic, `VlcEngine::setMedia` transmet le chemin ou l’URL à libVLC.
5. La position est interrogée toutes les 250 ms sans saturer le thread UI. Le widget `SeekSlider` convertit également un clic ou un glisser-déposer en position absolue dans la piste et émet `sliderMoved`, déjà connecté à `seekToSlider()`. Les clics effectués pendant `Opening` sont mémorisés jusqu’à ce que la durée soit connue, et un seek asynchrone n’est pas écrasé par le rafraîchissement périodique avant que libVLC ait atteint la position demandée.

### Pause et reprise

La machine à états distingue `Idle`, `Opening`, `Playing`, `Paused`, `Stopped`, `Ended` et `Error`. Le bouton **Play / Pause** et la touche Espace partagent la même méthode `togglePlayback()` :

- pendant la lecture, elle met en pause ;
- pendant la pause, elle appelle la reprise libVLC sans recharger le média ;
- la position atteinte est donc conservée ;
- la répétition automatique de la touche est désactivée.

### YouTube

Le script YouTube intégré à VLC 3.0.20 ne sait plus extraire les pages actuelles. Le chemin retenu est donc :

1. récupérer publiquement le titre et l’artiste avec **YouTube oEmbed** ;
2. à la lecture, exécuter **yt-dlp officiel avec Deno** dans un worker, avec le cookie explicitement fourni par l’utilisateur ;
3. lire le JSON sans journaliser son contenu ;
4. transmettre uniquement le flux temporaire à libVLC ;
5. conserver l’URL de la page dans la playlist et les exports M3U ;
6. résoudre à nouveau le flux à chaque lecture pour éviter son expiration.

Les réponses arrivant après un changement de piste sont ignorées. Aucun CAPTCHA ou mécanisme de contournement anti-robot n’est implémenté. Une session expirée ou un blocage YouTube peut empêcher la lecture.

## 5. Interface utilisateur

### Lecteur principal

- thème sombre original et icône SVG ;
- boutons `<<`, **Play / Pause** à deux états, Stop et `>>` ;
- progression, temps, volume et balance à terme ;
- titre, artiste et URL de la piste dans **Lecture en cours** ;
- raccourci Espace avec reprise à position conservée.

### Playlist et URL

- ajout, suppression, double-clic pour lire ;
- import/export M3U/M3U8 ;
- bouton **URL** placé après **Supprimer** ;
- combo box éditable contenant les 20 derniers liens, du plus récent au plus ancien ;
- dédoublonnage et validation du schéma et de l’hôte.

### Dialogues et égaliseur

Les combo boxes, menus, sélecteurs de fichiers et messages utilisent un thème clair à fort contraste, tandis que le lecteur reste sombre. Les sélecteurs de fichiers Qt non natifs garantissent un rendu homogène ; sur une installation native, ils accèdent directement au système de fichiers, sans montage Podman.

L’égaliseur libVLC propose dix bandes, un préampli et dix presets : Plat, Rock, Pop, Jazz, Classique, Voix, Headphones, Hall, Live et Techno.

## 6. Persistance et confidentialité

### Paramètres

`QSettings` conserve le volume, l’égaliseur, le dernier répertoire, la géométrie et l’historique URL.

- **Build natif :** emplacement natif de `QSettings` sur Windows et Linux.
- **Podman Linux :** `WINAMPSHARP_SETTINGS_DIR=/src/build` sélectionne un fichier INI dans le `build/` de l’hôte, persistant entre les conteneurs et ignoré par Git.

L’historique peut contenir des URL privées. Il doit être protégé comme toute donnée utilisateur et ne doit pas être publié.

### Cookies YouTube

- le cookie est fourni par l’utilisateur via `WINAMPSHARP_YOUTUBE_COOKIES` ou détecté dans `build/youtube-cookies.txt` ;
- `run.sh` en fait une copie temporaire en permissions `600`, nécessaire car yt-dlp réécrit les cookies ;
- la copie est supprimée à la fermeture et le fichier original n’est pas modifié par le lanceur ;
- `/build/youtube-cookies.txt` et les autres noms de cookies courants sont exclus par `.gitignore` ;
- les erreurs de résolution ne reprennent ni cookie ni URL signée.

## 7. Construction et dépendances par plateforme

| Sujet | Linux | Windows |
|---|---|---|
| Compilation | CMake, Ninja, GCC dans Podman | CMake, Ninja, MinGW UCRT64 via MSYS2 |
| Qt 6 | Paquets Ubuntu | Qt 6 Base via MSYS2 |
| libVLC/FFmpeg | Paquets de développement Ubuntu | SDK VLC 3.0.24 et FFmpeg via MSYS2 |
| Découverte des dépendances | `FindLibVLC` et `pkg-config` | `FindLibVLC` avec `LIBVLC_ROOT` et `pkg-config` MSYS2 |
| yt-dlp/Deno | Binaires Linux x86_64 épinglés et SHA-256 | Assets Windows à intégrer pour la lecture YouTube |
| Paramètres | INI dans `build/` sous Podman, sinon natif | Emplacement utilisateur Windows |
| Package cible | AppImage, Deb/RPM à finaliser | ZIP portable puis installateur Windows |
| Lancement actuel | Script X11/XWayland, PulseAudio et `/dev/snd` | Lanceur natif MSYS2, sans script Linux |

### Découverte des dépendances

Le projet utilise désormais `cmake/FindLibVLC.cmake` : `pkg-config` sous Linux et les chemins `LIBVLC_ROOT`, `sdk/include`, `sdk/lib` et `libvlc.dll` sous Windows. FFmpeg reste découvert avec `pkg-config`, fourni par les paquets Ubuntu et par MSYS2 dans la CI Windows.

Pour les toolchains MSVC sans `pkg-config`, les travaux restants sont :

- étendre `FindLibVLC` aux autres SDK et architectures ;
- ajouter un module `FindFFmpeg` natif ou des packages config équivalents ;
- définir les cibles importées avec includes, bibliothèques et plugins ;
- limiter l’installation du fichier `.desktop` à Linux ;
- ajouter les règles d’installation propres à Windows.

## 8. Abstractions à introduire pour finaliser le portage

### `PlatformPaths`

Centraliser les chemins de configuration, de cache, de documents et de fichiers temporaires avec `QStandardPaths`. Les chemins `/src` et `/run/user/1000` devront rester des surcharges propres au conteneur, jamais des valeurs imposées aux builds natifs.

### `ToolLocator`

Découvrir yt-dlp et Deno avec `QStandardPaths::findExecutable`, une variable d’environnement ou un dossier `tools/` distribué avec l’application. Le résolveur utilise déjà `QProcess` sans shell et ajoute le dossier de yt-dlp au début du `PATH` pour trouver Deno : cette base est réutilisable. Il restera à fournir les exécutables et sommes de contrôle propres à Windows et Linux, ainsi qu’à leurs architectures.

### `PlatformPackaging`

Les scripts `packaging/linux/build-appimage.sh` et `packaging/windows/build-zip.sh` assemblent les packages après les tests. Ils calculent la fermeture des dépendances avec `ldd`, copient les plugins Qt/VLC et intègrent yt-dlp/Deno avec vérification SHA-256, sans incorporer de cookies utilisateur.

Sous Linux, `AppRun` configure `PATH`, `LD_LIBRARY_PATH`, `QT_PLUGIN_PATH`, `QT_QPA_PLATFORM_PLUGIN_PATH`, `VLC_PLUGIN_PATH`, Fontconfig, `LIBGL_DRIVERS_PATH` et `__EGL_VENDOR_LIBRARY_FILENAMES` avant de lancer le binaire ; appimagetool 1.9.1 produit l’AppImage. Les dépendances propres aux plugins Qt sont également résolues, y compris xcb, Wayland, les pilotes DRI, Gallium et LLVM, pour éviter les conflits avec le Qt et les pilotes de l’hôte. Sous Windows, `WinAmpSharp.bat` configure les mêmes chemins de plugins et le dossier `tools/`, puis une archive ZIP est créée avec 7-Zip. La CI publie ces fichiers avec `actions/upload-artifact@v7.0.2`. Les installateurs natifs et la signature restent des travaux séparés.

## 9. Stratégie de tests multiplateforme

### Tests automatisés communs

- playlist, durées et validation d’URL ;
- analyse d’un WAV généré ;
- initialisation et réglages libVLC ;
- résolution yt-dlp avec un faux exécutable, sans vrai cookie ;
- historique URL et persistance `QSettings` ;
- interfaces avec le backend Qt `offscreen` lorsque disponible.

### Tests d’intégration par OS

- ouverture d’un fichier avec chemin contenant espaces et caractères Unicode ;
- lecture HTTP servie localement ;
- pause/reprise avec vérification de la position ;
- sélection de fichiers et persistance après redémarrage ;
- sortie audio et changement de périphérique ;
- démarrage du package installé.

Les tests YouTube réels restent **manuels et optionnels**, avec le cookie de l’utilisateur. Aucun secret ne doit être injecté dans la CI.

### CI actuelle et cible

Les workflows installent les dépendances avant configuration : paquets `apt` sous Ubuntu, MSYS2 UCRT64 et SDK VLC 3.0.24 sous Windows. Les runs Ubuntu et Windows sont validés. **La matrice active est limitée à Windows et Linux, conformément au périmètre du projet.**

```text
windows-latest / MinGW UCRT64 / tests + package Windows
ubuntu-latest / Podman ou natif / tests + package Linux
```

Après les tests, le job GCC publie `WinAmpSharp-Linux-x86_64.AppImage` et le job Windows publie `WinAmpSharp-Windows-x86_64.zip`.

La CI devra échouer si une étape propre à une plateforme est présentée comme validée sans avoir été exécutée.

## 10. Feuille de route priorisée

1. **P0 — Socle portable :** `PlatformPaths`, découverte CMake native et suppression des chemins `/src` du cœur hors conteneur.
2. **P1 — Build Windows :** conserver la compilation et les tests MSYS2 validés, avec les plugins audio et les outils yt-dlp/Deno adaptés.
3. **P1 — Persistance native :** valider `QSettings`, les dialogues et l’historique sur Windows et Linux.
4. **P2 — Distribution :** packages Windows et Linux avec notices de licences.
5. **P2 — CI multiplateforme :** tests et packages sur runners natifs.
6. **P3 — Évolution produit :** vidéo, visualiseur PCM, pochettes, skins déclaratifs JSON/image et lecture sans transition.

## 11. Limites actuelles assumées

- pas de vidéo, visualiseur FFT, skins externes ou lecture sans transition ;
- pas de packages installateurs finalisés ;
- assets yt-dlp/Deno actuellement limités à Linux x86_64 dans le `Containerfile` ;
- lanceur graphique Podman limité à X11/XWayland et aux sockets Linux ;
- lecture YouTube dépendante d’une session valide et des restrictions de YouTube.
