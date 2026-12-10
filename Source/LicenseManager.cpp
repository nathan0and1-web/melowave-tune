//==============================================================================
// MeloWave Tune - licence manager implementation
// Gumroad verify endpoint:
//   POST https://api.gumroad.com/v2/licenses/verify
//   form-urlencoded: product_id, license_key, increment_uses_count
//   -> { "success": true, "uses": n, "purchase": { ... } }
//==============================================================================

#include "LicenseManager.h"
#include "LicenseConfig.h"
#include "Sha256.h"

namespace mwtune
{
using namespace licenseconfig;

//==============================================================================
struct LicenseManager::VerifyThread : public juce::Thread
{
    VerifyThread (LicenseManager& ownerIn, juce::String keyIn, bool incrementIn, bool newActivationIn)
        : juce::Thread ("MeloWave Tune licence verify"),
          owner (ownerIn), key (std::move (keyIn)),
          increment (incrementIn), newActivation (newActivationIn)
    {
    }

    void run() override
    {
        juce::URL url ("https://api.gumroad.com/v2/licenses/verify");
        url = url.withPOSTData ("product_id=" + juce::URL::addEscapeChars (GUMROAD_PRODUCT_ID, true)
                                + "&license_key=" + juce::URL::addEscapeChars (key, true)
                                + "&increment_uses_count=" + (increment ? "true" : "false"));

        auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                           .withConnectionTimeoutMs (15000)
                           .withNumRedirectsToFollow (3);

        bool networkOk = false;
        bool success = false;
        int uses = 0;
        juce::String response;

        if (auto stream = url.createInputStream (options))
        {
            response = stream->readEntireStreamAsString();
            networkOk = response.isNotEmpty();
            if (networkOk)
            {
                auto json = juce::JSON::parse (response);
                if (auto* obj = json.getDynamicObject())
                {
                    success = (bool) obj->getProperty ("success");
                    uses = (int) obj->getProperty ("uses");
                }
            }
        }

        juce::MessageManager::callAsync ([this, networkOk, success, uses, response]
        {
            owner.onGumroadResult (networkOk, success, uses, newActivation, key, response);
        });
    }

