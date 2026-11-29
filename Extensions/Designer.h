#pragma once
#include "GmpiSdkCommon.h"
#include "RefCountMacros.h"

/*
#include "Extensions/Designer.h"
*/

// SynthEdit-specific.
namespace synthedit
{

// Lets a module's editor change its own design, as dragging a point of a path does in a drawing program.
// A host offers this only where the design can be edited: in the editor, on a panel that is not locked.
// Anywhere else the query fails, and the module should only display.
struct DECLSPEC_NOVTABLE IDesigner : public gmpi::api::IUnknown
{
public:
    // Stores a value as the default of one of the module's own pins, in the pin's own format (as setPin).
    // Fails for a pin whose value comes from elsewhere: a wire, or a parameter.
    // notify false: stored, nothing else. For each step of a mouse gesture.
    // notify true:  the gesture is over. Everything since the last one becomes a single undo step and the
    //               host refreshes whatever shows the pin, which may replace this module with a new instance.
    virtual gmpi::ReturnCode setPinDefault(int32_t pinId, int32_t size, const uint8_t* data, bool notify) = 0;

    // {0F8806E2-5534-45DC-922D-E56F03914A7C}
    inline static const gmpi::api::Guid guid =
    { 0x0f8806e2, 0x5534, 0x45dc, { 0x92, 0x2d, 0xe5, 0x6f, 0x03, 0x91, 0x4a, 0x7c } };
};

} //namespace synthedit
