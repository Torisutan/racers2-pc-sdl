// World.cpp -- cWorld, the engine world object (LR2.MAP: cWorld::InitialiseObject, cWorld::~cWorld).
// The TU also owns the per-TU 2*PI constant (0x0067dd14) of MathsConstants.h.

#include "World.h"
#include "File.h"
#include "MemorySystem.h"
#include "LoadWorld.h"       // g_classRegister
#include "InitCObject.h"     // sInitCObject (the record data starts with its cObjectControl word)
#include "WorldRecords.h"
#include "FileRecord.h"
#include "DebugHandling.h"
#include "MathsConstants.h"

// cWorld::InitialiseObject()  (OG 0x004e63b0, PS2 0x00219b60) -- open the world file, skip its two header
// ints, then spawn every object record through the class registry, except those on layer 0xff. The record
// data goes through one function-local temp buffer (0x0067dd10, guard 0x0067dd18), allocated on first use.
void cWorld::InitialiseObject()
{
    cObject::InitialiseObject();

    cFile file(m_fileName.name, (FileAccessType)0, 0);
    ReadFileInt(file);      // the version
    ReadFileInt(file);      // the number of objects

    unsigned char image[0x24];
    while (file.Read(image, sizeof(image), 0)) {
        cFileReader reader(image, sizeof(image));
        sWorldRecordHead header;
        const size_t bufferSize = 0x20000;
        if (!header.Read(reader) || (size_t)header.dataSize > bufferSize ||
            WorldRecordSize(header.className.d, (size_t)header.dataSize) > bufferSize)
            Fatal("World file '%s' is damaged", m_fileName.name);
        // The original used the record where it was read, so it needed one buffer only.
        static unsigned char *data = (unsigned char *)cMemorySystem::GetMemorySys()->GetMemoryHigh(
            (int)bufferSize, "World record as it is in the file");
        static sInitCObject *buffer = (sInitCObject *)cMemorySystem::GetMemorySys()->GetMemoryHigh(
            (int)bufferSize, "Load Temp Buffer this memory can be reclaimed with double ended memory system");
        file.Read(data, header.dataSize, 1);
        ReadWorldRecord(header.className.d, data, (size_t)header.dataSize, buffer);
        unsigned char layer = buffer->GetLayer();
        if (layer != 0xff)
            g_classRegister.ObjectFactory(header.className, header.dataSize, buffer, 1);
    }
}
