// maths.cpp — LEGO Racers 2 math helpers (Vector / Matrix / Quaternion).
// PS2 oracle owner "maths.cpp" (SLES_504.43). Audit BY ADDRESS. PC obj TBD.
//
// Layouts (confirmed from PS2 bodies): Vector = 3 floats; Matrix = 3x3 = 9 floats
// (row-major); Quaternion = 4 floats.

#include <math.h>    // sqrt -- VC6 /O2 emits the `fsqrt` intrinsic, matching the OG's bare fsqrt
#include "PortableMaths.h"
#include "Maths.h"   // Vector - spine type (was a local POD copy; the OG Vector has ctors)
#include "MathsConstants.h"
#include "FloatToInt.h"

float Lut[256];   // 0x00578cc0
int TableInited;   // 0x005790c0

// PC 0x004a4ce0, PAL 0x002e3980.
void Vector::LinearInterpolation(const Vector &from, const Vector &to, float t)
{
    x = from.x * t;
    y = from.y * t;
    z = from.z * t;
    t = 1.0f - t;
    x += to.x * t;
    y += to.y * t;
    z += to.z * t;
}

// PC 0x004a4e50, PAL 0x002e3b30.
Vector &Vector::TransposedMatMul(const Matrix &rotation)
{
    const float *m = rotation.m;
    float nx = m[6] * z;
    nx += m[3] * y;
    nx += m[0] * x;
    float ny = m[7] * z;
    ny += m[4] * y;
    ny += m[1] * x;
    float nz = m[8] * z;
    nz += m[5] * y;
    nz += m[2] * x;
    z = nz;
    y = ny;
    x = nx;
    return *this;
}

// PC 0x004a4ea0, PAL 0x002e3bb0. Multiply the rows of left by the columns of right.
Matrix &Matrix::GetMatMul(const Matrix &left, const Matrix &right)
{
    for (unsigned int row = 0; row < 3; row++) {
        float x = left.m[row * 3];
        float y = left.m[row * 3 + 1];
        float z = left.m[row * 3 + 2];
        for (unsigned int col = 0; col < 3; col++) {
            float sum = x * right.m[col];
            sum += y * right.m[col + 3];
            sum += z * right.m[col + 6];
            m[row * 3 + col] = sum;
        }
    }
    return *this;
}

// PC 0x004a4f00, PAL 0x002e3c30. Columns of left against columns of right.
Matrix &Matrix::GetMatMulTransposedFirst(const Matrix &left, const Matrix &right)
{
    const float *column = left.m;
    float *out = m;
    unsigned row = 0;
    do {
        float x = column[0];
        float y = column[3];
        float z = column[6];
        const float *other = right.m;
        unsigned col = 0;
        float *dest = out;
        do {
            float sum = x * other[0];
            sum += y * other[3];
            sum += z * other[6];
            *dest++ = sum;
            ++other;
        } while (++col < 3);
        ++column;
        out += 3;
    } while (++row < 3);
    return *this;
}

// PC 0x004a52c0, PAL 0x002e40b0. Left-multiply the rotation transpose by a diagonal matrix.
Matrix &Matrix::TransposedDiagMatMul(const MatDiag &diag, const Matrix &rotation)
{
    for (unsigned int i = 0; i < 3; i++) {
        float scale = diag.m[i];
        m[i * 3] = scale * rotation.m[i];
        m[i * 3 + 1] = scale * rotation.m[i + 3];
        m[i * 3 + 2] = scale * rotation.m[i + 6];
    }
    return *this;
}

// PC 0x004a5500, PAL 0x002e44f0. Postmultiply by the local rotation.
Quaternion &Quaternion::operator*=(const Quaternion &q)
{
    // Both platforms add q * w first, then *this * q.w, to the cross product. The product of the two w is rounded on its own,
    // as the products inside Dot and CrossProduct are. Copies before scaling, and that rounding: known only from the PC code order.
    Vector first = q;
    Vector second = *this;
    first *= w;
    second *= q.w;
    w = (float)(w * q.w) - Dot(q);
    CrossProduct(*this, q);
    Vector::operator+=(second);   // this one first: the order of the original's machine code
    Vector::operator+=(first);
    return *this;
}

