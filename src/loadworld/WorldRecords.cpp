// WorldRecords.cpp -- the start records of a world file's objects, read number by number. The original used the loaded file as it
// was; that needs its byte order and pointers of 4 bytes.

#include "TextCase.h"
#include "WorldRecords.h"
#include "AISystem.h"
#include "AwardDisplay.h"
#include "BonusVortex.h"
#include "BoulderSpitter.h"
#include "Camera.h"
#include "Car.h"
#include "cFlare.h"
#include "CheckPoint.h"
#include "CinematicCamera.h"
#include "Clouds.h"
#include "Foyer.h"
#include "HudMap.h"
#include "InitGeneralMobile.h"
#include "InitGeneralStatic.h"
#include "Laser.h"
#include "LegoTerrain.h"
#include "Lighting.h"
#include "Lightning.h"
#include "LoadWorld.h"
#include "Rain.h"
#include "ReverbArea.h"
#include "ScriptTrigger.h"
#include "Sea.h"
#include "ShootingStars.h"
#include "Skeleton.h"
#include "Skybox.h"
#include "Snow.h"
#include "Spinner.h"
#include "Spline.h"
#include "SplineLinker.h"
#include "SplineSkeleton.h"
#include "SpotLightLinker.h"
#include "StomperMech.h"
#include "Sunshine.h"
#include "SurfaceManager.h"
#include "ThePits.h"
#include "ThrusterMobile.h"
#include "Water.h"
#include "WaterCourses.h"
#include "Waterfalls.h"
#include "WeaponPickups.h"
#include "Wheel.h"

#include <string.h>

// The fields of a record, one group after the other: a letter for the kind and how many there are.
//   n  whole numbers of 4 bytes and floats
//   s  whole numbers of 2 bytes
//   b  bytes that stay as they are: text, colours of 4 bytes, parts nobody reads
//   p  pointers; 4 bytes in the file
//   f  bit fields that share a number: the widths, which add up to 32 or 16 bits, as in "f1+1+30"
//   a  the start of a structure with pointers, which begins at an address fit for one; nothing in the file
// "64(...)" repeats a list, "*(...)" repeats it to the end of the record. What the file has behind the listed fields is copied as it is;
// no code reads it.
//
// Each record starts with an sInitCObject: "n b48", the control word and two names.

struct sRecordSizes {
    size_t file;
    size_t memory;
};

constexpr int ReadCount(const char *&fields, int missing)
{
    if (*fields < '0' || *fields > '9')
        return missing;
    int count = 0;
    while (*fields >= '0' && *fields <= '9')
        count = count * 10 + (*fields++ - '0');
    return count;
}

constexpr size_t AlignPointer(size_t place) { return (place + alignof(void *) - 1) / alignof(void *) * alignof(void *); }

// The widths of bit fields; the result is the size of their number in bytes, or 0 if the widths do not fill one.
constexpr size_t AddWidths(const char *&fields)
{
    int bits = ReadCount(fields, 0);
    while (*fields == '+') {
        fields++;
        bits += ReadCount(fields, 0);
    }
    return (size_t)(bits == 32 ? 4 : bits == 16 ? 2 : 0);
}

// Adds up the list up to its end or its closing bracket; `fields` stands there afterwards.
constexpr sRecordSizes AddFields(const char *&fields, sRecordSizes at)
{
    while (*fields != 0 && *fields != ')') {
        if (*fields == '*') {           // "*(": counted by the size of the file
            fields += 2;
            AddFields(fields, at);
            fields++;
            continue;
        }
        const int repeat = ReadCount(fields, 1);
        const char kind = *fields++;
        if (kind == '(') {
            const char *list = fields;
            for (int i = 0; i < repeat; i++) {
                fields = list;
                at = AddFields(fields, at);
            }
            fields++;
        } else if (kind == 'f') {
            const size_t bytes = AddWidths(fields);
            if (bytes == 0)
                return sRecordSizes{ 0, 0 };        // fits no structure
            at.file += bytes;
            at.memory += bytes;
        } else if (kind != ' ') {
            const size_t count = (size_t)ReadCount(fields, 1);
            const size_t bytes = (size_t)(kind == 'a' ? 0 : kind == 'b' ? 1 : kind == 's' ? 2 : 4);
            at.file += count * bytes;
            if (kind == 'a' || kind == 'p')
                at.memory = AlignPointer(at.memory);
            at.memory += count * (kind == 'p' ? sizeof(void *) : bytes);
        }
    }
    return at;
}

