#include "driver_client.h"

#include <fltuser.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <set>
#include <sstream>

namespace {

void TouchMemoryPages(void* ptr, size_t size) {
    if (!ptr || size == 0) return;
    volatile uint8_t* p = static_cast<volatile uint8_t*>(ptr);
    for (size_t i = 0; i < size; i += 4096) {
        volatile uint8_t v = p[i];
        (void)v;
    }
    volatile uint8_t last = p[size - 1];
    (void)last;
}

class PinnedBuffer {
public:
    explicit PinnedBuffer(size_t bytes) : size_(bytes) {
        if (size_ > 0) {
            ptr_ = VirtualAlloc(nullptr, size_, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
            if (ptr_) {
                TouchMemoryPages(ptr_, size_);
                locked_ = (VirtualLock(ptr_, size_) != FALSE);
            }
        }
    }

    ~PinnedBuffer() {
        if (ptr_) {
            if (locked_) {
                VirtualUnlock(ptr_, size_);
            }
            VirtualFree(ptr_, 0, MEM_RELEASE);
        }
    }

    PinnedBuffer(const PinnedBuffer&) = delete;
    PinnedBuffer& operator=(const PinnedBuffer&) = delete;

    void* Data() const { return ptr_; }
    size_t Size() const { return size_; }
    bool IsLocked() const { return locked_; }
    bool Valid() const { return size_ == 0 || ptr_ != nullptr; }

private:
    void* ptr_ = nullptr;
    size_t size_ = 0;
    bool locked_ = false;
};

bool SetMinifilterInstanceRegistry(const wchar_t* serviceName, const wchar_t* altitude, std::wstring& outErr) {
    std::wstring instName = std::wstring(serviceName) + L" Instance";
    std::wstring basePath = std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\") + serviceName + L"\\Instances";
    std::wstring instPath = basePath + L"\\" + instName;

    HKEY hInstances = nullptr;
    LONG rc = RegCreateKeyExW(HKEY_LOCAL_MACHINE, basePath.c_str(), 0, nullptr,
                              REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hInstances, nullptr);
    if (rc != ERROR_SUCCESS) {
        outErr = L"创建 Instances 注册表键失败: " + FormatWin32Error(static_cast<DWORD>(rc));
        return false;
    }
    rc = RegSetValueExW(hInstances, L"DefaultInstance", 0, REG_SZ,
                        reinterpret_cast<const BYTE*>(instName.c_str()),
                        static_cast<DWORD>((instName.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(hInstances);
    if (rc != ERROR_SUCCESS) {
        outErr = L"写入 DefaultInstance 失败: " + FormatWin32Error(static_cast<DWORD>(rc));
        return false;
    }

    HKEY hInst = nullptr;
    rc = RegCreateKeyExW(HKEY_LOCAL_MACHINE, instPath.c_str(), 0, nullptr,
                         REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hInst, nullptr);
    if (rc != ERROR_SUCCESS) {
        outErr = L"创建默认实例注册表键失败: " + FormatWin32Error(static_cast<DWORD>(rc));
        return false;
    }
    std::wstring altStr = altitude ? altitude : L"370030";
    rc = RegSetValueExW(hInst, L"Altitude", 0, REG_SZ,
                        reinterpret_cast<const BYTE*>(altStr.c_str()),
                        static_cast<DWORD>((altStr.size() + 1) * sizeof(wchar_t)));
    DWORD flags = 0;
    LONG rc2 = RegSetValueExW(hInst, L"Flags", 0, REG_DWORD,
                              reinterpret_cast<const BYTE*>(&flags), sizeof(flags));
    RegCloseKey(hInst);
    if (rc != ERROR_SUCCESS || rc2 != ERROR_SUCCESS) {
        outErr = L"写入 Altitude/Flags 失败: " + FormatWin32Error(static_cast<DWORD>(rc != ERROR_SUCCESS ? rc : rc2));
        return false;
    }
    return true;
}

} // namespace

// ============================================================================
// Utility helpers
// ============================================================================
std::wstring FormatWin32Error(DWORD err) {
    wchar_t* buf = nullptr;
    DWORD len = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, err, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&buf), 0, nullptr);
    std::wstring msg;
    if (len > 0 && buf) {
        msg.assign(buf, len);
        while (!msg.empty() && (msg.back() == L'\r' || msg.back() == L'\n' || msg.back() == L' ')) {
            msg.pop_back();
        }
        LocalFree(buf);
    }
    wchar_t codeBuf[32];
    swprintf(codeBuf, 32, L"0x%08lX", static_cast<unsigned long>(err));
    if (msg.empty()) {
        return std::wstring(L"错误码 ") + codeBuf;
    }
    return msg + L" (" + codeBuf + L")";
}

std::wstring FormatHResult(HRESULT hr) {
    DWORD winErr = (HRESULT_FACILITY(hr) == FACILITY_WIN32) ? HRESULT_CODE(hr) : static_cast<DWORD>(hr);
    wchar_t* buf = nullptr;
    DWORD len = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, winErr, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&buf), 0, nullptr);
    std::wstring msg;
    if (len > 0 && buf) {
        msg.assign(buf, len);
        while (!msg.empty() && (msg.back() == L'\r' || msg.back() == L'\n' || msg.back() == L' ')) {
            msg.pop_back();
        }
        LocalFree(buf);
    }
    wchar_t codeBuf[32];
    swprintf(codeBuf, 32, L"HRESULT 0x%08lX", static_cast<unsigned long>(hr));
    if (msg.empty()) {
        return codeBuf;
    }
    return msg + L" (" + codeBuf + L")";
}

std::wstring WideToTrimmed(const std::wstring& s) {
    size_t start = 0;
    while (start < s.size() && std::iswspace(s[start])) ++start;
    size_t end = s.size();
    while (end > start && std::iswspace(s[end - 1])) --end;
    return s.substr(start, end - start);
}

