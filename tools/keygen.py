#!/usr/bin/env python3
"""MeloWave Tune - générateur de clés de licence signées Ed25519 (vente Payhip).

Format de clé (v1.0.1, compatible avec la limite Payhip de 100 caractères) :
    MWT2.<base64url sans padding de 68 octets>   -> 96 caractères au total
    68 octets = serial 4 octets (big-endian) || signature Ed25519 (64 octets)
    message signé = "TUNE|MWT-000001|3" (produit | serial | activations max)

Usage :
    python3 tools/keygen.py            # pool de 10 000 clés (max Payhip)
    python3 tools/keygen.py 500        # pool de 500 clés

Sorties :
    tools/keys/private.pem   CLÉ PRIVÉE Ed25519 - ne jamais committer/partager
    tools/keys/pool.csv      clés à importer dans Payhip (une par ligne,
                             sans en-tête, serials MWT-000001..MWT-010000)
    tools/keys/test-key.txt  clé de test pour Nathan (serial MWT-100001,
                             hors pool, jamais vendue)
    Source/LicensePublicKey.h  clé publique embarquée dans le plugin

La paire Ed25519 n'est générée qu'une fois : si tools/keys/private.pem
contient déjà une clé Ed25519, elle est réutilisée (les clés déjà vendues
restent valides). Cette paire est propre à MeloWave Tune : ne jamais
réutiliser la clé privée de MeloWave Pump (et inversement).

Dépendance : le module Python `cryptography` (pip install cryptography).
"""
import base64
import os
import sys

try:
    from cryptography.hazmat.primitives import serialization
    from cryptography.hazmat.primitives.asymmetric.ed25519 import (
        Ed25519PrivateKey,
    )
except ImportError:
    sys.exit("Module 'cryptography' manquant : pip install cryptography")

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KEYS_DIR = os.path.join(ROOT, "tools", "keys")
PRIVATE_PEM = os.path.join(KEYS_DIR, "private.pem")
POOL_CSV = os.path.join(KEYS_DIR, "pool.csv")
TEST_KEY = os.path.join(KEYS_DIR, "test-key.txt")
PUBLIC_HEADER = os.path.join(ROOT, "Source", "LicensePublicKey.h")

PRODUCT = "TUNE"
MAX_ACTIVATIONS = 3
TEST_SERIAL = 100001
KEY_LEN = 96        # longueur exacte de toutes les clés MWT2
MAX_KEY_LEN = 100   # limite Payhip par clé importée


def b64url(data: bytes) -> str:
    return base64.urlsafe_b64encode(data).decode().rstrip("=")


def serial_str(serial: int) -> str:
    return f"MWT-{serial:06d}"


def message_for(serial: int) -> bytes:
    return f"{PRODUCT}|{serial_str(serial)}|{MAX_ACTIVATIONS}".encode()


def make_key(priv: Ed25519PrivateKey, serial: int) -> str:
    sig = priv.sign(message_for(serial))
    assert len(sig) == 64
    return "MWT2." + b64url(serial.to_bytes(4, "big") + sig)


def ensure_keypair():
    """Returns (private_key, fresh_bool)."""
    os.makedirs(KEYS_DIR, exist_ok=True)
    if os.path.exists(PRIVATE_PEM):
        with open(PRIVATE_PEM, "rb") as f:
            data = f.read()
        key = serialization.load_pem_private_key(data, password=None)
        if isinstance(key, Ed25519PrivateKey):
            return key, False
        sys.exit(f"{PRIVATE_PEM} n'est pas une clé Ed25519 : "
                 "vérifie manuellement avant de continuer.")
    key = Ed25519PrivateKey.generate()
    pem = key.private_bytes(
        serialization.Encoding.PEM,
        serialization.PrivateFormat.PKCS8,
        serialization.NoEncryption(),
    )
    with open(PRIVATE_PEM, "wb") as f:
        f.write(pem)
    os.chmod(PRIVATE_PEM, 0o600)
    return key, True


def write_public_header(pub_raw: bytes) -> None:
    assert len(pub_raw) == 32
    rows = []
    for i in range(0, 32, 8):
        rows.append("    " + ", ".join(f"0x{b:02x}" for b in pub_raw[i:i + 8]) + ",")
    content = (
        "// MeloWave Tune - clé publique Ed25519 de vérification des licences.\n"
        "// Généré par tools/keygen.py. La clé privée correspondante reste chez\n"
        "// MeloWave Studio (tools/keys/private.pem, jamais publiée).\n"
        "#pragma once\n"
        "#include <cstdint>\n"
        "namespace mwtune::licenseconfig {\n"
        "inline constexpr uint8_t ED25519_PUBLIC_KEY[32] = {\n"
        + "\n".join(rows) + "\n"
        "};\n"
        f'inline constexpr const char* ED25519_PUBLIC_KEY_HEX = "{pub_raw.hex()}";\n'
        "} // namespace mwtune::licenseconfig\n"
    )
    with open(PUBLIC_HEADER, "w") as f:
        f.write(content)


def verify_key(pub, key: str) -> int:
    """Returns the serial if the key is valid, else raises."""
    assert key.startswith("MWT2."), "préfixe MWT2. manquant"
    raw = base64.urlsafe_b64decode(key[5:] + "=" * (-len(key[5:]) % 4))
    assert len(raw) == 68, f"longueur décodée {len(raw)} != 68"
    serial = int.from_bytes(raw[:4], "big")
    pub.verify(raw[4:], message_for(serial))  # lève InvalidSignature si faux
    return serial


def main() -> None:
    pool_size = int(sys.argv[1]) if len(sys.argv) > 1 else 10000
    if not (1 <= pool_size <= 10000):
        sys.exit("La taille du pool doit être entre 1 et 10000 (max Payhip).")

    priv, fresh = ensure_keypair()
    pub = priv.public_key()
    write_public_header(pub.public_bytes_raw())

    keys = [make_key(priv, i) for i in range(1, pool_size + 1)]

    # Auto-vérification complète avant écriture : signature, longueur, unicité.
    serials = [verify_key(pub, k) for k in keys]
    assert serials == list(range(1, pool_size + 1)), "serials du pool incorrects"
    assert len(set(keys)) == len(keys), "clés dupliquées dans le pool"
    assert all(len(k) == KEY_LEN for k in keys), "une clé ne fait pas 96 caractères"
    assert KEY_LEN <= MAX_KEY_LEN

    with open(POOL_CSV, "w") as f:
        f.write("\n".join(keys) + "\n")

    test_key = make_key(priv, TEST_SERIAL)
    assert verify_key(pub, test_key) == TEST_SERIAL
    assert len(test_key) == KEY_LEN
    assert test_key not in keys, "clé de test présente dans le pool !"
    with open(TEST_KEY, "w") as f:
        f.write(test_key + "\n")

    print(f"Paire Ed25519 : {'générée' if fresh else 'réutilisée'} ({PRIVATE_PEM})")
    print(f"Clé publique écrite : {PUBLIC_HEADER}")
    print(f"Pool Payhip : {len(keys)} clés (MWT-000001..MWT-{pool_size:06d}) -> {POOL_CSV}")
    print(f"Longueur des clés : {KEY_LEN} caractères (limite Payhip : {MAX_KEY_LEN})")
    print(f"Clé de test (serial MWT-{TEST_SERIAL}, hors pool) : {TEST_KEY}")
    print("RAPPEL : tools/keys/private.pem ne doit jamais être committée ni partagée.")


if __name__ == "__main__":
    main()
