// Screenshot.cpp -- the folder for photos (F10). The renderer saves the picture itself.
#include "Screenshot.h"
#include "Renderer.h"

sDirectoryName gScreenshotDirectory;
int gScreenshotDirectorySet;

// OG 0x004bb1f0
void SetScreenshotDirectory(const sDirectoryName &directory)
{
    gScreenshotDirectory = directory;
    gScreenshotDirectorySet = 1;
}

// OG 0x004bb210
void SaveScreenshot()
{
    if (gpRenderer)
        gpRenderer->SaveScreenshot();
}
