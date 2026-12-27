// StateHash.cpp -- a hash of the game's state after every physics step. Not in the original.
//
// It takes whole 32-bit values and not bytes, so it is the same on big-endian machines. 0 and -0 count as the same, as do all NaNs.
#include "StateHash.h"
#include "CmdLine.h"
#include "MobilePhysics.h"
#include "Object.h"
#include "ObjectList.h"
#include "RaceData.h"
#include "Random.h"
#include "Renderer.h"
#include "Texture.h"
#include "Times.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t sHash;
static unsigned int sStep;
static int sRacing;

static void Add(uint32_t value)
{
    for (int shift = 0; shift < 32; shift += 8)
        sHash = (sHash ^ ((value >> shift) & 0xff)) * 16777619u;   // FNV-1a
}

static void Add(const float *values, int count)
{
    for (int i = 0; i < count; i++) {
        uint32_t bits;
        memcpy(&bits, &values[i], 4);
        if ((bits & 0x7fffffff) == 0)
            bits = 0;
        else if ((bits & 0x7fffffff) > 0x7f800000)
            bits = 0x7fc00000;
        Add(bits);
    }
}

static void Add(const Vector &v) { Add(&v.x, 3); }

static void AddMobile(const cMobilePhysics &body)
{
    const Quaternion &q = body.quat;
    float w = q.w;
    Add(body.pos), Add((const Vector &)q), Add(&w, 1);
    Add(body.m_linMomentum), Add(body.m_angMomentum);
}

int StateHash_GetSeed(unsigned int &seed)
{
    static int given = CmdLine_HasArg("/seed");
    if (given)
        seed = (unsigned int)CmdLine_GetArgInt("/seed");
    return given;
}

// Numbers from the command line, "300,600".
struct sNumberList {
    char  text[200];
    char *next;

    sNumberList(const char *option) : next(text)
    {
        text[0] = 0;
        if (CmdLine_HasArg(option))
            CmdLine_GetArgValue(option, text, sizeof(text));
    }
    unsigned long First() const { return strtoul(next, 0, 10); }
    void Remove()
    {
        strtoul(next, &next, 10);
        if (*next)
            next++;   // the comma
    }
};

// The numbers of the steps for which a picture is still to be saved.
static sNumberList &PicturesLeft()
{
    static sNumberList list("/pictures");
    return list;
}

static int sMoviePicture;       // the number of the picture that is shown next, if it is to be saved

int StateHash_MoviePicture(int number)
{
    static const int wanted = CmdLine_HasArg("/moviepicture") ? CmdLine_GetArgInt("/moviepicture") : 0;
    sMoviePicture = number == wanted ? number : 0;
    return sMoviePicture != 0;
}

// "/texturesums FILE", when the first picture of "/pictures" is saved: every texture that is loaded, with a checksum of its pixels for each size.
static void WriteTextureSums()
{
    char name[260];
    static bool written = false;
    if (written || !CmdLine_HasArg("/texturesums") || !CmdLine_GetArgValue("/texturesums", name, sizeof(name)))
        return;
    written = true;
    FILE *file = fopen(name, "w");
    if (file == 0)
        return;
    for (int i = 0; i < 800; i++) {
        const cTexture &texture = *gpRenderer->GetTexture(i);
        if (!texture.m_inUse || texture.m_width <= 0 || texture.m_height <= 0)
            continue;
        unsigned char *pixels = (unsigned char *)malloc((size_t)texture.m_width * (size_t)texture.m_height * 4);
        if (pixels == 0)
            break;
        for (int side = 0; side < 6; side++) {
            for (int level = 0; gpRenderer->ReadTexture(i, side, level, pixels); level++) {
                const int width = texture.m_width >> level, height = texture.m_height >> level;
                uint32_t sum = 2166136261u;
                for (int j = 0; j < width * height * 4; j++)
                    sum = (sum ^ pixels[j]) * 16777619u;
                fprintf(file, "%d.%d.%d %dx%d %08x %s\n", i, side, level, width, height, sum, texture.m_name);
            }
        }
        free(pixels);
    }
    fclose(file);
}

