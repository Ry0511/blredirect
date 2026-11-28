#include "blredirect/redirect.h"

#include "blcore/blcore.h"
#include "blcore/engine/engine.h"
#include "blcore/ue3/uobject/uclass.h"
#include "blcore/ue3/uobject/uobject.h"
#include "blcore/util/common.h"
#include "blcore/util/hook.h"
#include "blcore/util/logging.h"
#include "blcore/util/sigscan.h"
#include "blredirect/engine.h"
#include "blredirect/flags.h"
#include "blredirect/types.h"

#include <libhat.hpp>

#include <optional>
#include <string>
#include <unordered_map>

namespace blredirect {

namespace engine = blcore::engine;
namespace hook = blcore::hook;
namespace ue3 = blcore::ue3;

namespace {

////////////////////////////////////////////////////////////////////////////////
// | GLOBALS |
////////////////////////////////////////////////////////////////////////////////

// UObject* ULinkerLoad::CreateExport
constexpr auto CREATE_EXPORT_SIG = hat::compile_signature<
    " 6A FF"                 // push -1
    " 68 ?? ?? ?? ??"        // push handler
    " 64 A1 00 00 00 00"     // mov eax, fs:[0]
    " 50"                    // push eax
    " 83 EC 6C"              // sub esp, 0x6c
    " 53 55 56 57"           // push ebx; push ebp; push esi; push edi
    " A1 ?? ?? ?? ??"        // mov eax, [security_cookie]
    " 33 C4"                 // xor eax, esp
    " 50"                    // push eax
    " 8D 84 24 80 00 00 00"  // lea eax, [esp + 0x80]
    " 64 A3 00 00 00 00"     // mov fs:[0], eax
    " 8B F9"                 // mov edi, ecx (this)
    " 8B 84 24 90 00 00 00"  // mov eax, [esp + 0x90] (Index)
    " 33 DB"                 // xor ebx, ebx
    " 89 5C 24 38"           // mov [esp + 0x38], ebx
    " 89 3D ?? ?? ?? ??"     // mov [GSerializedExportLinker], edi
    " A3"                    // mov [GSerializedExportIndex], eax
    >();

using CreateExportFn = ue3::UObject*(__thiscall*)(ue3::UObject * self, int32_t index);

CreateExportFn _fn_create_export{nullptr};

// NOLINTNEXTLINE(*-throwing-static-initialization)
std::unordered_map<uint64_t, bool> _mod_packages;

////////////////////////////////////////////////////////////////////////////////
// | Package Filter |
////////////////////////////////////////////////////////////////////////////////

// redirecting every forced export runs the game out of memory, so only packages saved uncooked
// (edited) count as mods
bool is_mod_package(ue3::UObject* linker, const FObjectExport& exp) {
    int32_t top_index = exp.OuterIndex - 1;
    const FObjectExport* top = export_map(linker).at(top_index);
    while (top != nullptr && top->OuterIndex > 0) {
        top_index = top->OuterIndex - 1;
        top = export_map(linker).at(top_index);
    }

    if (top == nullptr || top->OuterIndex != 0) {
        return false;
    }

    const uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(top->ObjectName.Index)) << 32)
                         | static_cast<uint32_t>(top->ObjectName.Number);

    auto [it, inserted] = _mod_packages.try_emplace(key, false);

    if (inserted) {
        const std::wstring package = get_export_path_name(linker, top_index, nullptr, true);
        const std::wstring file = find_package_file(package.c_str());
        const auto flags = (file.empty()) ? std::nullopt : read_package_flags(file);

        it->second = flags.has_value() && (*flags & PKG_Cooked) == 0;
        if (it->second) {
            BLCORE_INFO(
                "{} is a mod package, redirecting to: {}",
                blcore::util::narrow(package),
                blcore::util::narrow(file)
            );
        }
    }

    return it->second;
}

////////////////////////////////////////////////////////////////////////////////
// | Load/Find Export |
////////////////////////////////////////////////////////////////////////////////

ue3::UObject* load_from_package(ue3::UObject* linker, int32_t index, const FObjectExport& exp) {
    const FObjectExport* outer_export = export_map(linker).at(exp.OuterIndex - 1);
    if (outer_export == nullptr) {
        return nullptr;
    }

    if (outer_export->OuterIndex != 0) {
        ue3::UObject* group = index_to_object(linker, exp.OuterIndex);
        const bool group_is_cooked_copy = group != nullptr
                                          && group->Linker() != nullptr
                                          && linker_root(group->Linker()) != outermost(group);

        if (group == nullptr || group_is_cooked_copy) {
            return nullptr;
        }
    }

    auto* cls = reinterpret_cast<ue3::UClass*>(index_to_object(linker, exp.ClassIndex));
    if (cls == nullptr) {
        return nullptr;
    }

    const std::wstring path = get_export_path_name(linker, index, nullptr, true);
    return engine::static_load_object(cls, nullptr, path.c_str(), nullptr, LOAD_NoWarn);
}

////////////////////////////////////////////////////////////////////////////////
// | CreateExport Hook |
////////////////////////////////////////////////////////////////////////////////

ue3::UObject* __fastcall create_export_hook(
    ue3::UObject* self,
#ifndef WILLOW64
    void* /*edx*/,
#endif
    int32_t index
) {
    const FObjectExport* exp = export_map(self).at(index);

    // a forced export is a full copy of another package's object; only a mod package's copies are
    // redirected, and the loaded object being set stops the recursion through StaticLoadObject
    if (
        exp == nullptr
        || exp->Object != nullptr
        || (exp->ExportFlags & EF_ForcedExport) == 0
        || exp->OuterIndex <= 0
        || exp->ClassIndex == 0
        || !is_mod_package(self, *exp)
    ) {
        return _fn_create_export(self, index);
    }

    ue3::UObject* obj = load_from_package(self, index, *exp);
    if (obj != nullptr) {
        return obj;
    }

    return _fn_create_export(self, index);
}

}  // namespace

////////////////////////////////////////////////////////////////////////////////
// | ENTRY |
////////////////////////////////////////////////////////////////////////////////

bool install() {
    void* create_export = blcore::sigscan::find("ULinkerLoad::CreateExport", CREATE_EXPORT_SIG);
    const bool found_engine = find_engine();

    if (
        create_export == nullptr
        || !found_engine
        || engine::static_load_object_address() == nullptr
        || engine::gmalloc().data() == nullptr
    ) {
        return false;
    }

    return hook::install(
        "ULinkerLoad::CreateExport",
        create_export,
        reinterpret_cast<CreateExportFn>(&create_export_hook),
        &_fn_create_export
    );
}

}  // namespace blredirect
