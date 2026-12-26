// NetCipher.cpp -- include/NetCipher.h. Port only. The names in the comments are those of the Noise specification.
#include "NetCipher.h"
#include <monocypher.h>
#include <string.h>

static const char PROTOCOL_NAME[] = "Noise_NK_25519_ChaChaPoly_BLAKE2b";
static const size_t HASH_BLOCK = 128;       // of BLAKE2b

static_assert(sizeof(PROTOCOL_NAME) - 1 <= NET_HASH_SIZE, "a longer name would have to be hashed");

void NetPublicKey(unsigned char *publicKey, const unsigned char *secretKey) { crypto_x25519_public_key(publicKey, secretKey); }

void NetKeyedHash(unsigned char *hash, const unsigned char *key, int keySize, const unsigned char *data, int size)
{
    crypto_blake2b_keyed(hash, (size_t)NET_KEY_SIZE, key, (size_t)keySize, data, (size_t)size);
}

bool NetIsSame16(const unsigned char *a, const unsigned char *b) { return crypto_verify16(a, b) == 0; }

cNetCipher::~cNetCipher() { crypto_wipe(m_key, sizeof(m_key)); }
void cNetCipher::SetKey(const unsigned char *key) { memcpy(m_key, key, sizeof(m_key)); }

// As in RFC 8439. The nonce is four zeros and the counter with its lowest byte first.
static void Begin(crypto_aead_ctx &context, const unsigned char *key, uint64_t counter)
{
    unsigned char nonce[12] = {};
    for (int i = 0; i < 8; i++)
        nonce[4 + i] = (unsigned char)(counter >> (8 * i) & 0xff);
    crypto_aead_init_ietf(&context, key, nonce);
}

void cNetCipher::Seal(unsigned char *to, const unsigned char *content, int size, const unsigned char *open, int openSize, uint64_t counter) const
{
    crypto_aead_ctx context;
    Begin(context, m_key, counter);
    crypto_aead_write(&context, to, to + size, open, (size_t)openSize, content, (size_t)size);
    crypto_wipe(&context, sizeof(context));
}

int cNetCipher::Open(unsigned char *to, const unsigned char *sealed, int size, const unsigned char *open, int openSize, uint64_t counter) const
{
    if (size < NET_TAG_SIZE)
        return 0;
    const int length = size - NET_TAG_SIZE;
    crypto_aead_ctx context;
    Begin(context, m_key, counter);
    const int result = crypto_aead_read(&context, to, sealed + length, open, (size_t)openSize, sealed, (size_t)length);
    crypto_wipe(&context, sizeof(context));
    return result == 0;
}

// HMAC (RFC 2104) with BLAKE2b, of two pieces one after the other.
static void KeyedHash(unsigned char *hash, const unsigned char *key, const unsigned char *first, size_t firstSize, const unsigned char *second, size_t secondSize)
{
    unsigned char block[HASH_BLOCK], inner[NET_HASH_SIZE];
    crypto_blake2b_ctx context;
    for (size_t i = 0; i < HASH_BLOCK; i++)
        block[i] = (unsigned char)((i < (size_t)NET_HASH_SIZE ? key[i] : 0) ^ 0x36);
    crypto_blake2b_init(&context, NET_HASH_SIZE);
    crypto_blake2b_update(&context, block, sizeof(block));
    crypto_blake2b_update(&context, first, firstSize);
    crypto_blake2b_update(&context, second, secondSize);
    crypto_blake2b_final(&context, inner);
    for (unsigned char &byte : block)
        byte ^= 0x36 ^ 0x5c;
    crypto_blake2b_init(&context, NET_HASH_SIZE);
    crypto_blake2b_update(&context, block, sizeof(block));
    crypto_blake2b_update(&context, inner, sizeof(inner));
    crypto_blake2b_final(&context, hash);
    crypto_wipe(block, sizeof(block));
    crypto_wipe(inner, sizeof(inner));
}

// HKDF with two results. `chain` may be `first`.
static void DeriveKeys(unsigned char *first, unsigned char *second, const unsigned char *chain, const unsigned char *input, size_t size)
{
    static const unsigned char ONE = 1, TWO = 2;
    unsigned char key[NET_HASH_SIZE];
    KeyedHash(key, chain, input, size, 0, 0);
    KeyedHash(first, key, &ONE, 1, 0, 0);
    KeyedHash(second, key, first, (size_t)NET_HASH_SIZE, &TWO, 1);
    crypto_wipe(key, sizeof(key));
}

