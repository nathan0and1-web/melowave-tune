#pragma once
// Ed25519 signature verification for MWT2 licence keys.
// Pure offline check (Ed25519.h) shared by LicenseManager and the
// license_test console app. No juce_cryptography needed anymore.
#include <juce_core/juce_core.h>
#include "Ed25519.h"
#include "LicenseLogic.h"
#include "LicensePublicKey.h"

namespace mwtune::licenseverify {

// Full check: parse + Ed25519 signature against the given public key.
// On failure, errorOut (if given) receives a machine-readable reason
// ("format", "encoding", "serial", "signature").
inline bool verifyLicenseKey(const std::string& key,
                             const uint8_t publicKey[32],
                             licenselogic::ParsedKey* parsedOut = nullptr,
                             std::string* errorOut = nullptr)
{
    auto parsed = licenselogic::parseLicenseKey(key);
    if (parsedOut != nullptr)
        *parsedOut = parsed;
    if (!parsed.ok)
    {
        if (errorOut != nullptr)
            *errorOut = parsed.error;
        return false;
    }
    if (!ed25519::verify(publicKey, parsed.message, parsed.signature.data()))
    {
        if (errorOut != nullptr)
            *errorOut = "signature";
        return false;
    }
    return true;
}

// JUCE-string wrapper against an explicit public key (tests).
inline bool verifyLicenseKey(const juce::String& key,
                             const uint8_t publicKey[32],
                             licenselogic::ParsedKey* parsedOut = nullptr,
                             juce::String* errorOut = nullptr)
{
    std::string reason;
    const bool ok = verifyLicenseKey(key.toStdString(), publicKey, parsedOut, &reason);
    if (!ok && errorOut != nullptr)
        *errorOut = juce::String(reason);
    return ok;
}

// Production-key convenience wrapper (embedded Ed25519 public key).
inline bool verifyLicenseKey(const juce::String& key,
                             licenselogic::ParsedKey* parsedOut = nullptr,
                             juce::String* errorOut = nullptr)
{
    return verifyLicenseKey(key, licenseconfig::ED25519_PUBLIC_KEY, parsedOut, errorOut);
}

} // namespace mwtune::licenseverify