// PC 0x004a4d30, PAL 0x002e39f0.
Matrix &Matrix::operator=(const Quaternion &q)
{
    float xx = 2.0f * (q.x * q.x);
    float yy = 2.0f * (q.y * q.y);
    float zz = 2.0f * (q.z * q.z);
    float w2 = 2.0f * q.w;
    float wx = q.x * w2;
    float wy = q.y * w2;
    float wz = q.z * w2;
    float xy = 2.0f * (q.x * q.y);
    float xz = 2.0f * (q.x * q.z);
    float yz = 2.0f * (q.y * q.z);
    m[0] = 1.0f - yy - zz;
    m[1] = xy - wz;
    m[2] = xz + wy;
    m[3] = xy + wz;
    m[4] = 1.0f - xx - zz;
    m[5] = yz - wx;
    m[6] = xz - wy;
    m[7] = yz + wx;
    m[8] = 1.0f - xx - yy;
    return *this;
}

// Quaternion::operator=(const Matrix&)  (OG 0x004a55f0, 0x183; PS2 0x002e45d0) -- from a rotation matrix: by the trace
// when it is not negative, otherwise by the largest diagonal element.
Quaternion &Quaternion::operator=(const Matrix &matrix)
{
    float s;
    float trace = matrix.Get(2, 2) + matrix.Get(1, 1) + matrix.Get(0, 0);   // order of the original's machine code
    if (trace >= 0.0f) {
        s = (float)sqrt(trace + 1.0f);
        w = s * 0.5f;
        s = 0.5f / s;
        x = (matrix.Get(2, 1) - matrix.Get(1, 2)) * s;
        y = (matrix.Get(0, 2) - matrix.Get(2, 0)) * s;
        z = (matrix.Get(1, 0) - matrix.Get(0, 1)) * s;
    } else {
        int axis = 0;
        if (matrix.Get(1, 1) > matrix.Get(0, 0))
            axis = 1;
        if (matrix.Get(2, 2) > matrix.Get(axis, axis))
            axis = 2;
        switch (axis) {
        case 2:
            s = (float)sqrt(matrix.Get(2, 2) - (matrix.Get(0, 0) + matrix.Get(1, 1)) + 1.0f);
            z = s * 0.5f;
            s = 0.5f / s;
            x = (matrix.Get(2, 0) + matrix.Get(0, 2)) * s;
            y = (matrix.Get(2, 1) + matrix.Get(1, 2)) * s;
            w = (matrix.Get(1, 0) - matrix.Get(0, 1)) * s;
            break;
        case 1:
            s = (float)sqrt(matrix.Get(1, 1) - (matrix.Get(0, 0) + matrix.Get(2, 2)) + 1.0f);
            y = s * 0.5f;
            s = 0.5f / s;
            z = (matrix.Get(2, 1) + matrix.Get(1, 2)) * s;
            x = (matrix.Get(1, 0) + matrix.Get(0, 1)) * s;
            w = (matrix.Get(0, 2) - matrix.Get(2, 0)) * s;
            break;
        case 0:
            s = (float)sqrt(matrix.Get(0, 0) - (matrix.Get(1, 1) + matrix.Get(2, 2)) + 1.0f);
            x = s * 0.5f;
            s = 0.5f / s;
            y = (matrix.Get(1, 0) + matrix.Get(0, 1)) * s;
            z = (matrix.Get(2, 0) + matrix.Get(0, 2)) * s;
            w = (matrix.Get(2, 1) - matrix.Get(1, 2)) * s;
            break;
        }
    }
    return *this;
}

// PC 0x004a5780, PAL 0x002e4810. Blend the representation on the same hemisphere.
void Quaternion::LinearInterpolatation(const Quaternion &from, const Quaternion &to, float t)
{
    Quaternion end = to;
    if (end.Dot(from) + end.w * from.w < 0.0f) {
        end.x *= -1.0f;
        end.y *= -1.0f;
        end.z *= -1.0f;
        end.w *= -1.0f;
    }
    Vector::LinearInterpolation(from, end, t);
    w = (1.0f - t) * end.w + t * from.w;
    Normalise();
}

