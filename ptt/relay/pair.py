"""Generate a private LAN relay certificate and Arduino settings locally."""
import argparse
from datetime import datetime, timedelta, timezone
import getpass
import ipaddress
from pathlib import Path
import secrets

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import rsa
from cryptography.x509.oid import NameOID, ExtendedKeyUsageOID

from server import private_ip

HERE = Path(__file__).resolve().parent

def c_string(value):
    return '"' + ''.join(f"\\{b:03o}" for b in value.encode("utf-8")) + '"'

def pair(ip, ssid, password, directory, config):
    if not 1 <= len(ssid.encode()) <= 32 or not 8 <= len(password.encode()) <= 63:
        raise ValueError("Enter a Wi-Fi SSID and an 8–63 byte WPA2/WPA3 passphrase")
    if any(ord(c) < 32 for c in ssid + password):
        raise ValueError("Control characters are not supported")
    if directory.exists() or config.exists():
        raise ValueError("A pairing already exists. Back up and move both private/ and axl_local.h before re-pairing.")
    key = rsa.generate_private_key(public_exponent=65537, key_size=2048)
    name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, ip)])
    now = datetime.now(timezone.utc)
    cert = (
        x509.CertificateBuilder().subject_name(name).issuer_name(name)
        .public_key(key.public_key()).serial_number(x509.random_serial_number())
        .not_valid_before(now - timedelta(days=1)).not_valid_after(now + timedelta(days=365))
        .add_extension(x509.BasicConstraints(ca=True, path_length=0), critical=True)
        .add_extension(x509.SubjectAlternativeName([x509.IPAddress(ipaddress.IPv4Address(ip)), x509.DNSName(ip)]), critical=False)
        .add_extension(x509.ExtendedKeyUsage([ExtendedKeyUsageOID.SERVER_AUTH]), critical=False)
        .sign(key, hashes.SHA256())
    ).public_bytes(serialization.Encoding.PEM)
    token = secrets.token_hex(32)
    directory.mkdir(mode=0o700)
    (directory / "server.pem").write_bytes(cert)
    (directory / "token.txt").write_text(token, encoding="ascii")
    with (directory / "server-key.pem").open("xb") as f:
        f.write(key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
    config.write_text(
        "#pragma once\n#define AXL_PAIRED 1\n" +
        f"static constexpr char AXL_SSID[] = {c_string(ssid)};\n" +
        f"static constexpr char AXL_WIFI_PASSWORD[] = {c_string(password)};\n" +
        f'static constexpr char AXL_URL[] = "https://{ip}:8766/v1/ptt";\n' +
        f'static constexpr char AXL_TOKEN[] = "{token}";\n' +
        f"static constexpr unsigned long AXL_PAIR_EPOCH = {int(now.timestamp())}UL;\n" +
        'static constexpr char AXL_CERT[] = R"PEM(' + cert.decode("ascii") + ')PEM";\n', encoding="ascii")

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--bind", type=private_ip, required=True)
    args = ap.parse_args()
    try:
        pair(args.bind, input("Home Wi-Fi name: "), getpass.getpass("Home Wi-Fi password: "),
             HERE / "private", HERE.parent / "firmware" / "AXL_PTT" / "axl_local.h")
        print("Pairing created. Keep the generated files and paired firmware private.")
    except (OSError, ValueError) as e:
        ap.exit(1, f"Pairing failed: {e}\n")

if __name__ == "__main__":
    main()
