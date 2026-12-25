// Saves the screen as a numbered bitmap (PC only, file name [inferred]). Its .obj is 0x004bb1b0..0x004bb632: after
// the last function of Camera.cpp, before the start-up code of Pause.cpp at 0x004bb640.
#include <windows.h>
#include <d3d8.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Screenshot.h"
#include "File.h"
#include "Camera.h"        // g_screenSize
#include "PS2Renderer.h"
#include "WindowsInfo.h"
#include "PlatformFile.h"
#include "WindowUtil.h"
#include "MathsConstants.h"

sDirectoryName gScreenshotDirectory;
int gScreenshotDirectorySet;

// OG 0x004bb1f0
void SetScreenshotDirectory(const sDirectoryName &directory)
{
    gScreenshotDirectory = directory;
    gScreenshotDirectorySet = 1;
}

// OG 0x004bb210, 0x423 (PC only) -- save what the window shows as the next free \\PhotoNNN.bmp. The names of the locals are
// [inferred]. The client size is read into locals: retail loads the width before the border's division and the height after
// it, and keeps the height in its register over both of its uses (0x004bb2aa, 0x004bb2c2, 0x004bb2d2).
void SaveScreenshot()
{
    IDirect3DSurface8 *surface = 0;
    WORD screenWidth = GetSystemMetrics(SM_CXSCREEN);
    WORD screenHeight = GetSystemMetrics(SM_CYSCREEN);
    unsigned int number = 0;

    if (gScreenshotDirectorySet) {
        gMDRenderer.pDevice->CreateImageSurface(screenWidth, screenHeight, D3DFMT_A8R8G8B8, &surface);
        gMDRenderer.pDevice->GetFrontBuffer(surface);

        int windowWidth, windowHeight;
        int left, top, right, bottom;
        RECT rect;
        if (!g_screenSize->fullScreen) {
            RECT client;
            GetClientRect(gWindowsInfo.viewHwnd, &client);
            windowWidth = Window_GetWidth(gWindowsInfo.viewHwnd);
            windowHeight = Window_GetHeight(gWindowsInfo.viewHwnd);
            int clientWidth = client.right;     // [inferred, known only from the bytes]
            int border = (LOWORD(windowWidth) - clientWidth) / 2;
            int clientHeight = client.bottom;   // [inferred, known only from the bytes]
            top = LOWORD(windowHeight) - clientHeight - border;
            left = border;
            right = clientWidth - border;
            bottom = top + clientHeight;
            rect.left = LOWORD(Window_GetLeft(gWindowsInfo.viewHwnd)) + client.left;
            rect.right = LOWORD(Window_GetLeft(gWindowsInfo.viewHwnd)) + client.right;
            rect.bottom = LOWORD(Window_GetTop(gWindowsInfo.viewHwnd)) + client.bottom;
            rect.top = LOWORD(Window_GetTop(gWindowsInfo.viewHwnd)) + client.top;
        } else {
            windowWidth = g_screenSize->w;
            windowHeight = g_screenSize->h;
            top = 0;
            bottom = LOWORD(windowHeight);
            left = 0;
            right = LOWORD(windowWidth);
            rect.left = 0;
            rect.right = LOWORD(windowWidth);
            rect.bottom = LOWORD(windowHeight);
            rect.top = 0;
        }

        D3DLOCKED_RECT locked;
        if (FAILED(surface->LockRect(&locked, &rect, D3DLOCK_READONLY))) {
            if (surface)
                surface->Release();
            return;
        }

        // The bitmap's rows go from the bottom up, three bytes a pixel.
        BYTE *pixels = (BYTE *)malloc((bottom - top) * 3 * (right - left));
        BYTE *out = pixels;
        for (int y = bottom - 1; y >= top; y--) {
            DWORD *in = (DWORD *)((BYTE *)locked.pBits + (y * locked.Pitch + left * 4));
            for (int x = left; x < right; x++) {
                DWORD colour = *in++;
                *(WORD *)out = (WORD)colour;
                out += 2;
                *out++ = (BYTE)(colour >> 16);
            }
        }

        BITMAPFILEHEADER header;
        BITMAPINFOHEADER info;
        header.bfType = 0x4d42;   // "BM"
        header.bfSize = (right - left) * 3 * (bottom - top) + sizeof(header) + sizeof(info);
        header.bfReserved1 = 0;
        header.bfReserved2 = 0;
        header.bfOffBits = sizeof(header) + sizeof(info);
        info.biSize = sizeof(info);
        info.biWidth = right - left;
        info.biHeight = bottom - top;
        info.biPlanes = 1;
        info.biBitCount = 24;
        info.biCompression = BI_RGB;
        info.biSizeImage = 0;
        info.biXPelsPerMeter = 2834;
        info.biYPelsPerMeter = 2834;
        info.biClrUsed = 0;
        info.biClrImportant = 0;

        PlatformCreateFolder(gScreenshotDirectory.path);
        cFileCat::GetFileCat()->SetFlags(1, 1);

        int ok = 0;
        char path[128];
        char name[32];
        while (number < 1000) {
            strcpy(path, gScreenshotDirectory.path);
            sprintf(name, "\\Photo%03d.bmp", number++);
            strcat(path, name);
            if (!FileExists(path)) {
                ok = 1;
                break;
            }
        }

        if (ok) {
            cFile file(path, kFileWrite, &ok);
            if (ok) {
                file.Write(&header, sizeof(header));
                file.Write(&info, sizeof(info));
                file.Write(pixels, info.biHeight * info.biWidth * 3);
            }
            file.CloseFile();
        }

        cFileCat::GetFileCat()->SetFlags(1, 0);
        free(pixels);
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
        FILE *file = fopen(name, "wb");
        if (file) {
            BITMAPINFOHEADER info = { sizeof(info), (LONG)desc.Width, -(LONG)desc.Height, 1, 32, BI_RGB };
            BITMAPFILEHEADER header = { 0x4d42, 0, 0, 0, sizeof(header) + sizeof(info) };
            header.bfSize = header.bfOffBits + desc.Width * desc.Height * 4;
            fwrite(&header, sizeof(header), 1, file);
            fwrite(&info, sizeof(info), 1, file);
            for (unsigned int y = 0; y < desc.Height; y++)
                fwrite((char *)locked.pBits + y * locked.Pitch, desc.Width * 4, 1, file);
            fclose(file);
        }
        copy->UnlockRect();
    }
    if (copy)
        copy->Release();
    back->Release();
}
