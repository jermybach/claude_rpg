# Shared compiler policy: warnings high, exceptions OFF, RTTI OFF.
# Third-party targets (FetchContent) are left untouched — only sdlrpg_apply_flags()
# targets get the strict treatment.

if(MSVC)
    # CMake injects /EHsc by default; exceptions are disabled project-wide.
    # string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    # string(REPLACE "/GR" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

function(sdlrpg_apply_flags target)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4 /permissive- /utf-8
            $<$<COMPILE_LANGUAGE:CXX>:/EHs-c->   # no exceptions
            $<$<COMPILE_LANGUAGE:CXX>:/GR->      # no RTTI
        )
        # MSVC STL cooperates with exceptions-off when told so; noexcept termination semantics apply.
        target_compile_definitions(${target} PRIVATE _HAS_EXCEPTIONS=0 _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
    else()
        # Linux-aware future: same policy, clang/gcc spelling.
        target_compile_options(${target} PRIVATE -Wall -Wextra -fno-exceptions -fno-rtti)
    endif()
endfunction()
