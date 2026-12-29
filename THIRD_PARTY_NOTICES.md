# Dépendances tierces

Le MVP utilise les bibliothèques suivantes :

- **Qt 6** : interface, modèle, concurrence et tests. Qt est disponible sous plusieurs licences, dont LGPLv3/GPLv3 et des offres commerciales. Le choix de licence doit être confirmé avant distribution.
- **libVLC / VLC** : lecture multimédia. libVLC est généralement distribué sous LGPLv2.1 ou plus récent ; les plugins et codecs peuvent avoir leurs propres licences.
- **FFmpeg** : analyse des conteneurs et métadonnées. La licence dépend de la configuration de build (`--enable-gpl`, codecs externes, etc.). Le Containerfile utilise les paquets de la distribution et ne revend pas de configuration personnalisée.

L’image de développement installe ces dépendances depuis Ubuntu 24.04. Une distribution binaire devra inclure les notices et offres de source requises par les licences effectivement retenues, ainsi que les plugins Qt/VLC nécessaires.

Le thème QSS, l’icône SVG et le code original de ce dépôt ne reprennent pas les ressources graphiques de WinAmp. WinAmp est une marque de ses propriétaires respectifs ; ce projet n’est pas affilié à eux.
