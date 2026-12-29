// SPDX-License-Identifier: GPL-3.0-or-later
// The DLL's entry point: VirtualDJ asks for one class, a DSP effect (their SDK's DllGetClassObject).
#include "vdjplugin.h"

#include <cstring>

HINSTANCE ghInst = nullptr; // this DLL, for the windows the core opens (src/plugin)

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) ghInst = instance;
    return TRUE;
}

extern "C" VDJ_EXPORT HRESULT VDJ_API DllGetClassObject(const GUID& rclsid, const GUID& riid, void** ppObject) {
    if (!ppObject) return E_FAIL;
    *ppObject = nullptr;
    if (std::memcmp(&rclsid, &CLSID_VdjPlugin8, sizeof(GUID)) != 0) return CLASS_E_CLASSNOTAVAILABLE;
    if (std::memcmp(&riid, &IID_IVdjPluginDsp8, sizeof(GUID)) != 0) return CLASS_E_CLASSNOTAVAILABLE;
    *ppObject = static_cast<IVdjPluginDsp8*>(new ap::vdj::Plugin);
    return NO_ERROR;
}