std::string WideToAnsi(const std::wstring& ws) {
    if (ws.empty()) return {};
    int needed = WideCharToMultiByte(CP_ACP, 0, ws.c_str(), static_cast<int>(ws.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_ACP, 0, ws.c_str(), static_cast<int>(ws.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

std::wstring AnsiToWide(const std::string& s) {
    if (s.empty()) return {};
    int needed = MultiByteToWideChar(CP_ACP, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_ACP, 0, s.c_str(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

bool IsRunningAsAdmin() {
    BOOL isAdmin = FALSE;
    PSID adminGroup = nullptr;
    SID_IDENTIFIER_AUTHORITY ntAuth = SECURITY_NT_AUTHORITY;
    if (AllocateAndInitializeSid(&ntAuth, 2,
                                 SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS,
                                 0, 0, 0, 0, 0, 0, &adminGroup)) {
        CheckTokenMembership(nullptr, adminGroup, &isAdmin);
        FreeSid(adminGroup);
    }
    return isAdmin != FALSE;
}

std::wstring QueryServiceStatusText(const wchar_t* serviceName) {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) {
        DWORD err = GetLastError();
        if (err == ERROR_ACCESS_DENIED) return L"无权限查询";
        return L"SCM 打开失败";
    }

    SC_HANDLE svc = OpenServiceW(scm, serviceName, SERVICE_QUERY_STATUS);
    if (!svc) {
        DWORD err = GetLastError();
        CloseServiceHandle(scm);
        if (err == ERROR_SERVICE_DOES_NOT_EXIST) return L"未安装";
        if (err == ERROR_ACCESS_DENIED) return L"无权限查询";
        return L"查询失败";
    }

    SERVICE_STATUS status{};
    std::wstring text = L"未知状态";
    if (QueryServiceStatus(svc, &status)) {
        switch (status.dwCurrentState) {
            case SERVICE_RUNNING:          text = L"运行中"; break;
            case SERVICE_STOPPED:          text = L"已停止"; break;
            case SERVICE_START_PENDING:    text = L"正在启动"; break;
            case SERVICE_STOP_PENDING:     text = L"正在停止"; break;
            case SERVICE_PAUSED:           text = L"已暂停"; break;
            default:                       text = L"其他状态"; break;
        }
    }
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return text;
}

// ============================================================================
// SCM Driver Service Management
// ============================================================================
OperationResult InstallDriverService(const wchar_t* serviceName, const std::wstring& sysPath,
                                     bool isMinifilter, const wchar_t* altitude) {
    std::wstring trimmed = WideToTrimmed(sysPath);
    if (trimmed.empty()) {
        return {false, ERROR_INVALID_PARAMETER, L"驱动文件路径不能为空"};
    }
    DWORD attr = GetFileAttributesW(trimmed.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) {
        return {false, ERROR_FILE_NOT_FOUND, L"找不到驱动文件: " + trimmed};
    }

    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CREATE_SERVICE);
    if (!scm) {
        DWORD err = GetLastError();
        return {false, err, L"打开 SCM 失败（需要管理员权限）: " + FormatWin32Error(err)};
    }

    SC_HANDLE svc = CreateServiceW(
        scm, serviceName, serviceName,
        SERVICE_ALL_ACCESS,
        SERVICE_KERNEL_DRIVER,
        SERVICE_DEMAND_START,
        SERVICE_ERROR_NORMAL,
        trimmed.c_str(),
        isMinifilter ? L"FSFilter Activity Monitor" : nullptr,
        nullptr,
        isMinifilter ? L"FltMgr\0\0" : nullptr,
        nullptr, nullptr);

    DWORD createErr = GetLastError();
    bool alreadyExists = false;
    if (!svc) {
        if (createErr == ERROR_SERVICE_EXISTS) {
            alreadyExists = true;
            svc = OpenServiceW(scm, serviceName, SERVICE_ALL_ACCESS);
            if (svc) {
                ChangeServiceConfigW(svc, SERVICE_KERNEL_DRIVER, SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL,
                                     trimmed.c_str(),
                                     isMinifilter ? L"FSFilter Activity Monitor" : nullptr,
                                     nullptr,
                                     isMinifilter ? L"FltMgr\0\0" : nullptr,
                                     nullptr, nullptr, serviceName);
            }
        }
        if (!svc) {
            CloseServiceHandle(scm);
            return {false, createErr, std::wstring(L"创建服务 ") + serviceName + L" 失败: " + FormatWin32Error(createErr)};
        }
    }
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);

    if (isMinifilter) {
        std::wstring regErr;
        if (!SetMinifilterInstanceRegistry(serviceName, altitude, regErr)) {
            return {false, ERROR_REGISTRY_IO_FAILED, std::wstring(L"服务已注册，但配置 Minifilter Altitude 失败: ") + regErr};
        }
    }

    std::wstring msg = std::wstring(alreadyExists ? L"已更新服务 " : L"已安装服务 ") + serviceName + L" -> " + trimmed;
    if (isMinifilter) {
        msg += std::wstring(L" (Altitude=") + (altitude ? altitude : L"370030") + L")";
    }
    return {true, 0, msg};
}

OperationResult StartDriverService(const wchar_t* serviceName) {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) {
        DWORD err = GetLastError();
        return {false, err, L"打开 SCM 失败（需要管理员权限）: " + FormatWin32Error(err)};
    }
    SC_HANDLE svc = OpenServiceW(scm, serviceName, SERVICE_START | SERVICE_QUERY_STATUS);
    if (!svc) {
        DWORD err = GetLastError();
        CloseServiceHandle(scm);
        return {false, err, std::wstring(L"打开服务 ") + serviceName + L" 失败: " + FormatWin32Error(err)};
    }
    BOOL ok = StartServiceW(svc, 0, nullptr);
    DWORD err = GetLastError();
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);

    if (!ok) {
        if (err == ERROR_SERVICE_ALREADY_RUNNING) {
            return {true, err, std::wstring(L"服务 ") + serviceName + L" 已经在运行中"};
        }
        return {false, err, std::wstring(L"启动服务 ") + serviceName + L" 失败: " + FormatWin32Error(err)};
    }
    return {true, 0, std::wstring(L"已启动驱动服务 ") + serviceName};
}

OperationResult StopDriverService(const wchar_t* serviceName) {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) {
        DWORD err = GetLastError();
        return {false, err, L"打开 SCM 失败（需要管理员权限）: " + FormatWin32Error(err)};
    }
    SC_HANDLE svc = OpenServiceW(scm, serviceName, SERVICE_STOP | SERVICE_QUERY_STATUS);
    if (!svc) {
        DWORD err = GetLastError();
        CloseServiceHandle(scm);
        return {false, err, std::wstring(L"打开服务 ") + serviceName + L" 失败: " + FormatWin32Error(err)};
    }
    SERVICE_STATUS status{};
    BOOL ok = ControlService(svc, SERVICE_CONTROL_STOP, &status);
    DWORD err = GetLastError();
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);

    if (!ok) {
        if (err == ERROR_SERVICE_NOT_ACTIVE) {
            return {true, err, std::wstring(L"服务 ") + serviceName + L" 当前未运行"};
        }
        return {false, err, std::wstring(L"停止服务 ") + serviceName + L" 失败: " + FormatWin32Error(err)};
    }
    return {true, 0, std::wstring(L"已发送停止请求给驱动服务 ") + serviceName};
}

