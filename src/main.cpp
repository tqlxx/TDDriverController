#include "driver_client.h"

#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

constexpr const wchar_t* MAIN_CLASS_NAME = L"TDDriverControllerMainWnd";
constexpr const wchar_t* PAGE_CLASS_NAME = L"TDDriverControllerTabPage";
constexpr UINT_PTR TIMER_STATUS_ID = 1;

enum ControlId : int {
    IDC_BTN_ELEVATE        = 1000,
    IDC_BTN_REFRESH_STATUS = 1001,
    IDC_TAB_MAIN           = 1002,
    IDC_EDIT_LOG           = 1003,
    IDC_BTN_CLEAR_LOG      = 1004,

    // Tab 0: Service management
    IDC_SVC_KB_PATH        = 1501,
    IDC_SVC_KB_BROWSE      = 1502,
    IDC_SVC_KB_INSTALL     = 1503,
    IDC_SVC_KB_START       = 1504,
    IDC_SVC_KB_STOP        = 1505,
    IDC_SVC_KB_UNINSTALL   = 1506,

    IDC_SVC_NF_PATH        = 1511,
    IDC_SVC_NF_BROWSE      = 1512,
    IDC_SVC_NF_INSTALL     = 1513,
    IDC_SVC_NF_START       = 1514,
    IDC_SVC_NF_STOP        = 1515,
    IDC_SVC_NF_UNINSTALL   = 1516,

    IDC_SVC_FF_PATH        = 1521,
    IDC_SVC_FF_BROWSE      = 1522,
    IDC_SVC_FF_ALTITUDE    = 1523,
    IDC_SVC_FF_INSTALL     = 1524,
    IDC_SVC_FF_START       = 1525,
    IDC_SVC_FF_STOP        = 1526,
    IDC_SVC_FF_UNINSTALL   = 1527,

    // Tab 1: TDKeybd
    IDC_KB_BTN_CONNECT     = 2001,
    IDC_KB_BTN_DISCONNECT  = 2002,
    IDC_KB_BTN_BLOCK_ON    = 2003,
    IDC_KB_BTN_BLOCK_OFF   = 2004,

    // Tab 2: TDNetFilter
    IDC_NF_BTN_CONNECT     = 3001,
    IDC_NF_BTN_DISCONNECT  = 3002,
    IDC_NF_CHK_USE_MH_IPC  = 3003,
    IDC_NF_EDIT_PORT       = 3004,
    IDC_NF_EDIT_PID        = 3005,
    IDC_NF_BTN_CUR_PID     = 3006,
    IDC_NF_EDIT_BYPASS     = 3007,
    IDC_NF_BTN_AUTO_IP     = 3008,
    IDC_NF_BTN_APPLY_CFG   = 3009,
    IDC_NF_BTN_SRV_START   = 3010,
    IDC_NF_BTN_SRV_STOP    = 3011,
    IDC_NF_BTN_TEST_INTERCEPT = 3012,
    IDC_NF_EDIT_NAME       = 3013,
    IDC_NF_BTN_RESOLVE     = 3014,
    IDC_NF_EDIT_IPS        = 3015,
    IDC_NF_BTN_ADD_WHITE   = 3016,
    IDC_NF_BTN_ADD_BLACK   = 3017,
    IDC_NF_BTN_BLOCK_ALL   = 3018,
    IDC_NF_BTN_CLR_WHITE   = 3019,
    IDC_NF_BTN_CLR_BLACK   = 3020,
    IDC_NF_BTN_DISABLE     = 3021,
    IDC_NF_LIST_HISTORY    = 3022,

    // Tab 3: TDFileFilter
    IDC_FF_BTN_CONNECT     = 4001,
    IDC_FF_BTN_DISCONNECT  = 4002,
    IDC_FF_EDIT_DRV2       = 4003,
    IDC_FF_BTN_DRV2_SET    = 4004,
    IDC_FF_BTN_DRV2_OFF    = 4005,
    IDC_FF_BTN_DRV2_ALL    = 4006,
    IDC_FF_BTN_DRV2_RO     = 4007,
    IDC_FF_BTN_DRV2_NOEXE  = 4008,
    IDC_FF_EDIT_DRV3       = 4009,
    IDC_FF_BTN_DRV3_SET    = 4010,
    IDC_FF_BTN_DRV3_OFF    = 4011,
    IDC_FF_BTN_DRV3_ALL    = 4012,
    IDC_FF_BTN_DRV3_RO     = 4013,
    IDC_FF_BTN_DRV3_NOEXE  = 4014,
    IDC_FF_BTN_APP_ON      = 4015,
    IDC_FF_BTN_APP_OFF     = 4016,
    IDC_FF_EDIT_REDIRECT   = 4017,
    IDC_FF_BTN_PICK_REDIR  = 4018,
    IDC_FF_BTN_SET_REDIR   = 4019,
    IDC_FF_CMB_ACTION      = 4020,
    IDC_FF_CMB_MATCH       = 4021,
    IDC_FF_EDIT_PATH       = 4022,
    IDC_FF_EDIT_CHECKSUM   = 4023,
    IDC_FF_BTN_PICK_FILE   = 4024,
    IDC_FF_BTN_ADD_RULE    = 4025,
    IDC_FF_LIST_RULES      = 4026,
    IDC_FF_BTN_DEL_RULE    = 4027,
    IDC_FF_BTN_CLR_LIST    = 4028,
    IDC_FF_BTN_PUSH_RULES  = 4029,
    IDC_FF_BTN_CLR_DRV_RUL = 4030,
};

struct AppState {
    HINSTANCE hInst = nullptr;
    HWND hwndMain = nullptr;
    HFONT hFont = nullptr;
    HFONT hFontBold = nullptr;
    HFONT hFontMono = nullptr;
    HBRUSH hTabBrush = nullptr;

    // Header
    HWND lblPriv = nullptr;
    HWND btnElevate = nullptr;
    HWND lblSvcKB = nullptr;
    HWND lblSvcNF = nullptr;
    HWND lblSvcFF = nullptr;

    // Tab + Pages
    HWND hwndTab = nullptr;
    HWND pages[4]{};

    // Global log
    HWND editLog = nullptr;

    // Tab 0: Service controls
    HWND svcKbPath = nullptr;
    HWND svcKbState = nullptr;
    HWND svcNfPath = nullptr;
    HWND svcNfState = nullptr;
    HWND svcFfPath = nullptr;
    HWND svcFfAlt = nullptr;
    HWND svcFfState = nullptr;

    // Tab 1: TDKeybd controls
    HWND kbLblState = nullptr;
    HWND kbBtnConnect = nullptr;
    HWND kbBtnDisconnect = nullptr;
    HWND kbBtnBlockOn = nullptr;
    HWND kbBtnBlockOff = nullptr;

    // Tab 2: TDNetFilter controls
    HWND nfLblState = nullptr;
    HWND nfBtnConnect = nullptr;
    HWND nfBtnDisconnect = nullptr;
    HWND nfChkUseMh = nullptr;
    HWND nfEditPort = nullptr;
    HWND nfEditPid = nullptr;
    HWND nfEditBypass = nullptr;
    HWND nfBtnSrvStart = nullptr;
    HWND nfBtnSrvStop = nullptr;
    HWND nfLblSrvState = nullptr;
    HWND nfEditName = nullptr;
    HWND nfEditIps = nullptr;
    HWND nfListHistory = nullptr;

    // Tab 3: TDFileFilter controls
    HWND ffLblState = nullptr;
    HWND ffBtnConnect = nullptr;
    HWND ffBtnDisconnect = nullptr;
    HWND ffEditDrv2 = nullptr;
    HWND ffEditDrv3 = nullptr;
    HWND ffEditRedirect = nullptr;
    HWND ffCmbAction = nullptr;
    HWND ffCmbMatch = nullptr;
    HWND ffEditPath = nullptr;
    HWND ffEditChecksum = nullptr;
    HWND ffListRules = nullptr;
    bool ffRedirectConfigured = false;
    bool nfConfigApplied = false;

    // Clients & data
    TDKeybdClient kbClient;
    TDNetFilterClient nfClient;
    TDFileFilterClient ffClient;
    LocalBlockServer blockServer;
    std::vector<AppRuleDraft> fileRules;

    bool wsaReady = false;
};

AppState g_app;

// ============================================================================
// UI helpers
// ============================================================================
void SetFont(HWND hwnd, HFONT font) {
    SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
}

std::wstring GetWndText(HWND hwnd) {
    int len = GetWindowTextLengthW(hwnd);
    if (len <= 0) return {};
    std::wstring buf(static_cast<size_t>(len) + 1, L'\0');
    GetWindowTextW(hwnd, buf.data(), len + 1);
    buf.resize(static_cast<size_t>(len));
    return buf;
}

void AppendLog(const std::wstring& line) {
    if (!g_app.editLog) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t prefix[32];
    swprintf(prefix, 32, L"[%02u:%02u:%02u] ", st.wHour, st.wMinute, st.wSecond);
    std::wstring full = std::wstring(prefix) + line + L"\r\n";

    int len = GetWindowTextLengthW(g_app.editLog);
    if (len > 120000) {
        SetWindowTextW(g_app.editLog, L"");
        len = 0;
    }
    SendMessageW(g_app.editLog, EM_SETSEL, len, len);
    SendMessageW(g_app.editLog, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(full.c_str()));
    SendMessageW(g_app.editLog, EM_SCROLLCARET, 0, 0);
}

void LogResult(const OperationResult& res) {
    AppendLog(std::wstring(res.ok ? L"[OK] " : L"[ERR] ") + res.message);
}

