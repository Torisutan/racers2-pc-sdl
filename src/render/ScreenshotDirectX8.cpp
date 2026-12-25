// Saves the screen as a numbered bitmap (PC only, file name [inferred]). Its .obj is 0x004bb1b0..0x004bb632: after
// the last function of Camera.cpp, before the start-up code of Pause.cpp at 0x004bb640.
#include <windows.h>
#include <d3d8.h>
#include "Screenshot.h"
#include "Camera.h"        // g_screenSize
#include "PS2Renderer.h"
#include "PlatformWindow.h"


// OG 0x004bb210, 0x423 (PC only) -- save what the window shows as the next free \\PhotoNNN.bmp.
void cPS2Renderer::SaveScreenshot()
{
    IDirect3DSurface8 *surface = 0;
    WORD screenWidth = (WORD)GetSystemMetrics(SM_CXSCREEN);
    WORD screenHeight = (WORD)GetSystemMetrics(SM_CYSCREEN);

    if (gScreenshotDirectorySet) {
        gMDRenderer.pDevice->CreateImageSurface(screenWidth, screenHeight, D3DFMT_A8R8G8B8, &surface);
        gMDRenderer.pDevice->GetFrontBuffer(surface);

        // The picture of the window on the screen. The original worked its place out from the width of the borders.
        int width, height;
        POINT corner = { 0, 0 };
        if (!g_screenSize->fullScreen) {
            PlatformWindowSize(width, height);
            ClientToScreen((HWND)PlatformNativeWindow(), &corner);
        } else {
            width = g_screenSize->w;
            height = g_screenSize->h;
        }
        RECT rect = { corner.x, corner.y, corner.x + width, corner.y + height };

        D3DLOCKED_RECT locked;
        if (FAILED(surface->LockRect(&locked, &rect, D3DLOCK_READONLY))) {
            if (surface)
                surface->Release();
            return;
        }

        SavePhoto((const unsigned char *)locked.pBits, locked.Pitch, width, height);
        surface->UnlockRect();
        if (surface)
            surface->Release();
    }
}

// Writes the finished picture as a bitmap, also if the window is covered. Not in the original, which copies the screen.
void SaveBackBuffer(const char *name)
{
    IDirect3DSurface8 *back = 0, *copy = 0;
    D3DSURFACE_DESC desc;
    D3DLOCKED_RECT locked;
    if (FAILED(gMDRenderer.pDevice->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &back)))
        return;
    back->GetDesc(&desc);
    if ((desc.Format == D3DFMT_X8R8G8B8 || desc.Format == D3DFMT_A8R8G8B8)
        && SUCCEEDED(gMDRenderer.pDevice->CreateImageSurface(desc.Width, desc.Height, desc.Format, &copy))
        && SUCCEEDED(gMDRenderer.pDevice->CopyRects(back, 0, 0, copy, 0)) && SUCCEEDED(copy->LockRect(&locked, 0, D3DLOCK_READONLY))) {
        SaveBitmap(name, (const unsigned char *)locked.pBits, locked.Pitch, (int)desc.Width, (int)desc.Height);
        copy->UnlockRect();
    }
    if (copy)
        copy->Release();
    back->Release();
}
