// ScreenRays.cpp -- from a place on the picture back into the world (ScreenRays.h). Port only.
#include "ScreenRays.h"
#include <math.h>
#include <utility>

// Gauss and Jordan, with the largest number of each column. In double, as near and far are far apart.
static int Invert(const sMatrix4 &matrix, double (&inverse)[4][4])
{
    double rows[4][4];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            rows[i][j] = (double)matrix.m[i][j];
            inverse[i][j] = i == j ? 1.0 : 0.0;
        }
    for (int column = 0; column < 4; column++) {
        int best = column;
        for (int i = column + 1; i < 4; i++)
            if (fabs(rows[i][column]) > fabs(rows[best][column]))
                best = i;
        if (!(fabs(rows[best][column]) > 1e-12))
            return 0;
        for (int j = 0; j < 4; j++) {
            std::swap(rows[column][j], rows[best][j]);
            std::swap(inverse[column][j], inverse[best][j]);
        }
        const double scale = 1.0 / rows[column][column];
        for (int j = 0; j < 4; j++) {
            rows[column][j] *= scale;
            inverse[column][j] *= scale;
        }
        for (int i = 0; i < 4; i++) {
            const double times = rows[i][column];
            if (i == column)
                continue;
            for (int j = 0; j < 4; j++) {
                rows[i][j] -= times * rows[column][j];
                inverse[i][j] -= times * inverse[column][j];
            }
        }
    }
    return 1;
}

int FindScreenRays(const sMatrix4 &toPicture, sScreenRays &rays)
{
    double back[4][4];
    if (!Invert(toPicture, back))
        return 0;
    // The third row is the camera itself: only depth, and nothing to divide by. For a camera without vanishing point it is infinitely far away.
    const double eye = back[2][3];
    if (!(fabs(eye) > 1e-12) || fabs(back[0][3]) > fabs(eye) * 1e-4 || fabs(back[1][3]) > fabs(eye) * 1e-4)
        return 0;
    for (int i = 0; i < 3; i++) {
        rays.middle[i] = (float)(back[3][i] - back[2][i] * back[3][3] / eye);
        rays.right[i] = (float)back[0][i];
        rays.down[i] = (float)back[1][i];
    }
    rays.nearness[0] = (float)eye;
    rays.nearness[1] = (float)back[3][3];
    return 1;
}

int FindScreenMovement(const sMatrix4 &toPicture, const sMatrix4 &before, sScreenMovement &movement)
{
    double back[4][4];
    sScreenRays rays;
    if (!FindScreenRays(toPicture, rays) || !Invert(toPicture, back))
        return 0;
    // Nearly all depths are close to 1. Counted from there, what is left does not drown in what cancels out.
    for (int j = 0; j < 4; j++)
        back[3][j] += back[2][j];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            double sum = 0.0;
            for (int k = 0; k < 4; k++)
                sum += back[i][k] * (double)before.m[k][j];
            movement.toBefore[i][j] = (float)sum;
            movement.toPicture[i][j] = before.m[i][j];
        }
    const float (*const ways[3])[3] = { &rays.right, &rays.down, &rays.middle };
    static const int columns[3] = { 0, 1, 3 };
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            movement.sky[i][j] = 0.0f;
            for (int k = 0; k < 3; k++)
                movement.sky[i][j] += (*ways[i])[k] * before.m[k][columns[j]];
        }
    return 1;
}

cRect GetDrawnArea(const cRect &area, float part)
{
    if (part >= 1.0f)
        return area;
    const int left = (int)lroundf((float)area.x * part), top = (int)lroundf((float)area.y * part);
    return cRect(left, top, (int)lroundf((float)(area.x + area.w) * part) - left, (int)lroundf((float)(area.y + area.h) * part) - top);
}

void FindPixelPlace(unsigned number, float (&place)[2])
{
    for (unsigned i = 0; i < 2; i++) {
        const unsigned base = 2 + i;
        unsigned turned = 0, all = 1;               // the digits of the number the other way round
        for (unsigned rest = number + 1; rest > 0; rest /= base) {
            turned = turned * base + rest % base;
            all *= base;
        }
        place[i] = (float)((int)(turned * 2) - (int)all) / (float)(all * 2);
    }
}