// PC 0x004a5850, PAL 0x002e4930.
void Quaternion::CreateLineOfSightOri(const Vector &look, const Vector &eye, const Vector &up, int axis)
{
    Vector direction = look;
    direction -= eye;
    if (direction.GetLength() != 0.0f) {
        direction *= 1.0f / direction.GetLength();
        Vector vertical = up;
        CreateDirectionOri(direction, vertical, axis);
    }
}

// PC 0x004a5910, PAL 0x002e4a30.
void Quaternion::CreateDirectionOri(const Vector &direction, Vector &up, int axis)
{
    Vector right;
    if (axis != 0) {
        right = up;
        up.CrossProduct(direction, right);
        float upLength = up.GetLength();
        if (upLength == 0.0f)
            return;
        up *= 1.0f / upLength;
        right.CrossProduct(up, direction);
        float rightLength = right.GetLength();
        if (rightLength == 0.0f)
            return;
        right *= 1.0f / rightLength;
    } else {
        right.CrossProduct(up, direction);
        float rightLength = right.GetLength();
        if (rightLength == 0.0f)
            return;
        right *= 1.0f / rightLength;
        up.CrossProduct(direction, right);
        float upLength = up.GetLength();
        if (upLength == 0.0f)
            return;
        up *= 1.0f / upLength;
    }
    Matrix rotation;
    rotation.SetColumn(0, right);
    rotation.SetColumn(1, up);
    rotation.SetColumn(2, direction);
    *this = rotation;
}


// ---------------------------------------------------------------------------
// Power2(int) — PS2 0x2e4fa0, mangled Power2__Fi. Smallest power-of-two >= n,
// returned as its exponent (bit count). 56B on PS2.
int Power2(int n)
{
    int c = 0;
    do {
        if (n <= (1 << c))
            return 1 << c;
        c++;
    } while (c < 0x20);
    return 0;
}

// Power2Shift(int) — PS2 0x2e4fe0, mangled Power2Shift__Fi. Count trailing zeros. 56B.
//
// THE PARAMETER IS `int`, NOT `unsigned`. Three independent things say so and they agree:
//   * the oracle mangling `Power2Shift__Fi` -- `Fi` is "function taking int" (the comment above has
//     recorded that mangling all along, next to a declaration that contradicted it);
//   * LR2.MAP's demangled string is `Power2Shift(int)`;
//   * the OG body shifts with `d1 f9` = `sar ecx,1`, an ARITHMETIC shift. VC6 emits `sar` for a
//     signed >> and `shr` for an unsigned one, so the bytes fix the signedness directly.
// It was previously declared `unsigned` and the body carried `n = (unsigned)((int)n >> 1)` -- a cast
// round-trip whose only purpose was to force the `sar` that the correct parameter type gives for free.
// With `int` the plain shift is right, and the cast dance is gone.
int Power2Shift(int n)
{
    int c = 0;
    if (n != 0) {
        while ((n & 1) == 0) {
            c++;
            n >>= 1;
        }
    }
    return c;
}

// Vector::Normalise() — PC 0x004a4c80, PS2 0x002e3900. Normalise in place, RETURN the length.
// The zero guard returns 0.0f (0x0052f2f0) and leaves the vector untouched; 1.0f is 0x0052f2d0.
// Note the OG scales with the reciprocal loaded FIRST (`fld inv / fmul [ecx] / fstp [ecx]`), i.e.
// `inv * x`, not `x * inv` -- the operand order is a source-level choice, so spell it that way.
float Vector::Normalise()
{
    float len = (float)sqrt(x * x + y * y + z * z);
    if (len == 0.0f)
        return 0.0f;
    float inv = 1.0f / len;
    x = inv * x;
    y = inv * y;
    z = inv * z;
    return len;
}

