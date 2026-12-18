# Crypto vector and TLS interoperability receipt — 2026-12-16

Jet a0.0.47-dev, executable SHA-256 `ec726fdb8ff27d512febeefd4ad976ccebc85a06680d0ff30552ed8c3d8c97ce`, Linux x86-64. Peers: OpenSSL 3.6.5 and Mbed TLS 3.6.7 (50726656). These results cover selected operations in 94 upstream files and both public-policy and constrained engine exchanges, **not** full upstream equivalence.

## Peers

Use the [3.6.7 release archive](https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.7/mbedtls-3.6.7.tar.bz2), SHA-256 `a7e8bcbec0e6f761b4af24f25677626b35f762f68eef79c08677a363212d11f6`. With `peer` set to its extracted directory outside the checkout and `jet` to the compiler executable, reproduce the retired vendor configuration (default plus pthread threading):

```sh
(cd "$peer" && export CFLAGS='-O1 -DMBEDTLS_THREADING_C -DMBEDTLS_THREADING_PTHREAD -pthread' &&
 make -j2 lib && make -C programs -j2 ssl/ssl_server2 ssl/ssl_client2)
export PATH="$peer/programs/ssl:$PATH"
```

The C programs run only as external peers. Neither the library nor its test data is linked or copied into Core.

## Pure Jet vector checks

From the checkout root:

```sh
cache="${XDG_CACHE_HOME:-$HOME/.cache}/jet/vectors/mbed-tls/3.6.7"
mkdir -p "$cache"
cp "$peer"/tests/suites/*.data "$cache/"
cp "$peer"/framework/data_files/hash_file_[123] "$cache/"
awk -F'"' '/^pk_write_/ { print $2; if ($4) print $4 }' "$peer/tests/suites/test_suite_pkwrite.data" |
    sort -u | while read -r key; do cp "$peer/tests/$key" "$cache/"; done
"$jet" test Core/Crypto/Assurance.jet --filter 'Mbed TLS' -O1
"$jet" test Core/Crypto/Assurance.jet --filter 'Wycheproof Ed25519' -O1
"$jet" test Core/Crypto/PEM.jet --filter 'Encrypted blocks' -O1
"$jet" test Core/Crypto/X509CRL.jet --filter list -O1
```

The release contains **43,989 invocation records in 140 `.data` files** (description, optional `depends_on:` and invocation). Counts are not unique inputs or combinations of C configuration flags. The O1 test passed (1 passed, 0 failed, 0 skipped). It verifies the inventory of all 140 files and compares **29,132 records** in 94 files:

- **26,025** match on the operation tested, including accepted/rejected inputs. Negative cases generally compare rejection, not the C error number. The PSA multipart AEAD records check ciphertext, plaintext and authentication, not the C state machine. The `constant_time` vectors check functional results, not information flow.
- **3,033** match only on key material or format: 2,972 storage records check magic/version, bit count, payload length and bytes; 61 lifecycle records exercise export and re-import through scoped Jet secrets. These do **not** test PSA policy, key handles, slots, persistence across restarts or driver dispatch.
- **74** disagree and are excluded from the 29,058 matching checks. `Tests/Cases/Crypto/mbed-tls-vectors.tsv` starts with the pinned source path. Each row gives the file, matches, SHA-256 digest, total invocations, runner and optional one-based disagreement ordinals. The test rejects duplicate files, changed digests, counts or disagreement lists. `inventory` means **no** operation was tested.