    LicenseManager& owner;
    juce::String key;
    bool increment;
    bool newActivation;
};

//==============================================================================
LicenseManager::LicenseManager()
{
    propsOptions.applicationName = "MeloWave Tune";
    propsOptions.filenameSuffix = ".settings";
    propsOptions.folderName = "MeloWave Studio";
    propsOptions.osxLibrarySubFolder = "Application Support";
    propsOptions.storageFormat = juce::PropertiesFile::storeAsXML;
    props = std::make_unique<juce::PropertiesFile> (propsOptions);

    loadStoredState();
}

LicenseManager::~LicenseManager()
{
    if (verifyThread != nullptr)
        verifyThread->stopThread (5000);
}

void LicenseManager::saveProps()
{
    if (props != nullptr)
        props->saveIfNeeded();
}

void LicenseManager::loadStoredState()
{
    const double now = juce::Time::getCurrentTime().toMilliseconds() / 1000.0;

    if (props->getValue ("firstRunEpoch").isEmpty())
    {
        props->setValue ("firstRunEpoch", juce::String (now));
        saveProps();
    }

    storedKey = props->getValue ("licenseKey");
    const bool activated = props->getBoolValue ("activated", false);
    const juce::String storedFingerprint = props->getValue ("machineFingerprint");

    if (activated && storedKey.isNotEmpty())
    {
        if (storedFingerprint == machineFingerprintHash())
        {
            state = LicenseState::Activated;
            return;
        }
        // Different machine: the stored activation does not apply here.
        // Keep the key so the user can re-activate (counts as a new machine).
        lastError = "Cette cl\xc3\xa9 \xc3\xa9tait activ\xc3\xa9" "e sur une autre machine. "
                    "Cliquez sur Activer pour l'utiliser sur cet ordinateur.";
    }

    state = (getTrialDaysLeft() > 0) ? LicenseState::Trial : LicenseState::TrialExpired;
}

int LicenseManager::getTrialDaysLeft() const
{
    if (props == nullptr) return TRIAL_DAYS;
    const double firstRun = props->getValue ("firstRunEpoch").getDoubleValue();
    if (firstRun <= 0.0) return TRIAL_DAYS;
    const double now = juce::Time::getCurrentTime().toMilliseconds() / 1000.0;
    const double elapsedDays = (now - firstRun) / 86400.0;
    return std::max (0, TRIAL_DAYS - (int) std::floor (elapsedDays));
}

juce::String LicenseManager::getStatusMessage() const
{
    switch (state.load())
    {
        case LicenseState::Activated:
            return "Licence activ\xc3\xa9" "e. Merci !";
        case LicenseState::Activating:
            return "V\xc3\xa9rification de la cl\xc3\xa9 en cours...";
        case LicenseState::Trial:
        {
            const int days = getTrialDaysLeft();
            return "Essai gratuit : " + juce::String (days)
                   + (days > 1 ? " jours restants" : " jour restant")
                   + " (plugin complet).";
        }
        case LicenseState::TrialExpired:
            return "Essai termin\xc3\xa9. Activez MeloWave Tune ("
                   + juce::String (PRICE_LABEL) + " sur Gumroad) pour continuer sans coupures.";
        default:
            return {};
    }
}

juce::String LicenseManager::getLastError() const
{
    const juce::ScopedLock sl (lock);
    return lastError;
}

//==============================================================================
bool LicenseManager::isValidOfflineKey (const juce::String& keyIn)
{
    const juce::String key = keyIn.trim().toUpperCase();
    if (! key.startsWith ("MWT1-")) return false;

    juce::StringArray parts;
    parts.addTokens (key, "-", "");
    if (parts.size() != 5) return false;

    const juce::String payload = parts[1] + parts[2];
    const juce::String checksum = parts[3] + parts[4];
    if (payload.length() != 8 || checksum.length() != 8) return false;

    const std::string expected = Sha256::hashHex (
        std::string (OFFLINE_KEY_SALT) + payload.toStdString()).substr (0, 8);
    return checksum.toStdString() == juce::String (expected).toUpperCase().toStdString();
}

juce::String LicenseManager::machineFingerprintHash()
{
    juce::String raw = juce::SystemStats::getUniqueDeviceID();
    if (raw.isEmpty())
        raw = juce::SystemStats::getComputerName() + "|" + juce::SystemStats::getLogonName()
              + "|" + juce::SystemStats::getOperatingSystemName();
    return juce::String (Sha256::hashHex (raw.toStdString()).substr (0, 32));
}

//==============================================================================
bool LicenseManager::activateWithKey (const juce::String& keyIn)
{
    const juce::String key = keyIn.trim();
    {
        const juce::ScopedLock sl (lock);
        lastError.clear();
    }

    if (key.isEmpty())
    {
        const juce::ScopedLock sl (lock);
        lastError = "Entrez votre cl\xc3\xa9 de licence.";
        sendChangeMessage();
        return false;
    }

    // Offline MWT1 keys (generated by tools/generate_license.py)
    if (key.toUpperCase().startsWith ("MWT1-"))
    {
        if (isValidOfflineKey (key))
        {
            persistActivation (key.toUpperCase(), false);
            state = LicenseState::Activated;
            sendChangeMessage();
            return true;
        }
        const juce::ScopedLock sl (lock);
        lastError = "Cl\xc3\xa9 MWT1 invalide. V\xc3\xa9rifiez la saisie.";
        sendChangeMessage();
        return false;
    }

    // Gumroad keys need the product to be configured first.
    if (juce::String (GUMROAD_PRODUCT_ID).isEmpty())
    {
        const juce::ScopedLock sl (lock);
        lastError = "Activation Gumroad pas encore configur\xc3\xa9" "e : le produit "
                    "Gumroad n'est pas encore cr\xc3\xa9\xc3\xa9. L'essai gratuit "
                    "et les cl\xc3\xa9s MWT1 restent disponibles.";
        sendChangeMessage();
        return false;
    }

    startGumroadVerify (key, true, true);
    return true;
}

void LicenseManager::reverifyIfNeeded()
{
    if (state.load() != LicenseState::Activated) return;
    if (! props->getBoolValue ("gumroadKey", false)) return;
    if (juce::String (GUMROAD_PRODUCT_ID).isEmpty()) return;

    const double lastVerified = props->getValue ("lastVerifiedEpoch").getDoubleValue();
    const double now = juce::Time::getCurrentTime().toMilliseconds() / 1000.0;
    const double days = (now - lastVerified) / 86400.0;

    // Within the 30-day offline grace period: nothing to do.
    if (lastVerified > 0.0 && days < (double) OFFLINE_GRACE_DAYS) return;

    startGumroadVerify (storedKey, false, false);
}

void LicenseManager::startGumroadVerify (const juce::String& key, bool incrementUses, bool isNewActivation)
{
    if (verifyThread != nullptr && verifyThread->isThreadRunning())
        return;

    if (isNewActivation)
        state = LicenseState::Activating;

    verifyThread = std::make_unique<VerifyThread> (*this, key, incrementUses, isNewActivation);
    verifyThread->startThread();
    sendChangeMessage();
}

void LicenseManager::onGumroadResult (bool networkOk, bool success, int uses, bool isNewActivation,
                                      const juce::String& key, const juce::String& /*rawResponse*/)
{
    const juce::ScopedLock sl (lock);

    if (! networkOk)
    {
        // Network failure: never punish an already-activated user, and tell
        // a new activation attempt honestly that it needs a connection.
        if (isNewActivation)
        {
            state = (getTrialDaysLeft() > 0) ? LicenseState::Trial : LicenseState::TrialExpired;
            lastError = "Impossible de joindre Gumroad. V\xc3\xa9rifiez votre connexion "
                        "internet puis r\xc3\xa9" "essayez.";
        }
        // else: stay Activated (offline grace), retry at next launch.
        sendChangeMessage();
        return;
    }

    if (! success)
    {
        if (isNewActivation)
        {
            state = (getTrialDaysLeft() > 0) ? LicenseState::Trial : LicenseState::TrialExpired;
            lastError = "Cl\xc3\xa9 refus\xc3\xa9" "e par Gumroad. V\xc3\xa9rifiez qu'elle "
                        "correspond bien \xc3\xa0 MeloWave Tune.";
        }
        else
        {
            // Gumroad answered and the key is no longer valid (refund, etc.)
            props->setValue ("activated", false);
            saveProps();
            state = LicenseState::TrialExpired;
            lastError = "Votre cl\xc3\xa9 n'est plus valide (remboursement ou annulation). "
                        "Contactez le support si c'est une erreur.";
        }
        sendChangeMessage();
        return;
    }

    if (isNewActivation && uses > MAX_ACTIVATIONS)
    {
        state = (getTrialDaysLeft() > 0) ? LicenseState::Trial : LicenseState::TrialExpired;
        lastError = "Cette cl\xc3\xa9 a d\xc3\xa9j\xc3\xa0 \xc3\xa9t\xc3\xa9 activ\xc3\xa9" "e sur "
                    + juce::String (MAX_ACTIVATIONS) + " machines (maximum). "
                    "Contactez le support MeloWave Studio pour r\xc3\xa9initialiser vos activations.";
        sendChangeMessage();
        return;
    }

    persistActivation (key, true);
    state = LicenseState::Activated;
    lastError.clear();
    sendChangeMessage();
}

void LicenseManager::persistActivation (const juce::String& key, bool gumroad)
{
    storedKey = key;
    props->setValue ("activated", true);
    props->setValue ("licenseKey", key);
    props->setValue ("gumroadKey", gumroad);
    props->setValue ("machineFingerprint", machineFingerprintHash());
    props->setValue ("lastVerifiedEpoch",
                     juce::String (juce::Time::getCurrentTime().toMilliseconds() / 1000.0));
    saveProps();
}

} // namespace mwtune
