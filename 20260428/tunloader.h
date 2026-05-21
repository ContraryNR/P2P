#ifndef TUNLOADER_H
#define TUNLOADER_H

#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <QLibrary>
#include <QDebug>

// 1. 手动定义 Wintun 的句柄，避免直接依赖官方宏可能导致的解析错误
typedef struct _WINTUN_ADAPTER* WINTUN_ADAPTER_HANDLE;
typedef struct _WINTUN_SESSION* WINTUN_SESSION_HANDLE;

class tunloader {//从dll动态加载函数实现并维护函数指针的对象(类
public:
    // 2. 使用最原始的函数指针定义方式
    typedef WINTUN_ADAPTER_HANDLE (WINAPI *FuncCreateAdapter)(const wchar_t*, const wchar_t*, const GUID*);
    typedef void (WINAPI *FuncCloseAdapter)(WINTUN_ADAPTER_HANDLE);
    typedef void (WINAPI *FuncGetAdapterLUID)(WINTUN_ADAPTER_HANDLE, NET_LUID*);
    typedef WINTUN_SESSION_HANDLE (WINAPI *FuncStartSession)(WINTUN_ADAPTER_HANDLE, DWORD);
    typedef void (WINAPI *FuncEndSession)(WINTUN_SESSION_HANDLE);
    typedef HANDLE (WINAPI *FuncGetReadWaitEvent)(WINTUN_SESSION_HANDLE);
    typedef BYTE* (WINAPI *FuncReceivePacket)(WINTUN_SESSION_HANDLE, DWORD*);
    typedef void (WINAPI *FuncReleaseReceivePacket)(WINTUN_SESSION_HANDLE, const BYTE*);
    typedef BYTE* (WINAPI *FuncAllocateSendPacket)(WINTUN_SESSION_HANDLE, DWORD);
    typedef void (WINAPI *FuncSendPacket)(WINTUN_SESSION_HANDLE, const BYTE*);
    typedef BOOL (WINAPI *FuncDeleteDriver)(void);
    // typedef BOOL (WINAPI *FuncSetAdapterMtu)(WINTUN_ADAPTER_HANDLE, DWORD);
    // typedef DWORD (WINAPI *FuncGetRunningDriverVersion)(void);

    // 成员变量初始化为 nullptr
    FuncCreateAdapter        CreateAdapter = nullptr;
    FuncCloseAdapter         CloseAdapter = nullptr;
    FuncGetAdapterLUID       GetAdapterLUID = nullptr;
    FuncStartSession         StartSession = nullptr;
    FuncEndSession           EndSession = nullptr;
    FuncGetReadWaitEvent     GetReadWaitEvent = nullptr;
    FuncReceivePacket        ReceivePacket = nullptr;
    FuncReleaseReceivePacket ReleaseReceivePacket = nullptr;
    FuncAllocateSendPacket   AllocateSendPacket = nullptr;
    FuncSendPacket           SendPacket = nullptr;
    FuncDeleteDriver         DeleteDriver = nullptr;
    // FuncSetAdapterMtu        SetAdapterMtu = nullptr;
    // FuncGetRunningDriverVersion GetRunningDriverVersion = nullptr;

    bool load()
    {
        if (!m_lib.isLoaded()) {
            m_lib.setFileName("wintun.dll");
            if (!m_lib.load()) {
                qDebug() << "DLL Load Error:" << m_lib.errorString();
                return false;
            }
        }

// 3. 使用 (void*) 两次转换法，这是绕过编译器函数指针转换限制的终极方案
                //(二次强转,例如"(FuncCreateAdapter)(void*)")
#define RESOLVE(name, type) name = (type)(void*)m_lib.resolve("Wintun" #name)

        RESOLVE(CreateAdapter, FuncCreateAdapter);
        RESOLVE(CloseAdapter, FuncCloseAdapter);
        RESOLVE(GetAdapterLUID, FuncGetAdapterLUID);
        RESOLVE(StartSession, FuncStartSession);
        RESOLVE(EndSession, FuncEndSession);
        RESOLVE(GetReadWaitEvent, FuncGetReadWaitEvent);
        RESOLVE(ReceivePacket, FuncReceivePacket);
        RESOLVE(ReleaseReceivePacket, FuncReleaseReceivePacket);
        RESOLVE(AllocateSendPacket, FuncAllocateSendPacket);
        RESOLVE(SendPacket, FuncSendPacket);
        // RESOLVE(SetAdapterMtu, FuncSetAdapterMtu);
        // RESOLVE(GetRunningDriverVersion, FuncGetRunningDriverVersion);

        // 特殊处理 DeleteDriver，因为它的 DLL 导出名就是 WintunDeleteDriver
        DeleteDriver = (FuncDeleteDriver)(void*)m_lib.resolve("WintunDeleteDriver");

#undef RESOLVE

        // if (GetRunningDriverVersion)
        //     qDebug() << "Wintun 驱动版本:" << hex << GetRunningDriverVersion();
        //     // 版本号 0x000A0000 表示 10.0.0，0x000E0001 表示 14.0.1

        return CreateAdapter != nullptr;
    }

private:
    QLibrary m_lib;
};
#endif // TUNLOADER_H