OperationResult UninstallDriverService(const wchar_t* serviceName) {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) {
        DWORD err = GetLastError();
        return {false, err, L"打开 SCM 失败（需要管理员权限）: " + FormatWin32Error(err)};
    }
    SC_HANDLE svc = OpenServiceW(scm, serviceName, DELETE | SERVICE_STOP | SERVICE_QUERY_STATUS);
    if (!svc) {
        DWORD err = GetLastError();
        CloseServiceHandle(scm);
        return {false, err, std::wstring(L"打开服务 ") + serviceName + L" 失败: " + FormatWin32Error(err)};
    }
    SERVICE_STATUS status{};
    ControlService(svc, SERVICE_CONTROL_STOP, &status);
    BOOL ok = DeleteService(svc);
    DWORD err = GetLastError();
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);

    if (!ok) {
        return {false, err, std::wstring(L"卸载服务 ") + serviceName + L" 失败: " + FormatWin32Error(err)};
    }
    return {true, 0, std::wstring(L"已卸载服务 ") + serviceName};
}

// ============================================================================
// Network & Path Helpers
// ============================================================================
bool GetLocalHostIpv4s(std::vector<std::wstring>& outIps) {
    outIps.clear();
    std::set<std::wstring> unique;

    char hostName[256]{};
    if (gethostname(hostName, static_cast<int>(sizeof(hostName))) == 0) {
        std::wstring hostW = AnsiToWide(hostName);
        ADDRINFOW hints{};
        hints.ai_family = AF_INET;
        ADDRINFOW* result = nullptr;
        if (GetAddrInfoW(hostW.c_str(), nullptr, &hints, &result) == 0) {
            for (ADDRINFOW* p = result; p != nullptr && outIps.size() < tdproto::TDNET_MAX_BYPASS_IPS; p = p->ai_next) {
                if (p->ai_family == AF_INET && p->ai_addr) {
                    auto* sin = reinterpret_cast<sockaddr_in*>(p->ai_addr);
                    wchar_t ipBuf[64]{};
                    if (InetNtopW(AF_INET, &sin->sin_addr, ipBuf, 64)) {
                        std::wstring s(ipBuf);
                        if (unique.insert(s).second) {
                            outIps.push_back(s);
                        }
                    }
                }
            }
            FreeAddrInfoW(result);
        }
    }

    if (outIps.size() < tdproto::TDNET_MAX_BYPASS_IPS && unique.insert(L"127.0.0.1").second) {
        outIps.push_back(L"127.0.0.1");
    }
    return !outIps.empty();
}

bool ResolveDomainIpv4(const std::wstring& host, std::vector<std::wstring>& outIps, std::wstring& outErr) {
    outIps.clear();
    std::wstring trimmed = WideToTrimmed(host);
    if (trimmed.empty()) {
        outErr = L"请输入要解析的域名或主机名。";
        return false;
    }

    ADDRINFOW hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    ADDRINFOW* result = nullptr;
    int rc = GetAddrInfoW(trimmed.c_str(), nullptr, &hints, &result);
    if (rc != 0) {
        outErr = L"域名解析失败: " + FormatWin32Error(static_cast<DWORD>(rc));
        return false;
    }

    std::set<std::wstring> unique;
    for (ADDRINFOW* p = result; p != nullptr && outIps.size() < tdproto::TDNET_MAX_RULE_IPS; p = p->ai_next) {
        if (p->ai_family == AF_INET && p->ai_addr) {
            auto* sin = reinterpret_cast<sockaddr_in*>(p->ai_addr);
            wchar_t ipBuf[64]{};
            if (InetNtopW(AF_INET, &sin->sin_addr, ipBuf, 64)) {
                std::wstring ipStr(ipBuf);
                if (unique.insert(ipStr).second) {
                    outIps.push_back(ipStr);
                }
            }
        }
    }
    FreeAddrInfoW(result);

    if (outIps.empty()) {
        outErr = L"未解析到任何 IPv4 地址。";
        return false;
    }
    return true;
}

bool ParseIpv4List(const std::wstring& text, std::vector<uint32_t>& outNetworkOrderIps, size_t maxCount, std::wstring& outErr) {
    outNetworkOrderIps.clear();
    std::wstring normalized = text;
    for (wchar_t& ch : normalized) {
        if (ch == L',' || ch == L';' || ch == L'\r' || ch == L'\n' || ch == L'\t' || ch == L'，' || ch == L'；') {
            ch = L' ';
        }
    }

    std::wistringstream iss(normalized);
    std::wstring token;
    while (iss >> token) {
        IN_ADDR addr{};
        if (InetPtonW(AF_INET, token.c_str(), &addr) != 1) {
            outErr = L"无效的 IPv4 地址: " + token;
            return false;
        }
        if (outNetworkOrderIps.size() >= maxCount) {
            wchar_t msg[128];
            swprintf(msg, 128, L"IPv4 地址数量超过上限（最多 %zu 个）。", maxCount);
            outErr = msg;
            return false;
        }
        outNetworkOrderIps.push_back(static_cast<uint32_t>(addr.S_un.S_addr));
    }
    return true;
}

bool DosPathToNtDevicePath(const std::wstring& dosPath, std::wstring& outNtPath, std::wstring& outErr) {
    outNtPath.clear();
    std::wstring trimmed = WideToTrimmed(dosPath);
    if (trimmed.size() < 2 || trimmed[1] != L':') {
        outErr = L"请输入带盘符的绝对路径（例如 C:\\Windows\\notepad.exe）。";
        return false;
    }
    wchar_t drive[3] = { static_cast<wchar_t>(std::towupper(trimmed[0])), L':', L'\0' };
    wchar_t deviceName[512]{};
    DWORD len = QueryDosDeviceW(drive, deviceName, 512);
    if (len == 0) {
        outErr = L"QueryDosDeviceW 失败: " + FormatWin32Error(GetLastError());
        return false;
    }
    outNtPath = std::wstring(deviceName) + trimmed.substr(2);
    return true;
}

bool ComputeTDFileChecksum(const std::wstring& filePath, uint32_t& outChecksum, std::wstring& outErr) {
    outChecksum = 0;
    HANDLE hFile = CreateFileW(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        outErr = L"打开文件失败: " + FormatWin32Error(GetLastError());
        return false;
    }

    uint8_t buffer[tdproto::TDFILE_CHECKSUM_READ_LIMIT]{};
    DWORD bytesRead = 0;
    BOOL ok = ReadFile(hFile, buffer, static_cast<DWORD>(sizeof(buffer)), &bytesRead, nullptr);
    DWORD err = GetLastError();
    CloseHandle(hFile);

    if (!ok) {
        outErr = L"读取文件失败: " + FormatWin32Error(err);
        return false;
    }

    // Matches TDFileFilter.sys sub_117c0 (0x11c50..0x11c69)
    uint32_t sum = 0;
    for (DWORD i = 0; i < bytesRead; ++i) {
        sum += static_cast<uint32_t>(buffer[i]) << (i & 31u);
    }
    outChecksum = sum;
    return true;
}

