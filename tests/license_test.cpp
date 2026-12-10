// MeloWave Tune - Ed25519 licence verification tests (JUCE console app)
//
// Mode 1 (default, self-contained): builds a throwaway Ed25519 keypair
// from a fixed seed with the in-repo Ed25519.h signer, signs licence
// messages the same way tools/keygen.py does, and checks the production
// verification path accepts valid keys and rejects tampered variants.
// No secrets in the repo.
//
// Mode 2 (cross-test with the real keygen): pass the path of a key file
// (e.g. tools/keys/test-key.txt or a file holding the first pool key);
// the key is verified against the production public key embedded in the
// plugin, and tampered variants of it must be rejected. This proves
// Python keygen -> C++ verifier compatibility end to end.
#include <JuceHeader.h>
#include "Ed25519.h"
#include "LicenseLogic.h"
#include "LicenseVerify.h"
#include <cstdio>
#include <cstring>

using namespace mwtune;

static int total = 0, failed = 0;
#define CHECK(cond,msg) do{ total++; if(!(cond)){ failed++; std::printf("FAIL %s (line %d)\n",msg,__LINE__);} else std::printf("ok   %s\n",msg);}while(0)

static juce::String signSerial (const uint8_t seed[32], uint32_t serial)
{
    uint8_t sig[64];
    ed25519::sign (seed, licenselogic::signedMessage (serial), sig);
    return juce::String (licenselogic::buildLicenseKey (serial, sig));
}

static juce::String tamperSerial (const juce::String& key)
{
    auto parsed = licenselogic::parseLicenseKey (key.toStdString());
    return juce::String (licenselogic::buildLicenseKey (parsed.serialNumber + 1,
                                                        parsed.signature.data()));
}

static juce::String tamperSignature (const juce::String& key)
{
    auto parsed = licenselogic::parseLicenseKey (key.toStdString());
    auto sig = parsed.signature;
    if (! sig.empty())
        sig[sig.size() / 2] ^= 0x01;
    return juce::String (licenselogic::buildLicenseKey (parsed.serialNumber, sig.data()));
}

int main (int argc, char** argv)
{
    if (argc > 1)
    {
        // Cross-test against the production keypair via tools/keygen.py.
        juce::File f { juce::String (argv[1]) };
        if (! f.existsAsFile())
        {
            std::printf ("FAIL key file not found: %s\n", argv[1]);
            return 1;
        }
        juce::String key = f.loadFileAsString().trim();
        CHECK (key.length() == 96 && key.length() <= 100, "keygen key is 96 chars (Payhip limit 100)");
        licenselogic::ParsedKey parsed;
        juce::String reason;
        bool ok = licenseverify::verifyLicenseKey (key, &parsed, &reason);
        CHECK (ok, "keygen key accepted by production verifier");
        if (! ok)
            std::printf ("     reason: %s\n", reason.toRawUTF8());
        CHECK (parsed.product == "TUNE" && parsed.activations == 3, "keygen key fields parsed");
        CHECK (! licenseverify::verifyLicenseKey (tamperSerial (key)), "keygen key, tampered serial rejected");
        CHECK (! licenseverify::verifyLicenseKey (tamperSignature (key)), "keygen key, tampered signature rejected");
        CHECK (! licenseverify::verifyLicenseKey (key.dropLastCharacters (4)), "keygen key, truncated rejected");
        std::printf ("\n%d/%d licence cross-tests passed\n", total - failed, total);
        return failed ? 1 : 0;
    }

    // Self-contained roundtrip with a throwaway keypair (fixed seed).
    uint8_t seed[32];
    for (int i = 0; i < 32; ++i) seed[i] = (uint8_t) (i * 7 + 1);
    uint8_t pub[32];
    ed25519::publicKeyFromSeed (seed, pub);

    juce::String key = signSerial (seed, 42);
    CHECK (key.startsWith ("MWT2."), "signed key has MWT2. prefix");
    CHECK (key.length() == 96 && key.length() <= 100, "signed key is 96 chars (Payhip limit 100)");

    licenselogic::ParsedKey parsed;
    juce::String reason;
    bool ok = licenseverify::verifyLicenseKey (key, pub, &parsed, &reason);
    CHECK (ok, "valid signed key accepted");
    if (! ok)
        std::printf ("     reason: %s\n", reason.toRawUTF8());
    CHECK (parsed.serial == "MWT-000042" && parsed.activations == 3, "serial fields parsed");

    // Tolerant pasting: spaces / line breaks inside the key are stripped.
    juce::String wrapped = "  " + key.substring (0, 40) + "\n" + key.substring (40) + " \r\n";
    CHECK (licenseverify::verifyLicenseKey (wrapped, pub), "key with pasted whitespace accepted");

    CHECK (! licenseverify::verifyLicenseKey (tamperSerial (key), pub), "tampered serial rejected");
    CHECK (! licenseverify::verifyLicenseKey (tamperSignature (key), pub), "tampered signature rejected");
    CHECK (! licenseverify::verifyLicenseKey (key.dropLastCharacters (4), pub), "truncated key rejected");

    // A key signed for another product must not verify (product is bound
    // into the signed message).
    uint8_t foreignSig[64];
    ed25519::sign (seed, std::string ("PUMP|MWT-000042|3"), foreignSig);
    juce::String wrongProduct = juce::String (licenselogic::buildLicenseKey (42, foreignSig));
    juce::String wrongReason;
    CHECK (! licenseverify::verifyLicenseKey (wrongProduct, pub, nullptr, &wrongReason)
           && wrongReason == "signature", "other-product key rejected");

    // Serial 0 is not a sellable key.
    uint8_t sig0[64];
    ed25519::sign (seed, licenselogic::signedMessage (0), sig0);
    CHECK (! licenseverify::verifyLicenseKey (juce::String (licenselogic::buildLicenseKey (0, sig0)), pub),
           "serial 0 rejected");

    CHECK (! licenseverify::verifyLicenseKey (juce::String (""), pub), "empty key rejected");
    CHECK (! licenseverify::verifyLicenseKey (juce::String ("MWT1-AAAA-BBBB-CCCC-DDDD"), pub), "old MWT1 checksum format rejected");
    // A MeloWave Pump key (MWP2 prefix) must not activate Tune.
    CHECK (! licenseverify::verifyLicenseKey (juce::String ("MWP2.") + key.substring (5), pub),
           "MeloWave Pump MWP2 key rejected");

    // Every sampled serial yields exactly 96 chars (pool-wide invariant).
    bool all96 = true;
    for (uint32_t s : { 1u, 42u, 9999u, 10000u, 100001u, 999999u })
        all96 = all96 && signSerial (seed, s).length() == 96;
    CHECK (all96, "sampled serials all produce 96-char keys");
    CHECK (! licenseverify::verifyLicenseKey (juce::String ("nimporte quoi"), pub), "garbage rejected");

    // A key signed by another keypair must not verify.
    uint8_t seed2[32];
    for (int i = 0; i < 32; ++i) seed2[i] = (uint8_t) (i * 13 + 5);
    CHECK (! licenseverify::verifyLicenseKey (signSerial (seed2, 42), pub), "key from another keypair rejected");

    std::printf ("\n%d/%d licence tests passed\n", total - failed, total);
    return failed ? 1 : 0;
}
