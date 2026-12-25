// Terrain Editor.cpp (PC and PAL).
#include "Terrain2.h"
#include "Application.h"
#include "File.h"
#include "FileData.h"
#include "MemorySystem.h"
#include "MathsConstants.h"

// cTerrain2::eInitEditorData (OG 0x004f6df0, PAL 0x00306460).
void cTerrain2::eInitEditorData()
{
    if (cApplication::GetApp()->IsEditor()) {
        m_preOffsetHeights = static_cast<unsigned short *>(cMemorySystem::GetMemorySys()->GetMemoryHigh(
            (size_t)(m_dimX * m_dimZ) * sizeof(*m_preOffsetHeights), "Pre Offset Terrain Height Data"));
        for (int x = 0; x < m_dimX; ++x) {
            for (int z = 0; z < m_dimZ; ++z) {
                int rowStart = z * m_dimX;
                int height = m_heightMap[rowStart + x].height - m_heightOffsets[rowStart + x];
                if (height < 0)
                    height = 0;
                else if (height > 0xffff)
                    height = 0xffff;
                m_preOffsetHeights[rowStart + x] = (unsigned short)height;
            }
        }
    }
}

// cTerrain2::eWriteDataToDisk (OG 0x004f6eb0, PAL 0x00306590).
void cTerrain2::eWriteDataToDisk(int mode)
{
    if (mode)
        m_useTemporaryName = 0;
    sFileName name;
    dataDir.GetFileName(name, "ModData.hmd");
    if (m_useTemporaryName)
        name.MakeNameTemporary();
    int size = (int)((size_t)(m_dimX * m_dimZ) * sizeof(*m_heightOffsets));
    cFile file(name.name, kFileWrite, 0);
    ConvertFileShorts(m_heightOffsets, (size_t)(size / 2));       // the other way round it is the same
    file.Write(m_heightOffsets, size);
    ConvertFileShorts(m_heightOffsets, (size_t)(size / 2));
}