constexpr sRecordSizes GetSizes(const char *fields)
{
    sRecordSizes sizes = AddFields(fields, sRecordSizes{ 0, 0 });
    if (sizes.memory != sizes.file)     // with pointers
        sizes.memory = AlignPointer(sizes.memory);
    return sizes;
}

struct sRecordLayout {
    const char  *className;
    const char  *fields;
    sRecordSizes sizes;
    bool         fits;      // the fields fill the structure exactly
};

constexpr sRecordLayout Layout(const char *className, size_t structureSize, const char *fields)
{
    return sRecordLayout{ className, fields, GetSizes(fields), GetSizes(fields).memory == structureSize };
}

#define OBJECT "n b48 "
#define ATOM   "n10 "                       // sInitAtomPhysics
#define MOBILE OBJECT ATOM "n4 b128 f1+1+30 "     // sInitGeneralMobile
#define STATIC OBJECT ATOM "b128 "          // sInitGeneralStatic
#define MATERIAL "a n19 b8 p "                // cMaterialProps

// Every class that is registered with a start record. Sizes in numbers belong to structures which only their own source file knows.
static constexpr sRecordLayout RecordLayouts[] = {
    Layout("cAIQuad", sizeof(sInitAIQuad), OBJECT "n15 b38 s"),
    Layout("cAISection", sizeof(sInitAISection), OBJECT "n17 s2 n 8(n8 s2)"),
    Layout("cAISupervisor", sizeof(sInitAISupervisor), OBJECT "n4"),
    Layout("cAmbientLight", sizeof(sInitAmbientLight), OBJECT "b4"),
    Layout("cAwardDisplay", sizeof(sInitAwardDisplay), STATIC "b128 n"),
    Layout("cBergAIObject", sizeof(sInitCObject), OBJECT),
    Layout("cBonusAIObject", sizeof(sInitCObject), OBJECT),
    Layout("cBonusPickup", sizeof(sInitGeneralMobile), MOBILE),
    Layout("cBonusVortex", sizeof(sInitBonusVortex), STATIC "n"),
    Layout("cBoulderSpitter", sizeof(sInitBoulderSpitter), OBJECT "b16 n7"),
    Layout("cCamera", sizeof(sInitCamera), OBJECT "n11 f3+1+1+2+1+24 n"),
    Layout("cCar", sizeof(sInitCar), MOBILE "n5"),
    Layout("cCarAIObject", sizeof(sInitCObject), OBJECT),
    Layout("cCheckPoint", sizeof(sInitCheckPoint), STATIC "n48"),
    Layout("cCheckPointSupervisor", sizeof(sInitCheckPointSupervisor), OBJECT "n2"),
    Layout("cCinematicCamera", sizeof(sInitCinematicCamera), OBJECT "n8"),
    Layout("cCinematicTarget", sizeof(sInitCinematicTarget), OBJECT "n3"),
    Layout("cClouds", sizeof(sInitClouds), OBJECT "n15 b256 n4"),
    Layout("cDirectionalLight", sizeof(sInitDirectionalLight), OBJECT "n15"),
    Layout("cFireWork", 0x44, OBJECT "n4"),
    Layout("cFlare", sizeof(sInitFlareObj), OBJECT "n4 b4 n"),
    Layout("cFlareCircle", sizeof(sInitFlareCircle), OBJECT "n6 b4 n"),
    Layout("cFoyerHotSpot", sizeof(sInitFoyerHotSpot), OBJECT "n5"),
    Layout("cFoyerStartPos", sizeof(sInitFoyerStartPos), OBJECT "n8"),
    Layout("cGeneralMobile", sizeof(sInitGeneralMobile), MOBILE),
    Layout("cGeneralStatic", sizeof(sInitGeneralStatic), STATIC),
    Layout("cGeyser", 0x48, OBJECT "n4 b4"),
    Layout("cGoldenBrick", sizeof(sInitGeneralStatic), STATIC),
    Layout("cKillBox", sizeof(sInitKillBox), OBJECT "n6"),
    Layout("cKillSphere", sizeof(sInitKillSphere), OBJECT "n4"),
    Layout("cKillSphereSupervisor", sizeof(sInitCObject), OBJECT),
    Layout("cLaser", sizeof(sInitLaser), OBJECT "n7 b4 n9"),
    Layout("cLayerManager", sizeof(sInitLayerManager), OBJECT "b708 n80 b240"),
    Layout("cLegoStomperMech", sizeof(sInitLegoStomperMech), MOBILE "b256"),
    Layout("cLegoTerrain", sizeof(sInitLegoTerrain), STATIC "n11 b12 n3 f1+1+1+29 n16"),
    Layout("cLightning", sizeof(sInitLightning), OBJECT "n15"),
    Layout("cMapMarker", sizeof(sInitMapMarker), OBJECT "n5"),
    Layout("cMechAIObject", sizeof(sInitCObject), OBJECT),
    Layout("cMergedGeneralStatic", sizeof(sInitGeneralStatic), STATIC),
    Layout("cMiniFig", 0x54, OBJECT "n8"),
    Layout("cModelAndSpotLight", 0x118, OBJECT "n25 b128"),
    Layout("cPatch", sizeof(sInitGeneralStatic), STATIC),
    Layout("cPointLight", sizeof(sInitPointLight), OBJECT "n19"),
    Layout("cRaceStartPos", sizeof(sInitDirectionalObj), OBJECT "n7"),
    Layout("cReverbArea", sizeof(sInitReverbArea), OBJECT "n4"),
    Layout("cReverbGateway", sizeof(sInitReverbGateway), OBJECT "n10"),
    Layout("cReverbInit", sizeof(sInitCObject), OBJECT),
    Layout("cScriptTrigger", sizeof(sInitScriptTrigger), OBJECT "n4 b256 n"),
    Layout("cSea", sizeof(sInitSea), OBJECT "b280 n3 b4"),
    Layout("cShootingStars", sizeof(sInitShootingStars), OBJECT "n2"),
    Layout("cSkeleton", sizeof(sInitSkeleton), MOBILE "b256"),
    Layout("cSkyBox", sizeof(sInitSkyBox), OBJECT "b128"),
    Layout("cSpinner", sizeof(sInitSpinner), OBJECT "n10"),
    Layout("cSpline", sizeof(sInitSpline) - sizeof(cSplSection), OBJECT "n4 *(n7 f1+31)"),
    Layout("cSplineLinker", sizeof(sInitSplineLinker), OBJECT "b48 n8"),
    Layout("cSplineSkeleton", sizeof(sInitSplineSkeleton), OBJECT "b48 n4"),
    Layout("cSpotLight", sizeof(sInitSpotLight), OBJECT "n25"),
    Layout("cSpotLightLinker", sizeof(sInitSpotLightLinker), OBJECT "b24 n2"),
    Layout("cSteamPoint", sizeof(sInitSteamPoint), OBJECT "n7 b4 n9 b24 n4"),
    Layout("cSunFlare", sizeof(sInitSun), OBJECT "n4"),
    Layout("cSurfaceManager", sizeof(sInitSurfaceManager), OBJECT "64(n3 b4 s f1+1+14) b1536"),
    Layout("cTerrain2", sizeof(sInitTerrain2), STATIC "n11 b12 n3 f1+1+1+29 n16"),
    Layout("cThePits", sizeof(sInitThePits), STATIC),
    Layout("cThrusterMobile", sizeof(sInitThrusterMobile), MOBILE "b12 n"),
    Layout("cWaterCourse", sizeof(sInitWaterCourse), OBJECT "b256 n3 " MATERIAL "n168"),
    Layout("cWaterFall", sizeof(sInitWaterFall), OBJECT "b24 n b4 n3 b24 n"),
    Layout("cWaterSheet", sizeof(sInitWaterSheet), OBJECT "b256 n16 " MATERIAL "n2"),
    Layout("cWeaponPickup", sizeof(sInitWeaponPickup), STATIC),
    Layout("cWheel", sizeof(sInitWheel), MOBILE "n18"),
    Layout("cWorldProperties", 0x38, OBJECT "n"),
    Layout("cWorldRain", sizeof(sInitRain), OBJECT "n"),
    Layout("cWorldSnow", sizeof(sInitSnow), OBJECT "n2"),
    Layout("Sound", 0x14c, OBJECT "b200 n20"),
};

