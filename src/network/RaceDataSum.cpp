// RaceDataSum.cpp -- include/RaceDataSum.h
#include "RaceDataSum.h"
#include "File.h"
#include <memory>
#include <string.h>

static const unsigned int START = 2166136261u, FACTOR = 16777619u;
static const int          PIECE = 0x10000;

// What the picture and the sound need alone is not in here, so that a changed texture or a translation keeps nobody away.
static bool IsRaceData(const char *name)        // in capitals
{
    static const char *const kinds[] = { ".WRL", ".TDF", ".MD2", ".BCD", ".CCD", ".BSA", ".BSB", ".TXT" };
    static const char *const others[] = { "GAME DATA\\HUD\\", "GAME DATA\\TEXT\\", "GAME DATA\\FRONTEND\\" };
    for (const char *other : others) {
        if (strncmp(name, other, strlen(other)) == 0)
            return false;
    }
    const size_t length = strlen(name);
    for (const char *kind : kinds) {
        if (length > 4 && strcmp(name + length - 4, kind) == 0)
            return true;
    }
    return false;
}

static void Add(unsigned int &sum, const unsigned char *bytes, size_t size)
{
    size_t i = 0;
    for (; i + 4 <= size; i += 4) {
        sum = (sum ^ ((unsigned int)bytes[i] << 24 | (unsigned int)bytes[i + 1] << 16 | (unsigned int)bytes[i + 2] << 8 | bytes[i + 3])) * FACTOR;
        sum ^= sum >> 15;       // the highest bits count for all others too
    }
    for (; i < size; i++)
        sum = (sum ^ bytes[i]) * FACTOR;
}

static unsigned int CalculateRaceDataSum()
{
    cFileCat &catalogue = *cFileCat::GetFileCat();
    catalogue.Initialise(0);
    const std::unique_ptr<unsigned char[]> piece(new unsigned char[PIECE]);
    unsigned int all = 0;
    for (int i = 0; i < catalogue.field24; i++) {
        const sFileCatEntry &entry = catalogue.field20[i];
        if (!IsRaceData(entry.name.path))
            continue;
        unsigned int sum = START;
        Add(sum, (const unsigned char *)entry.name.path, strlen(entry.name.path));
        cFile file(entry.name.path, kFileRead, 0);
        for (int left = entry.size; left > 0; left -= PIECE) {
            const int size = left < PIECE ? left : PIECE;
            file.Read(piece.get(), size, 1);
            Add(sum, piece.get(), (size_t)size);
        }
        all += sum;     // so the order of the files does not matter
    }
    return all;
}

unsigned int GetRaceDataSum()
{
    static const unsigned int sum = CalculateRaceDataSum();
    return sum;
}
