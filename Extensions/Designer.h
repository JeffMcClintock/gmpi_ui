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
    // notify true:  the gesture is over. Everything since the last one becomes a single undo step, and the
    //               host refreshes whatever else shows the pin.
    virtual gmpi::ReturnCode setPinDefault(int32_t pinId, int32_t size, const uint8_t* data, bool notify) = 0;

    // {0F8806E2-5534-45DC-922D-E56F03914A7C}
    inline static const gmpi::api::Guid guid =
    { 0x0f8806e2, 0x5534, 0x45dc, { 0x92, 0x2d, 0xe5, 0x6f, 0x03, 0x91, 0x4a, 0x7c } };
};

// Implement this on a module's editor to be told when the user selects or deselects the module.
// Called only where IDesigner is offered, and only when the selection changes.
struct DECLSPEC_NOVTABLE IDesignerClient : public gmpi::api::IUnknown
{
public:
    virtual gmpi::ReturnCode onSelected(bool selected) = 0;

    // {FFB361D0-7B80-471A-BAF1-2CCBA3FEB733}
    inline static const gmpi::api::Guid guid =
    { 0xffb361d0, 0x7b80, 0x471a, { 0xba, 0xf1, 0x2c, 0xcb, 0xa3, 0xfe, 0xb7, 0x33 } };
};

} //namespace synthedit
