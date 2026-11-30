# audio-plugins#397: line coverage of a plugin's test executable.
#
# Off by default, so normal builds and releases are untouched. With -DSONGSMITH_COVERAGE=ON:
#   MSVC:  /Zi and /PROFILE, so Microsoft.CodeCoverage.Console (part of Visual Studio, Community included) can measure it.
#   Clang: LLVM source-based coverage (-fprofile-instr-generate -fcoverage-mapping), read with llvm-profdata and llvm-cov.
# scripts/coverage/ runs the tests and reports the coverage of each plugin's Source folder and of shared/Source.
option(SONGSMITH_COVERAGE "Build the test executable so its line coverage can be measured" OFF)

function(songsmith_enable_coverage target)
    if(NOT SONGSMITH_COVERAGE OR NOT TARGET ${target})
        return()
    endif()
    if(MSVC)
        target_compile_options(${target} PRIVATE /Zi)
        target_link_options(${target} PRIVATE /PROFILE /DEBUG)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${target} PRIVATE -fprofile-instr-generate -fcoverage-mapping)
        target_link_options(${target} PRIVATE -fprofile-instr-generate)
    else()
        message(WARNING "SONGSMITH_COVERAGE: no coverage flags for ${CMAKE_CXX_COMPILER_ID}")
    endif()
endfunction()
