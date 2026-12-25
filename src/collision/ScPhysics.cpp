// scPhysics.cpp, PC 0x004f50e0 and PAL 0x002292e0.
#include "CollisionSystem.h"
#include "MathsConstants.h"

// [inferred] A diagonal matrix with the same value in all three places; the same text stands in ScShell.cpp, ScPhysics.cpp and
// MaterialPoint.cpp. Matrix::Set here: [inferred, known only from the bytes (owner OK 24.12.2026)].
inline void SetDiagonal(Matrix &matrix, float value)
{
    for (unsigned int row = 0; row < 3; row++)
        for (unsigned int column = 0; column < 3; column++)
            if (row == column)
                matrix.Set((int)row, (int)column, value);
            else
                matrix.Set((int)row, (int)column, 0.0f);
}

scPhysics::scPhysics()
{
    pos.x = 0.0f;
    pos.y = 0.0f;
    pos.z = 0.0f;
    SetDiagonal(mat, 1.0f);
}
