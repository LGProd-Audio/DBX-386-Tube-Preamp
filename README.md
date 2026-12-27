# DBX 386 Tube Preamp (v2.0.0 Laboratory Edition)

Émulation logicielle open source (AU / VST3 / Standalone Universal Binary macOS) du préampli à lampes et convertisseur numérique **dbx 386**.

## Architecture DSP White-Box (v2.0.0)
- **Solveur Matriciel MNA / DK-Method Couplé** : Résolution simultanée des 5 nœuds de la double triode **12AU7A / ECC82** (*Cathode Commune* → *Cathode Follower*) par Newton-Raphson matriciel 5×5.
- **Équations Physiques de Dempwolf & Zölzer ($C^\infty$)** : Modélisation analytique infiniment dérivable de la triode (transition sans discontinuité au *cut-off*, conduction de grille et effet Miller dynamique).
- **Interactions Analogiques Matérielles** : Alimentation haute tension `B+` (200 V) partagée entre les deux canaux (*Rail Sag*), condensateurs électrolytiques non-linéaires sous 60 Hz, hystérésis magnétique d'entrée Mic, dérive thermique lente de cathode et diaphonie capacitive inter-canaux (`-78 dB`).
- **Limiteur Analogique VCA Blackmer (*PeakStopPlus™*)** : Modélisation physique de cellule VCA dbx à détecteur RMS logarithmique et écrêtage final à diodes Schottky.
- **Section Numérique Type IV™** : Émulation magnétique (Shape 1 & Shape 2), Dither TPDF / Noise Shaping SNR 2 d'ordre 3, filtres anti-repliement sélectionnables (`44.1` / `48` / `88.2` / `96 kHz`) et émulation d'horloge `AES/EBU` vs `S/PDIF`.

## Contrôles Studio & Interface
- **Stereo Link intelligent** : Synchronisation complète des paramètres et routage mono-vers-stéréo automatique lorsque activé.
- **Mesure dBu / dBFS calibrée** : Bascule *Analog* (pré-convertisseur) / *Digital* (post-convertisseur) sur 12 LEDs avec info-bulles de valeurs exactes en dB.
- **Zoom Vectoriel Mémorisé** : Échelle d'interface `100 %` / `125 %` / `150 %` enregistrée dans l'état du plugin.

## Licence
Ce projet est distribué sous licence **GNU General Public License v3.0 (GPLv3)**.
Vous êtes libre d'utiliser, d'étudier, de modifier et de redistribuer ce code source selon les termes du fichier `LICENSE`.

*Note : "dbx", "Type IV" et "PeakStopPlus" sont des marques déposées de Harman International Industries. Ce projet est une implémentation éducative et indépendante non affiliée au fabricant.*
