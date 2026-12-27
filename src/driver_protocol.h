#pragma once

#include <cstdint>
#include <cstddef>

namespace tdproto {

// ============================================================================
// TDKeybd.sys  (WDM PnP Keyboard Filter)
// ============================================================================
constexpr const wchar_t* DEVICE_TDKEYBD = L"\\\\.\\TDKeybd";
constexpr const wchar_t* SERVICE_TDKEYBD = L"TDKeybd";

// CTL_CODE(FILE_DEVICE_UNKNOWN (0x22), 0x0, METHOD_BUFFERED (0), FILE_ANY_ACCESS (0))
// Input: 1-byte uint8_t (non-zero = block Ctrl+Alt+Del, 0 = allow).
// IMPORTANT: Always pass InputBufferLength >= 1 and non-null SystemBuffer.
constexpr uint32_t IOCTL_TDKEYBD_SET_CAD_BLOCK = 0x00220000;

// ============================================================================
// TDNetFilter.sys  (WFP ALE_CONNECT_REDIRECT_V4 Callout)
// ============================================================================
constexpr const wchar_t* DEVICE_TDNETFILTER = L"\\\\.\\tdnetfilter";
constexpr const wchar_t* SERVICE_TDNETFILTER = L"TDNetFilter";

// CTL_CODE(FILE_DEVICE_NETWORK (0x12), func, METHOD_BUFFERED (0), FILE_ANY_ACCESS (0))
constexpr uint32_t IOCTL_TDNET_SET_CONFIG      = 0x00120004;
constexpr uint32_t IOCTL_TDNET_ADD_WHITELIST   = 0x00120008;
constexpr uint32_t IOCTL_TDNET_ADD_BLACKLIST   = 0x0012000C;
constexpr uint32_t IOCTL_TDNET_CLEAR_WHITELIST = 0x00120010;
constexpr uint32_t IOCTL_TDNET_CLEAR_BLACKLIST = 0x00120014;
constexpr uint32_t IOCTL_TDNET_DISABLE         = 0x00120018;

constexpr size_t TDNET_MAX_BYPASS_IPS = 128;
constexpr size_t TDNET_MAX_RULE_IPS   = 20;
constexpr size_t TDNET_MAX_RULE_NAME  = 0x44; // 68 bytes including NUL terminator
constexpr size_t TDNET_MAX_RULES      = 50;
constexpr uint16_t TDNET_DEFAULT_REDIRECT_PORT = 53176; // 0xCFB8 (verified from MasterHelper.exe)

// MasterHelper.exe IPC named kernel objects (NULL DACL)
constexpr const wchar_t* MH_SHM_WEBPOLICY       = L"Global\\WebPolicy Share Memory In MasterHelper.exe";
constexpr const wchar_t* MH_EVT_WEB_CONFIG      = L"Global\\TopDomain WebPolicy Config Event";
constexpr const wchar_t* MH_EVT_WEB_CONFIG_DONE = L"Global\\TopDomain WebPolicy Config SetFinished Event";
constexpr const wchar_t* MH_EVT_WEB_APPLY       = L"Global\\TopDomain WebPolicy ApplyPolicy Event";

#pragma pack(push, 1)

struct TDNetConfig {
    uint32_t bypassIps[TDNET_MAX_BYPASS_IPS]; // network byte order
    uint16_t redirectPort;                    // host byte order
    uint16_t padding;
    uint32_t proxyPid;
};
static_assert(sizeof(TDNetConfig) == 0x208, "TDNetConfig must be 0x208 bytes");

struct TDNetRuleEntry {
    char     name[TDNET_MAX_RULE_NAME];       // NUL-terminated ANSI string
    uint32_t ipList[TDNET_MAX_RULE_IPS];      // network byte order
    int32_t  ipCount;                         // valid entries in ipList (1..20)
};
static_assert(sizeof(TDNetRuleEntry) == 0x98, "TDNetRuleEntry must be 0x98 bytes");

// ============================================================================
// TDFileFilter.sys  (File System Minifilter)
// ============================================================================
constexpr const wchar_t* PORT_TDFILEFILTER    = L"\\TDFileFilterPort";
constexpr const wchar_t* SERVICE_TDFILEFILTER = L"TDFileFilter";

enum TDFileCommand : int32_t {
    CMD_APP_DISABLE           = 1,
    CMD_APP_ENABLE            = 2,
    CMD_APP_DISABLE_ALT       = 3,
    CMD_APP_SET_REDIRECT_PATH = 4,
    CMD_APP_SET_RULES         = 5,

    CMD_DRV2_SET_LIST         = 7,
    CMD_DRV2_DISABLE          = 8,
    CMD_DRV2_BLOCK_ALL        = 9,
    CMD_DRV2_BLOCK_EXE        = 10,
    CMD_DRV2_READ_ONLY        = 11,

    CMD_DRV3_SET_LIST         = 12,
    CMD_DRV3_DISABLE          = 13,
    CMD_DRV3_BLOCK_ALL        = 14,
    CMD_DRV3_BLOCK_EXE        = 15,
    CMD_DRV3_READ_ONLY        = 16,
};

struct TDFilePortMsg {
    int32_t  commandId;
    int32_t  reserved;
    uint64_t dataPtr; // raw user-mode pointer expected by driver
};
static_assert(sizeof(TDFilePortMsg) == 16, "TDFilePortMsg must be 16 bytes on x64");

struct TDAppRuleItem {
    uint32_t flags;
    uint32_t checksum;
    uint32_t stringOffset; // byte offset relative to start of TDAppRuleTableHeader
};
static_assert(sizeof(TDAppRuleItem) == 12, "TDAppRuleItem must be 12 bytes");

struct TDAppRuleTableHeader {
    uint32_t totalSize;
    uint32_t ruleCount;
    // Followed by TDAppRuleItem items[ruleCount] and NUL-terminated ANSI strings
};
static_assert(sizeof(TDAppRuleTableHeader) == 8, "TDAppRuleTableHeader must be 8 bytes");

#pragma pack(pop)

// Rule flags used in TDAppRuleItem::flags
constexpr uint32_t RULE_FLAG_ENABLED        = 0x80000000u;
constexpr uint32_t RULE_FLAG_ALLOW          = 0x00000001u; // 0 = block, 1 = allow
constexpr uint32_t RULE_FLAG_MATCH_ALL      = 0x00000002u;
constexpr uint32_t RULE_FLAG_MATCH_CHECKSUM = 0x00000004u;
constexpr uint32_t RULE_FLAG_MATCH_PATH     = 0x00000008u;

constexpr uint32_t RULE_PATH_MODE_MASK      = 0x00000300u;
constexpr uint32_t RULE_PATH_BASENAME       = 0x00000000u;
constexpr uint32_t RULE_PATH_FULLPATH       = 0x00000100u;
constexpr uint32_t RULE_PATH_DIR_DIRECT     = 0x00000200u;
constexpr uint32_t RULE_PATH_DIR_RECURSIVE  = 0x00000300u;

constexpr size_t TDFILE_MAX_REDIRECT_CHARS  = 129; // driver allocates (len_bytes + 2), max 0x82 wchars
constexpr size_t TDFILE_MAX_DRIVE_LETTERS   = 26;  // driver buffer is 0x104 bytes; keep strictly bounded
constexpr size_t TDFILE_CHECKSUM_READ_LIMIT = 0x800; // 2048 bytes

} // namespace tdproto