HWND MakeCtrl(const wchar_t* cls, const wchar_t* text, DWORD style, DWORD exStyle,
              int x, int y, int w, int h, HWND parent, int id, HFONT font = nullptr) {
    HWND hw = CreateWindowExW(exStyle, cls, text, style | WS_CHILD | WS_VISIBLE,
                              x, y, w, h, parent,
                              id ? reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)) : nullptr,
                              g_app.hInst, nullptr);
    SetFont(hw, font ? font : g_app.hFont);
    return hw;
}

void AddListColumn(HWND list, int idx, const wchar_t* title, int width) {
    LVCOLUMNW col{};
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
    col.fmt = LVCFMT_LEFT;
    col.cx = width;
    col.pszText = const_cast<wchar_t*>(title);
    ListView_InsertColumn(list, idx, &col);
}

std::wstring GetSelfDirectory() {
    wchar_t path[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return L".";
    std::wstring s(path, n);
    size_t pos = s.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? L"." : s.substr(0, pos);
}

std::wstring AutoLocateSys(const wchar_t* fileName) {
    std::wstring dir = GetSelfDirectory();
    std::wstring candidates[3];
    candidates[0] = dir + L"\\" + fileName;
    size_t p = dir.find_last_of(L"\\/");
    if (p != std::wstring::npos) {
        candidates[1] = dir.substr(0, p) + L"\\" + fileName;
    }
    wchar_t cwd[MAX_PATH]{};
    if (GetCurrentDirectoryW(MAX_PATH, cwd) > 0) {
        candidates[2] = std::wstring(cwd) + L"\\" + fileName;
    }
    for (const auto& c : candidates) {
        if (!c.empty()) {
            DWORD attr = GetFileAttributesW(c.c_str());
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
                return c;
            }
        }
    }
    return candidates[1].empty() ? candidates[0] : candidates[1];
}

void PopulateLocalBypassIps() {
    if (!g_app.wsaReady) return;
    std::vector<std::wstring> ips;
    GetLocalHostIpv4s(ips);
    std::wstring joined;
    for (size_t i = 0; i < ips.size(); ++i) {
        if (i > 0) joined += L", ";
        joined += ips[i];
    }
    SetWindowTextW(g_app.nfEditBypass, joined.c_str());
}

void UpdateBlockServerLabel() {
    if (!g_app.nfLblSrvState) return;
    if (g_app.blockServer.IsRunning()) {
        wchar_t buf[128];
        swprintf(buf, 128, L"本地拦截服务: 运行中 (127.0.0.1:%u, 命中=%llu)",
                 static_cast<unsigned>(g_app.blockServer.Port()),
                 static_cast<unsigned long long>(g_app.blockServer.HitCount()));
        SetWindowTextW(g_app.nfLblSrvState, buf);
    } else {
        SetWindowTextW(g_app.nfLblSrvState, L"本地拦截服务: 已停止");
    }
    EnableWindow(g_app.nfBtnSrvStart, !g_app.blockServer.IsRunning());
    EnableWindow(g_app.nfBtnSrvStop, g_app.blockServer.IsRunning());
}

void RefreshStatus() {
    std::wstring kbSvc = QueryServiceStatusText(tdproto::SERVICE_TDKEYBD);
    std::wstring nfSvc = QueryServiceStatusText(tdproto::SERVICE_TDNETFILTER);
    std::wstring ffSvc = QueryServiceStatusText(tdproto::SERVICE_TDFILEFILTER);

    SetWindowTextW(g_app.lblSvcKB, (L"TDKeybd: " + kbSvc + (g_app.kbClient.IsConnected() ? L" [已连]" : L"")).c_str());
    SetWindowTextW(g_app.lblSvcNF, (L"TDNetFilter: " + nfSvc + (g_app.nfClient.IsConnected() ? L" [已连]" : L"")).c_str());
    SetWindowTextW(g_app.lblSvcFF, (L"TDFileFilter: " + ffSvc + (g_app.ffClient.IsConnected() ? L" [已连]" : L"")).c_str());

    if (g_app.svcKbState) SetWindowTextW(g_app.svcKbState, (L"服务状态: " + kbSvc).c_str());
    if (g_app.svcNfState) SetWindowTextW(g_app.svcNfState, (L"服务状态: " + nfSvc).c_str());
    if (g_app.svcFfState) SetWindowTextW(g_app.svcFfState, (L"服务状态: " + ffSvc).c_str());

    SetWindowTextW(g_app.kbLblState, g_app.kbClient.IsConnected() ? L"连接状态: 已连接 \\\\.\\TDKeybd" : L"连接状态: 未连接");
    EnableWindow(g_app.kbBtnConnect, !g_app.kbClient.IsConnected());
    EnableWindow(g_app.kbBtnDisconnect, g_app.kbClient.IsConnected());
    EnableWindow(g_app.kbBtnBlockOn, g_app.kbClient.IsConnected());
    EnableWindow(g_app.kbBtnBlockOff, g_app.kbClient.IsConnected());

    SetWindowTextW(g_app.nfLblState, g_app.nfClient.IsConnected() ? L"连接状态: 已连接 \\\\.\\tdnetfilter" : L"连接状态: 未连接");
    EnableWindow(g_app.nfBtnConnect, !g_app.nfClient.IsConnected());
    EnableWindow(g_app.nfBtnDisconnect, g_app.nfClient.IsConnected());

    SetWindowTextW(g_app.ffLblState, g_app.ffClient.IsConnected() ? L"连接状态: 已连接 \\TDFileFilterPort" : L"连接状态: 未连接");
    EnableWindow(g_app.ffBtnConnect, !g_app.ffClient.IsConnected());
    EnableWindow(g_app.ffBtnDisconnect, g_app.ffClient.IsConnected());

    UpdateBlockServerLabel();
}

