// MovieTextureRenderer.cpp -- the PC movie player: a DirectShow graph whose last filter draws into textures.
// File name [inferred]. An .obj of its own directly in front of PlayMovie.cpp's (start-up code at 0x004994e0, the next
// one's at 0x0049a370), followed by the thunks of its vtables (0x0049a300..0x0049a368). No PS2 counterpart.
// The class CTextureRenderer comes from the DirectX 8 SDK sample directshow/players/texture3d (dshowtextures.h/.cpp): same
// class id, base class and methods, and the three size members of the sample stand first.
#include "MovieTextureRenderer.h"
#include "MathsConstants.h"
#include "PS2Renderer.h"
#include "BaseVideoRenderer.h"
#include "FMemclear.h"
#include "CmdLine.h"
#include <stdlib.h>

// The filter that draws a movie into textures, a DirectShow video renderer. No PS2 counterpart. The names of the class, of
// its overrides and of m_lVid* are the SDK sample's; all others here are [inferred].
struct __declspec(uuid("71771540-2017-11cf-ae26-0020afd79767")) CLSID_TextureRenderer;   // 0x00549770

class CTextureRenderer : public CBaseVideoRenderer {
public:
    CTextureRenderer(IUnknown *owner, HRESULT *result);
    virtual ~CTextureRenderer();
    virtual HRESULT SetMediaType(const CMediaType *type);      // slot 36
    virtual HRESULT DoRenderSample(IMediaSample *sample);      // slot 43, 0x00499d30
    virtual HRESULT CheckMediaType(const CMediaType *type);    // slot 44
    int  IsPlaying(IMediaEvent *events);
    void ClearTextures();

private:
    enum { MAX_TEXTURES = 8 };
    LONG               m_lVidWidth;                      // +0x148
    LONG               m_lVidHeight;                     // +0x14c
    LONG               m_lVidPitch;                      // +0x150  bytes per line of a sample
    IDirect3DTexture8 *m_systemTextures[MAX_TEXTURES];   // +0x154
    IDirect3DTexture8 *m_videoTextures[MAX_TEXTURES];    // +0x174
    int                m_textureCount;                   // +0x194
    int                m_columns;                        // +0x198
    int                m_rows;                           // +0x19c
    int                m_bytesPerPixel;                  // +0x1a0  of a sample
    D3DFORMAT          m_format;                         // +0x1a4
    int                m_textureWidth;                   // +0x1a8
    int                m_textureHeight;                  // +0x1ac
    sScreenVertex      m_vertices[4];                    // +0x1b0
    sPixelFormat       m_pixelFormat;                    // +0x230
    int                m_ready;                          // +0x250
    D3DSURFACE_DESC    m_screen;                         // +0x254
};
LR2_CHECK(sizeof(CTextureRenderer) == 0x278);