// Vector::operator*=(const Matrix&) — PC 0x004a4e00, 0x4f bytes, PS2 0x002e3ab0
// (__amu__6VectorFRC6Matrix). In-place row-major 3x3 transform: each component becomes
// the dot of one matrix ROW with the ORIGINAL vector, so all three dots must be computed
// before any component is written.
//
// The OG keeps all three results live on the x87 stack and pops them z, y, x — that pop
// order is stack discipline (row 0 was pushed deepest), NOT a source-level choice. What IS
// a source-level choice is the term order within each dot: the OG emits
// `fld m[2]; fmul z; fld m[1]; fmul y; faddp; fld m[0]; fmul x; faddp`, i.e. the z term
// FIRST, as in TransposedMatMul, and the updated vector is returned (PS2 returns it too).
Vector &Vector::operator*=(const Matrix &mat)
{
    const float *m = mat.m;
    float nx = m[2] * z;
    nx += m[1] * y;
    nx += m[0] * x;
    float ny = m[5] * z;
    ny += m[4] * y;
    ny += m[3] * x;
    float nz = m[8] * z;
    nz += m[7] * y;
    nz += m[6] * x;
    z = nz;
    y = ny;
    x = nx;
    return *this;
}

// Matrix::Transpose(const Matrix&) -- PS2 0x2e3dc0, PC 0x004a5040 (0x32 bytes). 3x3 transpose into this;
// returns this. Plain nested index loops per the PS2 twin (VC6 strength-reduces them to the two walkers).
Matrix* Matrix::Transpose(const Matrix& src)
{
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            m[i * 3 + j] = src.m[j * 3 + i];
    return this;
}


// ---------------------------------------------------------------------------
// Quaternion::Normalise()  (OG 0x004a5310, 0x66; PS2 Normalise__10QuaternionFv 0x002E4100, 0x8c)
// -- scale to unit length in place and RETURN THE OLD LENGTH.
//
// FOUND VIA tick 200: cSpinner::CalculateRotationQuat calls this on its freshly built quaternion, and
// include/Maths.h ALREADY declared the address with a float return -- the row simply never existed.
// 14 call sites reach it, so it is a genuinely shared helper rather than a one-caller leaf.
//
// THE NAME IS THE ORACLE'S AND THE BODY AGREES INDEPENDENTLY: LR2.MAP carries
// Normalise__10QuaternionFv in maths.cpp, unassigned, and this body loads FOUR floats from `this`,
// sums their squares, takes fsqrt and scales all four. (A stray prose note elsewhere in the ledger
// calls 0x004a5310 Matrix::Transpose -- that is wrong twice over: the real Transpose row is
// 0x004a5040, and a transpose has no square root.)
//
// Both pooled constants decode and settle the guard: 0x0052f2f0 is 0.0f and 0x0052f2d0 is 1.0f. The
// test is `fcom` + `test ah,0x40`, i.e. the C3 EQUAL bit -- so the degenerate check is an exact
// `len == 0.0f`, not a tolerance, and it returns 0.0f rather than leaving the value untouched.
//
// The sum is w*w + (x*x + y*y + z*z): the PS2 twin also adds the w square to the finished xyz sum.
float Quaternion::Normalise()
{
    float len = (float)sqrt(w * w + (x * x + y * y + z * z));
    if (len == 0.0f)
        return 0.0f;

    float inv = 1.0f / len;
    x = x * inv;
    y = y * inv;
    z = z * inv;
    w = w * inv;
    return len;
}


// ---------------------------------------------------------------------------
// Matrix::RotAnglesToMatrix(const Vector&)  OG 0x004a4f60 size 0xd3; PS2 0x002E3CB0 size 0x108.
// Build a rotation matrix from Euler angles and return this. Oracle name
// RotAnglesToMatrix__6MatrixFRC6Vector, maths.cpp. 14 call sites. Self contained: no calls.
// Off the header-declared-but-unrowed worklist (tick 202); Maths.h had carried the address.
//
// THE ELEMENT FORMULAS WERE RESOLVED BY SIMULATION, NOT BY EYE. Hand tracing an x87 stack across
// 69 instructions got the first element wrong because one mis-parsed operand byte shifts every
// later stack reference. A symbolic FPU stack simulator over the decoded stream prints the nine
// expressions directly. The hand traced attempt scored 37.3 percent; these are the simulated ones.
//
// The OG takes sin and cos of each component once, keeps sinX and sinY live on the FPU stack,
// spills cosX, cosY, cosZ and the two shared products sy.sx and sy.cx to the 20 byte frame, and
// puts sinZ in the INCOMING ARGUMENT slot: angles is dead after the six sin and cos calls, so VC6
// reuses that slot instead of growing the frame.
Matrix *Matrix::RotAnglesToMatrix(const Vector &angles)
{
    // The original keeps the sines of x and y in the FPU, not rounded to float; its products are rounded.
    double sx = Sin(angles.x), sy = Sin(angles.y);
    float cx = (float)Cos(angles.x), cy = (float)Cos(angles.y);
    float sz = (float)Sin(angles.z), cz = (float)Cos(angles.z);
    float sysx = (float)(sy * sx);
    float sycx = (float)(sy * (double)cx);
    m[0] = cz * cy;
    m[1] = -sz * cy;
    m[2] = (float)sy;
    m[3] = sysx * cz + sz * cx;
    m[4] = (-sysx * sz) + cz * cx;
    m[5] = -(float)((double)cy * sx);
    m[6] = (-sycx * cz) + (float)((double)sz * sx);
    m[7] = sycx * sz + (float)((double)cz * sx);
    m[8] = cy * cx;
    return this;
}

