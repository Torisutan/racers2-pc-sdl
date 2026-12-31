// Port: draws the bricks beside the background of the menus, see BackgroundSides.h.
//
// A cell of the grid is empty or has a brick with one stud. The top of each brick with a complete stud in the picture is found by this stud.
// Which bricks there are at the edges, where studs are cut off, is tried out: what is drawn with and without the brick is compared with the
// picture. Farther out the bricks of the picture are repeated.
#include "BackgroundSides.h"

#include <math.h>
#include <stdio.h>

#include <algorithm>
#include <iterator>
#include <vector>

#include "GameControl.h"
#include "OverlayTextures.h"
#include "Renderer.h"
#include "TGAReader.h"
#include "Texture.h"

namespace {

const int SIZE = sBackgroundSides::SIZE;
const int HALF = SIZE / 2;

enum eSurface : unsigned char { SURFACE_TOP, SURFACE_FRONT, SURFACE_SIDE };

struct sColour {
    int r, g, b;
};

// Measured in the pictures; all lengths in their texels.
struct sBrickDrawing {
    const char *name;
    sColour colours[3];             // by eSurface
    float acrossX, acrossY;         // from a stud to the next one to the right
    float towardsX, towardsY;       // and to the next one towards the viewer
    float studX, studY;             // the middle of the top of the stud 0, 0
    float cornerX, cornerY;         // from there to the corner of its cell
    float wall;                     // the height of a brick
    float studWidth, studDepth;     // half the size of the top of a stud
    float studHeight;
};

const sBrickDrawing DRAWINGS[4] = {
    { "Blue", { { 22, 50, 255 }, { 22, 50, 163 }, { 22, 86, 255 } },
      22.501f, 4.029f, -7.065f, 12.794f, 141.619f, 366.627f, -7.85f, -3.7f, 36.4f, 7.1f, 3.4f, 5.55f },
    { "Red", { { 242, 2, 2 }, { 85, 2, 2 }, { 186, 0, 0 } },
      23.272f, 4.164f, -7.289f, 13.233f, 210.812f, 192.714f, -8.0f, -3.85f, 37.45f, 7.4f, 3.475f, 5.9f },
    { "Yellow", { { 255, 220, 0 }, { 255, 168, 0 }, { 255, 240, 150 } },
      23.188f, 4.148f, -7.28f, 13.169f, 200.703f, 393.194f, -7.85f, -3.7f, 37.1f, 7.325f, 3.525f, 5.775f },
    { "Orange", { { 236, 132, 27 }, { 236, 97, 27 }, { 236, 160, 27 } },
      22.624f, 4.036f, -7.095f, 12.85f, 286.892f, 278.027f, -7.3f, -3.6f, 36.2f, 7.25f, 3.475f, 5.75f }
};

// The logo hides the bricks behind it.
bool IsLogo(float x, float y)
{
    return x < 264.0f && y < 84.0f;
}

float Square(float value)
{
    return value * value;
}

class cBrickPicture {
public:
    explicit cBrickPicture(const sBrickDrawing &drawing);
    bool Load();
    void FindBricks();
    bool IsLikeThePicture() const;
    eSurface GetSurface(float x, float y) const;

private:
    enum { CELLS = 180, MIDDLE = CELLS / 2, REACH = 85 };       // enough for a whole side
    enum eCell : unsigned char { CELL_UNKNOWN, CELL_EMPTY, CELL_BRICK };

    static size_t Index(int across, int towards) { return (size_t)((towards + MIDDLE) * CELLS + across + MIDDLE); }
    bool HasBrick(int across, int towards) const
    {
        return across >= -MIDDLE && across < MIDDLE && towards >= -MIDDLE && towards < MIDDLE && m_bricks[Index(across, towards)];
    }
    float StudX(int across, int towards) const { return m_drawing.studX + (float)across * m_drawing.acrossX + (float)towards * m_drawing.towardsX; }
    float StudY(int across, int towards) const { return m_drawing.studY + (float)across * m_drawing.acrossY + (float)towards * m_drawing.towardsY; }
    eSurface GetPicture(int x, int y) const { return m_picture[(size_t)(y * SIZE + x)]; }
    eCell ReadCell(int across, int towards) const;
    bool GetRepeated(int across, int towards) const;
    void TryBrick(int across, int towards);

