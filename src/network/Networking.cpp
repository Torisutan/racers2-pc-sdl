// Networking.cpp -- PS2 oracle: Networking.cpp. Backend base.
//
// A ONE-FUNCTION COMPILAND, and the oracle says so three separate ways:
//
//   8828    DoNetworkStoreRecall__11cObjectListFRUi (func,global) found in Networking.cpp
//   13910   00215CD0 00000048 .text  cObjectList::DoNetworkStoreRecall(unsigned int&)  (Networking.cpp)
//   9185    .mwcats_IsEditor__12cApplicationCFv   (Networking.cpp)
//
// The first is the ownership attestation; the second is the PS2 `.text` layout, showing this is the
// ONLY code Networking.cpp contributes -- 0x48 bytes at 0x00215CD0 and nothing else; the third is
// the inline list, and it CORROBORATES THE BODY: the single thing this TU inlines is
// cApplication::IsEditor, which is exactly the call the body makes. Three views of the map agree
// with each other and with the code.
//
// MOVED HERE FROM src/object/ObjectControl.cpp AT t1262. That file is named for Object Control.cpp,
// and this body was filed there BY CLASS -- the row's own note said so ("placed in ObjectControl.cpp
// by class") and also recorded that the PC address sits in a separate .obj from the main cObjectList
// cluster. Flagged by `--by-name` since t1247 and by `audit_owner_field.py --attested` since t1236;
// it was the last `--attested` disagreement, standing 26 ticks because its ADDRESS COMPANY is
// silent -- the neighbours are all Object Control.cpp rows, so the neighbourhood voted confidently
// for the wrong answer. An attestation needs no neighbours.

#include "ObjectList.h"         // cObjectList spine -- the class this method belongs to
#include "Application.h"        // cApplication::GetApp() @0x0049a760 + IsEditor (slot 5)
#include "ControlInterface.h"   // cControlInterface spine (singleton @0x0054a330); field18 @+0x18
#include "MathsConstants.h"
#include "GameControl.h"

// The control-interface singleton. Declared here rather than pulled from a header for the same
// reason ObjectControl.cpp declared it: it is a TU-local extern, and it travels with the body.

// cObjectList::DoNetworkStoreRecall(unsigned int&)  (OG FUN_004e7ae0, 0x22; PS2 0x215cd0, 0x48) --
// outside the editor, copy the network-replayed frame value into the control interface (+0x18).
// Dead `this`; thiscall, RET 4.
void cObjectList::DoNetworkStoreRecall(unsigned int &val)
{
    if (cApplication::GetApp()->IsEditor() == 0)
        g_controlInterface->field18 = (int)val;
}
