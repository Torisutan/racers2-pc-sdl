// NetworkGarage.cpp -- include/NetworkGarage.h
#include "NetworkGarage.h"
#include "BrickBuilder.h"
#include "File.h"
#include "FileData.h"
#include "GameData.h"
#include "GameControl.h"
#include "NetMessages.h"
#include "PlatformFile.h"
#include "Secondaries.h"
#include <string.h>

extern const char *SaveGameFileDirName;

struct sGarage {
    sCarCreationData cars[5][8];
    sCharacterInfo   characters[2];
    int              miniFig[2], car[2];        // the last choices
};
static_assert(sizeof(sGarage) % 4 == 0, "the file holds it as numbers of 4 bytes");

static const int MARKER = 0x4732524c, VERSION = 1;      // "LR2G"
static const size_t HEAD = 2 * 4, FILE_SIZE = HEAD + sizeof(sGarage) + 4;

static sGarage sSingle, sFile;      // the other one while that for the network is in use; what the file has
static bool    sIsUsed, sHasFile;

static int GetSum(const unsigned char *bytes, size_t count)
{
    unsigned int sum = 0;
    for (size_t i = 0; i < count; i++)
        sum = sum * 31 + bytes[i];
    return (int)sum;
}

static sGarage GetGarage()
{
    sGarage garage;
    memcpy((void *)garage.cars, (const void *)gpGameData->m_savedCars, sizeof(garage.cars));
    for (int i = 0; i < 2; i++) {
        garage.characters[i] = gpGameData->m_characters[i];
        garage.miniFig[i] = gpGameData->m_curMiniFig[i];
        garage.car[i] = gpGameData->m_curCar[i];
    }
    return garage;
}

static void SetGarage(const sGarage &garage)
{
    memcpy((void *)gpGameData->m_savedCars, (const void *)garage.cars, sizeof(garage.cars));
    for (int i = 0; i < 2; i++) {
        gpGameData->m_characters[i] = garage.characters[i];
        gpGameData->m_curMiniFig[i] = garage.miniFig[i];
        gpGameData->m_curCar[i] = garage.car[i];
    }
}

static bool GetPath(sDirectoryName &path)
{
    cGameManager::GetLR2DirectoryPath(path, 0);
    strcat(path.path, "\\");
    strcat(path.path, SaveGameFileDirName);
    const bool hasFolder = PlatformCreateFolder(path.path);
    strcat(path.path, "\\NetworkGarage");
    return hasFolder;
}

static bool ReadGarage(sGarage &garage)
{
    sDirectoryName path;
    if (!GetPath(path))
        return false;
    static unsigned char image[FILE_SIZE];
    bool isRead = false;
    cFileCat::GetFileCat()->SetFlags(1, 1);     // as for the saved game: not out of the archive
    if (FileExists(path.path)) {
        cFile file(path.path, kFileRead, 0);
        isRead = file.Size() == (int)FILE_SIZE && file.Read(image, FILE_SIZE, 1);
        file.CloseFile();
    }
    cFileCat::GetFileCat()->SetFlags(1, 0);
    if (!isRead || cFileReader(image, 4).Int() != MARKER || cFileReader(image + 4, 4).Int() != VERSION
        || cFileReader(image + FILE_SIZE - 4, 4).Int() != GetSum(image, FILE_SIZE - 4))
        return false;
    ConvertFileInts(image + HEAD, sizeof(garage) / 4);
    memcpy((void *)&garage, image + HEAD, sizeof(garage));
    for (auto &world : garage.cars) {
        for (sCarCreationData &car : world) {
            if (car.m_lead != 0 && !IsNetCarUsable(reinterpret_cast<const sBrickCreationWrapper &>(car)))
                car.m_lead = 0;
        }
    }
    for (int i = 0; i < 2; i++) {
        garage.miniFig[i] = garage.miniFig[i] < 0 ? 0 : garage.miniFig[i];
        garage.car[i] = garage.car[i] < 0 ? 0 : garage.car[i];
    }
    return true;
}

void NetworkGarage_Save()
{
    if (!sIsUsed)
        return;
    const sGarage garage = GetGarage();
    if (sHasFile && memcmp((const void *)&garage, (const void *)&sFile, sizeof(garage)) == 0)
        return;
    sDirectoryName path;
    if (!GetPath(path))
        return;
    static unsigned char image[FILE_SIZE];
    cFileWriter(image).Int(MARKER);
    cFileWriter(image + 4).Int(VERSION);
    memcpy(image + HEAD, (const void *)&garage, sizeof(garage));
    ConvertFileInts(image + HEAD, sizeof(garage) / 4);
    cFileWriter(image + FILE_SIZE - 4).Int(GetSum(image, FILE_SIZE - 4));
    cFile file(path.path, kFileWrite, 0);
    sHasFile = file.Write(image, (int)FILE_SIZE) != 0;
    file.CloseFile();
    sFile = garage;
}

void NetworkGarage_Use(bool isForNetwork)
{
    if (isForNetwork == sIsUsed)
        return;
    if (isForNetwork) {
        sSingle = GetGarage();
        sIsUsed = true;
        if (ReadGarage(sFile)) {
            sHasFile = true;
            SetGarage(sFile);
        }
    } else {
        NetworkGarage_Save();
        sIsUsed = false;
        SetGarage(sSingle);
    }
}

bool NetworkGarage_IsUsed()
{
    return sIsUsed;
}

cSavedGameGarage::cSavedGameGarage() : m_wasForNetwork(sIsUsed)
{
    NetworkGarage_Use(false);
}

cSavedGameGarage::~cSavedGameGarage()
{
    NetworkGarage_Use(m_wasForNetwork);
}