    const sBrickDrawing &m_drawing;
    float m_acrossByX, m_acrossByY, m_towardsByX, m_towardsByY;     // from texels to cells
    std::vector<eSurface> m_picture;
    std::vector<eCell> m_cells;                                     // what the picture shows
    std::vector<unsigned char> m_bricks;
};

cBrickPicture::cBrickPicture(const sBrickDrawing &drawing)
    : m_drawing(drawing), m_picture((size_t)(SIZE * SIZE)), m_cells((size_t)(CELLS * CELLS), CELL_UNKNOWN), m_bricks((size_t)(CELLS * CELLS))
{
    const float area = drawing.acrossX * drawing.towardsY - drawing.acrossY * drawing.towardsX;
    m_acrossByX = drawing.towardsY / area;
    m_acrossByY = -drawing.towardsX / area;
    m_towardsByX = -drawing.acrossY / area;
    m_towardsByY = drawing.acrossX / area;
}

// The picture is in four parts. Each texel becomes the surface with the nearest colour.
bool cBrickPicture::Load()
{
    for (int part = 0; part < 4; part++) {
        char name[128];
        cTGABitmap bitmap;
        snprintf(name, std::size(name), "Game Data\\Frontend\\Background\\PC\\Back%s%d.mip", m_drawing.name, part + 1);
        if (!bitmap.LoadFile(name, 0) || bitmap.GetWidth() != HALF || bitmap.GetHeight() != HALF || bitmap.GetBitsPerPixel() != 8)
            return false;
        const cBGRA *palette = (const cBGRA *)bitmap.GetPalette();
        const unsigned char *texels = (const unsigned char *)bitmap.GetData();
        eSurface surfaces[256];
        for (int i = 0; i < 256; i++) {
            int nearest = 0x7fffffff;
            for (int surface = SURFACE_TOP; surface <= SURFACE_SIDE; surface++) {
                const sColour &colour = m_drawing.colours[surface];
                const int r = palette[i].r - colour.r, g = palette[i].g - colour.g, b = palette[i].b - colour.b;
                const int distance = r * r + g * g + b * b;
                if (distance < nearest) {
                    nearest = distance;
                    surfaces[i] = (eSurface)surface;
                }
            }
        }
        const int left = part & 1 ? HALF : 0, top = part & 2 ? HALF : 0;
        for (int y = 0; y < HALF; y++)      // the lowest line comes first
            for (int x = 0; x < HALF; x++)
                m_picture[(size_t)((top + y) * SIZE + left + x)] = surfaces[texels[(HALF - 1 - y) * HALF + x]];
    }
    return true;
}

// Only for a cell whose stud is completely in the picture: its top has the light colour, and the part of its side below that the dark one.
cBrickPicture::eCell cBrickPicture::ReadCell(int across, int towards) const
{
    const sBrickDrawing &d = m_drawing;
    const float studX = StudX(across, towards), studY = StudY(across, towards), size = (float)(SIZE - 1);
    if (studX <= d.studWidth + 1.0f || studX >= size - d.studWidth || studY <= d.studDepth + 1.0f || studY >= size - d.studDepth - d.studHeight ||
        IsLogo(studX - 8.0f, studY - 6.0f))
        return CELL_UNKNOWN;
    const float width = d.studWidth - 1.0f, depth = d.studDepth - 0.8f;     // without the mixed colours at the outlines
    int tops = 0, rightTops = 0, sides = 0, rightSides = 0;
    for (int texelY = (int)(studY - d.studDepth); texelY <= (int)(studY + d.studDepth + d.studHeight); texelY++) {
        for (int texelX = (int)(studX - d.studWidth); texelX <= (int)(studX + d.studWidth); texelX++) {
            const float x = (float)texelX + 0.5f - studX, y = (float)texelY + 0.5f - studY;
            const eSurface surface = GetPicture(texelX, texelY);
            if (Square(x / width) + Square(y / depth) < 1.0f) {
                tops++;
                rightTops += surface == SURFACE_TOP;
            } else if (Square(x / (d.studWidth + 0.7f)) + Square(y / (d.studDepth + 0.9f)) > 1.0f &&
                       (Square(x / width) + Square((y - d.studHeight) / depth) < 1.0f ||
                        (fabsf(x) < width && y > 0.0f && y < d.studHeight))) {
                sides++;
                rightSides += surface == SURFACE_FRONT;
            }
        }
    }
    return rightTops * 5 > tops * 3 && rightSides * 5 > sides * 3 ? CELL_BRICK : CELL_EMPTY;
}

// A cell beyond the picture, or behind the logo, is like one in it. The steps are about as wide as the picture and half as high.
bool cBrickPicture::GetRepeated(int across, int towards) const
{
    for (int i = 0; i < 16; i++) {
        if (across < -MIDDLE || across >= MIDDLE || towards < -MIDDLE || towards >= MIDDLE)
            return false;
        const eCell cell = m_cells[Index(across, towards)];
        if (cell != CELL_UNKNOWN)
            return cell == CELL_BRICK;
        const float x = StudX(across, towards), y = StudY(across, towards);
        if (x <= m_drawing.studWidth + 1.0f) {
            across += 21;
            towards -= 7;
        } else if (x >= (float)(SIZE - 1) - m_drawing.studWidth) {
            across -= 21;
            towards += 7;
        } else if (y >= (float)(SIZE - 1) - m_drawing.studDepth - m_drawing.studHeight) {
            across -= 5;
            towards -= 16;
        } else {
            across += 5;
            towards += 16;
        }
    }
    return false;
}

// At the edge of the picture: takes what looks more like it there.
void cBrickPicture::TryBrick(int across, int towards)
{
    const float x = StudX(across, towards), y = StudY(across, towards);
    const int left = std::max((int)x - 19, 0), right = std::min((int)x + 20, SIZE);
    const int top = std::max((int)y - 13, 0), bottom = std::min((int)y + 48, SIZE);
    int wrong[2] = { 0, 0 };
    for (int brick = 0; brick < 2; brick++) {
        m_bricks[Index(across, towards)] = (unsigned char)brick;
        for (int texelY = top; texelY < bottom; texelY++)
            for (int texelX = left; texelX < right; texelX++)
                if (!IsLogo((float)texelX, (float)texelY))
                    wrong[brick] += GetSurface((float)texelX + 0.5f, (float)texelY + 0.5f) != GetPicture(texelX, texelY);
    }
    m_bricks[Index(across, towards)] = wrong[0] == wrong[1] ? GetRepeated(across, towards) : wrong[1] < wrong[0];
}

void cBrickPicture::FindBricks()
{
    for (int towards = -REACH; towards < REACH; towards++)
        for (int across = -REACH; across < REACH; across++)
            m_cells[Index(across, towards)] = ReadCell(across, towards);
    for (int towards = -REACH; towards < REACH; towards++)
        for (int across = -REACH; across < REACH; across++)
            m_bricks[Index(across, towards)] = GetRepeated(across, towards);
    for (int i = 0; i < 3; i++) {           // each one also depends on its neighbours
        for (int towards = -REACH; towards < REACH; towards++) {
            for (int across = -REACH; across < REACH; across++) {
                const float x = StudX(across, towards), y = StudY(across, towards);
                if (m_cells[Index(across, towards)] == CELL_UNKNOWN && x > -20.0f && x < (float)SIZE + 19.0f && y > -48.0f && y < (float)SIZE + 13.0f)
                    TryBrick(across, towards);
            }
        }
    }
}

bool cBrickPicture::IsLikeThePicture() const
{
    int wrong = 0, count = 0;
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x = x == 23 ? SIZE - 24 : x + 1) {
            if (IsLogo((float)x, (float)y))
                continue;
            count++;
            wrong += GetSurface((float)x + 0.5f, (float)y + 0.5f) != GetPicture(x, y);
        }
    }
    return wrong * 8 < count;
}

