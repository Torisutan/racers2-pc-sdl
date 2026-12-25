// The DirectInput mouse device (PC only, file name [inferred]). Its own .obj: 0x004ec3d0..0x004ec56e, opened by its
// copy of the 2*PI start-up code and closed by the keyboard's at 0x004ec570.
#include "DirectInput.h"
#include "MathsConstants.h"

HRESULT gMouseStateHR;      // 0x006e4554

// Gives an axis the range -255..255. (OG 0x004ec3f0)
int cMouseDevice::SetAxisRange(const DIDEVICEOBJECTINSTANCEA *object)
{
    DIPROPRANGE range;
    if (object->dwType & DIDFT_RELAXIS) {
        range.diph.dwObj = object->dwOfs;
        range.diph.dwSize = sizeof(range);
        range.diph.dwHeaderSize = sizeof(range.diph);
        range.diph.dwHow = DIPH_BYOFFSET;
        range.lMin = -255;
        range.lMax = 255;
        gMouseStateHR = diDevice->SetProperty(DIPROP_RANGE, &range.diph);
    }
    return 1;
}

// OG 0x004ec450
int __stdcall MouseAxisEnumCallback(const DIDEVICEOBJECTINSTANCEA *object, cMouseDevice *mouse)
{
    return mouse->SetAxisRange(object);
}

// Reads the mouse; a lost device is acquired again and read once more. (OG 0x004ec470)
int cMouseDevice::ReadState(int)
{
    if (diDevice != 0) {
        gMouseStateHR = diDevice->GetDeviceState(sizeof(state), &state);
        if (gMouseStateHR != 0) {
            gMouseStateHR = diDevice->Acquire();
            if (gMouseStateHR == 0)
                gMouseStateHR = diDevice->GetDeviceState(sizeof(state), &state);
        }
    }
    return 1;
}

// OG 0x004ec4d0
int cMouseDevice::IsButtonPressed(int button)
{
    if ((DWORD)button >= caps.dwButtons)
        return 0;
    return state.rgbButtons[button] != 0;
}

float cMouseDevice::GetButtonValue(int button)
{
    if (IsButtonPressed(button) == 1)
        return 1.0f;
    return 0.0f;
}

// An axis as -1..1; axes the mouse lacks read 0. (OG 0x004ec500, no PS2 counterpart)
float cMouseDevice::GetAxisValue(int axis)
{
    float value = 0.0f;
    int hasAxis = 1;
    switch (axis) {
    case 0:
        value = (float)state.lX;
        break;
    case 1:
        value = (float)state.lY;
        break;
    case 2:
        value = (float)state.lZ;
        break;
    default:
        hasAxis = 0;
        break;
    }
    if (hasAxis) {
        value *= 4.0f / 255.0f;
        if (value < -1.0f)
            value = -1.0f;
        else if (value > 1.0f)
            value = 1.0f;
    }
    return value;
}
