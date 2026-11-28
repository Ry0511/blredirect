#include "blredirect/helpers.h"

#include "blcore/blcore.h"
#include "blcore/engine/engine.h"
#include "blcore/ue3/fstring.h"
#include "blcore/ue3/uobject/uclass.h"
#include "blcore/ue3/uobject/uobject.h"
#include "blcore/util/common.h"
#include "blcore/util/logging.h"
#include "blcore/util/sigscan.h"
#include "blredirect/types.h"

#include <libhat.hpp>

#include <bit>
#include <fstream>
#include <string>
#include <unordered_map>

namespace blredirect {

namespace engine = blcore::engine;
namespace sigscan = blcore::sigscan;
namespace ue3 = blcore::ue3;

////////////////////////////////////////////////////////////////////////////////
// | SHARED |
////////////////////////////////////////////////////////////////////////////////

namespace {

using IndexToObjectFn = ue3::UObject*(__thiscall*)(ULinker * self, int32_t index);

// clang-format off

using GetExportPathNameFn = ue3::FString*(__thiscall*)(
    ULinker* self,
    ue3::FString* out,
    int32_t index,
    const wchar_t* fake_root,
    uint32_t resolve_forced_exports
);

// clang-format on

IndexToObjectFn _fn_index_to_object{nullptr};
GetExportPathNameFn _fn_get_export_path_name{nullptr};
FPackageFileCache** _gpackage_file_cache{nullptr};

// NOLINTNEXTLINE(*-throwing-static-initialization)
std::unordered_map<uint64_t, bool> _mod_packages;

////////////////////////////////////////////////////////////////////////////////
// | HELPERS |
////////////////////////////////////////////////////////////////////////////////

std::wstring export_path_name(ULinker* linker, int32_t index) {
    ue3::FString path{};
    _fn_get_export_path_name(linker, &path, index, nullptr, 1);
    return std::wstring{path.view()};
}

std::wstring find_package_file(const std::wstring& package) {
    ue3::FString filename{};
    FPackageFileCache* cache = *_gpackage_file_cache;
    const uint32_t found = cache->FindPackageFile(package.c_str(), nullptr, &filename, nullptr);
    return (found != 0) ? std::wstring{filename.view()} : std::wstring{};
}

bool is_saved_uncooked(const std::wstring& file) {
    constexpr uint32_t PKG_Cooked{0x8};

    // the summary layout: https://eliotvu.com/page/unreal-package-file-format
    std::ifstream stream{file, std::ios::binary};
    int32_t folder_name_length{0};
    uint32_t package_flags{0};

    stream.seekg(12);
    stream.read(reinterpret_cast<char*>(&folder_name_length), sizeof(folder_name_length));
    stream.seekg(
        (folder_name_length >= 0) ? folder_name_length : -folder_name_length * 2,
        std::ios::cur
    );
    stream.read(reinterpret_cast<char*>(&package_flags), sizeof(package_flags));

    return stream.good() && (package_flags & PKG_Cooked) == 0;
}

}  // namespace

////////////////////////////////////////////////////////////////////////////////
// | PUBLIC API |
////////////////////////////////////////////////////////////////////////////////

bool find_helpers() {
    // UObject* ULinkerLoad::IndexToObject(PACKAGE_INDEX Index)
    constexpr auto INDEX_TO_OBJECT_SIG = hat::compile_signature<
        " 6A FF"                    // push -1
        " 68 ?? ?? ?? ??"           // push handler
        " 64 A1 00 00 00 00"        // mov eax, fs:[0]
        " 50"                       // push eax
        " 83 EC 10"                 // sub esp, 0x10
        " 55 56 57"                 // push ebp; push esi; push edi
        " A1 ?? ?? ?? ??"           // mov eax, [security_cookie]
        " 33 C4"                    // xor eax, esp
        " 50"                       // push eax
        " 8D 44 24 20"              // lea eax, [esp + 0x20]
        " 64 A3 00 00 00 00"        // mov fs:[0], eax
        " 8B E9"                    // mov ebp, ecx (this)
        " 8B 44 24 30"              // mov eax, [esp + 0x30] (Index)
        " C7 44 24 10 00 00 00 00"  // mov [esp + 0x10], 0
        " 85 C0"                    // test eax, eax
        " 0F 8E"                    // jle imports
        >();

    // FString ULinker::GetExportPathName
    constexpr auto GET_EXPORT_PATH_NAME_SIG = hat::compile_signature<
        " 6A FF"                 // push -1
        " 68 ?? ?? ?? ??"        // push handler
        " 64 A1 00 00 00 00"     // mov eax, fs:[0]
        " 50"                    // push eax
        " 81 EC E0 00 00 00"     // sub esp, 0xe0
        " 53 55 56 57"           // push ebx; push ebp; push esi; push edi
        " A1 ?? ?? ?? ??"        // mov eax, [security_cookie]
        " 33 C4"                 // xor eax, esp
        " 50"                    // push eax
        " 8D 84 24 F4 00 00 00"  // lea eax, [esp + 0xf4]
        " 64 A3 00 00 00 00"     // mov fs:[0], eax
        " 89 4C 24 24"           // mov [esp + 0x24], ecx (this)
        " 33 FF"                 // xor edi, edi
        " 89 7C 24 14"           // mov [esp + 0x14], edi
        " 89 7C 24 18"           // mov [esp + 0x18], edi
        " 89 7C 24 1C"           // mov [esp + 0x1c], edi
        >();

    constexpr auto GPACKAGE_FILE_CACHE_SIG = hat::compile_signature<
        " 8B 0D ?? ?? ?? ??"  // mov ecx, [GPackageFileCache] <-
        " 8B 11"              // mov edx, [ecx]
        " 6A 00"              // push 0 (Language)
        " 8D 75 CC"           // lea esi, [ebp - 0x34] (OutFileName)
        " 56"                 // push esi
        " 8B 75 DC"           // mov esi, [ebp - 0x24] (Guid)
        " 56"                 // push esi
        " 50"                 // push eax (Name)
        " 8B 42 08"           // mov eax, [edx + 8] (FindPackageFile)
        " FF D0"              // call eax
        >();

    _fn_index_to_object = reinterpret_cast<IndexToObjectFn>(
        sigscan::find("ULinkerLoad::IndexToObject", INDEX_TO_OBJECT_SIG)
    );
    _fn_get_export_path_name = reinterpret_cast<GetExportPathNameFn>(
        sigscan::find("ULinker::GetExportPathName", GET_EXPORT_PATH_NAME_SIG)
    );
    _gpackage_file_cache = sigscan::find_global<FPackageFileCache*>(
        "GPackageFileCache",
        GPACKAGE_FILE_CACHE_SIG,
        2
    );

    return _fn_index_to_object != nullptr
           && _fn_get_export_path_name != nullptr
           && _gpackage_file_cache != nullptr
           && engine::static_load_object_address() != nullptr
           && engine::gmalloc().data() != nullptr;
}

// redirecting every forced export runs the game out of memory, so only packages saved uncooked
// (edited) count as mods
bool is_mod_package(ULinker* linker, const FObjectExport& exp) {
    int32_t top = exp.OuterIndex;
    while (linker->ExportMap().at(top - 1).OuterIndex > 0) {
        top = linker->ExportMap().at(top - 1).OuterIndex;
    }

    const FObjectExport& package = linker->ExportMap().at(top - 1);
    if (package.OuterIndex != 0) {
        return false;
    }

    auto [it, inserted] = _mod_packages.try_emplace(std::bit_cast<uint64_t>(package.ObjectName));
    if (!inserted) {
        return it->second;
    }

    const std::wstring name = export_path_name(linker, top - 1);
    const std::wstring file = find_package_file(name);
    it->second = is_saved_uncooked(file);
    if (it->second) {
        BLCORE_INFO(
            "{} is a mod package, redirecting to: {}",
            blcore::util::narrow(name),
            blcore::util::narrow(file)
        );
    }
    return it->second;
}

bool is_cooked_copy(ULinker* linker, const FObjectExport& exp) {
    if (linker->ExportMap().at(exp.OuterIndex - 1).OuterIndex == 0) {
        return false;
    }

    ue3::UObject* group = _fn_index_to_object(linker, exp.OuterIndex);
    if (group == nullptr) {
        return true;
    }

    auto* group_linker = reinterpret_cast<ULinker*>(group->Linker());
    return group_linker != nullptr && !engine::is_parent(group, group_linker->LinkerRoot());
}

ue3::UObject* load_from_package(ULinker* linker, int32_t index, const FObjectExport& exp) {
    constexpr uint32_t LOAD_NoWarn{0x2};

    auto* cls = reinterpret_cast<ue3::UClass*>(_fn_index_to_object(linker, exp.ClassIndex));
    if (cls == nullptr) {
        return nullptr;
    }

    const std::wstring path = export_path_name(linker, index);
    return engine::static_load_object(cls, nullptr, path.c_str(), nullptr, LOAD_NoWarn);
}

}  // namespace blredirect
