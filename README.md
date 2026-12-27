# DBX 386 Tube Preamp (v2.0.0)

Open-source emulation (AU / VST3 / Standalone macOS Universal Binary) of the tube preamp and converter.

## Francais - Architecture v2.0.0
- Solveur matriciel MNA 5x5 : double triode 12AU7A (Cathode Commune + Cathode Follower) avec equations Dempwolf C-infini.
- Analogique : rail B+ 200V partage, condensateurs non-lineaires, VCA Blackmer (PeakStopPlus), diaphonie (-78 dB).
- Numerique Type IV : Shape 1/2, Dither TPDF/SNR2 (ordre 3), filtres Sample Rate (44.1-96 kHz), horloge AES/S/PDIF.
- Ergonomie : Stereo Link, mesure dBu/dBFS calibree, zoom vectoriel memorise (100/125/150 %).

## English - Architecture v2.0.0
- Coupled 5x5 MNA solver: dual 12AU7A triode (Common Cathode + Cathode Follower) using C-infinity Dempwolf equations.
- Analog modeling: shared 200V B+ rail sag, nonlinear capacitors, Blackmer VCA (PeakStopPlus), crosstalk (-78 dB).
- Digital Type IV: Shape 1/2, TPDF/3rd-order SNR2 Dither, Sample Rate filters (44.1-96 kHz), AES/S/PDIF clock jitter.
- Workflow: smart Stereo Link, calibrated dBu/dBFS metering, saved vector UI zoom (100/125/150%).

## License
GNU General Public License v3.0 (GPLv3). Independent open-source project.
