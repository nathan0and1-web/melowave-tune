//==============================================================================
// MeloWave Tune - configuration licence / ventes (Payhip, 100 % PayPal)
//
// Vente via Payhip (boutique MELOWAWESTUDIO, plan gratuit) : chaque achat
// délivre une clé signée Ed25519 (format MWT2, 96 caractères) du pool
// généré par tools/keygen.py. Vérification 100 % hors-ligne dans le
// plugin (clé publique dans LicensePublicKey.h) : aucun réseau, aucune
// activation en ligne. Essai 14 jours, remboursement 14 jours.
//
// >>> NATHAN : remplacez PAYHIP_PRODUCT_URL par l'URL réelle de la fiche
// >>> Payhip MeloWave Tune dès qu'elle existe, puis recompilez. Tant que
// >>> l'URL contient « TODO », le bouton d'achat affiche un message
// >>> d'attente au lieu d'ouvrir un faux lien.
//==============================================================================

#pragma once

namespace mwtune::licenseconfig
{

// URL publique de la fiche Payhip (bouton « Acheter sur Payhip »).
inline constexpr const char* PAYHIP_PRODUCT_URL = "https://payhip.com/b/FOHAr";

// Code produit signé dans chaque clé (« TUNE|MWT-000001|3 »).
inline constexpr const char* PRODUCT_CODE = "TUNE";

// Prix de lancement décidé par Nathan (affiché dans l'interface).
inline constexpr const char* PRICE_LABEL = "29 \u20ac";

// Activations incluses par clé. Informatif en v1.0.1 : la vérification
// hors-ligne ne compte pas les machines ; le comptage strict des
// 3 activations est reporté à un serveur de licences en v1.1.
inline constexpr int MAX_ACTIVATIONS = 3;

// Durée de l'essai gratuit complet, en jours.
inline constexpr int TRIAL_DAYS = 14;

} // namespace mwtune::licenseconfig