// Matrix::operator+=(const Matrix&)  (OG 0x004a5110, 0x3f; PS2 0x002e3e80) -- element-wise add, row by row,
// returning *this.
Matrix &Matrix::operator+=(const Matrix &o)
{
    for (int r = 0; r < 3; r++) {
        m[r * 3 + 0] += o.m[r * 3 + 0];
        m[r * 3 + 1] += o.m[r * 3 + 1];
        m[r * 3 + 2] += o.m[r * 3 + 2];
    }
    return *this;
}

// Quaternion::CreateReorientationQuat(const Vector&, const Vector&)  (OG 0x004a5b90, 0x18e; PS2 0x002e4cb0) -- the
// rotation taking unit `from` onto unit `to`: half-angle from the dot product, axis = from x to. For nearly opposite
// vectors the axis is (0,1,0) x from, or (1,0,0) x from when that is too short.
void Quaternion::CreateReorientationQuat(const Vector &from, const Vector &to)
{
    float d = from.x * to.x + from.z * to.z + from.y * to.y;   // Dot, summed in the order of the original's machine code
    float c = (d + 1.0f) * 0.5f;
    float cosHalf = (float)sqrt(c);
    float sinHalf = (float)sqrt(1.0f - c);
    Vector axis;
    if (d < -0.999f) {
        axis = Vector(from.z, 0.0f, 0.0f - from.x);       // (0,1,0) x from, without the products by zero
        if (axis.GetLengthSquared() < 0.001f)
            axis = Vector(0.0f, 0.0f - from.z, from.y);   // (1,0,0) x from
    } else {
        axis.CrossProduct(from, to);
    }
    if (sinHalf < 1.0e-5f)
        axis = Vector(0.0f, 0.0f, 0.0f);
    else
        axis.Normalise();
    w = cosHalf;
    x = axis.x * sinHalf;
    y = axis.y * sinHalf;
    z = axis.z * sinHalf;
}

// Matrix::Invert(Matrix&)  (OG 0x004a5150, 0xfe; PS2 Invert__6MatrixFR6Matrix 0x002e3ee0) -- this = adjugate(src) / det,
// det == 0 giving the zero matrix. The cyclic index table {0,1,2,0,1} is a local array (PS2 copies it from the
// static initialiser `_502`); the cofactor is stored, then scaled, exactly as PS2 does.
Matrix &Matrix::Invert(Matrix &src)
{
    float det = src.Determinant();
    float invDet = 0.0f;
    if (det != 0.0f)
        invDet = 1.0f / det;
    int next[5] = { 0, 1, 2, 0, 1 };
    for (unsigned int i = 0; i < 3; i++) {
        int a = next[i + 1];
        int b = next[i + 2];
        for (unsigned int j = 0; j < 3; j++) {
            int c = next[j + 1];
            int d = next[j + 2];
            float left = src.m[a * 3 + c] * src.m[b * 3 + d];
            float right = src.m[a * 3 + d] * src.m[b * 3 + c];
            m[j * 3 + i] = left - right;
            m[j * 3 + i] *= invDet;
        }
    }
    return *this;
}

