# Changelog — MeloWave Tune

## v1.0.1 — 2026-12-10

- Licence Payhip Ed25519 : vente via Payhip (boutique MELOWAWESTUDIO,
  paiement PayPal) au lieu de Gumroad ; clés signées Ed25519 au format
  `MWT2.…` (96 caractères, pool de 10 000 clés généré par
  `tools/keygen.py`), vérifiées 100 % hors-ligne dans le plugin
- Suppression de l'activation réseau Gumroad et des anciennes clés
  MWT1 (plus acceptées) ; essai 14 jours et coupures après essai inchangés
- Comptage strict des 3 activations reporté à un serveur de licences v1.1
- Tests de licence ajoutés (`LicenseTest`, exécutés en CI) ; packaging CI
  nettoyé (artefacts `.exp`/`.lib` exclus des zips)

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