void ShowTabPage(int index) {
    for (int i = 0; i < 4; ++i) {
        if (!g_app.pages[i]) continue;
        if (i == index) {
            SetWindowPos(g_app.pages[i], HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
            RedrawWindow(g_app.pages[i], nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
        } else {
            ShowWindow(g_app.pages[i], SW_HIDE);
        }
    }
}

const wchar_t* MatchTypeToLabel(AppMatchType t) {
    switch (t) {
        case AppMatchType::Basename:     return L"文件名精确";
        case AppMatchType::FullPath:     return L"全路径精确";
        case AppMatchType::DirDirect:    return L"目录直属";
        case AppMatchType::DirRecursive: return L"目录递归";
        case AppMatchType::MatchAll:     return L"通配兜底";
        case AppMatchType::Checksum:     return L"校验和匹配";
    }
    return L"未知";
}

void RebuildFileRuleList() {
    ListView_DeleteAllItems(g_app.ffListRules);
    for (size_t i = 0; i < g_app.fileRules.size(); ++i) {
        const auto& r = g_app.fileRules[i];
        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = static_cast<int>(i);
        item.pszText = const_cast<wchar_t*>(r.allow ? L"允许" : L"阻止");
        ListView_InsertItem(g_app.ffListRules, &item);

        ListView_SetItemText(g_app.ffListRules, static_cast<int>(i), 1,
                             const_cast<wchar_t*>(MatchTypeToLabel(r.matchType)));

        std::wstring pathCol = r.path.empty() ? L"-" : r.path;
        ListView_SetItemText(g_app.ffListRules, static_cast<int>(i), 2,
                             const_cast<wchar_t*>(pathCol.c_str()));

        wchar_t csBuf[32];
        if (r.matchType == AppMatchType::Checksum) {
            swprintf(csBuf, 32, L"0x%08X", r.checksum);
        } else {
            swprintf(csBuf, 32, L"-");
        }
        ListView_SetItemText(g_app.ffListRules, static_cast<int>(i), 3, csBuf);
    }
}

void AppendNetHistoryRow(const wchar_t* typeLabel, const std::wstring& name, size_t count, const std::wstring& ips) {
    int idx = ListView_GetItemCount(g_app.nfListHistory);
    LVITEMW item{};
    item.mask = LVIF_TEXT;
    item.iItem = idx;
    item.pszText = const_cast<wchar_t*>(typeLabel);
    ListView_InsertItem(g_app.nfListHistory, &item);

    ListView_SetItemText(g_app.nfListHistory, idx, 1, const_cast<wchar_t*>(name.c_str()));
    std::wstring cntStr = std::to_wstring(count);
    ListView_SetItemText(g_app.nfListHistory, idx, 2, const_cast<wchar_t*>(cntStr.c_str()));
    ListView_SetItemText(g_app.nfListHistory, idx, 3, const_cast<wchar_t*>(ips.c_str()));
}

bool BrowseForFile(HWND owner, const wchar_t* filter, std::wstring& outPath) {
    wchar_t fileBuf[MAX_PATH]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        outPath = fileBuf;
        return true;
    }
    return false;
}

bool IsUseMasterHelperIpc() {
    return g_app.nfChkUseMh && (SendMessageW(g_app.nfChkUseMh, BM_GETCHECK, 0, 0) == BST_CHECKED);
}

// ============================================================================
// Tab Page Construction
// ============================================================================
void BuildServicePage(HWND page) {
    MakeCtrl(L"BUTTON", L"TDKeybd.sys（WDM 键盘过滤驱动）", BS_GROUPBOX, 0,
             14, 12, 868, 96, page, 0, g_app.hFontBold);
    MakeCtrl(L"STATIC", L"文件路径:", SS_LEFT, 0, 28, 40, 62, 20, page, 0);
    g_app.svcKbPath = MakeCtrl(L"EDIT", AutoLocateSys(L"TDKeybd.sys").c_str(),
                               ES_LEFT | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, 94, 37, 500, 24, page, IDC_SVC_KB_PATH);
    MakeCtrl(L"BUTTON", L"浏览...", BS_PUSHBUTTON, 0, 602, 36, 72, 26, page, IDC_SVC_KB_BROWSE);
    g_app.svcKbState = MakeCtrl(L"STATIC", L"服务状态: -", SS_LEFT, 0, 688, 40, 180, 20, page, 0);
    MakeCtrl(L"BUTTON", L"安装/更新服务", BS_PUSHBUTTON, 0, 28, 70, 118, 28, page, IDC_SVC_KB_INSTALL);
    MakeCtrl(L"BUTTON", L"启动服务", BS_PUSHBUTTON, 0, 156, 70, 96, 28, page, IDC_SVC_KB_START);
    MakeCtrl(L"BUTTON", L"停止服务", BS_PUSHBUTTON, 0, 262, 70, 96, 28, page, IDC_SVC_KB_STOP);
    MakeCtrl(L"BUTTON", L"卸载服务", BS_PUSHBUTTON, 0, 368, 70, 96, 28, page, IDC_SVC_KB_UNINSTALL);

    MakeCtrl(L"BUTTON", L"TDNetFilter.sys（WFP 网络重定向驱动）", BS_GROUPBOX, 0,
             14, 118, 868, 96, page, 0, g_app.hFontBold);
    MakeCtrl(L"STATIC", L"文件路径:", SS_LEFT, 0, 28, 146, 62, 20, page, 0);
    g_app.svcNfPath = MakeCtrl(L"EDIT", AutoLocateSys(L"TDNetFilter.sys").c_str(),
                               ES_LEFT | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, 94, 143, 500, 24, page, IDC_SVC_NF_PATH);
    MakeCtrl(L"BUTTON", L"浏览...", BS_PUSHBUTTON, 0, 602, 142, 72, 26, page, IDC_SVC_NF_BROWSE);
    g_app.svcNfState = MakeCtrl(L"STATIC", L"服务状态: -", SS_LEFT, 0, 688, 146, 180, 20, page, 0);
    MakeCtrl(L"BUTTON", L"安装/更新服务", BS_PUSHBUTTON, 0, 28, 176, 118, 28, page, IDC_SVC_NF_INSTALL);
    MakeCtrl(L"BUTTON", L"启动服务", BS_PUSHBUTTON, 0, 156, 176, 96, 28, page, IDC_SVC_NF_START);
    MakeCtrl(L"BUTTON", L"停止服务", BS_PUSHBUTTON, 0, 262, 176, 96, 28, page, IDC_SVC_NF_STOP);
    MakeCtrl(L"BUTTON", L"卸载服务", BS_PUSHBUTTON, 0, 368, 70 + 106, 96, 28, page, IDC_SVC_NF_UNINSTALL);

    MakeCtrl(L"BUTTON", L"TDFileFilter.sys（文件系统 Minifilter 驱动）", BS_GROUPBOX, 0,
             14, 224, 868, 112, page, 0, g_app.hFontBold);
    MakeCtrl(L"STATIC", L"文件路径:", SS_LEFT, 0, 28, 252, 62, 20, page, 0);
    g_app.svcFfPath = MakeCtrl(L"EDIT", AutoLocateSys(L"TDFileFilter.sys").c_str(),
                               ES_LEFT | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, 94, 249, 500, 24, page, IDC_SVC_FF_PATH);
    MakeCtrl(L"BUTTON", L"浏览...", BS_PUSHBUTTON, 0, 602, 248, 72, 26, page, IDC_SVC_FF_BROWSE);
    g_app.svcFfState = MakeCtrl(L"STATIC", L"服务状态: -", SS_LEFT, 0, 688, 252, 180, 20, page, 0);
    MakeCtrl(L"STATIC", L"Altitude:", SS_LEFT, 0, 28, 288, 60, 20, page, 0);
    g_app.svcFfAlt = MakeCtrl(L"EDIT", L"370030", ES_LEFT | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE,
                              94, 285, 90, 24, page, IDC_SVC_FF_ALTITUDE);
    MakeCtrl(L"BUTTON", L"安装/更新(含实例注册表)", BS_PUSHBUTTON, 0, 198, 284, 182, 28, page, IDC_SVC_FF_INSTALL);
    MakeCtrl(L"BUTTON", L"启动服务", BS_PUSHBUTTON, 0, 390, 284, 96, 28, page, IDC_SVC_FF_START);
    MakeCtrl(L"BUTTON", L"停止服务", BS_PUSHBUTTON, 0, 496, 284, 96, 28, page, IDC_SVC_FF_STOP);
    MakeCtrl(L"BUTTON", L"卸载服务", BS_PUSHBUTTON, 0, 602, 284, 96, 28, page, IDC_SVC_FF_UNINSTALL);

    const wchar_t* tip =
        L"使用前提：安装/启动内核驱动需要「管理员权限」（如当前不是，请点击右上角「以管理员重启」）。\r\n"
        L"签名注意：这三个驱动为极域早期证书（VeriSign 2009/2010 与 WoSign 2014），在启用强制签名校验的新版 Windows 10/11 上可能需要测试签名模式或对应环境。\r\n"
        L"控制说明：TDNetFilter.sys 需依赖本机代理端口（默认 53176）且 ProxyPid > 0；本程序已内置 FakeWebServer 拦截服务，也可勾选通过 MasterHelper.exe IPC 下发。";
    MakeCtrl(L"STATIC", tip, SS_LEFT, 0, 20, 348, 856, 70, page, 0);
}

void BuildKeybdPage(HWND page) {
    MakeCtrl(L"BUTTON", L"TDKeybd.sys — 键盘过滤控制 (\\\\.\\TDKeybd)",
             BS_GROUPBOX, 0, 14, 12, 868, 122, page, 0, g_app.hFontBold);

    g_app.kbBtnConnect = MakeCtrl(L"BUTTON", L"连接驱动", BS_PUSHBUTTON, 0,
                                  30, 40, 100, 30, page, IDC_KB_BTN_CONNECT);
    g_app.kbBtnDisconnect = MakeCtrl(L"BUTTON", L"断开连接", BS_PUSHBUTTON, 0,
                                     140, 40, 100, 30, page, IDC_KB_BTN_DISCONNECT);
    g_app.kbLblState = MakeCtrl(L"STATIC", L"连接状态: 未连接", SS_LEFT, 0,
                                260, 47, 360, 22, page, 0);

    g_app.kbBtnBlockOn = MakeCtrl(L"BUTTON", L"开启 Ctrl+Alt+Del 拦截 (val=1)", BS_PUSHBUTTON, 0,
                                  30, 84, 230, 32, page, IDC_KB_BTN_BLOCK_ON);
    g_app.kbBtnBlockOff = MakeCtrl(L"BUTTON", L"关闭 Ctrl+Alt+Del 拦截 (val=0)", BS_PUSHBUTTON, 0,
                                   274, 84, 230, 32, page, IDC_KB_BTN_BLOCK_OFF);

    MakeCtrl(L"BUTTON", L"驱动行为与配合说明", BS_GROUPBOX, 0,
             14, 148, 868, 196, page, 0, g_app.hFontBold);

    const wchar_t* notes =
        L"• 控制码：IOCTL 0x00220000（CTL_CODE(FILE_DEVICE_UNKNOWN, 0, METHOD_BUFFERED, FILE_ANY_ACCESS)）。\r\n"
        L"• 注意：TDKeybd.sys 为 PnP 键盘过滤驱动，仅作为普通服务 CreateService 启动并不会自动附加到键盘设备栈（需配合 UpperFilters 注册或 INF 安装）。\r\n"
        L"• 防护机制：本程序始终发送 1 字节非空缓冲区（uint8_t），避免触发驱动未校验长度/空指针导致的内核 BSOD。\r\n"
        L"• 句柄语义：TDKeybd.sys 在 IRP_MJ_CLOSE 时无条件清零屏蔽标志，因此断开连接或退出本程序会自动解除 Ctrl+Alt+Del 拦截。\r\n"
        L"• 官方调用链：StudentMain.exe 通过 libTDMaster.dll（LockLocalInput / UnLockLocalInput）间接触发键盘锁定。";
    MakeCtrl(L"STATIC", notes, SS_LEFT, 0, 30, 176, 836, 154, page, 0);
}

void BuildNetFilterPage(HWND page) {
    // Top connection & IPC mode strip
    g_app.nfBtnConnect = MakeCtrl(L"BUTTON", L"连接驱动", BS_PUSHBUTTON, 0,
                                  14, 8, 90, 28, page, IDC_NF_BTN_CONNECT);
    g_app.nfBtnDisconnect = MakeCtrl(L"BUTTON", L"断开连接", BS_PUSHBUTTON, 0,
                                     110, 8, 90, 28, page, IDC_NF_BTN_DISCONNECT);
    g_app.nfLblState = MakeCtrl(L"STATIC", L"连接状态: 未连接", SS_LEFT, 0,
                                210, 14, 250, 20, page, 0);
    g_app.nfChkUseMh = MakeCtrl(L"BUTTON", L"通过 MasterHelper.exe IPC 下发（共享内存/事件）",
                                BS_AUTOCHECKBOX, 0, 470, 12, 396, 22, page, IDC_NF_CHK_USE_MH_IPC);

    // Config group (0x120004) + built-in FakeWebServer
    MakeCtrl(L"BUTTON", L"基础重定向配置 (0x120004) 与内置 FakeWebServer",
             BS_GROUPBOX, 0, 14, 42, 868, 124, page, 0, g_app.hFontBold);

    MakeCtrl(L"STATIC", L"代理端口:", SS_LEFT, 0, 28, 69, 64, 20, page, 0);
    g_app.nfEditPort = MakeCtrl(L"EDIT", L"53176", ES_LEFT | ES_NUMBER | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE,
                                94, 66, 76, 24, page, IDC_NF_EDIT_PORT);

    MakeCtrl(L"STATIC", L"代理 PID:", SS_LEFT, 0, 182, 69, 62, 20, page, 0);
    g_app.nfEditPid = MakeCtrl(L"EDIT", L"0", ES_LEFT | ES_NUMBER | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE,
                               246, 66, 86, 24, page, IDC_NF_EDIT_PID);
    MakeCtrl(L"BUTTON", L"当前PID", BS_PUSHBUTTON, 0, 338, 65, 72, 26, page, IDC_NF_BTN_CUR_PID);

    MakeCtrl(L"STATIC", L"Bypass / 本机 IPv4 (最多 128 个):", SS_LEFT, 0, 428, 62, 240, 18, page, 0);
    MakeCtrl(L"BUTTON", L"自动获取本机IP", BS_PUSHBUTTON, 0, 742, 59, 124, 24, page, IDC_NF_BTN_AUTO_IP);
    g_app.nfEditBypass = MakeCtrl(L"EDIT", L"", ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL,
                                  WS_EX_CLIENTEDGE, 428, 86, 438, 66, page, IDC_NF_EDIT_BYPASS);

    MakeCtrl(L"BUTTON", L"应用基础配置", BS_PUSHBUTTON, 0, 28, 99, 108, 26, page, IDC_NF_BTN_APPLY_CFG);
    g_app.nfBtnSrvStart = MakeCtrl(L"BUTTON", L"启动拦截服务", BS_PUSHBUTTON, 0, 142, 99, 92, 26, page, IDC_NF_BTN_SRV_START);
    g_app.nfBtnSrvStop = MakeCtrl(L"BUTTON", L"停止拦截服务", BS_PUSHBUTTON, 0, 240, 99, 86, 26, page, IDC_NF_BTN_SRV_STOP);
    MakeCtrl(L"BUTTON", L"测试拦截:80", BS_PUSHBUTTON, 0, 332, 99, 86, 26, page, IDC_NF_BTN_TEST_INTERCEPT);
    g_app.nfLblSrvState = MakeCtrl(L"STATIC", L"本地拦截服务: 已停止", SS_LEFT, 0, 28, 134, 390, 20, page, 0);

    // Rules group (0x120008..0x120018)
    MakeCtrl(L"BUTTON", L"黑白名单规则控制 (0x120008 ~ 0x120018, 仅 TCP 80/8080/443)",
             BS_GROUPBOX, 0, 14, 174, 868, 246, page, 0, g_app.hFontBold);

    MakeCtrl(L"STATIC", L"规则名/域名:", SS_LEFT, 0, 28, 199, 80, 20, page, 0);
    g_app.nfEditName = MakeCtrl(L"EDIT", L"", ES_LEFT | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE,
                                110, 196, 210, 24, page, IDC_NF_EDIT_NAME);
    MakeCtrl(L"BUTTON", L"解析域名→IP", BS_PUSHBUTTON, 0, 328, 195, 98, 26, page, IDC_NF_BTN_RESOLVE);

    MakeCtrl(L"STATIC", L"IPv4 (0~20个):", SS_LEFT, 0, 442, 199, 92, 20, page, 0);
    g_app.nfEditIps = MakeCtrl(L"EDIT", L"", ES_LEFT | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE,
                               536, 196, 330, 24, page, IDC_NF_EDIT_IPS);

    MakeCtrl(L"BUTTON", L"加入白名单(模式1)", BS_PUSHBUTTON, 0, 28, 229, 134, 28, page, IDC_NF_BTN_ADD_WHITE);
    MakeCtrl(L"BUTTON", L"加入黑名单(模式2)", BS_PUSHBUTTON, 0, 168, 229, 134, 28, page, IDC_NF_BTN_ADD_BLACK);
    MakeCtrl(L"BUTTON", L"全禁上网(空白名单)", BS_PUSHBUTTON, 0, 308, 229, 142, 28, page, IDC_NF_BTN_BLOCK_ALL);
    MakeCtrl(L"BUTTON", L"清空白名单", BS_PUSHBUTTON, 0, 456, 229, 126, 28, page, IDC_NF_BTN_CLR_WHITE);
    MakeCtrl(L"BUTTON", L"清空黑名单", BS_PUSHBUTTON, 0, 588, 229, 126, 28, page, IDC_NF_BTN_CLR_BLACK);
    MakeCtrl(L"BUTTON", L"关闭过滤(模式0)", BS_PUSHBUTTON, 0, 720, 229, 146, 28, page, IDC_NF_BTN_DISABLE);

    g_app.nfListHistory = MakeCtrl(WC_LISTVIEWW, L"",
                                   LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER,
                                   0, 28, 265, 838, 144, page, IDC_NF_LIST_HISTORY);
    ListView_SetExtendedListViewStyle(g_app.nfListHistory, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    AddListColumn(g_app.nfListHistory, 0, L"类型", 104);
    AddListColumn(g_app.nfListHistory, 1, L"规则名/域名", 200);
    AddListColumn(g_app.nfListHistory, 2, L"IP数量", 68);
    AddListColumn(g_app.nfListHistory, 3, L"IPv4 列表", 440);
}

void BuildFileFilterPage(HWND page) {
    // Top connection strip
    g_app.ffBtnConnect = MakeCtrl(L"BUTTON", L"连接端口", BS_PUSHBUTTON, 0,
                                  14, 8, 96, 28, page, IDC_FF_BTN_CONNECT);
    g_app.ffBtnDisconnect = MakeCtrl(L"BUTTON", L"断开连接", BS_PUSHBUTTON, 0,
                                     118, 8, 96, 28, page, IDC_FF_BTN_DISCONNECT);
    g_app.ffLblState = MakeCtrl(L"STATIC", L"连接状态: 未连接", SS_LEFT, 0,
                                228, 14, 340, 20, page, 0);
    MakeCtrl(L"STATIC", L"缓冲区已 VirtualLock 锁页 | 清空规则发送 {totalSize=8, ruleCount=0}",
             SS_RIGHT, 0, 440, 14, 442, 20, page, 0);

    // Drive group 2
    MakeCtrl(L"BUTTON", L"盘符管控组 2 (USB / 移动盘)", BS_GROUPBOX, 0,
             14, 42, 426, 94, page, 0, g_app.hFontBold);
    MakeCtrl(L"STATIC", L"盘符字母:", SS_LEFT, 0, 28, 69, 64, 20, page, 0);
    g_app.ffEditDrv2 = MakeCtrl(L"EDIT", L"EF", ES_LEFT | ES_UPPERCASE | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE,
                                94, 66, 160, 24, page, IDC_FF_EDIT_DRV2);
    MakeCtrl(L"BUTTON", L"设置盘符 (cmd 7)", BS_PUSHBUTTON, 0, 264, 65, 160, 26, page, IDC_FF_BTN_DRV2_SET);
    MakeCtrl(L"BUTTON", L"关闭 (8)", BS_PUSHBUTTON, 0, 28, 98, 90, 26, page, IDC_FF_BTN_DRV2_OFF);
    MakeCtrl(L"BUTTON", L"全禁 (9)", BS_PUSHBUTTON, 0, 124, 98, 90, 26, page, IDC_FF_BTN_DRV2_ALL);
    MakeCtrl(L"BUTTON", L"只读 (11)", BS_PUSHBUTTON, 0, 220, 98, 90, 26, page, IDC_FF_BTN_DRV2_RO);
    MakeCtrl(L"BUTTON", L"禁执行 (10)", BS_PUSHBUTTON, 0, 316, 98, 108, 26, page, IDC_FF_BTN_DRV2_NOEXE);

    // Drive group 3
    MakeCtrl(L"BUTTON", L"盘符管控组 3 (光驱 / 备用组)", BS_GROUPBOX, 0,
             456, 42, 426, 94, page, 0, g_app.hFontBold);
    MakeCtrl(L"STATIC", L"盘符字母:", SS_LEFT, 0, 470, 69, 64, 20, page, 0);
    g_app.ffEditDrv3 = MakeCtrl(L"EDIT", L"G", ES_LEFT | ES_UPPERCASE | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE,
                                536, 66, 160, 24, page, IDC_FF_EDIT_DRV3);
    MakeCtrl(L"BUTTON", L"设置盘符 (cmd 12)", BS_PUSHBUTTON, 0, 706, 65, 160, 26, page, IDC_FF_BTN_DRV3_SET);
    MakeCtrl(L"BUTTON", L"关闭 (13)", BS_PUSHBUTTON, 0, 470, 98, 90, 26, page, IDC_FF_BTN_DRV3_OFF);
    MakeCtrl(L"BUTTON", L"全禁 (14)", BS_PUSHBUTTON, 0, 566, 98, 90, 26, page, IDC_FF_BTN_DRV3_ALL);
    MakeCtrl(L"BUTTON", L"只读 (16)", BS_PUSHBUTTON, 0, 662, 98, 90, 26, page, IDC_FF_BTN_DRV3_RO);
    MakeCtrl(L"BUTTON", L"禁执行 (15)", BS_PUSHBUTTON, 0, 758, 98, 108, 26, page, IDC_FF_BTN_DRV3_NOEXE);

    // App (.exe) control group
    MakeCtrl(L"BUTTON", L"应用程序 (.exe) 执行管控与规则表 (cmd 1 ~ 5)", BS_GROUPBOX, 0,
             14, 144, 868, 276, page, 0, g_app.hFontBold);

    MakeCtrl(L"BUTTON", L"启用应用管控(2)", BS_PUSHBUTTON, 0, 28, 169, 126, 26, page, IDC_FF_BTN_APP_ON);
    MakeCtrl(L"BUTTON", L"禁用应用管控(1)", BS_PUSHBUTTON, 0, 160, 169, 126, 26, page, IDC_FF_BTN_APP_OFF);
    MakeCtrl(L"STATIC", L"NT重定向:", SS_LEFT, 0, 294, 173, 62, 20, page, 0);
    g_app.ffEditRedirect = MakeCtrl(L"EDIT", L"", ES_LEFT | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE,
                                    358, 170, 262, 24, page, IDC_FF_EDIT_REDIRECT);
    MakeCtrl(L"BUTTON", L"浏览转NT路径", BS_PUSHBUTTON, 0, 626, 169, 114, 26, page, IDC_FF_BTN_PICK_REDIR);
    MakeCtrl(L"BUTTON", L"设置重定向(4)", BS_PUSHBUTTON, 0, 746, 169, 120, 26, page, IDC_FF_BTN_SET_REDIR);

    // Rule builder row
    g_app.ffCmbAction = MakeCtrl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 0,
                                 28, 206, 72, 140, page, IDC_FF_CMB_ACTION);
    SendMessageW(g_app.ffCmbAction, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"阻止"));
    SendMessageW(g_app.ffCmbAction, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"允许"));
    SendMessageW(g_app.ffCmbAction, CB_SETCURSEL, 0, 0);

    g_app.ffCmbMatch = MakeCtrl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 0,
                                106, 206, 114, 180, page, IDC_FF_CMB_MATCH);
    SendMessageW(g_app.ffCmbMatch, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"文件名精确"));
    SendMessageW(g_app.ffCmbMatch, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"全路径精确"));
    SendMessageW(g_app.ffCmbMatch, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"目录直属"));
    SendMessageW(g_app.ffCmbMatch, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"目录递归"));
    SendMessageW(g_app.ffCmbMatch, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"通配兜底"));
    SendMessageW(g_app.ffCmbMatch, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"校验和匹配"));
    SendMessageW(g_app.ffCmbMatch, CB_SETCURSEL, 0, 0);

    g_app.ffEditPath = MakeCtrl(L"EDIT", L"notepad.exe", ES_LEFT | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE,
                                226, 206, 286, 24, page, IDC_FF_EDIT_PATH);
    g_app.ffEditChecksum = MakeCtrl(L"EDIT", L"0x00000000", ES_LEFT | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE,
                                    518, 206, 110, 24, page, IDC_FF_EDIT_CHECKSUM);
    MakeCtrl(L"BUTTON", L"选文件算校验和", BS_PUSHBUTTON, 0, 634, 205, 126, 26, page, IDC_FF_BTN_PICK_FILE);
    MakeCtrl(L"BUTTON", L"添加规则", BS_PUSHBUTTON, 0, 768, 205, 98, 26, page, IDC_FF_BTN_ADD_RULE);

    // Rules ListView
    g_app.ffListRules = MakeCtrl(WC_LISTVIEWW, L"",
                                 LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER,
                                 0, 28, 240, 838, 134, page, IDC_FF_LIST_RULES);
    ListView_SetExtendedListViewStyle(g_app.ffListRules, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    AddListColumn(g_app.ffListRules, 0, L"动作", 68);
    AddListColumn(g_app.ffListRules, 1, L"匹配模式", 112);
    AddListColumn(g_app.ffListRules, 2, L"路径 / 文件名", 500);
    AddListColumn(g_app.ffListRules, 3, L"校验和", 130);

    MakeCtrl(L"BUTTON", L"删除选中", BS_PUSHBUTTON, 0, 28, 382, 100, 28, page, IDC_FF_BTN_DEL_RULE);
    MakeCtrl(L"BUTTON", L"清空列表", BS_PUSHBUTTON, 0, 136, 382, 100, 28, page, IDC_FF_BTN_CLR_LIST);
    MakeCtrl(L"BUTTON", L"下发规则表到驱动 (cmd 5)", BS_PUSHBUTTON, 0, 466, 382, 196, 28, page, IDC_FF_BTN_PUSH_RULES);
    MakeCtrl(L"BUTTON", L"清空驱动规则表 (cmd 5)", BS_PUSHBUTTON, 0, 670, 382, 196, 28, page, IDC_FF_BTN_CLR_DRV_RUL);
}