// Matrix::Determinant()  (OG 0x004a5250, 0x37; PS2 0x002e4010) -- cofactor expansion along the first row.
// Each cofactor goes through a left and a right product, as in Vector::CrossProduct (Maths.h).
float Matrix::Determinant()
{
    float det;
    float left = m[4] * m[8];
    float right = m[5] * m[7];
    det = (left - right) * m[0];
    left = m[5] * m[6];
    right = m[3] * m[8];
    det += (left - right) * m[1];
    left = m[3] * m[7];
    right = m[4] * m[6];
    det += (left - right) * m[2];
    return det;
}

// Matrix::CreateReorientationMatrix(const Vector&, const Vector&)  (OG 0x004a5290, 0x2c; PS2 0x002e4070) --
// build the rotation taking `from` onto `to` as a quaternion, then convert it into this matrix.
void Matrix::CreateReorientationMatrix(const Vector &from, const Vector &to)
{
    Quaternion q;
    q.CreateReorientationQuat(from, to);
    *this = q;
}

// InitSineTable(float*, int)  (OG 0x004a5e10, 0x48; PS2 InitSineTable__FPfi 0x002e5020) -- fill `count`
// entries with one full sine period: table[i] = sin(2 * pi * i / count).
void InitSineTable(float *table, int count)
{
    float step = 1.0f / (float)count;
    for (int i = 0; i < count; i++) {
        float a = step * ((float)i * PI);   // OG: fild i; fmul pi; fmul step -- this association order
        table[i] = (float)Sin(a + a);
    }
}

// Matrix::CreateSkewSymTransSquared(const Vector&)  (OG 0x004a5080, 0x89; PS2 0x002e3e10)
Matrix &Matrix::CreateSkewSymTransSquared(const Vector &v)
{
    float xx = v.x * v.x;
    float yy = v.y * v.y;
    float zz = v.z * v.z;
    float xy = -(v.y * v.x);
    float xz = -(v.z * v.x);
    float yz = -(v.z * v.y);
    m[0] = zz + yy;
    m[4] = zz + xx;
    m[8] = yy + xx;
    m[1] = m[3] = xy;
    m[2] = m[6] = xz;
    m[7] = m[5] = yz;
    return *this;
}

// cCompressedQuat::operator=(const Quaternion&)  (OG 0x004a5380, 0xb1; PS2 0x002e4190)
cCompressedQuat &cCompressedQuat::operator=(const Quaternion &q)
{
    const unsigned int x = (unsigned int)FloatToInt(q.x * 511.0f) & 0x3ff;
    const unsigned int y = (unsigned int)FloatToInt(q.y * 511.0f) & 0x3ff;
    const unsigned int z = (unsigned int)FloatToInt(q.z * 511.0f) & 0x3ff;
    m_bits = x | y << 10 | z << 20 | (q.w < 0.0f ? 1u << 30 : 0u);
    return *this;
}

// Quaternion::operator=(const cCompressedQuat&)  (OG 0x004a5440, 0xb7; PS2 0x002e4370) -- w follows from the unit
// length.
Quaternion &Quaternion::operator=(const cCompressedQuat &q)
{
    x = (float)q.GetX() * (1.0f / 511.0f);
    y = (float)q.GetY() * (1.0f / 511.0f);
    z = (float)q.GetZ() * (1.0f / 511.0f);
    float ww = 1.0f - (x * x + y * y + z * z);
    if (ww <= 0.0f) {
        ww = 0.0f;
    } else {
        ww = (float)sqrt(ww);
        if (q.IsWNegative())
            ww = -ww;
    }
    w = ww;
    Normalise();
    return *this;
}

// RotVectorAroundAnAxis(Vector&, const Vector&, float, unsigned int)  (OG 0x004a5d20, 0x9a; PS2 0x002e4e40)
void RotVectorAroundAnAxis(Vector &v, const Vector &axis, float angle, unsigned int normalise)
{
    Vector unit = axis;
    if (normalise)
        unit.Normalise();
    float half = angle * 0.5f;
    double s = Sin(half);   // not rounded to float in the original
    unit.x = (float)((double)unit.x * s);
    unit.y = (float)((double)unit.y * s);
    unit.z = (float)((double)unit.z * s);
    Quaternion q(unit, (float)Cos(half));
    Matrix rotation;
    rotation = q;
    v *= rotation;
}