// 0x00499500. Plays one movie through a DirectShow graph: the file, the MPEG splitter, the DirectSound renderer for the
// sound and the texture renderer above for the picture. No PS2 counterpart; all names [inferred].
int PlayMovieFile(const sFileName &name, int canSkip)
{
    IPin *splitterInput = 0;
    IPin *videoInput = 0;
    IPin *audioInput = 0;
    IPin *sourceOutput = 0;
    IPin *splitterAudio = 0;
    IPin *splitterVideo = 0;
    IBaseFilter *audioRenderer = 0;
    IBaseFilter *splitter = 0;
    IGraphBuilder *graph = 0;
    IMediaControl *control = 0;
    IMediaEvent *events = 0;
    HRESULT result;
    WCHAR path[MAX_PATH];

    MultiByteToWideChar(CP_ACP, 0, name.name, -1, path, MAX_PATH);
    if (CmdLine_HasArg("fol"))
        canSkip = 1;

    if (CoCreateInstance(CLSID_FilterGraph, 0, CLSCTX_INPROC_SERVER, IID_IGraphBuilder, (void **)&graph) == 0) {
        if (CoCreateInstance(CLSID_MPEG1Splitter, 0, CLSCTX_INPROC_SERVER, IID_IBaseFilter, (void **)&splitter) == 0) {
            if (CoCreateInstance(CLSID_DSoundRender, 0, CLSCTX_INPROC_SERVER, IID_IBaseFilter, (void **)&audioRenderer) == 0) {
                if (graph->AddFilter(splitter, L"MPEGSPLITTER") == 0) {
                    if (graph->AddFilter(audioRenderer, L"ATDAUDIORENDERER") == 0) {
                        CTextureRenderer *renderer = new CTextureRenderer(0, &result);
                        IBaseFilter *videoRenderer = renderer;
                        if (graph->AddFilter(videoRenderer, L"ATDTEXTURERENDERER") == 0) {
                            IBaseFilter *source;
                            if (graph->AddSourceFilter(path, L"SOURCE", &source) == 0) {
                                IEnumPins *pins;
                                IPin *pin;
                                PIN_INFO info;

                                audioRenderer->EnumPins(&pins);
                                while (pins->Next(1, &pin, 0) == 0) {
                                    pin->QueryPinInfo(&info);
                                    pin->Release();
                                    if (info.dir == PINDIR_INPUT)
                                        break;
                                }
                                pins->Release();

                                result = splitter->FindPin(L"Input", &splitterInput);
                                result = videoRenderer->FindPin(L"In", &videoInput);
                                result = audioRenderer->FindPin(info.achName, &audioInput);
                                result = source->FindPin(L"Output", &sourceOutput);
                                result = graph->Connect(sourceOutput, splitterInput);
                                result = splitter->FindPin(L"Audio", &splitterAudio);
                                result = splitter->FindPin(L"Video", &splitterVideo);
                                result = graph->Connect(splitterAudio, audioInput);
                                result = graph->Connect(splitterVideo, videoInput);

                                if (graph->QueryInterface(&control) == 0) {
                                    if (graph->QueryInterface(&events) == 0) {
                                        renderer->ClearTextures();
                                        control->Run();
                                        GetAsyncKeyState(VK_ESCAPE);
                                        while (renderer->IsPlaying(events) == 1) {
                                            Sleep(100);
                                            if (canSkip == 1 && (GetAsyncKeyState(VK_ESCAPE) & 1))
                                                break;
                                        }
                                        control->Stop();
                                        events->Release();
                                    }
                                    control->Release();
                                }

                                if (sourceOutput != 0)
                                    sourceOutput->Release();
                                if (videoInput != 0)
                                    videoInput->Release();
                                if (audioInput != 0)
                                    audioInput->Release();
                                if (splitterVideo != 0)
                                    splitterVideo->Release();
                                if (splitterAudio != 0)
                                    splitterAudio->Release();
                                if (splitterInput != 0)
                                    splitterInput->Release();
                                graph->RemoveFilter(source);
                                source->Release();
                            }
                            graph->RemoveFilter(videoRenderer);
                        }
                        graph->RemoveFilter(audioRenderer);
                    }
                    graph->RemoveFilter(splitter);
                }
                audioRenderer->Release();
            }
            splitter->Release();
        }
        graph->Release();
    }
    return 1;
}

// 0x00499920
CTextureRenderer::CTextureRenderer(IUnknown *owner, HRESULT *result)
    : CBaseVideoRenderer(__uuidof(CLSID_TextureRenderer), 0, owner, result), m_textureCount(0)
{
    int i;

    for (i = 0; i < MAX_TEXTURES; i++) {
        m_systemTextures[i] = 0;
        m_videoTextures[i] = 0;
    }
    *result = S_OK;
}

// 0x00499a00, deleting 0x004999e0
CTextureRenderer::~CTextureRenderer()
{
    int i;

    for (i = m_textureCount - 1; i >= 0; i--) {
        if (m_videoTextures[i] != 0)
            m_videoTextures[i]->Release();
        if (m_systemTextures[i] != 0)
            m_systemTextures[i]->Release();
    }
}

// 0x00499a70. Only 24 bit pictures are taken.
HRESULT CTextureRenderer::CheckMediaType(const CMediaType *type)
{
    HRESULT result = S_FALSE;

    if (*type->FormatType() == FORMAT_VideoInfo && *type->Type() == MEDIATYPE_Video
        && *type->Subtype() == MEDIASUBTYPE_RGB24)
        result = S_OK;
    return result;
}