// What is seen at a place: a stud, or else the first thing on the way from the height of the tops down to the ground.
eSurface cBrickPicture::GetSurface(float x, float y) const
{
    const sBrickDrawing &d = m_drawing;
    const float fromX = x - d.studX, fromY = y - d.studY;
    const float studMiddle = fromY - d.studHeight * 0.5f;       // studs are too small for a second one to reach this place
    const int nearAcross = (int)floorf(fromX * m_acrossByX + studMiddle * m_acrossByY + 0.5f);
    const int nearTowards = (int)floorf(fromX * m_towardsByX + studMiddle * m_towardsByY + 0.5f);
    if (HasBrick(nearAcross, nearTowards)) {
        const float studX = x - StudX(nearAcross, nearTowards), studY = y - StudY(nearAcross, nearTowards);
        if (Square(studX / d.studWidth) + Square(studY / d.studDepth) < 1.0f)
            return SURFACE_TOP;
        if (Square(studX / d.studWidth) + Square((studY - d.studHeight) / d.studDepth) < 1.0f ||
            (fabsf(studX) < d.studWidth && studY > 0.0f && studY < d.studHeight))
            return SURFACE_FRONT;
    }
    const float cornerX = fromX - d.cornerX, cornerY = fromY - d.cornerY;
    const float acrossAt = cornerX * m_acrossByX + cornerY * m_acrossByY, towardsAt = cornerX * m_towardsByX + cornerY * m_towardsByY;
    int across = (int)floorf(acrossAt), towards = (int)floorf(towardsAt);
    const float acrossStep = 1.0f / m_acrossByY, towardsStep = 1.0f / m_towardsByY;     // lower by this is one cell farther back
    float nextAcross = (acrossAt - (float)across) * acrossStep, nextTowards = (towardsAt - (float)towards) * towardsStep;
    eSurface surface = SURFACE_TOP;
    while (!HasBrick(across, towards)) {
        if (std::min(nextAcross, nextTowards) >= d.wall)
            return SURFACE_TOP;         // the ground has the same colour
        if (nextAcross < nextTowards) {
            across--;
            nextAcross += acrossStep;
            surface = SURFACE_SIDE;
        } else {
            towards--;
            nextTowards += towardsStep;
            surface = SURFACE_FRONT;
        }
    }
    return surface;
}

