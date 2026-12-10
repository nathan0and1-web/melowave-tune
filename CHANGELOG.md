# Changelog — MeloWave Tune

## v1.0.0 — 2026-12-10

Première version commerciale.

- Détection de hauteur YIN originale (interpolation parabolique, médiane
  anti-octave), plages Soprano / Alto-Ténor / Basse / Instrument
- Correction vers la gamme : 12 tonalités × 9 gammes, hystérésis anti-rebond
- Retune Speed 0–400 ms, Amount, Humanize (relâche les notes tenues)
- Pitch-shift TD-PSOLA original, préservation des formants, Formant Shift ±6 st
- Modes Live (faible latence) et Studio (qualité), latence déclarée au DAW
- Mix, gains entrée/sortie, bypass ; paramètres automatables (APVTS)
- Presets : Naturel, Pop, Hard Tune Rap, Live, Robot, Doux
- Interface MeloWave : note détectée/cible, écart en cents, courbe de hauteur
- Essai 14 jours complet ; activation Gumroad (3 machines, grâce hors-ligne
  30 jours) et clés hors-ligne MWT1 ; produit Gumroad 29 € (permalink ueivl)
- Démo audio mesurée : erreur moyenne 40,2 → 0,6 cents après correction
- Tests DSP autonomes (`engine_test`) exécutés en CI
- CI Windows + Linux (release Windows d'abord), macOS Intel en
  continue-on-error ; installateur Windows pour FL Studio
