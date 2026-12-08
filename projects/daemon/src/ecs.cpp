#include "ecs.hpp"
#include <switchu/smi_protocol.hpp>
#include <switchu/file_log.hpp>

#include <switch/services/fsldr.h>
#include <switch/services/lr.h>

#include <stratosphere.hpp>
#include <stratosphere/fssrv/interface_adapters/fssrv_filesystem_interface_adapter.hpp>

#include <atomic>
#include <memory>
#include <mutex>
#ifdef CARDSNX_LITE
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <string>
#include <vector>
#include <sys/stat.h>
#endif

namespace ams::os {
    void Initialize();
}

namespace switchu::daemon {

namespace {

struct EcsServerOptions {
    static constexpr size_t PointerBufferSize = 0x800;
    static constexpr size_t MaxDomains = 0x40;
    static constexpr size_t MaxDomainObjects = 0x100;
    static constexpr bool CanDeferInvokeRequest = false;
    static constexpr bool CanManageMitmServers = false;
};

using EcsServerManager = ::ams::sf::hipc::ServerManager<0, EcsServerOptions, 8>;

constexpr size_t kAmsHeapSize = 2 * 1024 * 1024;
constexpr size_t kManagerThreadStackSize = 0x8000;
constexpr s32 kManagerThreadPriority = 10;

alignas(::ams::os::MemoryPageSize) uint8_t g_amsHeap[kAmsHeapSize] = {};
alignas(::ams::os::ThreadStackAlignment) uint8_t g_managerThreadStack[kManagerThreadStackSize] = {};

EcsServerManager g_manager;
::ams::os::ThreadType g_managerThread = {};
std::once_flag g_runtimeOnce;
std::atomic<bool> g_allocatorReady{false};
std::atomic<bool> g_runtimeReady{false};

void managerThreadEntry(void*) {
    switchu::FileLog::log("[ecs] stratosphere manager thread started");
    g_manager.LoopProcess();
    switchu::FileLog::log("[ecs] stratosphere manager thread exiting");
}

Result initializeRuntime() {
    Result rc = 0;
    std::call_once(g_runtimeOnce, [&] {
        initializeExternalContentAllocator();

        auto amsRc = ::ams::os::CreateThread(&g_managerThread, managerThreadEntry, nullptr,
                                             g_managerThreadStack, sizeof(g_managerThreadStack),
                                             kManagerThreadPriority);
        rc = amsRc.GetValue();
        if (R_FAILED(rc)) {
            switchu::FileLog::log("[ecs] stratosphere CreateThread FAIL: 0x%X", rc);
            return;
        }

        ::ams::os::StartThread(&g_managerThread);
        g_runtimeReady.store(true);
        switchu::FileLog::log("[ecs] stratosphere runtime ready");
    });

    return g_runtimeReady.load() ? 0 : rc;
}

Result ldrAtmosRegisterExternalCode(uint64_t program_id, Handle* out_h) {
    return serviceDispatchIn(ldrShellGetServiceSession(),
        smi::kLdrAtmosRegisterExternalCode, program_id,
        .out_handle_attrs = { SfOutHandleAttr_HipcMove },
        .out_handles = out_h,
    );
}

Result ldrAtmosUnregisterExternalCode(uint64_t program_id) {
    return serviceDispatchIn(ldrShellGetServiceSession(),
        smi::kLdrAtmosUnregisterExternalCode, program_id);
}

}

void initializeExternalContentAllocator() {
    bool expected = false;
    if (g_allocatorReady.compare_exchange_strong(expected, true)) {
        ::ams::init::InitializeAllocator(g_amsHeap, sizeof(g_amsHeap));
        ::ams::os::Initialize();
        ::ams::os::SetThreadNamePointer(::ams::os::GetCurrentThread(), "SwitchU.daemon.Main");
    }
}

static Result serveExternalContent(uint64_t programId, std::shared_ptr<::ams::fs::fsa::IFileSystem> fs) {
    Result rc = initializeRuntime();
    if (R_FAILED(rc))
        return rc;

    Handle handle = INVALID_HANDLE;
    rc = ldrAtmosRegisterExternalCode(programId, &handle);
    if (R_FAILED(rc))
        return rc;

    auto object = ::ams::sf::CreateSharedObjectEmplaced<
        ::ams::fssrv::sf::IFileSystem,
        ::ams::fssrv::impl::FileSystemInterfaceAdapter>(std::move(fs), false);
    const auto result = g_manager.RegisterSession(handle, ::ams::sf::cmif::ServiceObjectHolder(std::move(object)));
    if (result.IsFailure()) {
        ldrAtmosUnregisterExternalCode(programId);
        svcCloseHandle(handle);
    }
    return result.GetValue();
}

#ifdef CARDSNX_LITE
// Lite: the HOME menu's code, read from the SD card once at start and served from memory after
// that. Every HOME press used to make the loader read the menu's code from the SD card through
// this process; with a game or port reading the card hard at the same moment (a loading screen),
// that read could stall the loader, and with it the whole console.
namespace {
constexpr size_t kMenuImageMax = 48u << 20;
alignas(0x1000) uint8_t g_menuImage[kMenuImageMax];
size_t g_menuImageSize = 0;
bool g_menuImageTried = false;
std::string g_menuImageDir;

bool buildMenuImage(const char* exefs_path) {
    const std::string dir = std::string("sdmc:") + exefs_path;
    std::vector<std::string> names;
    std::vector<size_t> sizes;
    DIR* d = opendir(dir.c_str());
    if (!d) return false;
    while (dirent* ent = readdir(d)) {
        if (ent->d_name[0] == '.') continue;
        struct stat st{};
        const std::string file = dir + "/" + ent->d_name;
        if (stat(file.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) continue;
        names.emplace_back(ent->d_name);
        sizes.push_back(static_cast<size_t>(st.st_size));
    }
    closedir(d);
    if (names.empty()) return false;

    // PFS0: header, entries, the names, then the files (offsets from the end of the names).
    struct Header { char magic[4]; s32 count; u32 namesSize; u32 reserved; };
    struct Entry { u64 offset; u64 size; u32 nameOffset; u32 reserved; };
    static_assert(sizeof(Header) == 0x10 && sizeof(Entry) == 0x18);
    size_t namesSize = 0;
    for (const auto& n : names) namesSize += n.size() + 1;
    const size_t metaRaw = sizeof(Header) + names.size() * sizeof(Entry) + namesSize;
    const size_t meta = (metaRaw + 0x1F) & ~size_t(0x1F);
    namesSize += meta - metaRaw; // (padded with zeros so the files start 0x20-aligned)
    size_t total = meta;
    for (size_t s : sizes) total += (s + 0x1F) & ~size_t(0x1F);
    if (total > kMenuImageMax) {
        switchu::FileLog::log("[ecs] menu code is %zu bytes, more than %zu: read from the SD card", total, kMenuImageMax);
        return false;
    }

    std::memset(g_menuImage, 0, meta);
    auto* header = reinterpret_cast<Header*>(g_menuImage);
    std::memcpy(header->magic, "PFS0", 4);
    header->count = static_cast<s32>(names.size());
    header->namesSize = static_cast<u32>(namesSize);
    auto* entries = reinterpret_cast<Entry*>(g_menuImage + sizeof(Header));
    char* nameTable = reinterpret_cast<char*>(entries + names.size());
    size_t nameAt = 0, dataAt = 0;
    for (size_t i = 0; i < names.size(); ++i) {
        entries[i].offset = dataAt;
        entries[i].size = sizes[i];
        entries[i].nameOffset = static_cast<u32>(nameAt);
        std::memcpy(nameTable + nameAt, names[i].c_str(), names[i].size() + 1);
        nameAt += names[i].size() + 1;
        FILE* f = std::fopen((dir + "/" + names[i]).c_str(), "rb");
        if (!f) return false;
        const size_t got = std::fread(g_menuImage + meta + dataAt, 1, sizes[i], f);
        std::fclose(f);
        if (got != sizes[i]) return false;
        dataAt += (sizes[i] + 0x1F) & ~size_t(0x1F);
    }
    g_menuImageSize = total;
    g_menuImageDir = exefs_path;
    switchu::FileLog::log("[ecs] menu code kept in memory: %zu files, %zu bytes", names.size(), total);
    return true;
}
}
#endif

Result registerExternalContent(uint64_t program_id, const char* exefs_path) {
    Result rc = initializeRuntime(); // initialize the allocator before making filesystem objects
    if (R_FAILED(rc))
        return rc;

#ifdef CARDSNX_LITE
    if (program_id == smi::kMenuTakeoverProgramId) {
        if (!g_menuImageTried) {
            g_menuImageTried = true;
            if (!buildMenuImage(exefs_path)) g_menuImageSize = 0;
        }
        if (g_menuImageSize != 0 && g_menuImageDir == exefs_path) {
            auto storage = std::make_shared<::ams::fs::MemoryStorage>(g_menuImage, static_cast<s64>(g_menuImageSize));
            auto pfs = std::make_shared<::ams::fssystem::PartitionFileSystem>();
            const auto result = pfs->Initialize(std::shared_ptr<::ams::fs::IStorage>(std::move(storage)));
            if (result.IsSuccess())
                return serveExternalContent(program_id, std::move(pfs));
            switchu::FileLog::log("[ecs] menu code in memory unusable (0x%X): read from the SD card", result.GetValue());
            g_menuImageSize = 0;
        }
    }
#endif

    FsFileSystem sd{};
    rc = fsOpenSdCardFileSystem(&sd);
    if (R_FAILED(rc))
        return rc;

    auto remote = std::make_shared<::ams::fs::RemoteFileSystem>(sd);
    auto subdir = std::make_shared<::ams::fssystem::SubDirectoryFileSystem>(std::move(remote));
    ::ams::fs::Path path;
    auto result = path.Initialize(exefs_path, std::strlen(exefs_path));
    if (result.IsSuccess())
        result = path.Normalize(::ams::fs::PathFlags{});
    if (result.IsSuccess())
        result = subdir->Initialize(path);
    if (result.IsFailure())
        return result.GetValue();
    return serveExternalContent(program_id, std::move(subdir));
}

Result registerSystemAppletCode(uint64_t programId) {
    Result rc = initializeRuntime();
    if (R_FAILED(rc))
        return rc;
    rc = lrInitialize();
    if (R_FAILED(rc))
        return rc;

    constexpr auto storage = NcmStorageId_BuiltInSystem;
    char path[FS_MAX_PATH]{};
    LrLocationResolver resolver{};
    rc = lrOpenLocationResolver(storage, &resolver);
    if (R_SUCCEEDED(rc)) {
        rc = lrLrResolveProgramPath(&resolver, programId, path);
        serviceClose(&resolver.s);
    }
    lrExit();
    if (R_FAILED(rc))
        return rc;

    rc = fsldrInitialize();
    if (R_FAILED(rc))
        return rc;
    FsFileSystem code{};
    FsCodeInfo info{};
    rc = fsldrOpenCodeFileSystem(&info, programId, storage, path, FsContentAttributes_None, &code);
    fsldrExit();
    if (R_FAILED(rc))
        return rc;
    return serveExternalContent(programId, std::make_shared<::ams::fs::RemoteFileSystem>(code));
}

Result unregisterExternalContent(uint64_t program_id) {
    Result rc = ldrAtmosUnregisterExternalCode(program_id);
    if (R_FAILED(rc))
        switchu::FileLog::log("[ecs] Unregister FAIL: 0x%X", rc);
    else
        switchu::FileLog::log("[ecs] unregistered 0x%016lX", program_id);
    return rc;
}

}
