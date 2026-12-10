//==============================================================================
// MeloWave Tune - configuration de la licence / des ventes
//
// >>> NATHAN : c'est LE fichier de configuration des ventes. Tout le reste
// >>> du plugin lit ces constantes.
//
// État au 2026-12-10 : le produit Gumroad « MeloWave Tune » (29 €) est créé
// en brouillon (permalink « ueivl ») et le product_id ci-dessous est le vrai.
// Avant de publier le produit, revérifiez le product_id dans l'éditeur
// Gumroad (bloc « License key » du produit) : s'il a changé, remplacez la
// valeur, recompilez, et l'activation suivra. Pensez aussi à activer
// « Generate a unique license key per sale » dans le produit Gumroad.
//
// L'activation Gumroad (POST /v2/licenses/verify) est fonctionnelle de bout
// en bout dans le code ; l'essai 14 jours et les clés hors-ligne MWT1
// (tools/generate_license.py) restent disponibles en parallèle.
//==============================================================================

#pragma once

namespace mwtune::licenseconfig
{

// Identifiant du produit Gumroad de Nathan (produit brouillon créé le
// 2026-12-10, permalink « ueivl », pas encore publié).
// Nathan : revérifiez cette valeur dans l'éditeur Gumroad du produit
// (bloc « License key ») avant la publication.
inline constexpr const char* GUMROAD_PRODUCT_ID = "vNSIZObTEtUeIS6fBJuDyw==";

// URL publique de la page d'achat Gumroad (bouton « Acheter sur Gumroad »).
inline constexpr const char* GUMROAD_PRODUCT_URL = "https://nathanspark5528.gumroad.com/l/ueivl";

// Prix de lancement décidé par Nathan (affiché dans l'interface).
inline constexpr const char* PRICE_LABEL = "29 \u20ac";

// Nombre maximal d'activations (machines) par clé Gumroad.
inline constexpr int MAX_ACTIVATIONS = 3;

// Durée de l'essai gratuit complet, en jours.
inline constexpr int TRIAL_DAYS = 14;

// Période de grâce hors-ligne après une vérification réussie, en jours.
inline constexpr int OFFLINE_GRACE_DAYS = 30;

// Sel des clés hors-ligne MWT1 (doit rester identique dans
// tools/generate_license.py). Protection v1 simple, voir README.
inline constexpr const char* OFFLINE_KEY_SALT = "MeloWaveTune-v1-2026";

} // namespace mwtune::licenseconfig
