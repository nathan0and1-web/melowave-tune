# MeloWave Tune

**Correction vocale en temps réel (effet autotune) — VST3 / AU / Standalone**
par **MeloWave Studio**. Prix : **29 €** sur Payhip, avec **14 jours d'essai gratuit complet**.

> *English summary at the bottom of this file.*

Choisissez la tonalité et la gamme de votre morceau : MeloWave Tune détecte la
note chantée et la corrige vers la note juste, du polissage naturel au
hard-tune robotique du rap et de la pop.

## Fonctions

- **Détection de hauteur YIN** (implémentation originale de l'algorithme publié)
  avec interpolation parabolique et filtrage anti-erreurs d'octave
- **Correction vers la gamme** : 12 tonalités × 9 gammes (majeure, mineure
  naturelle, mineure harmonique, pentatoniques majeure/mineure, blues,
  dorien, mixolydien, chromatique), avec hystérésis anti-rebond entre notes
- **Retune Speed** 0–400 ms : 0 = snap hard-tune, ~80–150 ms = naturel
- **Amount** 0–100 % : force de la correction
- **Humanize** : relâche la correction sur les notes tenues (vibrato préservé)
- **Formant** : timbre préservé par défaut (pitch-shift TD-PSOLA), décalage
  ±6 demi-tons pour les voix graves/aiguës créatives
- **Mix** sec/corrigé, gains d'entrée/sortie, bypass
- **Types de voix** : Soprano, Alto/Ténor, Basse, Instrument (plages de détection)
- **Affichage en direct** : note détectée, note cible, écart en cents, courbe de hauteur
- **Modes Live / Studio** : Live minimise la latence pour enregistrer,
  Studio maximise la qualité (latence compensée automatiquement par le DAW)
- **Presets** : Naturel, Pop, Hard Tune Rap, Live, Robot, Doux
- Tous les paramètres sont **automatisables** et l'état est sauvegardé dans le projet

## Installation (Windows + FL Studio)

1. Téléchargez `MeloWaveTune-Windows.zip` (Payhip ou page de release) et
   dézippez-le.
2. Lancez **`install-windows.bat`** et acceptez l'autorisation administrateur :
   le plugin est copié dans `C:\Program Files\Common Files\VST3`.
3. Dans FL Studio : **Options → Manage plugins → Find more plugins**.
4. « MeloWave Tune » apparaît dans la liste (MeloWave Studio). Chargez-le sur
   la piste de votre voix (Mixer → effet sur la tranche du micro).
5. Réglez la **tonalité** et la **gamme** de votre morceau, choisissez un
   preset, et chantez.

**macOS** : copiez `MeloWave Tune.vst3` dans `~/Library/Audio/Plug-Ins/VST3`
(ou le composant AU dans `~/Library/Audio/Plug-Ins/Components`), puis rescannez.
**Linux** : copiez le dossier `.vst3` dans `~/.vst3`.

## Conseils d'utilisation

- **Enregistrement** : mode **Live**, preset Live, Retune ~40 ms.
- **Mixage** : mode **Studio** (qualité max, latence compensée par FL Studio).
- **Hard-tune rap** : preset Hard Tune Rap (Retune 0 ms, Amount 100 %).
- **Naturel** : preset Naturel (Retune ~120 ms, Humanize 60 %).
- Placez MeloWave Tune **avant** la reverb/delay, après un éventuel gate/compresseur léger.
- Si la détection hésite entre deux notes, vérifiez la tonalité/gamme : c'est
  presque toujours ça.

## Latence

La latence dépend du type de voix (période maximale à décaler) et est
**déclarée au DAW** (`setLatencySamples`), qui la compense en lecture/mixage :

| Type de voix | Live | Studio |
|---|---|---|
| Soprano (110 Hz min) | 937 samples (~20 ms) | 1304 samples (~27 ms) |
| Alto/Ténor (75 Hz min) | 1344 samples (~28 ms) | 1882 samples (~39 ms) |
| Basse / Instrument (65 Hz min) | 1541 samples (~32 ms) | 2162 samples (~45 ms) |

En mode Live, la fenêtre d'analyse YIN est plus courte et la marge du
pitch-shifter réduite : réaction plus rapide et latence plus faible, au prix
d'une détection un peu moins stable sur les voix graves et d'un léger
compromis sur les formants extrêmes des notes les plus basses. Pour chanter
en direct avec retour casque, utilisez le monitoring direct de votre
interface audio si la latence gêne encore.

## Essai et licence

- **Essai gratuit de 14 jours**, plugin complet, dès le premier lancement.
- Après l'essai : coupures brèves périodiques (0,4 s toutes les 12 s) et
  bannière, jusqu'à activation.
- **Achat : 29 € sur Payhip** (boutique MELOWAWESTUDIO) — bouton
  « Acheter sur Payhip » dans le plugin. Paiement PayPal ou carte via
  Payhip, TVA UE/UK gérée par Payhip.
- **Activation** : collez la clé reçue par e-mail après l'achat dans le champ
  licence du plugin. La clé (format `MWT2.…`, 96 caractères) est signée
  Ed25519 et vérifiée **100 % hors-ligne** dans le plugin — aucun réseau,
  aucune activation en ligne. La licence couvre **3 activations**
  (comptage strict reporté à un serveur de licences en v1.1 ; en v1.0.1
  l'activation est liée à l'empreinte de la machine).

### Pour Nathan : vendre avec Payhip

1. Créez la fiche Payhip « MeloWave Tune » (29 €) dans la boutique
   MELOWAWESTUDIO, joignez le zip Windows (et les autres plateformes).
2. Importez les clés de licence : `tools/keys/pool.csv` (10 000 clés
   générées par `tools/keygen.py`, une par ligne). Payhip délivre une
   clé par achat. Si l'import complet échoue, importez par lots
   (un premier lot de ~165 clés a fonctionné pour MeloWave Pump).
3. Branchez l'URL réelle de la fiche dans `PAYHIP_PRODUCT_URL`
   (`Source/LicenseConfig.h`), recompilez, publiez la release, puis
   remplacez le zip sur Payhip et publiez la fiche.
4. **Ne partagez jamais `tools/keys/private.pem`** : c'est la clé privée
   qui signe toutes les licences. Elle reste hors git (`.gitignore`).

### Limites honnêtes de la protection

Les clés sont signées Ed25519 : sans la clé privée, personne ne peut en
générer de valides — c'est une vraie protection cryptographique. En
revanche, la vérification étant hors-ligne, le plugin ne peut pas compter
combien de machines utilisent la même clé : la limite de 3 activations
est contractuelle en v1.0.1 et deviendra technique avec le serveur de
licences prévu en v1.1. L'essai de 14 jours est stocké localement
(PropertiesFile) et peut être contourné par un utilisateur technique.
C'est le niveau de protection habituel des plugins indépendants à ce
prix, sans changer l'expérience des acheteurs honnêtes.

## Démo audio

`demo/demo_before.wav` : voix synthétique par formants chantant une mélodie
en Do majeur, volontairement fausse de +30 à +50 cents.
`demo/demo_after.wav` : la même voix corrigée par le moteur de MeloWave Tune
(Do majeur, Studio, Retune 40 ms). Erreur moyenne mesurée par autocorrélation :
**40,2 cents → 0,6 cent** après correction (voir `tools/measure_demo.py`).

## Développement

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
./build/engine_test   # tests DSP autonomes (YIN, quantifieur, PSOLA, moteur)
./build/LicenseTest_artefacts/Release/LicenseTest   # tests de licence Ed25519
python3 tools/keygen.py   # régénère le pool de clés (clé privée requise, locale)
```

Le moteur DSP (`Source/DSP/`) est indépendant de JUCE : détection YIN,
quantification de gamme et pitch-shift TD-PSOLA sont des implémentations
originales. La CI GitHub Actions compile Windows + Linux (tests inclus) et
macOS Intel en `continue-on-error`, et publie la release Windows d'abord.

Licence JUCE : palier Starter gratuit jusqu'à 20 000 $ de revenus annuels ;
au-delà, passer en Indie (voir le brief produit).

---

# MeloWave Tune (English)

**Real-time vocal pitch correction (autotune-style) — VST3 / AU / Standalone**
by **MeloWave Studio**. **€29** on Payhip, **14-day full free trial**.

Pick your song's key and scale: MeloWave Tune detects the sung note and
corrects it to the nearest in-scale pitch, from natural polish to robotic
rap/pop hard-tune.

**Features:** original YIN pitch detection; 12 keys × 9 scales with
anti-bounce hysteresis; Retune Speed 0–400 ms (0 = hard-tune snap); Amount;
Humanize (relaxes correction on held notes); formant preservation with
±6-semitone formant shift (TD-PSOLA); dry/wet Mix; input/output gains;
Soprano / Alto-Tenor / Bass / Instrument voice ranges; live note, target and
cents display with pitch-history curve; Live and Studio modes with
host-compensated latency; presets (Natural, Pop, Hard Tune Rap, Live, Robot,
Soft); fully automatable parameters.

**Install (Windows/FL Studio):** unzip, run `install-windows.bat` (admin),
then in FL Studio go to Options → Manage plugins → Find more plugins and
load "MeloWave Tune" on your vocal track. Set key/scale, pick a preset, sing.

**Trial & licence:** 14-day full trial from first launch; afterwards brief
periodic dropouts until activation. Buy on Payhip (€29) — paste the emailed
key into the plugin; the Ed25519-signed key is verified fully offline
(3 activations included; strict counting planned for a v1.1 licence server).

**Demo:** `demo/demo_before.wav` (formant voice singing 30–50 cents sharp)
vs `demo/demo_after.wav` (corrected): measured mean pitch error drops from
40.2 cents to 0.6 cents.

**Build:** `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release`
(JUCE 8.0.4 via FetchContent). Run `./build/engine_test` for the DSP test
suite and the LicenseTest console app for the licence tests.