constexpr bool AllFit()
{
    for (const sRecordLayout &layout : RecordLayouts)
        if (!layout.fits)
            return false;
    return true;
}
static_assert(AllFit(), "a list of fields does not fill its structure");

// Class names compare without case, as in cClassRegister.
static const sRecordLayout *FindLayout(const char *className)
{
    for (const sRecordLayout &layout : RecordLayouts)
        if (CompareIgnoringCase(layout.className, className) == 0)
            return &layout;
    return 0;
}

int sWorldRecordHead::Read(cFileReader &file)
{
    tag = file.Int();
    file.Bytes(className.d, sizeof(className.d));
    className.d[sizeof(className.d) - 1] = 0;
    version = file.Int();
    dataSize = file.Int();
    return !file.failed && dataSize >= (int)sizeof(int);     // at least the control word
}

size_t WorldRecordSize(const char *className, size_t fileSize)
{
    const sRecordLayout *layout = FindLayout(className);
    if (layout == 0)
        return fileSize;                                     // cClassRegister reports the unknown class
    if (fileSize <= layout->sizes.file)
        return layout->sizes.memory;
    return layout->sizes.memory + (fileSize - layout->sizes.file);
}

struct cRecordCopy {
    cFileReader    file;
    unsigned char *out;
    size_t         place;

