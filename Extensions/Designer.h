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

// Implement this on a module's editor to hear from the editor about designing it.
// Called only where IDesigner is offered.
struct DECLSPEC_NOVTABLE IDesignerClient : public gmpi::api::IUnknown
{
public:
    // The user selected or deselected the module. Called only when the selection changes.
    virtual gmpi::ReturnCode onSelected(bool selected) = 0;

    // Start editing, as a double-click would: a drawing tool has just added the module.
    virtual gmpi::ReturnCode beginEditing() = 0;

    // The user resized the module, from one size to another: a design may stretch to fit. Called after arrange(),
    // for each step of a drag. The host makes the drag one undo step, with every setPinDefault made here.
    virtual gmpi::ReturnCode onResized(float fromWidth, float fromHeight, float toWidth, float toHeight) = 0;

    // {2945C302-05CB-4DB5-8DCC-C2C9696DC4B4}
    inline static const gmpi::api::Guid guid =
    { 0x2945c302, 0x05cb, 0x4db5, { 0x8d, 0xcc, 0xc2, 0xc9, 0x69, 0x6d, 0xc4, 0xb4 } };
};

} //namespace synthedit
