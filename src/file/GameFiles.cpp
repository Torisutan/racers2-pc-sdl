// GameFiles.cpp -- see GameFiles.h. Port only.
//
// The game has its data in GAMEDATA.GTC, in compressed blocks of 128 KB. COMPRESS.INF says where each block is, FILELIST.INF which files are in them.
#include "GameFiles.h"
#include "File.h"
#include "FileData.h"
#include "PlatformFile.h"
#include "RenderBackends.h"     // SetStartError
#include <cstring>
#include <string>
#include <vector>

static const char *const GAME_FILES[] = { "GAMEDATA.GTC", "FILELIST.INF", "COMPRESS.INF" };
static const int BLOCK_SIZE = 0x20000;
static const int BLOCK_ENTRY_SIZE = 20;     // place in the file, two sizes of which the second one is that in the file, and two numbers without a use

// The whole file, empty if it cannot be read
static std::vector<unsigned char> ReadWholeFile(const char *name)
{
    std::vector<unsigned char> data;
    cPlatformFile *file = PlatformOpenFile(name, FILE_MODE_READ);
    const int size = PlatformFileSize(file);
    if (size > 0) {
        data.resize((size_t)size);
        if (PlatformReadFile(file, data.data(), size) != size)
            data.clear();
    }
    PlatformCloseFile(file);
    return data;
}

static int GetFileSize(const char *name)
{
    cPlatformFile *file = PlatformOpenFile(name, FILE_MODE_READ);
    const int size = PlatformFileSize(file);
    PlatformCloseFile(file);
    return size;
}

static int GetInt(const std::vector<unsigned char> &data, size_t place)
{
    return cFileReader(data.data() + place, 4).Int();
}

// Whether each of the `count` entries is inside of what it is a part of
static bool IsInside(int offset, int size, long long whole)
{
    return offset >= 0 && size >= 0 && (long long)offset + size <= whole;
}

static const char *FindDamagedFile()
{
    const std::vector<unsigned char> blocks = ReadWholeFile("COMPRESS.INF");
    if (blocks.empty() || blocks.size() % BLOCK_ENTRY_SIZE != 0)
        return "COMPRESS.INF";
    const int archiveSize = GetFileSize("GAMEDATA.GTC");
    for (size_t place = 0; place < blocks.size(); place += BLOCK_ENTRY_SIZE) {
        const int size = GetInt(blocks, place + 8);
        if (!IsInside(GetInt(blocks, place), size < BLOCK_SIZE ? size : BLOCK_SIZE, archiveSize))
            return "GAMEDATA.GTC";
    }

    const std::vector<unsigned char> files = ReadWholeFile("FILELIST.INF");
    if (files.empty() || files.size() % sizeof(sFileCatEntry) != 0)
        return "FILELIST.INF";
    const long long whole = (long long)(blocks.size() / BLOCK_ENTRY_SIZE) * BLOCK_SIZE;
    for (size_t place = 0; place < files.size(); place += sizeof(sFileCatEntry)) {
        if (memchr(files.data() + place, 0, sizeof(sDirectoryName)) == nullptr)
            return "FILELIST.INF";
        if (!IsInside(GetInt(files, place + 0x80), GetInt(files, place + 0x84), whole))
            return "COMPRESS.INF";
    }
    return nullptr;
}

static bool HasGameFiles()
{
    for (const char *name : GAME_FILES)
        if (PlatformPathExists(name))
            return true;
    return false;
}

void LookForGameFiles()
{
    char before[1024], program[1024];
    if (HasGameFiles() || !PlatformCurrentFolder(before, sizeof(before)) || !PlatformProgramFolder(program, sizeof(program)) || !PlatformUseFolder(program))
        return;
    if (!HasGameFiles())
        PlatformUseFolder(before);
}

int CheckGameFiles()
{
    std::string missing;
    for (const char *name : GAME_FILES) {
        if (!PlatformPathExists(name))
            missing += std::string(missing.empty() ? "" : ", ") + name;
    }
    const char *damaged = missing.empty() ? FindDamagedFile() : nullptr;
    if (missing.empty() && damaged == nullptr)
        return 1;

    char folder[512];
    if (!PlatformCurrentFolder(folder, sizeof(folder)))
        strcpy(folder, ".");
    if (damaged == nullptr) {
        SetStartError("The data of the game are missing in the folder\n%s\n\nMissing: %s\n\nThey do not come with this program. Copy GAMEDATA.GTC, FILELIST.INF, COMPRESS.INF "
                      "and the folder \"game data\" from the folder of your installed LEGO Racers 2 to there or into the folder of this program, or start the game with --game and that folder.", folder, missing.c_str());
    } else {
        SetStartError("%s is damaged or not complete in the folder\n%s\n\nCopy GAMEDATA.GTC, FILELIST.INF and COMPRESS.INF from the folder of your installed "
                      "LEGO Racers 2 again.", damaged, folder);
    }
    return 0;
}
