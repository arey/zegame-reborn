# New code: strict. Original 1998-2001 code: -Wall without the purely stylistic noise.
function(zg_strict_warnings)
    if(MSVC)
        set(flags /W4)
    else()
        # The engine headers contain Visual C++ pragmas.
        set(flags -Wall -Wextra -Wno-unknown-pragmas)
    endif()
    set_property(SOURCE ${ARGV} APPEND PROPERTY COMPILE_OPTIONS ${flags})
endfunction()

function(zg_engine_warnings)
    if(MSVC)
        # char* parameters receive string literals everywhere: not const-correct yet.
        set(flags /W3 /wd4996 /Zc:strictStrings-)
    else()
        # char* parameters receive string literals everywhere: not const-correct yet.
        # The rest is style (unused variables, signed counters...), noise in 25-year-old code.
        set(flags -Wall -Wno-write-strings -Wno-unknown-pragmas -Wno-reorder -Wno-sign-compare
                  -Wno-switch -Wno-unused-variable -Wno-unused-but-set-variable)
    endif()
    set_property(SOURCE ${ARGV} APPEND PROPERTY COMPILE_OPTIONS ${flags})
endfunction()
