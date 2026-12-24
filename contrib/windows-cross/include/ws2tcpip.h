#pragma once
#include_next <ws2tcpip.h>
/* In the import library, but not declared by this toolkit's header. */
#ifdef __cplusplus
extern "C"
#endif
__declspec(dllimport) INT WSAAPI GetAddrInfoExCancel(LPHANDLE lpHandle);