Disagreements: `pkcs7` 39 ASN.1 mutations accepted; `x509parse` 15 non-INTEGER serial tags and two explicit v1 CRL versions rejected; `x509write` five name/attribute cases; `pkparse` one compressed EC key accepted; `asn1parse` one empty BIT STRING with seven unused bits rejected; `pk` one incorrect PSS salt length rejected (the peer's non-PSA configuration also rejects it).

The other ten disagreements are `lmots` 14 and `lms` 22–24 (Jet accepts public-key parameter combinations the peer rejects) and `oid` 4–9 (different extended-key-usage description strings).

### Per-suite results

Matching checks / upstream records, omitting `test_suite_` and `.data`. The six PSA storage and lifecycle files in the last two rows are material/format checks only.

| Family | Suite counts |
| --- | --- |
| MPI | `bignum.generated` 1786/1786, `bignum_core.generated` 9247/9247, `bignum_mod.generated` 1932/1932, `bignum_mod_raw.generated` 2577/2577 |
| MPI operations | `bignum.misc` 181/651, `bignum_core.misc` 50/182, `bignum_mod.misc` 2/121, `bignum_mod_raw` 13/59, `bignum_random` 6/111 |
| DRBG and selection | `ctr_drbg` 258/294, `hmac_drbg.misc` 9/37, `constant_time` 169/288 |
| Symmetric primitives | `aes.rest` 4/7, `des` 82/84, `cmac` 10/24, `nist_kw` 98/127 |
| Key agreement and curves | `dhm` 33/39, `ecjpake` 36/79, `ecp` 19/558, `ecp.generated` 229/229 |
| Signatures and padding | `lmots` 11/17, `lms` 20/25, `pkcs1_v15` 1/14, `pkcs1_v15.constant_time` 14/18 |
| Encodings | `base64` 84/96, `oid` 57/74 |
| DRBG | `hmac_drbg.no_reseed` 300/300, `hmac_drbg.nopr` 300/300, `hmac_drbg.pr` 300/300, `random` 4/13 |
| AES | `aes.cbc` 72/72, `aes.cfb` 132/132, `aes.ctr` 44/44, `aes.ecb` 77/80, `aes.ofb` 8/8, `aes.xts` 38/47 |
| Block and stream | `aria` 29/31, `block_cipher` 63/64, `camellia` 58/60, `ccm` 361/460, `chacha20` 8/10, `chachapoly` 6/9, `poly1305` 12/13 |
| Cipher | `cipher.aes` 600/618, `cipher.aria` 84/88, `cipher.camellia` 263/279, `cipher.ccm` 216/216, `cipher.chacha20` 28/34, `cipher.chachapoly` 30/36 |
| Cipher | `cipher.constant_time` 64/64, `cipher.des` 141/156, `cipher.gcm` 1184/1187, `cipher.nist_kw` 68/70, `cipher.null` 24/24, `cipher.padding` 52/56 |
| GCM | `gcm.aes128_de` 168/352, `gcm.aes128_en` 168/352, `gcm.aes192_de` 168/338, `gcm.aes192_en` 168/338, `gcm.aes256_de` 168/338, `gcm.aes256_en` 168/338, `gcm.camellia` 54/54, `gcm.misc` 3/4 |
| Digests and derivation | `hkdf` 21/26, `md` 313/316, `mdx` 15/17, `shax` 581/606, `pkcs5` 62/68, `pkcs12` 12/18 |
| Public key | `ecdh` 9/38, `ecdsa` 50/106, `pk` 39/407, `pkcs1_v21` 66/323, `rsa` 48/250 |
| Formats | `asn1parse` 163/211, `asn1write` 132/132, `pem` 16/23, `pkcs7` 736/821, `pkparse` 36/594, `pkwrite` 39/39, `x509parse` 332/878, `x509write` 31/80 |
| PSA primitives | `psa_crypto` 537/1975, `psa_crypto_constant_time` 10/10, `psa_crypto_hash` 167/167, `psa_crypto_low_hash.generated` 42/42 |
| PSA output bytes | `psa_crypto.pbkdf2` 1/4, `psa_crypto_util` 8/47 |
| PSA lifecycle | `psa_crypto.persistent` 10/10, `psa_crypto_persistent_key` 14/75, `psa_crypto_slot_management` 37/71 |
| PSA storage | `psa_crypto_storage_format.current` 1457/1457, `psa_crypto_storage_format.misc` 4/5, `psa_crypto_storage_format.v0` 1511/1511 |

The three other O1 filters passed 1, 1 and 3 tests respectively, none failed or skipped. The 210 Wycheproof Ed25519 cases are independent of the Mbed TLS count.

The MPI miscellaneous checks include arithmetic and conditional limb operations, not C buffer or residue-width contracts. `ecp.generated` compares modular reductions; `ecp` checks private keys. `dhm` checks group rejection or agreement of two Jet endpoints, not peer interop. `ecjpake` checks round-one parsing. CTR_DRBG uses the default AES-256 configuration. The two PSA output checks cover PBKDF2-HMAC-SHA256 and successful raw ECDSA-to-DER conversions, not the derivation or driver API.

`pkwrite` compares exact PEM and DER bytes, including public keys derived from private keys, not PSA opaque keys or all C buffer sizes. `random` checks distinct 32-byte outputs from two independently seeded generators for CTR_DRBG and three HMAC_DRBG digests. `gcm.misc` checks empty IV rejection and a one-byte update at each cumulative AAD and data limit, not null pointers or oversized C buffers.

**14,857 records are untested**: 6,756 in 70 partially compared files and 8,101 in 46 inventory-only files. Only 24 files match on every record within the scope above. The earlier 21,301-record subset passed at O0, O1 and O2; those results do not extend to the expanded set. These direct runs do not establish a passing compiler core profile; the previous profile attempt stopped in `Core/Events/Events.jet`.

### Inventory only

These are the remaining suite names. Inventory is not an exemption: in particular, peer exchanges below do not run SSL vectors, and direct primitive tests do not cover PSA policy, error injection or C dispatch.

- Crypto: `block_cipher.psa`, `cipher.misc`, `constant_time_hmac`, `entropy`, `md.psa`.
- Transport: `mps`, `net`, `ssl`, `ssl.records`, `ssl.tls-defrag`, `ssl_decrypt.misc`.
- PSA: `psa_crypto.concurrent`, `psa_crypto_attributes`, `psa_crypto_driver_wrappers`, `psa_crypto_ecp`, `psa_crypto_entropy`, `psa_crypto_generate_key.generated`, `psa_crypto_init`, `psa_crypto_memory`, `psa_crypto_metadata`, `psa_crypto_not_supported.generated`, `psa_crypto_not_supported.misc`, `psa_crypto_op_fail.generated`, `psa_crypto_op_fail.misc`, `psa_crypto_pake`, `psa_crypto_se_driver_hal`, `psa_crypto_se_driver_hal_mocks`, `psa_its`.
- C configuration and infrastructure: `alignment`, `common`, `config.crypto_combinations`, `config.mbedtls_boolean`, `config.psa_boolean`, `config.psa_combinations`, `config.tls_combinations`, `debug`, `error`, `memory_buffer_alloc`, `platform`, `platform_printf`, `platform_threading`, `platform_unix`, `platform_util`, `test_helpers`, `timing`, `version`.

## Constant-time evidence

```sh
"$jet" test Core/Crypto/Assurance.jet --filter 'AES-CCM' -O1
for t in 0 1 2; do
    JET_X64_EMIT_LOG=Core/Crypto/,Core/Net/TLS/ JET_X64_EMIT_LOG_REPORT="$scratch/o$t.log" \
        "$jet" test Core/Crypto/Assurance.jet -O$t --filter emission || exit 1
done
fixture=Tests/Cases/CoreNetTLS/ConstantTimePrimitivesEmitNoSecretBranchOrIndex.fixture
"$jet" build "$fixture/check.jet" -O2 --output-dir "$scratch"
"$scratch/check" "$fixture/secrets.txt" "$scratch/o0.log" "$scratch/o1.log" "$scratch/o2.log"
```

With `scratch` an external temporary directory, the two timing tests and the emission entry passed (3 passed, 0 failed, 0 skipped). The timing samples include X448, P-521, AES-128-CCM sealing, AES-256-CCM forged tags, ARIA, Camellia, CTR_DRBG and PBKDF2. The entry also exercises CCM authentication and CMAC with 128- and 256-bit keys.

The separately compiled verifier passed on two existing sets of O0/O1/O2 logs. Each log contained 1,041 functions. Secrets reached 659/543/382 functions in 1,516/1,144/850 instances respectively. Both sets gave 92/76/76 expected findings, zero unexpected findings and zero missing roots. Run the three levels together: the verifier requires every expected function to produce a finding somewhere across the supplied logs. These checks cover the logged x86-64 paths and declared secrets, not every secret-dependent primitive.

## Loopback exchanges

```sh
python3 Tests/Cases/TLSInterop/matrix.py "$jet"
"$jet" test Core/Net/TLS/Server12.jet --filter 'client roots' -O1
"$jet" test Core/Net/TLS/Server12.jet --filter X448 -O1
"$jet" test Core/Net/TLS/Server13.jet --filter X448 -O1
```

**144 passed, 0 failed.** The case `TLSInterop/core_tls_matrix_against_openssl_and_mbed_tls` invokes this driver. Each cell requires certificate verification and an HTTP exchange. Cell labels name the external peer's role. The matrix is the Cartesian product of:

- OpenSSL or Mbed TLS, each as client and server;
- TLS 1.2 or 1.3, RSA or ECDSA server identity;
- AES-128-GCM/SHA-256, AES-256-GCM/SHA-384 or ChaCha20-Poly1305/SHA-256 (ECDHE-RSA or ECDHE-ECDSA on TLS 1.2);
- X25519, P-256 or P-384 key exchange.

All 72 external-server cells required Core to present its client certificate. The reverse 72 verify Core's server, not client authentication by Core. For TLS 1.2 ECDSA the P-384-only clients use a temporary P-384 chain. X25519 clients must also advertise the leaf's P-256 curve; the driver checks the peer's reported ephemeral key to rule out fallback. Other cells advertise one exchange group.

**Private engine: 328 passed, 0 failed.** The driver copies checkout Core sources and the part registry into its temporary directory, appends `engine.template` to the private engine module and runs the constrained test at O1. This tests the checkout without extending `policy_suites` or `policy_groups` in `Core/Net/TLS.jet`. The public applications above are built separately using the supplied toolchain's Core.

The 320 mutual-authentication exchanges require a verified chain at each end, the configured version and suite, and HTTP data. Each peer and role uses five groups (the three above plus X448 and P-521) and 16 version/identity/suite combinations. TLS 1.2 adds AES-128-CCM and AES-256-CCM for ECDHE-ECDSA only; TLS 1.3 adds AES-128-CCM/SHA-256 for both identities. These include 80 CCM, 64 X448 and 64 P-521 exchanges (overlapping subsets). The Core server authenticates the client in 160 exchanges. Eight further probes require Core to reject missing and untrusted client chains with each peer on each version. The three direct handshake filters each passed 1 test, 0 failed, 0 skipped.

The matrix does not cover the entire upstream TLS catalogue. Its engine-only suites, groups and reverse client authentication are not evidence of equivalent public-policy support.