    // 0 as well once the record has turned out to be shorter than its fields; what is missing stays 0.
    size_t Left() const { return file.failed ? 0 : file.size - file.pos; }

    void Copy(char kind, size_t count)
    {
        if (kind == 'a' || kind == 'p')
            place = AlignPointer(place);
        if (kind == 'a')
            return;
        if (kind == 'p') {
            void *none = 0;
            for (size_t i = 0; i < count; i++, place += sizeof(none))
                memcpy(out + place, &none, sizeof(none));
            file.Skip(count * 4);
            return;
        }
        const size_t bytes = count * (kind == 'b' ? 1 : kind == 's' ? 2 : 4);
        file.Bytes(out + place, bytes);
        if (kind == 'n')
            ConvertFileInts(out + place, count);
        else if (kind == 's')
            ConvertFileShorts(out + place, count);
        place += bytes;
    }

    void CopyBitFields(const char *&fields)
    {
        const char *widths = fields;
        const size_t bytes = AddWidths(widths);
        cBitFields number(bytes == 2 ? file.Word() : file.Unsigned(), (int)bytes * 8);
        while (number.used < number.size) {
            number.Take(ReadCount(fields, 1));
            if (*fields == '+')
                fields++;
        }
        if (bytes == 2) {
            const uint16_t half = (uint16_t)number.memory;
            memcpy(out + place, &half, sizeof(half));
        } else {
            memcpy(out + place, &number.memory, sizeof(number.memory));
        }
        place += bytes;
    }

    void CopyFields(const char *&fields)
    {
        while (*fields != 0 && *fields != ')') {
            if (*fields == '*') {
                const char *list = fields + 2;
                fields = list;
                const size_t bytes = AddFields(fields, sRecordSizes{ 0, 0 }).file;
                while (Left() >= bytes) {
                    const char *start = list;
                    CopyFields(start);
                }
                fields++;
                continue;
            }
            const int repeat = ReadCount(fields, 1);
            const char kind = *fields++;
            if (kind == '(') {
                const char *list = fields;
                for (int i = 0; i < repeat; i++) {
                    fields = list;
                    CopyFields(fields);
                }
                fields++;
            } else if (kind == 'f') {
                CopyBitFields(fields);
            } else if (kind != ' ') {
                Copy(kind, (size_t)ReadCount(fields, 1));
            }
        }
    }
};

void ReadWorldRecord(const char *className, const void *image, size_t fileSize, void *out)
{
    const sRecordLayout *layout = FindLayout(className);
    cRecordCopy copy = { cFileReader(image, fileSize), (unsigned char *)out, 0 };
    memset(out, 0, WorldRecordSize(className, fileSize));    // the gaps in front of pointers, and what a short record lacks
    if (layout != 0) {
        const char *fields = layout->fields;
        copy.CopyFields(fields);
    }
    if (copy.Left() != 0)
        copy.Copy('b', copy.Left());
}
