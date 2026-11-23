#include "blcore/engine/engine.h"
#include "blcore/ue3/mapping/field.h"
#include "blcore/ue3/mapping/vfunc.h"
#include "blcore/util/sigscan.h"

#include <libhat.hpp>

#include <fstream>

#include "blredirect/engine.h"

namespace blredirect {

namespace engine = blcore::engine;
namespace sigscan = blcore::sigscan;
namespace ue3 = blcore::ue3;

namespace {

using IndexToObjectFn = ue3::UObject*(__thiscall*)(ue3::UObject * self, int32_t index);

using GetExportPathNameFn = FString*(__thiscall*)(ue3::UObject * self,
                                                  FString* out,
                                                  int32_t index,
                                                  const wchar_t* fake_root,
                                                  uint32_t resolve_forced_exports);

using FindPackageFileSig = uint32_t(
    const wchar_t* name,
    const FGuid* guid,
    FString* out_filename,
    const wchar_t* language
);

constexpr size_t LINKER_ROOT = 0x3C;
constexpr size_t EXPORT_MAP = 0xD8;
constexpr size_t FIND_PACKAGE_FILE = 2;

IndexToObjectFn fn_index_to_object = nullptr;
GetExportPathNameFn fn_get_export_path_name = nullptr;
FPackageFileCache** gpackage_file_cache = nullptr;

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

std::wstring take_string(FString& str) {
    std::wstring result = str.Data != nullptr ? str.Data : L"";
    engine::gmalloc().free(str.Data);
    str = {};
    return result;
}

}  // namespace

bool find_engine() {
    fn_index_to_object = reinterpret_cast<IndexToObjectFn>(
        sigscan::find("ULinkerLoad::IndexToObject", INDEX_TO_OBJECT_SIG)
    );
    fn_get_export_path_name = reinterpret_cast<GetExportPathNameFn>(
        sigscan::find("ULinker::GetExportPathName", GET_EXPORT_PATH_NAME_SIG)
    );
    gpackage_file_cache = sigscan::find_global<FPackageFileCache*>(
        "GPackageFileCache",
        GPACKAGE_FILE_CACHE_SIG,
        2
    );

    return fn_index_to_object != nullptr
           && fn_get_export_path_name != nullptr
           && gpackage_file_cache != nullptr;
}

ue3::UObject* index_to_object(ue3::UObject* linker, int32_t index) {
    return fn_index_to_object(linker, index);
}

std::wstring get_export_path_name(
    ue3::UObject* linker,
    int32_t index,
    const wchar_t* fake_root,
    bool resolve_forced_exports
) {
    FString path{};
    fn_get_export_path_name(linker, &path, index, fake_root, resolve_forced_exports ? 1U : 0U);
    return take_string(path);
}

std::wstring find_package_file(const wchar_t* package) {
    FString filename{};
    const uint32_t found = ue3::invoke_virtual<FindPackageFileSig>(
        *gpackage_file_cache,
        FIND_PACKAGE_FILE,
        package,
        nullptr,
        &filename,
        nullptr
    );

    std::wstring result = take_string(filename);
    return found != 0 ? result : L"";
}

ue3::UObject* linker_root(ue3::UObject* linker) {
    return ue3::field<ue3::UObject*>(linker, LINKER_ROOT);
}

TChunkedArray<FObjectExport>& export_map(ue3::UObject* linker) {
    return ue3::field<TChunkedArray<FObjectExport>>(linker, EXPORT_MAP);
}

ue3::UObject* outermost(ue3::UObject* obj) {
    while (obj->Outer() != nullptr) {
        obj = obj->Outer();
    }
    return obj;
}

std::optional<uint32_t> read_package_flags(const std::wstring& file) {
    // quickly probe a packages header and grab its flags, any uncooked packages are likely to have
    // been modified. See: https://eliotvu.com/page/unreal-package-file-format
    constexpr uint32_t PACKAGE_FILE_MAGIC = 0x9E2A83C1;

    std::ifstream stream{file, std::ios::binary};
    const auto read = [&stream](auto& out) {
        stream.read(reinterpret_cast<char*>(&out), sizeof(out));
        return stream.good();
    };

    uint32_t tag = 0;
    uint32_t file_version = 0;
    int32_t total_header_size = 0;
    int32_t folder_name_length = 0;
    uint32_t package_flags = 0;

    if (
        !read(tag)
        || tag != PACKAGE_FILE_MAGIC
        || !read(file_version)
        || !read(total_header_size)
        || !read(folder_name_length)
    ) {
        return std::nullopt;
    }

    stream.seekg(
        folder_name_length >= 0
            ? folder_name_length
            : -folder_name_length * static_cast<int32_t>(sizeof(wchar_t)),
        std::ios::cur
    );

    if (!read(package_flags)) {
        return std::nullopt;
    }

    return package_flags;
}

}  // namespace blredirect