// ============================================================================
// LocalBlockServer (Native Win32 CreateThread for x86_64-win32-seh compatibility)
// ============================================================================
LocalBlockServer::~LocalBlockServer() {
    Stop();
}

OperationResult LocalBlockServer::Start(uint16_t port) {
    if (running_.load()) {
        return {true, 0, L"本地拦截服务已在运行中（端口 " + std::to_wstring(port_) + L"）"};
    }
    if (port == 0) {
        return {false, ERROR_INVALID_PARAMETER, L"监听端口不能为 0"};
    }

    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        DWORD err = static_cast<DWORD>(WSAGetLastError());
        return {false, err, L"创建监听 Socket 失败: " + FormatWin32Error(err)};
    }

    BOOL reuse = TRUE;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    InetPtonW(AF_INET, L"127.0.0.1", &addr.sin_addr);

    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        DWORD err = static_cast<DWORD>(WSAGetLastError());
        closesocket(s);
        return {false, err, L"绑定 127.0.0.1:" + std::to_wstring(port) + L" 失败: " + FormatWin32Error(err)};
    }
    if (listen(s, SOMAXCONN) == SOCKET_ERROR) {
        DWORD err = static_cast<DWORD>(WSAGetLastError());
        closesocket(s);
        return {false, err, L"监听端口失败: " + FormatWin32Error(err)};
    }

    listenSock_ = s;
    port_ = port;
    stopRequested_.store(false);
    running_.store(true);

    HANDLE th = CreateThread(nullptr, 0, &LocalBlockServer::ThreadEntry, this, 0, nullptr);
    if (!th) {
        DWORD err = GetLastError();
        closesocket(listenSock_);
        listenSock_ = INVALID_SOCKET;
        running_.store(false);
        return {false, err, L"创建监听线程失败: " + FormatWin32Error(err)};
    }
    hThread_ = th;
    return {true, 0, L"已启动本地拦截服务 (FakeWebServer): 127.0.0.1:" + std::to_wstring(port)};
}

void LocalBlockServer::Stop() {
    if (!running_.load() && listenSock_ == INVALID_SOCKET && !hThread_) {
        return;
    }
    stopRequested_.store(true);
    if (listenSock_ != INVALID_SOCKET) {
        closesocket(listenSock_);
        listenSock_ = INVALID_SOCKET;
    }
    if (hThread_) {
        WaitForSingleObject(hThread_, 2000);
        CloseHandle(hThread_);
        hThread_ = nullptr;
    }
    running_.store(false);
}

DWORD WINAPI LocalBlockServer::ThreadEntry(LPVOID param) {
    static_cast<LocalBlockServer*>(param)->RunLoop();
    return 0;
}

void LocalBlockServer::RunLoop() {
    static const char kBlockResponse[] =
        "HTTP/1.1 403 Forbidden\r\n"
        "Content-Type: text/html; charset=utf-8\r\n"
        "Connection: close\r\n"
        "\r\n"
        "<!DOCTYPE html><html><head><meta charset='utf-8'><title>Blocked</title></head>"
        "<body style='font-family:sans-serif;text-align:center;margin-top:80px;'>"
        "<h2>访问已被 TDNetFilter 拦截</h2>"
        "<p>此连接已被 TDDriverController 内置本地拦截服务阻断。</p></body></html>";

    while (!stopRequested_.load()) {
        SOCKET s = listenSock_;
        if (s == INVALID_SOCKET) break;

        SOCKET client = accept(s, nullptr, nullptr);
        if (client == INVALID_SOCKET) {
            if (stopRequested_.load()) break;
            Sleep(10);
            continue;
        }

        hits_.fetch_add(1);

        DWORD rcvTimeout = 300;
        setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&rcvTimeout), sizeof(rcvTimeout));
        char req[512]{};
        int n = recv(client, req, static_cast<int>(sizeof(req) - 1), 0);
        if (n > 0) {
            if (std::strncmp(req, "GET ", 4) == 0 ||
                std::strncmp(req, "POST ", 5) == 0 ||
                std::strncmp(req, "HEAD ", 5) == 0 ||
                std::strncmp(req, "PUT ", 4) == 0 ||
                std::strncmp(req, "CONNECT ", 8) == 0) {
                send(client, kBlockResponse, static_cast<int>(sizeof(kBlockResponse) - 1), 0);
            }
        }
        shutdown(client, SD_BOTH);
        closesocket(client);
    }
    running_.store(false);
}

// ============================================================================
// MasterHelper.exe IPC Helpers
// ============================================================================
OperationResult MasterHelperSendWebConfig(uint32_t proxyPid, uint32_t redirectPort) {
    HANDLE hMap = OpenFileMappingW(FILE_MAP_WRITE, FALSE, tdproto::MH_SHM_WEBPOLICY);
    if (!hMap) {
        DWORD err = GetLastError();
        return {false, err, L"打开 MasterHelper 共享内存失败（MasterHelper.exe 是否运行？）: " + FormatWin32Error(err)};
    }
    auto* view = static_cast<uint32_t*>(MapViewOfFile(hMap, FILE_MAP_WRITE, 0, 0, 8));
    if (!view) {
        DWORD err = GetLastError();
        CloseHandle(hMap);
        return {false, err, L"映射 MasterHelper 共享内存失败: " + FormatWin32Error(err)};
    }
    view[0] = proxyPid;
    view[1] = redirectPort;
    UnmapViewOfFile(view);
    CloseHandle(hMap);

    HANDLE hEvtDone = OpenEventW(SYNCHRONIZE | EVENT_MODIFY_STATE, FALSE, tdproto::MH_EVT_WEB_CONFIG_DONE);
    if (hEvtDone) ResetEvent(hEvtDone);

    HANDLE hEvtCfg = OpenEventW(EVENT_MODIFY_STATE, FALSE, tdproto::MH_EVT_WEB_CONFIG);
    if (!hEvtCfg) {
        DWORD err = GetLastError();
        if (hEvtDone) CloseHandle(hEvtDone);
        return {false, err, L"打开 WebPolicy Config Event 失败: " + FormatWin32Error(err)};
    }
    SetEvent(hEvtCfg);
    CloseHandle(hEvtCfg);

    bool finished = false;
    if (hEvtDone) {
        finished = (WaitForSingleObject(hEvtDone, 2000) == WAIT_OBJECT_0);
        CloseHandle(hEvtDone);
    }

    wchar_t msg[192];
    swprintf(msg, 192, L"已通过 MasterHelper IPC 发送配置: PID=%u, Port=%u%s",
             proxyPid, redirectPort, finished ? L" [已确认]" : L" [等待确认超时]");
    return {true, 0, msg};
}