// 0x00499ac0. The format of the pictures is known: find a texture format and create enough textures for one picture.
HRESULT CTextureRenderer::SetMediaType(const CMediaType *type)
{
    IDirect3DDevice8 *device = gMDRenderer.GetDevice();
    VIDEOINFO *info = (VIDEOINFO *)type->Format();
    int i;

    m_ready = 0;
    switch (info->bmiHeader.biBitCount) {
    case 24:
        m_bytesPerPixel = 3;
        break;
    case 32:
        m_bytesPerPixel = 4;
        break;
    default:
        return S_OK;
    }

    D3DFORMAT formats[7] = {
        D3DFMT_X8R8G8B8, D3DFMT_A8R8G8B8, D3DFMT_R5G6B5, D3DFMT_X1R5G5B5, D3DFMT_A1R5G5B5, D3DFMT_A4R4G4B4, D3DFMT_X4R4G4B4
    };
    for (i = 0; i < 7; i++) {
        if (gMDRenderer.IsTextureFormatSupported(formats[i]) == 1) {
            m_format = formats[i];
            break;
        }
    }
    if (i == 7)
        return S_OK;

    m_pixelFormat.Initialise(m_format);
    m_lVidWidth = info->bmiHeader.biWidth;
    m_lVidHeight = abs(info->bmiHeader.biHeight);
    m_lVidPitch = (m_lVidWidth * m_bytesPerPixel + 3) & ~3;
    m_textureWidth = m_lVidWidth;
    m_textureHeight = m_lVidHeight;
    gMDRenderer.ClampTextureSize(&m_textureWidth, &m_textureHeight, 0);

    m_rows = 0;
    m_columns = 0;
    int x;
    int y;
    for (x = 0; x * m_textureWidth < m_lVidWidth; x++)
        m_columns++;
    for (y = 0; y * m_textureHeight < m_lVidHeight; y++)
        m_rows++;
    m_textureCount = m_rows * m_columns;

    for (i = 0; i < m_textureCount; i++) {
        device->CreateTexture(m_textureWidth, m_textureHeight, 1, 0, m_format, D3DPOOL_SYSTEMMEM, &m_systemTextures[i]);
        device->CreateTexture(m_textureWidth, m_textureHeight, 1, 0, m_format, D3DPOOL_DEFAULT, &m_videoTextures[i]);
    }

    IDirect3DSurface8 *backBuffer = 0;
    device->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &backBuffer);
    backBuffer->GetDesc(&m_screen);
    backBuffer->Release();

    for (i = 0; i < 4; i++) {
        m_vertices[i].z = 0.5f;
        m_vertices[i].rhw = 2.0f;
        m_vertices[i].diffuse = cBGRA(0xffffffff);
        m_vertices[i].specular = cBGRA(0);
    }
    m_ready = 1;
    return S_OK;
}