// ============================================================================
// Command Handling
// ============================================================================
bool ApplyNetConfigNow() {
    std::wstring portText = WideToTrimmed(GetWndText(g_app.nfEditPort));
    std::wstring pidText = WideToTrimmed(GetWndText(g_app.nfEditPid));
    unsigned long portVal = wcstoul(portText.c_str(), nullptr, 10);
    unsigned long pidVal = wcstoul(pidText.c_str(), nullptr, 10);
    if (portVal == 0 || portVal > 65535) {
        AppendLog(L"[ERR] 代理端口必须在 1..65535 之间。");
        return false;
    }
    if (pidVal == 0) {
        AppendLog(L"[WARN] ProxyPid 为 0 时 TDNetFilter.sys 不会改写目标地址，请填入代理进程 PID 或点击「当前PID」。");
    }

    if (IsUseMasterHelperIpc()) {
        auto res = MasterHelperSendWebConfig(static_cast<uint32_t>(pidVal), static_cast<uint32_t>(portVal));
        LogResult(res);
        if (res.ok) g_app.nfConfigApplied = true;
        return res.ok;
    }

    std::vector<uint32_t> bypassIps;
    std::wstring err;
    if (!ParseIpv4List(GetWndText(g_app.nfEditBypass), bypassIps, tdproto::TDNET_MAX_BYPASS_IPS, err)) {
        AppendLog(L"[ERR] Bypass IP 解析失败: " + err);
        return false;
    }
    auto res = g_app.nfClient.SetConfig(bypassIps, static_cast<uint16_t>(portVal), static_cast<uint32_t>(pidVal));
    LogResult(res);
    if (res.ok) g_app.nfConfigApplied = true;
    return res.ok;
}

