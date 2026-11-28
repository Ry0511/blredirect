#include "blredirect/redirect.h"

#include "blcore/blcore.h"
#include "blcore/ue3/uobject/uobject.h"
#include "blcore/util/hook.h"
#include "blcore/util/sigscan.h"
#include "blredirect/helpers.h"
#include "blredirect/types.h"

#include <libhat.hpp>

namespace blredirect {

namespace hook = blcore::hook;
namespace sigscan = blcore::sigscan;
namespace ue3 = blcore::ue3;

namespace {

using CreateExportFn = ue3::UObject*(__thiscall*)(ULinker * self, int32_t index);

CreateExportFn _fn_create_export{nullptr};

ue3::UObject* __fastcall create_export_hook(ULinker* self, void* /*edx*/, int32_t index) {
    constexpr uint32_t EF_ForcedExport{0x1};

    const FObjectExport& exp = self->ExportMap().at(index);

    // a forced export is a full copy of another package's object; only a mod package's copies are
    // redirected, and the loaded object being set stops the recursion through StaticLoadObject
    if (
        exp.Object != nullptr
        || (exp.ExportFlags & EF_ForcedExport) == 0
        || exp.OuterIndex <= 0
        || exp.ClassIndex == 0
        || !is_mod_package(self, exp)
        || is_cooked_copy(self, exp)
    ) {
        return _fn_create_export(self, index);
    }

    ue3::UObject* obj = load_from_package(self, index, exp);
    return (obj != nullptr) ? obj : _fn_create_export(self, index);
}

}  // namespace

bool install() {
    // UObject* ULinkerLoad::CreateExport(INT Index)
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

    void* create_export = sigscan::find("ULinkerLoad::CreateExport", CREATE_EXPORT_SIG);
    const bool found_helpers = find_helpers();
    if (create_export == nullptr || !found_helpers) {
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