OperationResult MasterHelperSendWebPolicy(uint32_t mode, const std::wstring& commaSeparatedTargets) {
    HANDLE hMap = OpenFileMappingW(FILE_MAP_WRITE, FALSE, tdproto::MH_SHM_WEBPOLICY);
    if (!hMap) {
        DWORD err = GetLastError();
        return {false, err, L"打开 MasterHelper 共享内存失败（MasterHelper.exe 是否运行？）: " + FormatWin32Error(err)};
    }

    std::wstring payload = WideToTrimmed(commaSeparatedTargets);
    if (!payload.empty() && payload.back() != L',') {
        payload.push_back(L',');
    }
    uint32_t strBytes = static_cast<uint32_t>(payload.size() * sizeof(wchar_t));
    size_t mapBytes = 12 + strBytes + sizeof(wchar_t);
    if (mapBytes > 0x500000) {
        CloseHandle(hMap);
        return {false, ERROR_INVALID_PARAMETER, L"策略数据超过共享内存上限 (5 MB)"};
    }

    auto* base = static_cast<uint8_t*>(MapViewOfFile(hMap, FILE_MAP_WRITE, 0, 0, mapBytes));
    if (!base) {
        DWORD err = GetLastError();
        CloseHandle(hMap);
        return {false, err, L"映射 MasterHelper 共享内存失败: " + FormatWin32Error(err)};
    }

    auto* hdr = reinterpret_cast<uint32_t*>(base);
    hdr[0] = 0;
    hdr[1] = mode;
    hdr[2] = strBytes;
    if (strBytes > 0) {
        std::memcpy(base + 12, payload.data(), strBytes);
    }
    std::memset(base + 12 + strBytes, 0, sizeof(wchar_t));

    UnmapViewOfFile(base);
    CloseHandle(hMap);

    HANDLE hEvtApply = OpenEventW(EVENT_MODIFY_STATE, FALSE, tdproto::MH_EVT_WEB_APPLY);
    if (!hEvtApply) {
        DWORD err = GetLastError();
        return {false, err, L"打开 WebPolicy ApplyPolicy Event 失败: " + FormatWin32Error(err)};
    }
    SetEvent(hEvtApply);
    CloseHandle(hEvtApply);

    wchar_t msg[192];
    swprintf(msg, 192, L"已通过 MasterHelper IPC 触发 ApplyPolicy: mode=%u, bytes=%u", mode, strBytes);
    return {true, 0, msg};
}

// ============================================================================
// TDKeybdClient
// ============================================================================
TDKeybdClient::~TDKeybdClient() {
    Disconnect();
}

OperationResult TDKeybdClient::Connect() {
    if (IsConnected()) {
        return {true, 0, L"已连接到 \\\\.\\TDKeybd"};
    }
    HANDLE h = CreateFileW(tdproto::DEVICE_TDKEYBD, GENERIC_READ | GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        return {false, err, L"打开 \\\\.\\TDKeybd 失败: " + FormatWin32Error(err)};
    }
    hDevice_ = h;
    return {true, 0, L"成功连接 \\\\.\\TDKeybd"};
}

void TDKeybdClient::Disconnect() {
    if (hDevice_ != INVALID_HANDLE_VALUE) {
        CloseHandle(hDevice_);
        hDevice_ = INVALID_HANDLE_VALUE;
    }
}

bool TDKeybdClient::IsConnected() const {
    return hDevice_ != INVALID_HANDLE_VALUE;
}

OperationResult TDKeybdClient::SetCtrlAltDelBlock(bool block) {
    if (!IsConnected()) {
        return {false, ERROR_INVALID_HANDLE, L"尚未连接 \\\\.\\TDKeybd"};
    }
    // Always supply a valid 1-byte non-null buffer to avoid BSOD in TDKeybd!0x14480
    uint8_t value = block ? 1u : 0u;
    DWORD returned = 0;
    BOOL ok = DeviceIoControl(hDevice_, tdproto::IOCTL_TDKEYBD_SET_CAD_BLOCK,
                              &value, static_cast<DWORD>(sizeof(value)),
                              nullptr, 0, &returned, nullptr);
    if (!ok) {
        DWORD err = GetLastError();
        return {false, err, L"发送 IOCTL 0x220000 失败: " + FormatWin32Error(err)};
    }
    return {true, 0, block ? L"已开启 Ctrl+Alt+Del 拦截 (IOCTL 0x220000, val=1)"
                           : L"已关闭 Ctrl+Alt+Del 拦截 (IOCTL 0x220000, val=0)"};
}

// ============================================================================
// TDNetFilterClient
// ============================================================================
TDNetFilterClient::~TDNetFilterClient() {
    Disconnect();
}

OperationResult TDNetFilterClient::Connect() {
    if (IsConnected()) {
        return {true, 0, L"已连接到 \\\\.\\tdnetfilter"};
    }
    HANDLE h = CreateFileW(tdproto::DEVICE_TDNETFILTER, GENERIC_READ | GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        return {false, err, L"打开 \\\\.\\tdnetfilter 失败: " + FormatWin32Error(err)};
    }
    hDevice_ = h;
    return {true, 0, L"成功连接 \\\\.\\tdnetfilter"};
}

void TDNetFilterClient::Disconnect() {
    if (hDevice_ != INVALID_HANDLE_VALUE) {
        CloseHandle(hDevice_);
        hDevice_ = INVALID_HANDLE_VALUE;
    }
}

bool TDNetFilterClient::IsConnected() const {
    return hDevice_ != INVALID_HANDLE_VALUE;
}

OperationResult TDNetFilterClient::SetConfig(const std::vector<uint32_t>& bypassIps, uint16_t redirectPort, uint32_t proxyPid) {
    if (!IsConnected()) {
        return {false, ERROR_INVALID_HANDLE, L"尚未连接 \\\\.\\tdnetfilter"};
    }
    if (bypassIps.size() > tdproto::TDNET_MAX_BYPASS_IPS) {
        return {false, ERROR_INVALID_PARAMETER, L"Bypass IP 数量超过 128 上限"};
    }
    tdproto::TDNetConfig cfg{};
    for (size_t i = 0; i < bypassIps.size(); ++i) {
        cfg.bypassIps[i] = bypassIps[i];
    }
    cfg.redirectPort = redirectPort;
    cfg.padding = 0;
    cfg.proxyPid = proxyPid;

    DWORD returned = 0;
    BOOL ok = DeviceIoControl(hDevice_, tdproto::IOCTL_TDNET_SET_CONFIG,
                              &cfg, static_cast<DWORD>(sizeof(cfg)),
                              nullptr, 0, &returned, nullptr);
    if (!ok) {
        DWORD err = GetLastError();
        return {false, err, L"应用配置 (0x120004) 失败: " + FormatWin32Error(err)};
    }
    wchar_t msg[160];
    swprintf(msg, 160, L"已应用网络配置 (0x120004): Port=%u, PID=%u, BypassIPs=%zu",
             static_cast<unsigned>(redirectPort), proxyPid, bypassIps.size());
    return {true, 0, msg};
}

