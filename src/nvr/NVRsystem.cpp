// NVR system.cpp -- the memory-card interface; the PC build has only an empty one. Its .obj is 0x004c1cb0..0x004c1d7a:
// after the last function of LapTimer.cpp, before the start-up code of Skeleton.cpp.
#include "NVRsystem.h"
#include "MathsConstants.h"

// OG 0x004c1cd0
cPS2NVRInterface::cPS2NVRInterface()
{
}

void cPS2NVRInterface::OnBootCheck(sResource * /*r*/)
{
}

// OG 0x004c1d00
cNVRInterface::sResource *cPS2NVRInterface::CreateResource(signed char * /*a*/, signed char * /*b*/, signed char * /*c*/, int /*d*/, int /*e*/, signed char * /*f*/)
{
    return 0;
}

void cPS2NVRInterface::DestroyResource(sResource * /*r*/)
{
}

// OG 0x004c1d10
int cPS2NVRInterface::GetNVRStatusInfo(int /*a*/, int /*b*/, int /*c*/, int /*d*/)
{
    return 0;
}

void cPS2NVRInterface::InterrorgateNVRDevice(int /*a*/, int /*b*/)
{
}

void cPS2NVRInterface::OpenNVRFile(int /*a*/)
{
}

void cPS2NVRInterface::SeekNVRFile(int /*a*/, int /*b*/, int /*c*/)
{
}

void cPS2NVRInterface::ReadNVRFile(int /*a*/, int /*b*/, int /*c*/)
{
}

void cPS2NVRInterface::WriteNVRFile(int /*a*/, int /*b*/, int /*c*/)
{
}

void cPS2NVRInterface::FormatNVRDevice(int /*a*/)
{
}

void cPS2NVRInterface::CloseNVRFile(int /*a*/)
{
}

void cPS2NVRInterface::ResourceSync()
{
}

// OG 0x004c1d30
cNVRInterface *cNVRInterface::GetNVRSystem()
{
    static cPS2NVRInterface NVRInterface;   // 0x0067a3e0
    return &NVRInterface;
}