bool EnsureNetFilterReadyForRules() {
    bool useMh = IsUseMasterHelperIpc();
    if (!useMh && !g_app.nfClient.IsConnected()) {
        AppendLog(L"[ERR] 请先点击「连接驱动」打开 \\\\.\\tdnetfilter");
        return false;
    }

    if (!g_app.blockServer.IsRunning()) {
        unsigned long portVal = wcstoul(WideToTrimmed(GetWndText(g_app.nfEditPort)).c_str(), nullptr, 10);
        if (portVal == 0 || portVal > 65535) {
            portVal = tdproto::TDNET_DEFAULT_REDIRECT_PORT;
            SetWindowTextW(g_app.nfEditPort, std::to_wstring(portVal).c_str());
        }
        auto srvRes = g_app.blockServer.Start(static_cast<uint16_t>(portVal));
        LogResult(srvRes);
        if (!srvRes.ok) {
            UpdateBlockServerLabel();
            return false;
        }
        wchar_t pidBuf[32];
        swprintf(pidBuf, 32, L"%lu", static_cast<unsigned long>(GetCurrentProcessId()));
        SetWindowTextW(g_app.nfEditPid, pidBuf);
        g_app.nfConfigApplied = false; // Force re-applying config with new server PID/port
        UpdateBlockServerLabel();
    }

    unsigned long curPid = wcstoul(WideToTrimmed(GetWndText(g_app.nfEditPid)).c_str(), nullptr, 10);
    if (!g_app.nfConfigApplied || curPid == 0) {
        if (curPid == 0) {
            wchar_t pidBuf[32];
            swprintf(pidBuf, 32, L"%lu", static_cast<unsigned long>(GetCurrentProcessId()));
            SetWindowTextW(g_app.nfEditPid, pidBuf);
        }
        if (WideToTrimmed(GetWndText(g_app.nfEditBypass)).empty()) {
            PopulateLocalBypassIps();
        }
        if (!ApplyNetConfigNow()) {
            return false;
        }
    }
    return true;
}

