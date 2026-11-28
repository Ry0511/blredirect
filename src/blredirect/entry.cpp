#include "blcore/blcore.h"
#include "blcore/plugin/plugin.h"
#include "blcore/plugin/plugin_api_v1.h"
#include "blredirect/redirect.h"

#include <string_view>

namespace {

void BLCORE_CALL get_name(const char** out_name, size_t* out_size) {
    constexpr std::string_view NAME{"blredirect"};
    *out_name = NAME.data();
    *out_size = NAME.size();
}

void BLCORE_CALL get_version(blcore::PluginVersion_v1* out) {
    *out = blcore::PluginVersion_v1{
        .major = BLREDIRECT_VERSION_MAJOR,
        .minor = BLREDIRECT_VERSION_MINOR,
        .patch = BLREDIRECT_VERSION_PATCH,
    };
}

blcore::ApiResult BLCORE_CALL on_load() {
    return (blredirect::install()) ? blcore::API_OK : blcore::API_FAIL;
}

void BLCORE_CALL on_shutdown() {}

}  // namespace

BLCORE_PLUGIN_ENTRY(handle) {
    const blcore::PluginApi_v1 api{
        .get_name = &get_name,
        .get_version = &get_version,
        .on_load = &on_load,
        .on_shutdown = &on_shutdown,
    };
    return blcore::register_api(handle, api);
}