int StateHash_PictureDue(char name[32])
{
    if (sMoviePicture) {
        static int movie = 0;
        snprintf(name, 32, "movie_%d.bmp", ++movie);
        sMoviePicture = 0;
        return 1;
    }
    // "/shown 5,80": the 5th and the 80th picture since the start, also of menus and loading screens.
    static sNumberList wanted("/shown");
    static unsigned long shown = 0;
    shown++;
    if (*wanted.next && shown >= wanted.First()) {
        snprintf(name, 32, "shown_%lu.bmp", wanted.First());
        wanted.Remove();
        return 1;
    }
    sNumberList &pictures = PicturesLeft();
    if (*pictures.next == 0 || !sRacing || sStep < pictures.First())
        return 0;
    snprintf(name, 32, "picture_%lu.bmp", pictures.First());
    pictures.Remove();
    WriteTextureSums();
    return 1;
}

void StateHash_Step(unsigned int step)
{
    sStep = step;
    sRacing = cRandomWrapper::GetRandomWrapper()->m_randomEnabled;   // on only while a track runs
    static FILE *file = 0;
    static int state = 0, steps = 0;   // state: 0 not looked up yet, 1 on, 2 off, 3 waits for the pictures
    if (state == 0) {
        char name[260];
        state = 2;
        if (CmdLine_HasArg("/statehash") && CmdLine_GetArgValue("/statehash", name, sizeof(name))) {
            file = fopen(name, "w");
            if (file)
                state = 1;
        }
        steps = CmdLine_HasArg("/steps") ? CmdLine_GetArgInt("/steps") : 0;
    }
    // On a busy computer many steps may pass before the next picture is drawn. If none is drawn at all, it ends with code 3.
    if (state == 3 && (*PicturesLeft().next == 0 || (int)step >= steps + 600)) {
        Times_Write();
        _Exit(*PicturesLeft().next ? 3 : 0);
    }
    if (state != 1)
        return;

    sHash = 2166136261u;
    static int detail = CmdLine_HasArg("/detail") ? CmdLine_GetArgInt("/detail") : 0;   // each body for the first N steps
    int bodies = 0;
    // Between two races the list may still hold objects that are gone; it is only made again in the next step.
    unsigned int count = sRacing || cObjectList::PhysicalAndCollidablesValid ? cObjectList::NumPhysicalObjects : 0;
    for (unsigned int i = 0; i < count; i++) {
        const cAtomPhysics *physics = cObjectList::MainpPhysicalList[i]->m_physics;
        // A driver's head follows the animation of the body, which is only calculated again after the body was drawn. So it
        // depends on the frame rate. Nothing in the race depends on it.
        // In a network race the camera and the arrow on the screen belong to another car on every computer.
        const cObject &listed = *cObjectList::MainpPhysicalList[i];
        const bool isPrivate = gpRaceData != 0 && gpRaceData->m_mode == 2 && (listed.m_objType == 0x300 || strncmp(listed.m_objName.d, "HUD ", 4) == 0);
        if (physics && physics->IsMobile(0) && !isPrivate && strcmp(cObjectList::MainpPhysicalList[i]->m_objName.d, "MiniFigHead") != 0) {
            const cMobilePhysics &body = *(const cMobilePhysics *)physics;
            AddMobile(body);
            if ((int)step < detail) {
                const cObject &object = *cObjectList::MainpPhysicalList[i];
                fprintf(file, "  %u %d %s type %d flags %x quat %.9g %.9g %.9g %.9g pos %.9g %.9g %.9g mom %.9g %.9g %.9g ang %.9g %.9g %.9g\n", step, bodies,
                        object.m_objName.d, object.m_objType, object.m_State.GetWord(), (double)((const Vector &)body.quat).x, (double)((const Vector &)body.quat).y, (double)((const Vector &)body.quat).z, (double)body.quat.w, (double)body.pos.x, (double)body.pos.y, (double)body.pos.z,
                        (double)body.m_linMomentum.x, (double)body.m_linMomentum.y, (double)body.m_linMomentum.z,
                        (double)body.m_angMomentum.x, (double)body.m_angMomentum.y, (double)body.m_angMomentum.z);
            }
            bodies++;
        }
    }
    const cRandomWrapper &random = *cRandomWrapper::GetRandomWrapper();
    Add(random.a0.m_state), Add(random.b0.m_state);
    fprintf(file, "%u %d %08x %08x\n", step, bodies, sHash, random.a0.m_state);
    fflush(file);
    if (steps && sRacing && (int)step >= steps) {
        fclose(file);
        if (*PicturesLeft().next == 0) {
            Times_Write();
            _Exit(0);
        }
        state = 3;
    }
}