// The column of the picture that a column of the texture continues.
int GetColumn(int x)
{
    return x < HALF ? x - HALF + sBackgroundSides::OVERLAP : x + HALF - sBackgroundSides::OVERLAP;
}

int CreateSides(const sBrickDrawing &drawing)
{
    cBrickPicture picture(drawing);
    if (!picture.Load())
        return -1;
    picture.FindBricks();
    if (!picture.IsLikeThePicture())
        return -1;

    std::vector<eSurface> middles((size_t)(SIZE * SIZE));
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++)
            middles[(size_t)(y * SIZE + x)] = picture.GetSurface((float)GetColumn(x) + 0.5f, (float)y + 0.5f);

    const int samples = 3;
    std::vector<cBGRA> texels((size_t)(SIZE * SIZE));
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            const eSurface middle = middles[(size_t)(y * SIZE + x)];
            bool outline = false;
            for (int nearY = std::max(y - 1, 0); nearY <= std::min(y + 1, SIZE - 1); nearY++)
                for (int nearX = std::max(x - 1, 0); nearX <= std::min(x + 1, SIZE - 1); nearX++)
                    outline |= middles[(size_t)(nearY * SIZE + nearX)] != middle;
            int counts[3] = { 0, 0, 0 };
            if (outline) {
                for (int i = 0; i < samples * samples; i++)
                    counts[picture.GetSurface((float)GetColumn(x) + ((float)(i % samples) + 0.5f) / (float)samples,
                                              (float)y + ((float)(i / samples) + 0.5f) / (float)samples)]++;
            } else {
                counts[middle] = samples * samples;
            }
            int r = 0, g = 0, b = 0;
            for (int surface = SURFACE_TOP; surface <= SURFACE_SIDE; surface++) {
                r += counts[surface] * drawing.colours[surface].r;
                g += counts[surface] * drawing.colours[surface].g;
                b += counts[surface] * drawing.colours[surface].b;
            }
            cBGRA &texel = texels[(size_t)(y * SIZE + x)];
            texel.r = (unsigned char)(r / (samples * samples));
            texel.g = (unsigned char)(g / (samples * samples));
            texel.b = (unsigned char)(b / (samples * samples));
            texel.a = 0xff;
        }
    }
    cBitmap bitmap;
    bitmap.SetType(BITMAP_TYPE_1);
    bitmap.SetBitsPerPixel(32);
    bitmap.SetWidth(SIZE);
    bitmap.SetHeight(SIZE);
    bitmap.SetMipMaps(1);
    bitmap.SetData(texels.data());
    const int texture = gpRenderer->LoadTexture("", 0, 0, 0, 1);
    int hasAlpha = 0;
    if (!gpRenderer->CreateTexture(BITMAP_TYPE_1, texture, SIZE, SIZE, 1, hasAlpha, 0)) {
        gpRenderer->UnloadTexture(texture, 1);
        return -1;
    }
    gpRenderer->GetTexture(texture)->UploadBitmap(bitmap);
    return texture;
}

struct sSides {
    bool made;
    int texture;
};
sSides sMade[4];
const int FIRST_BACKGROUND = 0xe9, BACKGROUND_PARTS = 16;     // LoadSecondaryBackGroundTextures

} // namespace

int GetBackgroundSides(int texture)
{
    int part = 0;
    while (part < BACKGROUND_PARTS && gTheGameManager.m_overlayTextureMgr->m_tex[FIRST_BACKGROUND + part].m_handle != texture)
        part++;
    if (part == BACKGROUND_PARTS)
        return -1;
    const int background = part / 4;
    sSides &sides = sMade[background];
    if (!sides.made) {
        sides.made = true;
        sides.texture = CreateSides(DRAWINGS[background]);
    }
    return sides.texture;
}

void RemoveBackgroundSides()
{
    for (sSides &sides : sMade) {
        if (sides.made && sides.texture != -1)
            gpRenderer->UnloadTexture(sides.texture, 1);
        sides.made = false;
    }
}
