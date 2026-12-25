// The DirectInput keyboard device (PC only, file name [inferred]). Its own .obj: 0x004ec570..0x004ec642, opened by
// its copy of the 2*PI start-up code and closed by the one of DInputFormat.cpp at 0x004ec650.
#include "DirectInput.h"
#include "FMemclear.h"
#include "MathsConstants.h"

HRESULT gKeyboardStateHR;   // 0x006e455c

// Reads the keys; a lost device is acquired again and read once more, or all keys are up. (OG 0x004ec590)
int cKeyboardDevice::ReadState(int)
{
    if (diDevice != 0) {
        gKeyboardStateHR = diDevice->GetDeviceState(sizeof(keys), keys);
        if (gKeyboardStateHR != 0) {
            gKeyboardStateHR = diDevice->Acquire();
            if (gKeyboardStateHR == 0)
                gKeyboardStateHR = diDevice->GetDeviceState(sizeof(keys), keys);
            else
                fmemclear(keys, sizeof(keys));
        }
    }
    return 1;
}

// The top bit of the key's byte. (OG 0x004ec630)
int cKeyboardDevice::IsButtonPressed(int key)
{
    return keys[key] >> 7;
}

float cKeyboardDevice::GetButtonValue(int key)
{
    if (IsButtonPressed(key) == 1)
        return 1.0f;
    return 0.0f;
}
