# Dépendances tierces

Le MVP utilise les bibliothèques suivantes :

- **Qt 6** : interface, modèle, concurrence et tests. Qt est disponible sous plusieurs licences, dont LGPLv3/GPLv3 et des offres commerciales. Le choix de licence doit être confirmé avant distribution.
- **libVLC / VLC** : lecture multimédia. libVLC est généralement distribué sous LGPLv2.1 ou plus récent ; les plugins et codecs peuvent avoir leurs propres licences.
- **FFmpeg** : analyse des conteneurs et métadonnées. La licence dépend de la configuration de build (`--enable-gpl`, codecs externes, etc.). Le Containerfile utilise les paquets de la distribution et ne revend pas de configuration personnalisée.
- **yt-dlp** : résolution des flux YouTube avec le binaire officiel 2026.12.12. yt-dlp est distribué sous The Unlicense ; ses composants et extracteurs peuvent avoir leurs propres notices.
- **Deno** : exécution des défis JavaScript nécessaires à yt-dlp, binaire officiel 2.9.10 distribué sous licence MIT. Les composants EJS sont fournis avec le binaire officiel yt-dlp.

L’image de développement installe les dépendances système depuis Ubuntu 24.04 et les binaires yt-dlp/Deno depuis leurs releases officielles, avec vérification SHA-256. Une distribution binaire devra inclure les notices et offres de source requises par les licences effectivement retenues, ainsi que les plugins Qt/VLC nécessaires.

Le thème QSS, l’icône SVG et le code original de ce dépôt ne reprennent pas les ressources graphiques de WinAmp. WinAmp est une marque de ses propriétaires respectifs ; ce projet n’est pas affilié à eux.
