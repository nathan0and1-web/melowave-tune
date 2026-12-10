#!/usr/bin/env python3
"""Génère des clés de licence hors-ligne MWT1 pour MeloWave Tune.

Usage :
    python3 tools/generate_license.py            # une clé
    python3 tools/generate_license.py 10         # dix clés

Format : MWT1-XXXX-XXXX-XXXX-XXXX
  - les 8 premiers caractères (hex) sont l'identifiant aléatoire,
  - les 8 derniers sont les 8 premiers hex du SHA-256(sel + identifiant),
    en majuscules. Le sel doit rester identique à OFFLINE_KEY_SALT dans
    Source/LicenseConfig.h.

Ces clés servent de secours (ventes directes, cadeaux, tests) ; l'activation
principale des acheteurs passe par Gumroad. Protection v1 simple : voir le
README, section « Licence et limites honnêtes ».
"""
import hashlib
import secrets
import sys

SALT = "MeloWaveTune-v1-2026"  # doit correspondre à Source/LicenseConfig.h


def make_key() -> str:
    payload = secrets.token_hex(4).upper()  # 8 hex chars
    checksum = hashlib.sha256((SALT + payload).encode()).hexdigest()[:8].upper()
    return f"MWT1-{payload[:4]}-{payload[4:]}-{checksum[:4]}-{checksum[4:]}"


def main() -> None:
    count = int(sys.argv[1]) if len(sys.argv) > 1 else 1
    for _ in range(count):
        print(make_key())


if __name__ == "__main__":
    main()