OperationResult TDNetFilterClient::AddRule(bool isWhitelist, const std::string& name, const std::vector<uint32_t>& ips) {
    if (!IsConnected()) {
        return {false, ERROR_INVALID_HANDLE, L"尚未连接 \\\\.\\tdnetfilter"};
    }
    if (ips.size() > tdproto::TDNET_MAX_RULE_IPS) {
        return {false, ERROR_INVALID_PARAMETER, L"单条规则最多支持 20 个 IPv4 地址（防止驱动溢出）"};
    }

    tdproto::TDNetRuleEntry entry{};
    // Guard against unbounded strcpy in TDNetFilter.sys sub_14000166c
    constexpr size_t maxNameCopy = 63; // strictly < 0x44 with guaranteed NUL
    std::string safeName = name;
    if (safeName.empty() && ips.empty()) {
        // Matches MasterHelper.exe MODE_OPEN empty / MODE_DISABLE empty (0x40f088)
        safeName = " ";
    }
    size_t copyLen = std::min(safeName.size(), maxNameCopy);
    if (copyLen > 0) {
        std::memcpy(entry.name, safeName.data(), copyLen);
    }
    entry.name[copyLen] = '\0';

    for (size_t i = 0; i < ips.size(); ++i) {
        entry.ipList[i] = ips[i];
    }
    entry.ipCount = static_cast<int32_t>(ips.size());

    DWORD ioctl = isWhitelist ? tdproto::IOCTL_TDNET_ADD_WHITELIST : tdproto::IOCTL_TDNET_ADD_BLACKLIST;
    DWORD returned = 0;
    BOOL ok = DeviceIoControl(hDevice_, ioctl, &entry, static_cast<DWORD>(sizeof(entry)),
                              nullptr, 0, &returned, nullptr);
    if (!ok) {
        DWORD err = GetLastError();
        return {false, err, (isWhitelist ? L"添加白名单 (0x120008) 失败: " : L"添加黑名单 (0x12000C) 失败: ") + FormatWin32Error(err)};
    }

    wchar_t msg[200];
    if (ips.empty()) {
        swprintf(msg, 200, L"已发送空%s (0x%06lX, ipCount=0)，切换至模式 %d",
                 isWhitelist ? L"白名单（全禁上网）" : L"黑名单",
                 static_cast<unsigned long>(ioctl),
                 isWhitelist ? 1 : 2);
    } else {
        swprintf(msg, 200, L"已添加%s (0x%06lX)，切换至模式 %d: IPs=%zu",
                 isWhitelist ? L"白名单规则" : L"黑名单规则",
                 static_cast<unsigned long>(ioctl),
                 isWhitelist ? 1 : 2,
                 ips.size());
    }
    return {true, 0, msg};
}

OperationResult TDNetFilterClient::ClearWhitelist() {
    if (!IsConnected()) {
        return {false, ERROR_INVALID_HANDLE, L"尚未连接 \\\\.\\tdnetfilter"};
    }
    DWORD returned = 0;
    BOOL ok = DeviceIoControl(hDevice_, tdproto::IOCTL_TDNET_CLEAR_WHITELIST,
                              nullptr, 0, nullptr, 0, &returned, nullptr);
    if (!ok) {
        DWORD err = GetLastError();
        return {false, err, L"清空白名单 (0x120010) 失败: " + FormatWin32Error(err)};
    }
    return {true, 0, L"已清空白名单 (0x120010)"};
}

OperationResult TDNetFilterClient::ClearBlacklist() {
    if (!IsConnected()) {
        return {false, ERROR_INVALID_HANDLE, L"尚未连接 \\\\.\\tdnetfilter"};
    }
    DWORD returned = 0;
    BOOL ok = DeviceIoControl(hDevice_, tdproto::IOCTL_TDNET_CLEAR_BLACKLIST,
                              nullptr, 0, nullptr, 0, &returned, nullptr);
    if (!ok) {
        DWORD err = GetLastError();
        return {false, err, L"清空黑名单 (0x120014) 失败: " + FormatWin32Error(err)};
    }
    return {true, 0, L"已清空黑名单 (0x120014)"};
}

OperationResult TDNetFilterClient::DisableFilter() {
    if (!IsConnected()) {
        return {false, ERROR_INVALID_HANDLE, L"尚未连接 \\\\.\\tdnetfilter"};
    }
    // Pass 0x98 zeroed buffer matching MasterHelper.exe (0x4034cb)
    tdproto::TDNetRuleEntry dummy{};
    DWORD returned = 0;
    BOOL ok = DeviceIoControl(hDevice_, tdproto::IOCTL_TDNET_DISABLE,
                              &dummy, static_cast<DWORD>(sizeof(dummy)),
                              nullptr, 0, &returned, nullptr);
    if (!ok) {
        DWORD err = GetLastError();
        // Known driver bug: sub_140001024 sets g_FilterMode = 0 then falls through to STATUS_INVALID_PARAMETER.
        if (err == ERROR_INVALID_PARAMETER) {
            return {true, err, L"已发送关闭过滤 (0x120018)；驱动存在 fall-through 缺陷，返回 ERROR_INVALID_PARAMETER 属预期现象（模式已置 0）"};
        }
        return {false, err, L"关闭过滤 (0x120018) 失败: " + FormatWin32Error(err)};
    }
    return {true, 0, L"已关闭网络过滤 (0x120018, 模式 0)"};
}

// ============================================================================
// TDFileFilterClient
// ============================================================================
TDFileFilterClient::~TDFileFilterClient() {
    Disconnect();
}

OperationResult TDFileFilterClient::Connect() {
    if (IsConnected()) {
        return {true, 0, L"已连接到 \\TDFileFilterPort"};
    }
    HANDLE hPort = INVALID_HANDLE_VALUE;
    HRESULT hr = FilterConnectCommunicationPort(tdproto::PORT_TDFILEFILTER, 0, nullptr, 0, nullptr, &hPort);
    if (FAILED(hr) || hPort == nullptr || hPort == INVALID_HANDLE_VALUE) {
        return {false, static_cast<DWORD>(hr), L"连接 \\TDFileFilterPort 失败: " + FormatHResult(hr)};
    }
    hPort_ = hPort;
    return {true, 0, L"成功连接 \\TDFileFilterPort"};
}

