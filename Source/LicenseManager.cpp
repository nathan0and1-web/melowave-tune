//==============================================================================
// MeloWave Tune - licence manager implementation (signed Ed25519 keys, offline)
//==============================================================================

#include "LicenseManager.h"
#include "LicenseConfig.h"
#include "LicenseLogic.h"
#include "LicenseVerify.h"
#include "Sha256.h"

namespace mwtune
{
using namespace licenseconfig;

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

void LicenseManager::saveProps()
{
    if (props != nullptr)
        props->saveIfNeeded();
}

void LicenseManager::setError (const juce::String& message)
{
    const juce::ScopedLock sl (lock);
    lastError = message;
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
        licenselogic::ParsedKey parsed;
        if (licenseverify::verifyLicenseKey (storedKey, &parsed))
        {
            if (storedFingerprint == machineFingerprintHash())
            {
                const juce::ScopedLock sl (lock);
                activatedSerial = parsed.serial;
                state = LicenseState::Activated;
                return;
            }
            // Same key, different machine: ask for a fresh activation so
            // the binding moves to this computer.
            setError (juce::String::fromUTF8 ("Cette clé était activée sur une autre machine. "
                                              "Cliquez sur Activer pour l'utiliser sur cet ordinateur."));
        }
        else
        {
            // Stored key no longer verifies (e.g. a v1.0.0 key from the
            // old system): drop the activation, fall back to the trial.
            props->setValue ("activated", false);
            saveProps();
        }
    }

    state = (getTrialDaysLeft() > 0) ? LicenseState::Trial : LicenseState::TrialExpired;
}

int LicenseManager::getTrialDaysLeft() const
{
    if (props == nullptr) return TRIAL_DAYS;
    return licenselogic::trialDaysLeft (props->getValue ("firstRunEpoch").getDoubleValue(),
                                         juce::Time::getCurrentTime().toMilliseconds() / 1000.0);
}

juce::String LicenseManager::getStatusMessage() const
{
    switch (state.load())
    {
        case LicenseState::Activated:
            return juce::String::fromUTF8 ("Licence activée. Merci !");
        case LicenseState::Trial:
        {
            const int days = getTrialDaysLeft();
            return juce::String::fromUTF8 ("Essai gratuit : ") + juce::String (days)
                   + (days > 1 ? juce::String::fromUTF8 (" jours restants") : juce::String::fromUTF8 (" jour restant"))
                   + juce::String::fromUTF8 (" (plugin complet).");
        }
        case LicenseState::TrialExpired:
            return juce::String::fromUTF8 ("Essai terminé. Activez MeloWave Tune (")
                   + juce::String (PRICE_LABEL)
                   + juce::String::fromUTF8 (" sur Payhip) pour continuer sans coupures.");
        default:
            return {};
    }
}

juce::String LicenseManager::getLastError() const
{
    const juce::ScopedLock sl (lock);
    return lastError;
}

juce::String LicenseManager::getActivatedSerial() const
{
    const juce::ScopedLock sl (lock);
    return activatedSerial;
}

//==============================================================================
bool LicenseManager::isValidSignedKey (const juce::String& key)
{
    return licenseverify::verifyLicenseKey (key);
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
    setError ({});

    if (key.isEmpty())
    {
        setError (juce::String::fromUTF8 ("Entrez votre clé de licence (reçue par e-mail après l'achat)."));
        sendChangeMessage();
        return false;
    }

    licenselogic::ParsedKey parsed;
    juce::String reason;
    if (! licenseverify::verifyLicenseKey (key, &parsed, &reason))
    {
        if (reason == "signature")
            setError (juce::String::fromUTF8 ("Clé invalide : la signature ne correspond pas. "
                                              "Vérifiez que vous avez copié la clé entière, sans espace."));
        else
            setError (juce::String::fromUTF8 ("Format de clé non reconnu. La clé commence par « MWT2. » "
                                              "et se trouve dans l'e-mail reçu après l'achat."));
        state = (getTrialDaysLeft() > 0) ? LicenseState::Trial : LicenseState::TrialExpired;
        sendChangeMessage();
        return false;
    }

    persistActivation (key, parsed.serial);
    state = LicenseState::Activated;
    sendChangeMessage();
    return true;
}

void LicenseManager::persistActivation (const juce::String& key, const juce::String& serial)
{
    storedKey = key;
    {
        const juce::ScopedLock sl (lock);
        activatedSerial = serial;
        lastError.clear();
    }
    props->setValue ("activated", true);
    props->setValue ("licenseKey", key);
    props->setValue ("licenseSerial", serial);
    props->setValue ("machineFingerprint", machineFingerprintHash());
    props->setValue ("activatedEpoch",
                     juce::String (juce::Time::getCurrentTime().toMilliseconds() / 1000.0));
    saveProps();
}

} // namespace mwtune
