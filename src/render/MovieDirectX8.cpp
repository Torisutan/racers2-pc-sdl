// MovieDirectX8.cpp -- shows the pictures of a movie with DirectX 8. Port only; it follows CTextureRenderer of the original
// (MovieTextureRenderer.cpp in the decomp), which divided a picture among several textures for old cards and always showed the one before.
#include <windows.h>
#include <d3d8.h>
#include "MovieFile.h"
#include "PS2Renderer.h"

static IDirect3DTexture8 *sTexture;
static int                sWidth, sHeight;        // of the texture

int cPS2Renderer::BeginMovie(int width, int height)
{
    static const D3DFORMAT formats[] = { D3DFMT_X8R8G8B8, D3DFMT_A8R8G8B8 };
    PrepareMovieTexture(-1);
    EndMovie();
    for (D3DFORMAT format : formats) {
        if (IsTextureFormatSupported(format) != 1)
            continue;
        sWidth = width;
        sHeight = height;
        ClampTextureSize(&sWidth, &sHeight, 0);
        if (sWidth < width || sHeight < height)
            return 0;
        // The managed memory of DirectX keeps a copy, so the texture survives a switch to another program in full screen.
        if (SUCCEEDED(GetDevice()->CreateTexture((UINT)sWidth, (UINT)sHeight, 1, 0, format, D3DPOOL_MANAGED, &sTexture)))
            return 1;
    }
    return 0;
}

void cPS2Renderer::EndMovie()
{
    if (sTexture)
        sTexture->Release();
    sTexture = 0;
}

void cPS2Renderer::ShowMoviePicture(const sMoviePicture &picture)
{
    IDirect3DDevice8 *device = GetDevice();
    D3DLOCKED_RECT locked;
    if (sTexture == 0 || FAILED(sTexture->LockRect(0, &locked, 0, 0)))
        return;
    cMovieFile::ToPixels(picture, (unsigned char *)locked.pBits, locked.Pitch);
    sTexture->UnlockRect(0);

    // Over the whole screen, as in the original.
    if (SUCCEEDED(device->BeginScene())) {
        SetZBuffer(0);
        SetTransparency(0);
        SetRenderState(D3DRS_ALPHATESTENABLE, 0);
        SetStreamSource(0, 0, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
        sScreenVertex corners[4];
        for (int i = 0; i < 4; i++) {
            const int right = i & 1, bottom = i >> 1;
            corners[i].x = right ? (float)(int)displayMode.Width : 0.0f;
            corners[i].y = bottom ? (float)(int)displayMode.Height : 0.0f;
            corners[i].z = 0.5f;
            corners[i].rhw = 1.0f;
            corners[i].diffuse = cBGRA(0xffffffff);
            corners[i].specular = cBGRA(0);
            corners[i].uv.u = right ? (float)picture.width / (float)sWidth : 0.0f;
            corners[i].uv.v = bottom ? (float)picture.height / (float)sHeight : 0.0f;
        }
        device->SetTexture(0, sTexture);
        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(sScreenVertex));
        device->SetTexture(0, 0);
        device->EndScene();
    }
    DisplayBackSurface();
}