void RunInterceptSelfTest() {
    if (!g_app.wsaReady) {
        AppendLog(L"[ERR] Winsock 未初始化，无法执行拦截测试。");
        return;
    }

    uint64_t hitsBefore = g_app.blockServer.HitCount();
    AppendLog(L"正在测试 IPv4 TCP:80 拦截（目标 223.5.5.5:80，超时 1.5s）...");

    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        AppendLog(L"[ERR] 创建测试 Socket 失败: " + FormatWin32Error(static_cast<DWORD>(WSAGetLastError())));
        return;
    }

    u_long nonBlock = 1;
    ioctlsocket(s, FIONBIO, &nonBlock);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(80);
    InetPtonW(AF_INET, L"223.5.5.5", &addr.sin_addr);

    int rc = connect(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    bool connected = (rc == 0);
    if (!connected && WSAGetLastError() == WSAEWOULDBLOCK) {
        fd_set wfds{};
        FD_ZERO(&wfds);
        FD_SET(s, &wfds);
        timeval tv{1, 500000};
        if (select(0, nullptr, &wfds, nullptr, &tv) > 0) {
            int soErr = 0;
            int soLen = sizeof(soErr);
            if (getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&soErr), &soLen) == 0 && soErr == 0) {
                connected = true;
            } else {
                AppendLog(L"[WARN] 测试连接失败 (SO_ERROR=" + std::to_wstring(soErr) + L"): " + FormatWin32Error(static_cast<DWORD>(soErr)));
                closesocket(s);
                return;
            }
        } else {
            AppendLog(L"[WARN] 测试连接超时 (1.5s)。若本机有网络但连接超时，请检查驱动/防火墙是否异常或拦截服务未在运行。");
            closesocket(s);
            return;
        }
    } else if (!connected) {
        AppendLog(L"[WARN] 测试 connect 失败: " + FormatWin32Error(static_cast<DWORD>(WSAGetLastError())));
        closesocket(s);
        return;
    }

    // Switch back to blocking with short receive timeout to read HTTP response
    nonBlock = 0;
    ioctlsocket(s, FIONBIO, &nonBlock);
    DWORD rcvTimeout = 1500;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&rcvTimeout), sizeof(rcvTimeout));

    const char req[] = "GET / HTTP/1.0\r\nHost: test\r\n\r\n";
    send(s, req, static_cast<int>(sizeof(req) - 1), 0);

    char resp[1024]{};
    int n = recv(s, resp, static_cast<int>(sizeof(resp) - 1), 0);
    closesocket(s);

    // Give listener thread a brief moment to increment atomic hit counter
    Sleep(30);
    uint64_t hitsAfter = g_app.blockServer.HitCount();
    UpdateBlockServerLabel();

    bool hitLocal = (hitsAfter > hitsBefore);
    bool gotBlockPage = (n > 0 && std::string(resp, static_cast<size_t>(n)).find("TDNetFilter") != std::string::npos);

    if (hitLocal || gotBlockPage) {
        AppendLog(L"[OK] 拦截生效！IPv4 TCP:80 已被 TDNetFilter.sys 重定向到本程序 (127.0.0.1:" +
                  std::to_wstring(g_app.blockServer.Port()) + L")。"
                  L" 注意：TDNetFilter.sys 不拦截 IPv6、UDP/QUIC(HTTP/3)、非 80/443/8080 端口或本地代理软件转发流量。");
    } else {
        AppendLog(L"[WARN] 未被拦截！测试连接未命中内置拦截服务。请确认："
                  L"1) TDNetFilter 驱动服务已安装并处于「运行中」；"
                  L"2) 已点击「应用基础配置」且 ProxyPid > 0；"
                  L"3) 当前模式为白名单(1)或包含测试 IP 的黑名单(2)；"
                  L"4) 注意若驱动 WFP Callout 使用 FWP_ACTION_CALLOUT_INSPECTION 且无权限修改，或系统存在冲突的 WFP 驱动/代理，也可能无法重定向。");
    }
}

