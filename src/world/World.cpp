// World.cpp -- cWorld, the engine world object (LR2.MAP: cWorld::InitialiseObject, cWorld::~cWorld).
// The TU also owns the per-TU 2*PI constant (0x0067dd14) of MathsConstants.h.

#include "World.h"
#include "File.h"
#include "MemorySystem.h"
#include "LoadWorld.h"       // g_classRegister
#include "InitCObject.h"     // sInitCObject (the record data starts with its cObjectControl word)
#include "MathsConstants.h"

// cWorld::InitialiseObject()  (OG 0x004e63b0, PS2 0x00219b60) -- open the world file, skip its two header
// ints, then spawn every object record through the class registry, except those on layer 0xff. The record
// data goes through one function-local temp buffer (0x0067dd10, guard 0x0067dd18), allocated on first use.
void cWorld::InitialiseObject()
{
    cObject::InitialiseObject();

    cFile file(m_fileName.name, (FileAccessType)0, 0);
    int version;
    int count;
    file.Read(&version, 4, 1);
    file.Read(&count, 4, 1);

    sWorldObjectHeader header;
    while (file.Read(&header, 0x20, 0)) {
        int size;
        file.Read(&size, 4, 1);
        static sInitCObject *buffer = (sInitCObject *)cMemorySystem::GetMemorySys()->GetMemoryHigh(
            0x20000, "Load Temp Buffer this memory can be reclaimed with double ended memory system");
        file.Read(buffer, size, 1);
        unsigned char layer = buffer->control.m_layer;
        if (layer != 0xff)
            g_classRegister.ObjectFactory(header.m_className, size, buffer, 1);
    }
}
