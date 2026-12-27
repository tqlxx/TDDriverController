#pragma once

#include "driver_protocol.h"

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

struct OperationResult {
    bool ok = false;
    DWORD code = 0;
    std::wstring message;
};

enum class AppMatchType : int {
    Basename     = 0, // Flags: 0x00000008 | 0x000
    FullPath     = 1, // Flags: 0x00000008 | 0x100
    DirDirect    = 2, // Flags: 0x00000008 | 0x200
    DirRecursive = 3, // Flags: 0x00000008 | 0x300
    MatchAll     = 4, // Flags: 0x00000002
    Checksum     = 5, // Flags: 0x00000004
};

struct AppRuleDraft {
    bool allow = false;
    AppMatchType matchType = AppMatchType::Basename;
    std::wstring path;
    uint32_t checksum = 0;
};

// Utility helpers
std::wstring FormatWin32Error(DWORD err);
std::wstring FormatHResult(HRESULT hr);
std::wstring WideToTrimmed(const std::wstring& s);
std::string WideToAnsi(const std::wstring& ws);
std::wstring AnsiToWide(const std::string& s);

bool IsRunningAsAdmin();
std::wstring QueryServiceStatusText(const wchar_t* serviceName);

// Driver SCM service management
OperationResult InstallDriverService(const wchar_t* serviceName, const std::wstring& sysPath,
                                     bool isMinifilter = false, const wchar_t* altitude = L"370030");
OperationResult StartDriverService(const wchar_t* serviceName);
OperationResult StopDriverService(const wchar_t* serviceName);
OperationResult UninstallDriverService(const wchar_t* serviceName);

// Network & path helpers
bool GetLocalHostIpv4s(std::vector<std::wstring>& outIps);
bool ResolveDomainIpv4(const std::wstring& host, std::vector<std::wstring>& outIps, std::wstring& outErr);
bool ParseIpv4List(const std::wstring& text, std::vector<uint32_t>& outNetworkOrderIps, size_t maxCount, std::wstring& outErr);
bool DosPathToNtDevicePath(const std::wstring& dosPath, std::wstring& outNtPath, std::wstring& outErr);
bool ComputeTDFileChecksum(const std::wstring& filePath, uint32_t& outChecksum, std::wstring& outErr);

// ============================================================================
// Built-in Local FakeWebServer (matches StudentMain.exe redirect sink)
// ============================================================================
class LocalBlockServer {
public:
    LocalBlockServer() = default;
    ~LocalBlockServer();

    LocalBlockServer(const LocalBlockServer&) = delete;
    LocalBlockServer& operator=(const LocalBlockServer&) = delete;

    OperationResult Start(uint16_t port);
    void Stop();

    bool IsRunning() const { return running_.load(); }
    uint16_t Port() const { return port_; }
    uint64_t HitCount() const { return hits_.load(); }

private:
    static DWORD WINAPI ThreadEntry(LPVOID param);
    void RunLoop();

    SOCKET listenSock_ = INVALID_SOCKET;
    HANDLE hThread_ = nullptr;
    std::atomic<bool> running_{false};
    std::atomic<bool> stopRequested_{false};
    std::atomic<uint64_t> hits_{0};
    uint16_t port_ = 0;
};

// ============================================================================
// MasterHelper.exe IPC Client (NULL DACL shared memory + named events)
// ============================================================================
OperationResult MasterHelperSendWebConfig(uint32_t proxyPid, uint32_t redirectPort);
// mode: 0 = MODE_ENABLE (disable filter), 1 = MODE_OPEN (whitelist), 2 = MODE_DISABLE (blacklist)
OperationResult MasterHelperSendWebPolicy(uint32_t mode, const std::wstring& commaSeparatedTargets);

// ============================================================================
// TDKeybd.sys Client
// ============================================================================
class TDKeybdClient {
public:
    TDKeybdClient() = default;
    ~TDKeybdClient();

    TDKeybdClient(const TDKeybdClient&) = delete;
    TDKeybdClient& operator=(const TDKeybdClient&) = delete;

    OperationResult Connect();
    void Disconnect();
    bool IsConnected() const;

    OperationResult SetCtrlAltDelBlock(bool block);

private:
    HANDLE hDevice_ = INVALID_HANDLE_VALUE;
};

// ============================================================================
// TDNetFilter.sys Client
// ============================================================================
class TDNetFilterClient {
public:
    TDNetFilterClient() = default;
    ~TDNetFilterClient();

    TDNetFilterClient(const TDNetFilterClient&) = delete;
    TDNetFilterClient& operator=(const TDNetFilterClient&) = delete;

    OperationResult Connect();
    void Disconnect();
    bool IsConnected() const;

    OperationResult SetConfig(const std::vector<uint32_t>& bypassIps, uint16_t redirectPort, uint32_t proxyPid);
    // Allows ips.empty() to send an empty rule (name=" ", ipCount=0) matching MasterHelper.exe MODE_OPEN empty
    OperationResult AddRule(bool isWhitelist, const std::string& name, const std::vector<uint32_t>& ips);
    OperationResult ClearWhitelist();
    OperationResult ClearBlacklist();
    OperationResult DisableFilter();

private:
    HANDLE hDevice_ = INVALID_HANDLE_VALUE;
};

// ============================================================================
// TDFileFilter.sys Client
// ============================================================================
class TDFileFilterClient {
public:
    TDFileFilterClient() = default;
    ~TDFileFilterClient();

    TDFileFilterClient(const TDFileFilterClient&) = delete;
    TDFileFilterClient& operator=(const TDFileFilterClient&) = delete;

    OperationResult Connect();
    void Disconnect();
    bool IsConnected() const;

    OperationResult SetAppControlEnabled(bool enable);
    OperationResult SetRedirectPath(const std::wstring& path);
    OperationResult SetAppRules(const std::vector<AppRuleDraft>& rules);
    OperationResult ClearAppRules();
    // Sends { totalSize = 8, ruleCount = 0 } matching StudentMain.exe 0x455fde
    OperationResult ClearAppRulesEmptyTable();

    // group: 2 or 3
    OperationResult SetDriveList(int group, const std::string& letters);
    // group: 2 or 3; mode: 0 = off, 1 = block all, 2 = read only, 3 = block exe
    OperationResult SetDriveMode(int group, int mode);

private:
    OperationResult SendRawCommand(int32_t cmd, void* dataPtr, size_t pinSize);

    HANDLE hPort_ = INVALID_HANDLE_VALUE;
};
