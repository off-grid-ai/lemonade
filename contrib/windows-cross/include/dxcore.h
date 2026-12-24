/************************************************************
*                                                           *
* Copyright (c) Microsoft Corporation.                      *
* Licensed under the MIT license.                           *
*                                                           *
************************************************************/

#ifndef _DXCOREEXTMODULE_H_
#define _DXCOREEXTMODULE_H_

#include <winapifamily.h>
#include "dxcore_interface.h"

#pragma region Application Family or OneCore Family
#if WINAPI_FAMILY_PARTITION(WINAPI_PARTITION_APP | WINAPI_PARTITION_SYSTEM)

#if (_WIN32_WINNT >= _WIN32_WINNT_WIN10)

STDAPI
DXCoreCreateAdapterFactory(
    REFIID riid,
    _COM_Outptr_ void** ppvFactory
);

template <class T>
HRESULT
DXCoreCreateAdapterFactory(
    _COM_Outptr_ T** ppvFactory
)
{
    return DXCoreCreateAdapterFactory(IID_PPV_ARGS(ppvFactory));
}

#endif // (_WIN32_WINNT >= _WIN32_WINNT_WIN10)

#endif /* WINAPI_FAMILY_PARTITION(WINAPI_PARTITION_APP | WINAPI_PARTITION_SYSTEM) */
#pragma endregion

#endif // _DXCOREEXTMODULE_H_



#if defined(__cplusplus) && defined(__MINGW32__)
__CRT_UUID_DECL(IDXCoreAdapterFactory,0x78ee5945, 0xc36e, 0x4b13, 0xa6, 0x69, 0x00, 0x5d, 0xd1, 0x1c, 0x0f, 0x06)
__CRT_UUID_DECL(IDXCoreAdapter,0xf0db4c7f, 0xfe5a, 0x42a2, 0xbd, 0x62, 0xf2, 0xa6, 0xcf, 0x6f, 0xc8, 0x3e)
#endif