cNetHandshake::cNetHandshake(bool isGuest, const unsigned char *prologue, int prologueSize, const unsigned char *hostKey, const unsigned char *newKey)
    : m_isGuest(isGuest), m_step(0), m_hostKey(), m_newKey(), m_otherKey(), m_chain(), m_hash()
{
    unsigned char hostPublicKey[NET_KEY_SIZE];
    memcpy(m_hostKey, hostKey, sizeof(m_hostKey));
    memcpy(m_newKey, newKey, sizeof(m_newKey));
    if (isGuest)
        memcpy(hostPublicKey, hostKey, sizeof(hostPublicKey));
    else
        NetPublicKey(hostPublicKey, hostKey);
    memcpy(m_hash, PROTOCOL_NAME, sizeof(PROTOCOL_NAME) - 1);       // the rest are zeros
    memcpy(m_chain, m_hash, sizeof(m_chain));
    MixHash(prologue, prologueSize);
    MixHash(hostPublicKey, NET_KEY_SIZE);
}

cNetHandshake::~cNetHandshake()
{
    crypto_wipe(m_hostKey, sizeof(m_hostKey));
    crypto_wipe(m_newKey, sizeof(m_newKey));
    crypto_wipe(m_chain, sizeof(m_chain));
}

void cNetHandshake::MixHash(const unsigned char *data, int size)
{
    crypto_blake2b_ctx context;
    crypto_blake2b_init(&context, NET_HASH_SIZE);
    crypto_blake2b_update(&context, m_hash, sizeof(m_hash));
    crypto_blake2b_update(&context, data, (size_t)size);
    crypto_blake2b_final(&context, m_hash);
}

bool cNetHandshake::MixKey(const unsigned char *secretKey, const unsigned char *publicKey)
{
    static const unsigned char NOTHING[NET_KEY_SIZE] = {};
    unsigned char shared[NET_KEY_SIZE], key[NET_HASH_SIZE];
    crypto_x25519(shared, secretKey, publicKey);
    const bool isGood = crypto_verify32(shared, NOTHING) != 0;      // with a few forged public keys everyone gets 0
    DeriveKeys(m_chain, key, m_chain, shared, sizeof(shared));
    m_cipher.SetKey(key);
    crypto_wipe(shared, sizeof(shared));
    crypto_wipe(key, sizeof(key));
    return isGood;
}

int cNetHandshake::Write(unsigned char *to, const unsigned char *content, int size)
{
    if (m_step != (m_isGuest ? 0 : 1))
        return 0;
    NetPublicKey(to, m_newKey);                                     // e
    MixHash(to, NET_KEY_SIZE);
    if (!MixKey(m_newKey, m_isGuest ? m_hostKey : m_otherKey)) {    // es, or ee
        m_step = -1;
        return 0;
    }
    m_cipher.Seal(to + NET_KEY_SIZE, content, size, m_hash, NET_HASH_SIZE, 0);
    MixHash(to + NET_KEY_SIZE, size + NET_TAG_SIZE);
    m_step++;
    return 1;
}

int cNetHandshake::Read(unsigned char *to, const unsigned char *message, int size)
{
    if (m_step != (m_isGuest ? 1 : 0))
        return 0;
    m_step = -1;
    if (size < NET_HANDSHAKE_SIZE)
        return 0;
    memcpy(m_otherKey, message, sizeof(m_otherKey));                // e
    MixHash(message, NET_KEY_SIZE);
    if (!MixKey(m_isGuest ? m_newKey : m_hostKey, m_otherKey)       // ee, or es
        || !m_cipher.Open(to, message + NET_KEY_SIZE, size - NET_KEY_SIZE, m_hash, NET_HASH_SIZE, 0))
        return 0;
    MixHash(message + NET_KEY_SIZE, size - NET_KEY_SIZE);
    m_step = m_isGuest ? 2 : 1;
    return 1;
}

void cNetHandshake::GetCiphers(cNetCipher &sending, cNetCipher &receiving) const
{
    unsigned char guest[NET_HASH_SIZE], host[NET_HASH_SIZE];        // who sends with it; only the first half counts
    DeriveKeys(guest, host, m_chain, 0, 0);
    sending.SetKey(m_isGuest ? guest : host);
    receiving.SetKey(m_isGuest ? host : guest);
    crypto_wipe(guest, sizeof(guest));
    crypto_wipe(host, sizeof(host));
}