void HandleCommand(WORD id) {
    switch (id) {
        case IDC_BTN_ELEVATE: {
            wchar_t selfPath[MAX_PATH]{};
            if (GetModuleFileNameW(nullptr, selfPath, MAX_PATH) > 0) {
                HINSTANCE hRes = ShellExecuteW(g_app.hwndMain, L"runas", selfPath, nullptr, nullptr, SW_SHOWNORMAL);
                if (reinterpret_cast<INT_PTR>(hRes) > 32) {
                    DestroyWindow(g_app.hwndMain);
                } else {
                    AppendLog(L"[ERR] 管理员提权启动被取消或失败。");
                }
            }
            break;
        }
        case IDC_BTN_REFRESH_STATUS:
            RefreshStatus();
            AppendLog(L"已刷新驱动服务与连接状态。");
            break;
        case IDC_BTN_CLEAR_LOG:
            SetWindowTextW(g_app.editLog, L"");
            break;

        // ---- Tab 0: Services ----
        case IDC_SVC_KB_BROWSE: {
            std::wstring p;
            if (BrowseForFile(g_app.hwndMain, L"驱动文件 (*.sys)\0*.sys\0所有文件 (*.*)\0*.*\0", p)) {
                SetWindowTextW(g_app.svcKbPath, p.c_str());
            }
            break;
        }
        case IDC_SVC_KB_INSTALL:
            LogResult(InstallDriverService(tdproto::SERVICE_TDKEYBD, GetWndText(g_app.svcKbPath), false));
            RefreshStatus();
            break;
        case IDC_SVC_KB_START:
            LogResult(StartDriverService(tdproto::SERVICE_TDKEYBD));
            RefreshStatus();
            break;
        case IDC_SVC_KB_STOP:
            g_app.kbClient.Disconnect();
            LogResult(StopDriverService(tdproto::SERVICE_TDKEYBD));
            RefreshStatus();
            break;
        case IDC_SVC_KB_UNINSTALL:
            g_app.kbClient.Disconnect();
            LogResult(UninstallDriverService(tdproto::SERVICE_TDKEYBD));
            RefreshStatus();
            break;

        case IDC_SVC_NF_BROWSE: {
            std::wstring p;
            if (BrowseForFile(g_app.hwndMain, L"驱动文件 (*.sys)\0*.sys\0所有文件 (*.*)\0*.*\0", p)) {
                SetWindowTextW(g_app.svcNfPath, p.c_str());
            }
            break;
        }
        case IDC_SVC_NF_INSTALL:
            LogResult(InstallDriverService(tdproto::SERVICE_TDNETFILTER, GetWndText(g_app.svcNfPath), false));
            RefreshStatus();
            break;
        case IDC_SVC_NF_START:
            LogResult(StartDriverService(tdproto::SERVICE_TDNETFILTER));
            RefreshStatus();
            break;
        case IDC_SVC_NF_STOP:
            g_app.nfClient.Disconnect();
            g_app.nfConfigApplied = false;
            LogResult(StopDriverService(tdproto::SERVICE_TDNETFILTER));
            RefreshStatus();
            break;
        case IDC_SVC_NF_UNINSTALL:
            g_app.nfClient.Disconnect();
            g_app.nfConfigApplied = false;
            LogResult(UninstallDriverService(tdproto::SERVICE_TDNETFILTER));
            RefreshStatus();
            break;

        case IDC_SVC_FF_BROWSE: {
            std::wstring p;
            if (BrowseForFile(g_app.hwndMain, L"驱动文件 (*.sys)\0*.sys\0所有文件 (*.*)\0*.*\0", p)) {
                SetWindowTextW(g_app.svcFfPath, p.c_str());
            }
            break;
        }
        case IDC_SVC_FF_INSTALL: {
            std::wstring alt = WideToTrimmed(GetWndText(g_app.svcFfAlt));
            LogResult(InstallDriverService(tdproto::SERVICE_TDFILEFILTER, GetWndText(g_app.svcFfPath),
                                           true, alt.empty() ? L"370030" : alt.c_str()));
            RefreshStatus();
            break;
        }
        case IDC_SVC_FF_START:
            LogResult(StartDriverService(tdproto::SERVICE_TDFILEFILTER));
            RefreshStatus();
            break;
        case IDC_SVC_FF_STOP:
            g_app.ffClient.Disconnect();
            LogResult(StopDriverService(tdproto::SERVICE_TDFILEFILTER));
            RefreshStatus();
            break;
        case IDC_SVC_FF_UNINSTALL:
            g_app.ffClient.Disconnect();
            LogResult(UninstallDriverService(tdproto::SERVICE_TDFILEFILTER));
            RefreshStatus();
            break;

        // ---- Tab 1: TDKeybd ----
        case IDC_KB_BTN_CONNECT:
            LogResult(g_app.kbClient.Connect());
            RefreshStatus();
            break;
        case IDC_KB_BTN_DISCONNECT:
            g_app.kbClient.Disconnect();
            AppendLog(L"已断开 \\\\.\\TDKeybd（驱动已自动解除 Ctrl+Alt+Del 拦截）。");
            RefreshStatus();
            break;
        case IDC_KB_BTN_BLOCK_ON:
            LogResult(g_app.kbClient.SetCtrlAltDelBlock(true));
            break;
        case IDC_KB_BTN_BLOCK_OFF:
            LogResult(g_app.kbClient.SetCtrlAltDelBlock(false));
            break;

        // ---- Tab 2: TDNetFilter ----
        case IDC_NF_BTN_CONNECT:
            LogResult(g_app.nfClient.Connect());
            RefreshStatus();
            break;
        case IDC_NF_BTN_DISCONNECT:
            g_app.nfClient.Disconnect();
            g_app.nfConfigApplied = false;
            AppendLog(L"已断开 \\\\.\\tdnetfilter。");
            RefreshStatus();
            break;
        case IDC_NF_BTN_CUR_PID: {
            wchar_t pidBuf[32];
            swprintf(pidBuf, 32, L"%lu", static_cast<unsigned long>(GetCurrentProcessId()));
            SetWindowTextW(g_app.nfEditPid, pidBuf);
            break;
        }
        case IDC_NF_BTN_AUTO_IP:
            PopulateLocalBypassIps();
            AppendLog(L"已自动枚举本机 IPv4 并填入 Bypass 列表。");
            break;
        case IDC_NF_BTN_APPLY_CFG:
            ApplyNetConfigNow();
            break;
        case IDC_NF_BTN_SRV_START: {
            unsigned long portVal = wcstoul(WideToTrimmed(GetWndText(g_app.nfEditPort)).c_str(), nullptr, 10);
            if (portVal == 0 || portVal > 65535) {
                AppendLog(L"[ERR] 本地拦截服务端口必须在 1..65535 之间。");
                break;
            }
            auto res = g_app.blockServer.Start(static_cast<uint16_t>(portVal));
            LogResult(res);
            if (res.ok) {
                wchar_t pidBuf[32];
                swprintf(pidBuf, 32, L"%lu", static_cast<unsigned long>(GetCurrentProcessId()));
                SetWindowTextW(g_app.nfEditPid, pidBuf);
                if (g_app.nfClient.IsConnected() || IsUseMasterHelperIpc()) {
                    ApplyNetConfigNow();
                }
            }
            UpdateBlockServerLabel();
            break;
        }
        case IDC_NF_BTN_SRV_STOP:
            g_app.blockServer.Stop();
            AppendLog(L"已停止内置本地拦截服务。");
            UpdateBlockServerLabel();
            break;
        case IDC_NF_BTN_TEST_INTERCEPT:
            RunInterceptSelfTest();
            break;
        case IDC_NF_BTN_RESOLVE: {
            if (!g_app.wsaReady) {
                AppendLog(L"[ERR] Winsock 未初始化，无法解析域名。");
                break;
            }
            std::vector<std::wstring> ips;
            std::wstring err;
            std::wstring host = WideToTrimmed(GetWndText(g_app.nfEditName));
            if (!ResolveDomainIpv4(host, ips, err)) {
                AppendLog(L"[ERR] " + err);
                break;
            }
            std::wstring joined;
            for (size_t i = 0; i < ips.size(); ++i) {
                if (i > 0) joined += L", ";
                joined += ips[i];
            }
            SetWindowTextW(g_app.nfEditIps, joined.c_str());
            AppendLog(L"[OK] 域名 " + host + L" 解析到 " + std::to_wstring(ips.size()) + L" 个 IPv4: " + joined);
            break;
        }
        case IDC_NF_BTN_ADD_WHITE:
        case IDC_NF_BTN_ADD_BLACK: {
            if (!EnsureNetFilterReadyForRules()) break;
            bool isWhite = (id == IDC_NF_BTN_ADD_WHITE);
            std::wstring nameW = WideToTrimmed(GetWndText(g_app.nfEditName));
            std::wstring ipsW = WideToTrimmed(GetWndText(g_app.nfEditIps));

            if (IsUseMasterHelperIpc()) {
                std::wstring target = !nameW.empty() ? nameW : ipsW;
                auto res = MasterHelperSendWebPolicy(isWhite ? 1u : 2u, target);
                LogResult(res);
                if (res.ok) AppendNetHistoryRow(isWhite ? L"MH白名单" : L"MH黑名单", target, 0, L"(由MasterHelper解析)");
                break;
            }

            std::vector<uint32_t> ips;
            std::wstring err;
            if (!ipsW.empty() && !ParseIpv4List(ipsW, ips, tdproto::TDNET_MAX_RULE_IPS, err)) {
                AppendLog(L"[ERR] " + err);
                break;
            }
            auto res = g_app.nfClient.AddRule(isWhite, WideToAnsi(nameW), ips);
            LogResult(res);
            if (res.ok) {
                AppendNetHistoryRow(isWhite ? L"白名单(1)" : L"黑名单(2)",
                                    nameW.empty() ? L"(未命名)" : nameW, ips.size(),
                                    ips.empty() ? L"(空规则)" : ipsW);
            }
            break;
        }
        case IDC_NF_BTN_BLOCK_ALL: {
            if (!EnsureNetFilterReadyForRules()) break;
            if (IsUseMasterHelperIpc()) {
                auto res = MasterHelperSendWebPolicy(1u, L"");
                LogResult(res);
                if (res.ok) AppendNetHistoryRow(L"MH全禁(1)", L"(空白名单)", 0, L"MODE_OPEN empty");
                break;
            }
            LogResult(g_app.nfClient.ClearWhitelist());
            auto res = g_app.nfClient.AddRule(true, " ", {});
            LogResult(res);
            if (res.ok) AppendNetHistoryRow(L"全禁(模式1)", L"(空白名单)", 0, L"ipCount=0");
            break;
        }
        case IDC_NF_BTN_CLR_WHITE:
            LogResult(g_app.nfClient.ClearWhitelist());
            break;
        case IDC_NF_BTN_CLR_BLACK:
            LogResult(g_app.nfClient.ClearBlacklist());
            break;
        case IDC_NF_BTN_DISABLE:
            if (IsUseMasterHelperIpc()) {
                auto res = MasterHelperSendWebPolicy(0u, L"");
                LogResult(res);
                if (res.ok) AppendNetHistoryRow(L"MH放行(0)", L"MODE_ENABLE", 0, L"-");
                break;
            }
            LogResult(g_app.nfClient.DisableFilter());
            break;

        // ---- Tab 3: TDFileFilter ----
        case IDC_FF_BTN_CONNECT:
            LogResult(g_app.ffClient.Connect());
            RefreshStatus();
            break;
        case IDC_FF_BTN_DISCONNECT:
            g_app.ffClient.Disconnect();
            AppendLog(L"已断开 \\TDFileFilterPort。");
            RefreshStatus();
            break;
        case IDC_FF_BTN_DRV2_SET:
            LogResult(g_app.ffClient.SetDriveList(2, WideToAnsi(GetWndText(g_app.ffEditDrv2))));
            break;
        case IDC_FF_BTN_DRV2_OFF:   LogResult(g_app.ffClient.SetDriveMode(2, 0)); break;
        case IDC_FF_BTN_DRV2_ALL:   LogResult(g_app.ffClient.SetDriveMode(2, 1)); break;
        case IDC_FF_BTN_DRV2_RO:    LogResult(g_app.ffClient.SetDriveMode(2, 2)); break;
        case IDC_FF_BTN_DRV2_NOEXE: LogResult(g_app.ffClient.SetDriveMode(2, 3)); break;
        case IDC_FF_BTN_DRV3_SET:
            LogResult(g_app.ffClient.SetDriveList(3, WideToAnsi(GetWndText(g_app.ffEditDrv3))));
            break;
        case IDC_FF_BTN_DRV3_OFF:   LogResult(g_app.ffClient.SetDriveMode(3, 0)); break;
        case IDC_FF_BTN_DRV3_ALL:   LogResult(g_app.ffClient.SetDriveMode(3, 1)); break;
        case IDC_FF_BTN_DRV3_RO:    LogResult(g_app.ffClient.SetDriveMode(3, 2)); break;
        case IDC_FF_BTN_DRV3_NOEXE: LogResult(g_app.ffClient.SetDriveMode(3, 3)); break;

        case IDC_FF_BTN_APP_ON:
            if (!g_app.ffRedirectConfigured) {
                AppendLog(L"[提示] 尚未设置重定向路径 (cmd 4)，拦截 .exe 时 STATUS_REPARSE 可能失败。");
            }
            LogResult(g_app.ffClient.SetAppControlEnabled(true));
            break;
        case IDC_FF_BTN_APP_OFF:
            LogResult(g_app.ffClient.SetAppControlEnabled(false));
            break;
        case IDC_FF_BTN_PICK_REDIR: {
            std::wstring dosPath;
            if (BrowseForFile(g_app.hwndMain, L"可执行文件 (*.exe)\0*.exe\0所有文件 (*.*)\0*.*\0", dosPath)) {
                std::wstring ntPath, err;
                if (DosPathToNtDevicePath(dosPath, ntPath, err)) {
                    SetWindowTextW(g_app.ffEditRedirect, ntPath.c_str());
                    AppendLog(L"[OK] 已转换为 NT 路径: " + ntPath);
                } else {
                    SetWindowTextW(g_app.ffEditRedirect, dosPath.c_str());
                    AppendLog(L"[WARN] NT 路径转换失败: " + err);
                }
            }
            break;
        }
        case IDC_FF_BTN_SET_REDIR: {
            auto res = g_app.ffClient.SetRedirectPath(WideToTrimmed(GetWndText(g_app.ffEditRedirect)));
            LogResult(res);
            if (res.ok) g_app.ffRedirectConfigured = true;
            break;
        }
        case IDC_FF_BTN_PICK_FILE: {
            std::wstring filePath;
            if (BrowseForFile(g_app.hwndMain, L"可执行文件 (*.exe)\0*.exe\0所有文件 (*.*)\0*.*\0", filePath)) {
                uint32_t checksum = 0;
                std::wstring err;
                if (ComputeTDFileChecksum(filePath, checksum, err)) {
                    wchar_t hexBuf[32];
                    swprintf(hexBuf, 32, L"0x%08X", checksum);
                    SetWindowTextW(g_app.ffEditChecksum, hexBuf);
                    SetWindowTextW(g_app.ffEditPath, filePath.c_str());
                    SendMessageW(g_app.ffCmbMatch, CB_SETCURSEL, static_cast<WPARAM>(AppMatchType::Checksum), 0);
                    AppendLog(L"[OK] 计算校验和 " + std::wstring(hexBuf) + L" <- " + filePath);
                } else {
                    AppendLog(L"[ERR] " + err);
                }
            }
            break;
        }
        case IDC_FF_BTN_ADD_RULE: {
            int actIdx = static_cast<int>(SendMessageW(g_app.ffCmbAction, CB_GETCURSEL, 0, 0));
            int matchIdx = static_cast<int>(SendMessageW(g_app.ffCmbMatch, CB_GETCURSEL, 0, 0));
            if (actIdx < 0) actIdx = 0;
            if (matchIdx < 0) matchIdx = 0;

            AppRuleDraft draft{};
            draft.allow = (actIdx == 1);
            draft.matchType = static_cast<AppMatchType>(matchIdx);
            draft.path = WideToTrimmed(GetWndText(g_app.ffEditPath));

            if (draft.matchType == AppMatchType::Checksum) {
                std::wstring csText = WideToTrimmed(GetWndText(g_app.ffEditChecksum));
                draft.checksum = static_cast<uint32_t>(wcstoul(csText.c_str(), nullptr, 0));
            } else if (draft.matchType == AppMatchType::MatchAll) {
                draft.path.clear();
            } else if (draft.path.empty()) {
                AppendLog(L"[ERR] 路径/文件名匹配规则不能为空。");
                break;
            }

            g_app.fileRules.push_back(draft);
            RebuildFileRuleList();
            AppendLog(L"已添加规则到待下发列表（当前共 " + std::to_wstring(g_app.fileRules.size()) + L" 条）。");
            break;
        }
        case IDC_FF_BTN_DEL_RULE: {
            int sel = ListView_GetNextItem(g_app.ffListRules, -1, LVNI_SELECTED);
            if (sel >= 0 && static_cast<size_t>(sel) < g_app.fileRules.size()) {
                g_app.fileRules.erase(g_app.fileRules.begin() + sel);
                RebuildFileRuleList();
            }
            break;
        }
        case IDC_FF_BTN_CLR_LIST:
            g_app.fileRules.clear();
            RebuildFileRuleList();
            AppendLog(L"已清空本地待下发规则列表。");
            break;
        case IDC_FF_BTN_PUSH_RULES:
            LogResult(g_app.ffClient.SetAppRules(g_app.fileRules));
            break;
        case IDC_FF_BTN_CLR_DRV_RUL:
            LogResult(g_app.ffClient.ClearAppRulesEmptyTable());
            break;

        default:
            break;
    }
}

