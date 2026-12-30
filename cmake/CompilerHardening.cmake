# Strict warnings and practical hardening for Snail's first-party C++ code.
# Imported Qt targets are treated as system includes by CMake, so -Werror only
# applies to our own translation units.

option(SNAIL_SANITIZE "Enable ASan/UBSan for first-party code (GCC/Clang)" OFF)

function(snail_enable_hardening target)
    set_target_properties(${target} PROPERTIES
        CXX_EXTENSIONS OFF
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON)
    target_compile_features(${target} PRIVATE cxx_std_23)

    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4 /WX /permissive- /utf-8
            /Zc:__cplusplus /Zc:preprocessor /Zc:inline
            /guard:cf /sdl /analyze)
        target_link_options(${target} PRIVATE
            /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /guard:cf)
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            target_compile_options(${target} PRIVATE -Wno-unused-command-line-argument)
        endif()
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Werror
            -Wconversion -Wsign-conversion -Wshadow
            -Wold-style-cast -Wcast-align -Wcast-qual
            -Wnull-dereference -Wdouble-promotion -Wformat=2
            -Wimplicit-fallthrough -Woverloaded-virtual -Wnon-virtual-dtor
            -Wuseless-cast -Wzero-as-null-pointer-constant
            -Wno-error=deprecated-declarations)
        target_compile_options(${target} PRIVATE
            $<$<CONFIG:Release>:-fstack-protector-strong>
            $<$<CONFIG:Release>:-fstack-clash-protection>
            $<$<CONFIG:Release>:-fvisibility=hidden>
            $<$<CONFIG:Release>:-fvisibility-inlines-hidden>
            $<$<CONFIG:Release>:-D_FORTIFY_SOURCE=3>)
        if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|i.86")
            target_compile_options(${target} PRIVATE $<$<CONFIG:Release>:-fcf-protection=full>)
        endif()
        if(UNIX)
            target_link_options(${target} PRIVATE
                $<$<CONFIG:Release>:-Wl,-z,relro>
                $<$<CONFIG:Release>:-Wl,-z,now>
                $<$<CONFIG:Release>:-Wl,-z,noexecstack>
                $<$<CONFIG:Release>:-Wl,--as-needed>)
        endif()
        if(SNAIL_SANITIZE AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(${target} PRIVATE -fsanitize=address,undefined)
        endif()
    endif()
endfunction()
