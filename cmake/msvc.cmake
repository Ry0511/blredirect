set(CMAKE_C_COMPILER cl)
set(CMAKE_CXX_COMPILER cl)

add_compile_options(/utf-8)
add_compile_definitions(_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR)

set(TOOLCHAIN_WARNING_OPTIONS /W4)