void TDFileFilterClient::Disconnect() {
    if (hPort_ != INVALID_HANDLE_VALUE) {
        CloseHandle(hPort_);
        hPort_ = INVALID_HANDLE_VALUE;
    }
}

bool TDFileFilterClient::IsConnected() const {
    return hPort_ != INVALID_HANDLE_VALUE;
}

OperationResult TDFileFilterClient::SendRawCommand(int32_t cmd, void* dataPtr, size_t pinSize) {
    if (!IsConnected()) {
        return {false, ERROR_INVALID_HANDLE, L"尚未连接 \\TDFileFilterPort"};
    }
    (void)pinSize;
    tdproto::TDFilePortMsg msg{};
    msg.commandId = cmd;
    msg.reserved = 0;
    msg.dataPtr = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(dataPtr));

    DWORD bytesReturned = 0;
    HRESULT hr = FilterSendMessage(hPort_, &msg, static_cast<DWORD>(sizeof(msg)),
                                   nullptr, 0, &bytesReturned);
    if (FAILED(hr)) {
        return {false, static_cast<DWORD>(hr), L"发送命令 " + std::to_wstring(cmd) + L" 失败: " + FormatHResult(hr)};
    }
    return {true, 0, L"命令 " + std::to_wstring(cmd) + L" 执行成功"};
}

OperationResult TDFileFilterClient::SetAppControlEnabled(bool enable) {
    int32_t cmd = enable ? tdproto::CMD_APP_ENABLE : tdproto::CMD_APP_DISABLE;
    auto res = SendRawCommand(cmd, nullptr, 0);
    if (res.ok) {
        res.message = enable ? L"已启用应用执行管控 (cmd 2)" : L"已禁用应用执行管控 (cmd 1)";
    }
    return res;
}

OperationResult TDFileFilterClient::SetRedirectPath(const std::wstring& path) {
    if (!IsConnected()) {
        return {false, ERROR_INVALID_HANDLE, L"尚未连接 \\TDFileFilterPort"};
    }
    if (path.size() > tdproto::TDFILE_MAX_REDIRECT_CHARS) {
        return {false, ERROR_INVALID_PARAMETER, L"重定向路径超过 129 个宽字符上限"};
    }

    size_t bufBytes = (path.size() + 1) * sizeof(wchar_t);
    PinnedBuffer pinned(bufBytes);
    if (!pinned.Valid()) {
        return {false, ERROR_NOT_ENOUGH_MEMORY, L"分配锁定缓冲区失败"};
    }
    auto* dst = static_cast<wchar_t*>(pinned.Data());
    if (!path.empty()) {
        std::memcpy(dst, path.data(), path.size() * sizeof(wchar_t));
    }
    dst[path.size()] = L'\0';

    auto res = SendRawCommand(tdproto::CMD_APP_SET_REDIRECT_PATH, dst, bufBytes);
    if (res.ok) {
        res.message = L"已设置重定向路径 (cmd 4): " + path + (pinned.IsLocked() ? L" [已锁页]" : L"");
    }
    return res;
}

OperationResult TDFileFilterClient::SetAppRules(const std::vector<AppRuleDraft>& rules) {
    if (!IsConnected()) {
        return {false, ERROR_INVALID_HANDLE, L"尚未连接 \\TDFileFilterPort"};
    }
    if (rules.empty()) {
        return ClearAppRulesEmptyTable();
    }

    std::vector<std::string> ansiStrings;
    ansiStrings.reserve(rules.size());

    size_t itemsOffset = sizeof(tdproto::TDAppRuleTableHeader);
    if (rules.size() > (0x100000u / sizeof(tdproto::TDAppRuleItem))) {
        return {false, ERROR_INVALID_PARAMETER, L"规则数量过大"};
    }
    size_t stringsStart = itemsOffset + rules.size() * sizeof(tdproto::TDAppRuleItem);
    size_t stringPoolSize = 0;

    for (const auto& r : rules) {
        bool needPath = (r.matchType == AppMatchType::Basename ||
                         r.matchType == AppMatchType::FullPath ||
                         r.matchType == AppMatchType::DirDirect ||
                         r.matchType == AppMatchType::DirRecursive);
        std::string s = needPath ? WideToAnsi(WideToTrimmed(r.path)) : std::string();
        if (needPath && s.empty()) {
            return {false, ERROR_INVALID_PARAMETER, L"路径/文件名匹配规则的文本不能为空"};
        }
        if (needPath) {
            stringPoolSize += s.size() + 1;
        }
        ansiStrings.push_back(std::move(s));
    }

    size_t totalSize = stringsStart + stringPoolSize;
    if (totalSize > 4u * 1024u * 1024u) {
        return {false, ERROR_INVALID_PARAMETER, L"规则表总大小超过 4 MB 限制"};
    }

    PinnedBuffer pinned(totalSize);
    if (!pinned.Valid()) {
        return {false, ERROR_NOT_ENOUGH_MEMORY, L"分配锁定规则表缓冲区失败"};
    }
    auto* base = static_cast<uint8_t*>(pinned.Data());
    std::memset(base, 0, totalSize);

    auto* hdr = reinterpret_cast<tdproto::TDAppRuleTableHeader*>(base);
    hdr->totalSize = static_cast<uint32_t>(totalSize);
    hdr->ruleCount = static_cast<uint32_t>(rules.size());

    auto* items = reinterpret_cast<tdproto::TDAppRuleItem*>(base + itemsOffset);
    size_t curStrOff = stringsStart;

    for (size_t i = 0; i < rules.size(); ++i) {
        const auto& r = rules[i];
        uint32_t flags = tdproto::RULE_FLAG_ENABLED | (r.allow ? tdproto::RULE_FLAG_ALLOW : 0u);
        uint32_t checksum = 0;
        uint32_t strOff = 0;

        switch (r.matchType) {
            case AppMatchType::Basename:
                flags |= tdproto::RULE_FLAG_MATCH_PATH | tdproto::RULE_PATH_BASENAME;
                strOff = static_cast<uint32_t>(curStrOff);
                break;
            case AppMatchType::FullPath:
                flags |= tdproto::RULE_FLAG_MATCH_PATH | tdproto::RULE_PATH_FULLPATH;
                strOff = static_cast<uint32_t>(curStrOff);
                break;
            case AppMatchType::DirDirect:
                flags |= tdproto::RULE_FLAG_MATCH_PATH | tdproto::RULE_PATH_DIR_DIRECT;
                strOff = static_cast<uint32_t>(curStrOff);
                break;
            case AppMatchType::DirRecursive:
                flags |= tdproto::RULE_FLAG_MATCH_PATH | tdproto::RULE_PATH_DIR_RECURSIVE;
                strOff = static_cast<uint32_t>(curStrOff);
                break;
            case AppMatchType::MatchAll:
                flags |= tdproto::RULE_FLAG_MATCH_ALL;
                break;
            case AppMatchType::Checksum:
                flags |= tdproto::RULE_FLAG_MATCH_CHECKSUM;
                checksum = r.checksum;
                break;
        }

        if (strOff != 0) {
            const auto& s = ansiStrings[i];
            std::memcpy(base + curStrOff, s.c_str(), s.size() + 1);
            curStrOff += s.size() + 1;
        }

        items[i].flags = flags;
        items[i].checksum = checksum;
        items[i].stringOffset = strOff;
    }

    auto res = SendRawCommand(tdproto::CMD_APP_SET_RULES, base, totalSize);
    if (res.ok) {
        wchar_t msg[160];
        swprintf(msg, 160, L"已下发应用规则表 (cmd 5): %zu 条, %zu 字节%s",
                 rules.size(), totalSize, pinned.IsLocked() ? L" [已锁页]" : L"");
        res.message = msg;
    }
    return res;
}

