#ifndef LR2_NETCIPHER_H
#define LR2_NETCIPHER_H

// The encryption of a connection between a guest and the host of a game. Port only. Nothing here is of our own making: it is the handshake
// Noise_NK_25519_ChaChaPoly_BLAKE2b as in https://noiseprotocol.org/noise.html, with the calculations of third_party/monocypher. tools/nettest
// compares it with published values. It knows neither sockets nor where random numbers come from.
//
// The guest knows the public key of the host beforehand. Only who has the secret one can answer, and both throw in a new key for each connection,
// so what was recorded cannot be read later or sent again.

#include <stdint.h>

const int NET_KEY_SIZE = 32;
const int NET_TAG_SIZE = 16;                                // added to everything that is sealed; shows whether it was changed
const int NET_HANDSHAKE_SIZE = NET_KEY_SIZE + NET_TAG_SIZE; // added to the content of a message of the handshake
const int NET_HASH_SIZE = 64;

void NetPublicKey(unsigned char *publicKey, const unsigned char *secretKey);
// BLAKE2b with a key of 64 bytes at most; NET_KEY_SIZE bytes. Who does not know the key cannot calculate it.
void NetKeyedHash(unsigned char *hash, const unsigned char *key, int keySize, const unsigned char *data, int size);
bool NetIsSame16(const unsigned char *a, const unsigned char *b);      // 16 bytes; takes as long wherever they differ

// One direction. Never the same counter for two different contents!
struct cNetCipher {
    cNetCipher() : m_key() {}
    ~cNetCipher();
    cNetCipher(const cNetCipher &) = default;
    cNetCipher &operator=(const cNetCipher &) = default;
    void SetKey(const unsigned char *key);
    // `size` bytes become size + NET_TAG_SIZE. `open` is not secret, but it cannot be changed either.
    void Seal(unsigned char *to, const unsigned char *content, int size, const unsigned char *open, int openSize, uint64_t counter) const;
    // `size` with the tag. 0 = it is not as it was sealed; then nothing is written.
    int  Open(unsigned char *to, const unsigned char *sealed, int size, const unsigned char *open, int openSize, uint64_t counter) const;

private:
    unsigned char m_key[NET_KEY_SIZE];
};

// The guest writes the first message and the host the second one. Then both have the keys for everything after that.
struct cNetHandshake {
    // The prologue is what both have to know already; if it differs, the handshake fails. `hostKey`: the guest has the public one, the host the
    // secret one. `newKey` is secret and random, for this connection only.
    cNetHandshake(bool isGuest, const unsigned char *prologue, int prologueSize, const unsigned char *hostKey, const unsigned char *newKey);
    ~cNetHandshake();
    cNetHandshake(const cNetHandshake &) = default;     // to try whether a message fits
    cNetHandshake &operator=(const cNetHandshake &) = delete;

    // `size` bytes become size + NET_HANDSHAKE_SIZE, and the other way round. 0 = not this one's turn, or not what the other side should have sent;
    // after that the handshake is of no use any more.
    int  Write(unsigned char *to, const unsigned char *content, int size);
    int  Read(unsigned char *to, const unsigned char *message, int size);
    bool IsDone() const { return m_step == 2; }
    void GetCiphers(cNetCipher &sending, cNetCipher &receiving) const;     // once it is done
    const unsigned char *GetHash() const { return m_hash; }                // stands for the whole handshake, the same for both sides

private:
    void MixHash(const unsigned char *data, int size);
    bool MixKey(const unsigned char *secretKey, const unsigned char *publicKey);

    const bool    m_isGuest;
    int           m_step;                       // messages so far; -1 = failed
    unsigned char m_hostKey[NET_KEY_SIZE];
    unsigned char m_newKey[NET_KEY_SIZE];
    unsigned char m_otherKey[NET_KEY_SIZE];     // the new public one of the other side
    unsigned char m_chain[NET_HASH_SIZE];
    unsigned char m_hash[NET_HASH_SIZE];
    cNetCipher    m_cipher;
};

#endif // LR2_NETCIPHER_H