// ============================================================================
// Window Procedures
// ============================================================================
LRESULT CALLBACK PageWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_COMMAND:
        case WM_NOTIFY:
            return SendMessageW(g_app.hwndMain, msg, wParam, lParam);

        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkMode(hdc, TRANSPARENT);
            return reinterpret_cast<LRESULT>(g_app.hTabBrush);
        }

        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_app.hwndMain = hwnd;
            g_app.hTabBrush = GetSysColorBrush(COLOR_WINDOW);

            g_app.hFont = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                      CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
            g_app.hFontBold = CreateFontW(-12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                          CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
            g_app.hFontMono = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                          CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");

            // Header status box
            MakeCtrl(L"BUTTON", L"驱动服务与权限状态", BS_GROUPBOX, 0,
                     12, 8, 900, 62, hwnd, 0, g_app.hFontBold);

            bool admin = IsRunningAsAdmin();
            g_app.lblPriv = MakeCtrl(L"STATIC", admin ? L"权限: 管理员" : L"权限: 普通用户",
                                     SS_LEFT, 0, 24, 34, 96, 20, hwnd, 0, g_app.hFontBold);
            g_app.lblSvcKB = MakeCtrl(L"STATIC", L"TDKeybd: -", SS_LEFT, 0, 126, 34, 178, 20, hwnd, 0);
            g_app.lblSvcNF = MakeCtrl(L"STATIC", L"TDNetFilter: -", SS_LEFT, 0, 312, 34, 190, 20, hwnd, 0);
            g_app.lblSvcFF = MakeCtrl(L"STATIC", L"TDFileFilter: -", SS_LEFT, 0, 510, 34, 196, 20, hwnd, 0);
            g_app.btnElevate = MakeCtrl(L"BUTTON", L"以管理员重启", BS_PUSHBUTTON, 0, 712, 28, 98, 28, hwnd, IDC_BTN_ELEVATE);
            EnableWindow(g_app.btnElevate, !admin);
            MakeCtrl(L"BUTTON", L"刷新状态", BS_PUSHBUTTON, 0, 816, 28, 84, 28, hwnd, IDC_BTN_REFRESH_STATUS);

            // Tab control
            g_app.hwndTab = CreateWindowExW(0, WC_TABCONTROLW, L"",
                                            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                                            12, 78, 900, 462, hwnd,
                                            reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_TAB_MAIN)),
                                            g_app.hInst, nullptr);
            SetFont(g_app.hwndTab, g_app.hFont);

            const wchar_t* tabTitles[4] = {
                L"驱动服务管理 (安装/启停)",
                L"键盘过滤 (TDKeybd.sys)",
                L"网络过滤 (TDNetFilter.sys)",
                L"文件过滤 (TDFileFilter.sys)"
            };
            for (int i = 0; i < 4; ++i) {
                TCITEMW tie{};
                tie.mask = TCIF_TEXT;
                tie.pszText = const_cast<wchar_t*>(tabTitles[i]);
                TabCtrl_InsertItem(g_app.hwndTab, i, &tie);
            }

            RECT tabRc{};
            GetClientRect(g_app.hwndTab, &tabRc);
            TabCtrl_AdjustRect(g_app.hwndTab, FALSE, &tabRc);
            MapWindowPoints(g_app.hwndTab, hwnd, reinterpret_cast<POINT*>(&tabRc), 2);
            int px = tabRc.left;
            int py = tabRc.top;
            int pw = tabRc.right - tabRc.left;
            int ph = tabRc.bottom - tabRc.top;

            for (int i = 0; i < 4; ++i) {
                g_app.pages[i] = CreateWindowExW(0, PAGE_CLASS_NAME, L"",
                                                 WS_CHILD | WS_CLIPSIBLINGS,
                                                 px, py, pw, ph, hwnd, nullptr, g_app.hInst, nullptr);
            }

            BuildServicePage(g_app.pages[0]);
            BuildKeybdPage(g_app.pages[1]);
            BuildNetFilterPage(g_app.pages[2]);
            BuildFileFilterPage(g_app.pages[3]);

            // Default TDNetFilter PID = current process & auto-fill local IPv4s
            WSADATA wsa{};
            g_app.wsaReady = (WSAStartup(MAKEWORD(2, 2), &wsa) == 0);
            wchar_t pidBuf[32];
            swprintf(pidBuf, 32, L"%lu", static_cast<unsigned long>(GetCurrentProcessId()));
            SetWindowTextW(g_app.nfEditPid, pidBuf);
            PopulateLocalBypassIps();

            ShowTabPage(0);

            // Bottom log panel
            MakeCtrl(L"STATIC", L"操作日志:", SS_LEFT, 0, 14, 548, 80, 20, hwnd, 0, g_app.hFontBold);
            MakeCtrl(L"BUTTON", L"清空日志", BS_PUSHBUTTON, 0, 822, 544, 90, 24, hwnd, IDC_BTN_CLEAR_LOG);
            g_app.editLog = MakeCtrl(L"EDIT", L"",
                                     ES_LEFT | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                                     WS_EX_CLIENTEDGE, 12, 572, 900, 118, hwnd, IDC_EDIT_LOG, g_app.hFontMono);

            SetTimer(hwnd, TIMER_STATUS_ID, 1000, nullptr);
            RefreshStatus();
            AppendLog(L"TDDriverController v2 已启动（已兼容 MasterHelper.exe / StudentMain.exe 协议细节）。");
            if (!admin) {
                AppendLog(L"[提示] 当前非管理员权限，安装/启动驱动或打开设备句柄前请先点击「以管理员重启」。");
            }
            return 0;
        }

        case WM_TIMER:
            if (wParam == TIMER_STATUS_ID && g_app.blockServer.IsRunning()) {
                UpdateBlockServerLabel();
            }
            return 0;

        case WM_NOTIFY: {
            auto* hdr = reinterpret_cast<NMHDR*>(lParam);
            if (hdr && hdr->idFrom == IDC_TAB_MAIN && hdr->code == TCN_SELCHANGE) {
                int sel = TabCtrl_GetCurSel(g_app.hwndTab);
                ShowTabPage(sel);
            }
            return 0;
        }

        case WM_COMMAND: {
            WORD id = LOWORD(wParam);
            HandleCommand(id);
            return 0;
        }

        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkMode(hdc, TRANSPARENT);
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
        }

        case WM_DESTROY: {
            KillTimer(hwnd, TIMER_STATUS_ID);
            g_app.blockServer.Stop();
            g_app.kbClient.Disconnect();
            g_app.nfClient.Disconnect();
            g_app.ffClient.Disconnect();
            if (g_app.wsaReady) {
                WSACleanup();
                g_app.wsaReady = false;
            }
            if (g_app.hFont) DeleteObject(g_app.hFont);
            if (g_app.hFontBold) DeleteObject(g_app.hFontBold);
            if (g_app.hFontMono) DeleteObject(g_app.hFontMono);
            PostQuitMessage(0);
            return 0;
        }

        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
    g_app.hInst = hInstance;

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    WNDCLASSEXW pageWc{};
    pageWc.cbSize = sizeof(pageWc);
    pageWc.lpfnWndProc = PageWndProc;
    pageWc.hInstance = hInstance;
    pageWc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    pageWc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    pageWc.lpszClassName = PAGE_CLASS_NAME;
    RegisterClassExW(&pageWc);

    WNDCLASSEXW mainWc{};
    mainWc.cbSize = sizeof(mainWc);
    mainWc.lpfnWndProc = MainWndProc;
    mainWc.hInstance = hInstance;
    mainWc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    mainWc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    mainWc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    mainWc.lpszClassName = MAIN_CLASS_NAME;
    if (!RegisterClassExW(&mainWc)) {
        return 1;
    }

    RECT wr{0, 0, 924, 702};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRectEx(&wr, style, FALSE, 0);

    HWND hwnd = CreateWindowExW(0, MAIN_CLASS_NAME,
                                L"TDnetCtrl 内核驱动控制器 v2 (TDKeybd / TDNetFilter / TDFileFilter)",
                                style, CW_USEDEFAULT, CW_USEDEFAULT,
                                wr.right - wr.left, wr.bottom - wr.top,
                                nullptr, nullptr, hInstance, nullptr);
    if (!hwnd) {
        return 1;
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}
