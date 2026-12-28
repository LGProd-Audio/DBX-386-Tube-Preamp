# DBX 386 Tube Preamp — v2.0.1 (Laboratory Edition)

![DBX 386 Tube Preamp Interface](screenshot.png)

## Français

### Présentation du matériel d'origine
Le dbx 386 est un préamplificateur double canal pour microphone et instrument au format rack 1U. Il associe des lampes à vide **12AU7** fonctionnant sous haute tension (200 V) à un convertisseur analogique-numérique intégré, offrant ainsi une coloration harmonique chaleureuse tout en protégeant le signal numérique contre l'écrêtage brusque.

### Architecture & Nouveautés (v2.0.1)
* **Modélisation physique White-Box :** Résolution simultanée des étages de la double triode via une matrice nodale couplée à 5 nœuds et des équations analytiques continues sans discontinuité (Dempwolf).
* **Interactions analogiques fidèles :** Chute de tension de l'alimentation haute tension partagée entre les deux canaux, distorsion non linéaire des condensateurs sous 60 Hz, dérive thermique lente de cathode et diaphonie stéréo inter-canaux (-78 dB).
* **Conversion et limitation :** Émulation du limiteur VCA Blackmer (PeakStopPlus) à détection RMS avec écrêtage doux, courbes de bande magnétique (Shape 1 & 2), mise en forme spectrale du bruit (Dither TPDF / SNR 2) et filtrage anti-repliement adapté à la fréquence d'échantillonnage (44.1 à 96 kHz).
* **Ergonomie studio :** Liaison stéréo intelligente, affichage calibré sur 12 segments lumineux (bascule Analogique / Numérique) et sauvegarde automatique de la taille de fenêtre (100 % / 125 % / 150 %).

### Installation (macOS & Windows)
* **macOS (Universal Binary Intel & Apple Silicon) :** Téléchargez le fichier `.pkg` depuis l'onglet **Releases**, faites un clic droit > **Ouvrir** et suivez l'assistant pour installer les formats **AU**, **VST3** et **Standalone**.
* **Windows (64-bit) :** Téléchargez l'archive `.zip` depuis l'onglet **Releases** (ou **Actions**), puis copiez `DBX 386 Tube Preamp.vst3` dans `C:\Program Files\Common Files\VST3`.

---

## English

### Original Hardware Overview
The dbx 386 is a 1U rackmount dual-channel microphone and instrument preamplifier. It pairs high-voltage (200 V) **12AU7** vacuum tubes with a built-in analog-to-digital converter, delivering rich harmonic warmth while protecting digital recordings from harsh clipping.

### Architecture & Key Features (v2.0.1)
* **White-Box Physical Modeling:** Simultaneous resolution of both dual-triode stages using a 5-node coupled nodal matrix and smooth, continuous analytical tube equations (Dempwolf) and an unrolled low-CPU analytical matrix solver.
* **Authentic Analog Interactions:** Shared high-voltage power rail sag across both channels, low-frequency nonlinear capacitor distortion, slow cathode thermal drift, and stereo crosstalk (-78 dB).
* **Conversion & Limiting:** Physical emulation of the Blackmer VCA limiter (PeakStopPlus) with RMS detection and soft clipping, magnetic tape saturation curves (Shape 1 & 2), 3rd-order noise shaping (TPDF / SNR 2 Dither), and selectable sample-rate anti-aliasing filters (44.1 to 96 kHz).
* **Studio Workflow:** Smart stereo linking, calibrated 12-segment metering (Analog / Digital toggle), and persistent window scaling (100% / 125% / 150%).

### Installation (macOS & Windows)
* **macOS (Universal Binary Intel & Apple Silicon):** Download the `.pkg` installer from the **Releases** tab, right-click > **Open**, and follow the wizard to install the **AU**, **VST3**, and **Standalone** versions.
* **Windows (64-bit):** Download the `.zip` archive from the **Releases** (or **Actions**) tab, and copy `DBX 386 Tube Preamp.vst3` into `C:\Program Files\Common Files\VST3`.

---

### Licence / License
Ce projet indépendant est distribué sous licence **GNU General Public License v3.0 (GPLv3)**.  
This independent open-source project is licensed under the **GNU General Public License v3.0 (GPLv3)**.