// 0x00499d30. One picture arrives: copied into the textures in system memory, drawn from those of the last picture
// over the whole screen, then handed on to the card.
// The two loops that copy the pixels are assembler in retail too (tools/user_rulings.py, movie-sample-asm). Still open: stack
// slots and the registers of `line * m_columns`.
HRESULT CTextureRenderer::DoRenderSample(IMediaSample *sample)
{
    if (m_systemTextures[0] != 0) {
        int sampleSize = m_bytesPerPixel;
        sPixelFormat format = m_pixelFormat;
        IDirect3DDevice8 *device = gMDRenderer.GetDevice();
        unsigned char *picture;
        int row;
        int column;

        sample->GetPointer(&picture);
        int index = 0;
        for (row = 0; row < m_rows; row++) {
            for (column = 0; column < m_columns; column++, index++) {
                D3DLOCKED_RECT rect;
                if (m_systemTextures[index]->LockRect(0, &rect, 0, 0) != 0)
                    return E_FAIL;
                unsigned char *source = picture + (row * (m_lVidWidth * m_textureHeight) + column * m_textureWidth) * m_bytesPerPixel;
                unsigned char *target = (unsigned char *)rect.pBits;
                int width = min(m_lVidWidth - column * m_textureWidth, m_textureWidth);
                int height = min(m_lVidHeight - row * m_textureHeight, m_textureHeight);
                int sourceSkip = m_lVidPitch - m_bytesPerPixel * width;
                int targetSkip = rect.Pitch - format.bytesPerPixel * width;

                if (m_bytesPerPixel >= 3) {
                    if (format.bytesPerPixel == 4) {
                        // Four bytes are read for each pixel, so the unused top byte gets the first byte of the next one.
                        // The last pixel of a line is read as two bytes and one, not to read behind the picture; its top
                        // byte is the second byte of the pixel before it.
                        width--;
                        sourceSkip += m_bytesPerPixel;
                        targetSkip += format.bytesPerPixel;
                        __asm {
                            mov  esi, source
                            mov  edi, target
                            mov  ebx, sampleSize
                            mov  edx, height
                            mov  ecx, width
                        pixel32:
                            mov  eax, [esi]
                            add  esi, ebx
                            mov  [edi], eax
                            add  edi, 4
                            dec  ecx
                            jnz  pixel32
                            mov  al, [esi + 2]
                            mov  ecx, width
                            shl  eax, 16
                            mov  ax, [esi]
                            add  esi, sourceSkip
                            mov  [edi], eax
                            add  edi, targetSkip
                            dec  edx
                            jnz  pixel32
                        }
                    } else if (format.bytesPerPixel == 2) {
                        // A pixel of the sample is blue, green, red.
                        __asm {
                            mov  esi, source
                            mov  edi, target
                            mov  edx, width
                        pixel16:
                            movzx ebx, byte ptr [esi]
                            mov  cl, format.blueLoss
                            shr  ebx, cl
                            mov  cl, format.blueShift
                            movzx eax, byte ptr [esi + 1]
                            shl  ebx, cl
                            mov  cl, format.greenLoss
                            shr  eax, cl
                            mov  cl, format.greenShift
                            shl  eax, cl
                            or   ebx, eax
                            movzx eax, byte ptr [esi + 2]
                            mov  cl, format.redLoss
                            add  esi, sampleSize
                            shr  eax, cl
                            mov  cl, format.redShift
                            shl  eax, cl
                            or   ebx, eax
                            mov  [edi], bx
                            add  edi, 2
                            dec  edx
                            jnz  pixel16
                            mov  edx, width
                            add  esi, sourceSkip
                            add  edi, targetSkip
                            dec  height
                            jnz  pixel16
                        }
                    }
                }
                if (m_systemTextures[index]->UnlockRect(0) != 0)
                    return E_FAIL;
            }
        }

        if (device->BeginScene() == 0) {
            gMDRenderer.SetZBuffer(0);
            gMDRenderer.SetTransparency(0);
            gMDRenderer.SetRenderState(D3DRS_ALPHATESTENABLE, 0);
            gMDRenderer.SetStreamSource(0, 0, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);

            float scaleX = (float)(int)m_screen.Width / m_lVidWidth;
            float scaleY = (float)(int)m_screen.Height / m_lVidHeight;
            float y = 0.0f;
            for (row = 0; row < m_rows; row++) {
                float x = 0.0f;
                float v;
                int line = m_rows - row - 1;
                int used = m_lVidHeight - line * m_textureHeight;
                if (used < m_textureHeight)
                    v = (float)used / m_textureHeight;
                else
                    v = 1.0f;
                float height = m_textureHeight * v * scaleY;
                int texture = line * m_columns;   // [inferred, known only from the bytes (owner OK 24.12.2026)]
                for (column = 0; column < m_columns; column++) {
                    float u;
                    int usedWidth = m_lVidWidth - column * m_textureWidth;
                    if (usedWidth < m_textureWidth)
                        u = (float)usedWidth / m_textureWidth;
                    else
                        u = 1.0f;
                    float width = m_textureWidth * u * scaleX;
                    float right = x + width;
                    float bottom = height + y;

                    m_vertices[0].x = m_vertices[2].x = x;
                    m_vertices[0].y = m_vertices[1].y = y;
                    m_vertices[1].x = m_vertices[3].x = right;
                    m_vertices[2].y = m_vertices[3].y = bottom;
                    m_vertices[0].uv.u = m_vertices[2].uv.u = 0.0f;
                    m_vertices[1].uv.u = m_vertices[3].uv.u = u;
                    m_vertices[0].uv.v = m_vertices[1].uv.v = v;
                    m_vertices[2].uv.v = m_vertices[3].uv.v = 0.0f;
                    device->SetTexture(0, m_videoTextures[texture + column]);
                    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, m_vertices, sizeof(sScreenVertex));
                    x += width;
                }
                y += height;
            }
            device->SetTexture(0, 0);
        }
        device->EndScene();
        gpRenderer->DisplayBackSurface();
        for (int i = 0; i < m_textureCount; i++)
            device->UpdateTexture(m_systemTextures[i], m_videoTextures[i]);
    }
    return S_OK;
}

// 0x0049a1e0. The movie runs until the event DirectShow sends at its end.
int CTextureRenderer::IsPlaying(IMediaEvent *events)
{
    long code;
    long parameter1;
    long parameter2;

    events->GetEvent(&code, &parameter1, &parameter2, 0);
    return code != EC_COMPLETE;
}

// 0x0049a210. Black textures before the first picture arrives.
void CTextureRenderer::ClearTextures()
{
    if (m_systemTextures[0] != 0) {
        int size = m_pixelFormat.bytesPerPixel * m_textureWidth;
        int i;

        for (i = 0; i < m_textureCount; i++) {
            D3DLOCKED_RECT rect;
            if (m_systemTextures[i]->LockRect(0, &rect, 0, 0) != 0)
                return;
            unsigned char *line = (unsigned char *)rect.pBits;
            int y;
            for (y = 0; y < m_textureHeight; y++) {
                fmemclear(line, size);
                line += rect.Pitch;
            }
            if (m_systemTextures[i]->UnlockRect(0) != 0)
                return;
            gMDRenderer.GetDevice()->UpdateTexture(m_systemTextures[i], m_videoTextures[i]);
        }
    }
}
