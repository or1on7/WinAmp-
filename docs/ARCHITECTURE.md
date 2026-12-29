# Architecture du MVP

## Vue d’ensemble

```text
MainWindow (thread UI Qt)
   ├── PlaylistModel
   ├── VlcEngine ───────────► libVLC ─► sortie audio
   ├── QTimer de position ───► getters libVLC
   ├── QFutureWatcher ───────► QtConcurrent ─► MediaProbe ─► FFmpeg
   └── widgets égaliseur ────► VlcEngine
```

`winampsharp_core` contient les modules sans interface graphique. L’exécutable `winampsharp` ajoute les widgets, les ressources et les workers `QtConcurrent`.

## Lecture libVLC

`VlcEngine` possède l’instance libVLC, le media player et l’égaliseur. Il les libère dans l’ordre inverse dans son destructeur. `setMedia` crée un média à partir d’un chemin local ou d’une URL, le confie au player puis libère la référence de création.

Les événements libVLC arrivent sur leurs threads internes. Le callback ne touche pas aux widgets : il poste une invocation Qt queued vers `VlcEngine`, dont l’affinité est le thread UI. Les signaux d’état, d’erreur et de fin sont ensuite consommés par `MainWindow`.

États applicatifs :

```text
Idle → Opening → Playing ↔ Paused
  ↑       │          │         │
  │       └──────────┴──→ Stopped
  │                  └──→ Ended
  └────────────────────→ Error
```

La position est interrogée toutes les 250 ms par un `QTimer`. Cette approche évite de saturer l’UI avec des événements de position et reste simple pour le MVP.

## Analyse FFmpeg

L’ajout d’un fichier crée immédiatement une ligne avec le nom de fichier comme titre de repli. Un `QFutureWatcher` lance ensuite `MediaProbe::probe` dans le pool global `QtConcurrent`.

FFmpeg ouvre le conteneur, lit les informations de flux et sélectionne le meilleur flux audio. Aucun décodage complet n’est effectué. Au retour du worker, la ligne est retrouvée par son `QUrl`, ce qui évite de mettre à jour une mauvaise ligne si la playlist a été modifiée pendant l’analyse.

## Résolution YouTube

Lors du double-clic sur une URL YouTube, `MainWindow` lance `YoutubeResolver` dans un worker `QtConcurrent` au lieu d’ouvrir directement la page avec libVLC. Le worker exécute le binaire officiel yt-dlp avec Deno, le fichier de cookies fourni par `WINAMPSHARP_YOUTUBE_COOKIES`, un délai maximal et sans cache disque.

La réponse JSON fournit le flux audio temporaire, le titre, l’artiste et la durée. Seule l’URL de la page YouTube est conservée dans `PlaylistTrack` et dans les exports M3U ; le flux signé n’est utilisé que pour l’appel `libvlc_media_player_set_media`. Une nouvelle résolution est effectuée à chaque lecture pour éviter les flux expirés. Les réponses arrivant après un changement de piste sont ignorées et les erreurs ne reprennent ni les cookies ni les URL signées.

## Playlist

`PlaylistModel` est un `QAbstractTableModel` en lecture seule avec trois colonnes : titre, artiste et durée. Les sources sont dédoublonnées par URL dans le contrôleur UI. Les suppressions sont effectuées de bas en haut pour préserver les index. Si le titre courant est supprimé, la lecture est arrêtée.

Le format M3U est volontairement simple : les lignes `#EXTINF` sont ignorées à l’import et régénérées à l’export. Les chemins relatifs sont résolus par rapport au dossier de la playlist.

## Égaliseur

Les dix fréquences sont 60, 170, 310, 600, 1 000, 3 000, 6 000, 12 000, 14 000 et 16 000 Hz. Les gains et le préampli sont bornés entre −20 et +20 dB. Les valeurs sont conservées même lorsque l’égaliseur est désactivé et réappliquées lors d’un changement de média.

## Threads et cycle de vie

- Seule l’UI Qt manipule les widgets et le modèle.
- FFmpeg tourne dans des workers et ne reçoit que des valeurs copiées.
- Les callbacks libVLC postent leurs événements vers le thread UI.
- À la destruction, les watchers sont déconnectés avant la destruction du contrôleur, le timer est arrêté et libVLC est arrêté puis libéré.

## Évolution prévue

La vidéo nécessitera une abstraction de sortie native/callback selon la plateforme. Le visualiseur utilisera les callbacks PCM libVLC et un buffer circulaire, sans second décodage FFmpeg. Les skins seront déclaratifs (JSON + images), sans exécution de scripts provenant d’un thème.
