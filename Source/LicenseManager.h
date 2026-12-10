//==============================================================================
// MeloWave Tune - licence manager
//
// States:
//   Trial        : full plugin for TRIAL_DAYS from first launch.
//   TrialExpired : periodic brief dropouts + banner until activation.
//   Activated    : Gumroad key (online verify, 3 machines max, 30-day
//                  offline grace) or offline MWT1 key (checksum, see
//                  tools/generate_license.py).
//
// All network access happens on a background thread; the audio thread only
// reads atomics. Configuration lives in LicenseConfig.h.
//==============================================================================

#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>
#include <atomic>

namespace mwtune
{

enum class LicenseState
{
    Trial,
    TrialExpired,
    Activated,
    Activating // background verification in progress
};

class LicenseManager : public juce::ChangeBroadcaster
{
public:
    LicenseManager();
    ~LicenseManager() override;

    LicenseState getState() const { return state.load(); }
    bool isFullyUsable() const
    {
        const auto s = state.load();
        return s == LicenseState::Trial || s == LicenseState::Activated
               || s == LicenseState::Activating;
    }

    int getTrialDaysLeft() const;
    juce::String getStatusMessage() const;   // French, for the UI
    juce::String getLastError() const;

    // Try to activate with a user-entered key. Gumroad keys go through the
    // online verify endpoint (background thread); keys starting with "MWT1-"
    // are validated offline. Returns false only for immediately-invalid input.
    bool activateWithKey (const juce::String& key);

    // Re-verify an existing Gumroad activation in the background if the
    // offline grace period has elapsed. Safe to call at startup.
    void reverifyIfNeeded();

    static bool isValidOfflineKey (const juce::String& key);
    static juce::String machineFingerprintHash();

private:
    struct VerifyThread;
    void startGumroadVerify (const juce::String& key, bool incrementUses, bool isNewActivation);
    void onGumroadResult (bool networkOk, bool success, int uses, bool isNewActivation,
                          const juce::String& key, const juce::String& rawResponse);
    void persistActivation (const juce::String& key, bool gumroad);
    void loadStoredState();
    void saveProps();

    juce::PropertiesFile::Options propsOptions;
    std::unique_ptr<juce::PropertiesFile> props;

    std::atomic<LicenseState> state { LicenseState::Trial };
    juce::String storedKey;
    juce::String lastError;
    juce::CriticalSection lock;
    std::unique_ptr<VerifyThread> verifyThread;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LicenseManager)
};

} // namespace mwtune