OperationResult TDFileFilterClient::ClearAppRules() {
    auto res = SendRawCommand(tdproto::CMD_APP_SET_RULES, nullptr, 0);
    if (res.ok) {
        res.message = L"已清空驱动应用规则表 (cmd 5, dataPtr=NULL)";
    }
    return res;
}

OperationResult TDFileFilterClient::ClearAppRulesEmptyTable() {
    if (!IsConnected()) {
        return {false, ERROR_INVALID_HANDLE, L"尚未连接 \\TDFileFilterPort"};
    }
    PinnedBuffer pinned(sizeof(tdproto::TDAppRuleTableHeader));
    if (!pinned.Valid()) {
        return {false, ERROR_NOT_ENOUGH_MEMORY, L"分配锁定缓冲区失败"};
    }
    auto* hdr = static_cast<tdproto::TDAppRuleTableHeader*>(pinned.Data());
    hdr->totalSize = sizeof(tdproto::TDAppRuleTableHeader); // 8
    hdr->ruleCount = 0;

    auto res = SendRawCommand(tdproto::CMD_APP_SET_RULES, hdr, sizeof(tdproto::TDAppRuleTableHeader));
    if (res.ok) {
        res.message = L"已清空驱动应用规则表 (cmd 5, {totalSize=8, ruleCount=0})";
    }
    return res;
}

OperationResult TDFileFilterClient::SetDriveList(int group, const std::string& letters) {
    if (!IsConnected()) {
        return {false, ERROR_INVALID_HANDLE, L"尚未连接 \\TDFileFilterPort"};
    }
    if (group != 2 && group != 3) {
        return {false, ERROR_INVALID_PARAMETER, L"盘符策略组仅支持 2 或 3"};
    }

    std::string clean;
    bool seen[26]{};
    for (unsigned char ch : letters) {
        if (ch >= 'a' && ch <= 'z') ch = static_cast<unsigned char>(ch - 'a' + 'A');
        if (ch >= 'A' && ch <= 'Z') {
            int idx = ch - 'A';
            if (!seen[idx]) {
                seen[idx] = true;
                clean.push_back(static_cast<char>(ch));
            }
        }
    }
    if (clean.empty()) {
        return {false, ERROR_INVALID_PARAMETER, L"请至少输入一个有效盘符字母（A-Z）"};
    }
    if (clean.size() > tdproto::TDFILE_MAX_DRIVE_LETTERS) {
        clean.resize(tdproto::TDFILE_MAX_DRIVE_LETTERS);
    }

    size_t bufBytes = clean.size() + 1;
    PinnedBuffer pinned(bufBytes);
    if (!pinned.Valid()) {
        return {false, ERROR_NOT_ENOUGH_MEMORY, L"分配锁定缓冲区失败"};
    }
    auto* dst = static_cast<char*>(pinned.Data());
    std::memcpy(dst, clean.data(), clean.size());
    dst[clean.size()] = '\0';

    int32_t cmd = (group == 2) ? tdproto::CMD_DRV2_SET_LIST : tdproto::CMD_DRV3_SET_LIST;
    auto res = SendRawCommand(cmd, dst, bufBytes);
    if (res.ok) {
        res.message = L"已设置盘符组 " + std::to_wstring(group) + L" 列表 (cmd " + std::to_wstring(cmd) +
                      L"): \"" + AnsiToWide(clean) + L"\"" + (pinned.IsLocked() ? L" [已锁页]" : L"");
    }
    return res;
}

OperationResult TDFileFilterClient::SetDriveMode(int group, int mode) {
    if (group != 2 && group != 3) {
        return {false, ERROR_INVALID_PARAMETER, L"盘符策略组仅支持 2 或 3"};
    }
    int32_t cmd = 0;
    const wchar_t* modeText = L"";
    if (group == 2) {
        switch (mode) {
            case 0: cmd = tdproto::CMD_DRV2_DISABLE;   modeText = L"关闭"; break;
            case 1: cmd = tdproto::CMD_DRV2_BLOCK_ALL; modeText = L"全禁"; break;
            case 2: cmd = tdproto::CMD_DRV2_READ_ONLY; modeText = L"只读"; break;
            case 3: cmd = tdproto::CMD_DRV2_BLOCK_EXE; modeText = L"禁执行 .exe"; break;
            default: return {false, ERROR_INVALID_PARAMETER, L"无效模式"};
        }
    } else {
        switch (mode) {
            case 0: cmd = tdproto::CMD_DRV3_DISABLE;   modeText = L"关闭"; break;
            case 1: cmd = tdproto::CMD_DRV3_BLOCK_ALL; modeText = L"全禁"; break;
            case 2: cmd = tdproto::CMD_DRV3_READ_ONLY; modeText = L"只读"; break;
            case 3: cmd = tdproto::CMD_DRV3_BLOCK_EXE; modeText = L"禁执行 .exe"; break;
            default: return {false, ERROR_INVALID_PARAMETER, L"无效模式"};
        }
    }

    auto res = SendRawCommand(cmd, nullptr, 0);
    if (res.ok) {
        res.message = L"盘符组 " + std::to_wstring(group) + L" 模式已设为「" + modeText +
                      L"」(cmd " + std::to_wstring(cmd) + L")";
    }
    return res;
}
