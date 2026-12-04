# Loaded after CMake's Windows compiler rules. lld-link on Linux can embed the
# manifest itself, so drop the mt.exe-based vs_link_exe/vs_link_dll front-end.
foreach(_lang C CXX)
    foreach(_rule LINK_EXECUTABLE CREATE_SHARED_LIBRARY CREATE_SHARED_MODULE)
        if(DEFINED CMAKE_${_lang}_${_rule})
            string(REGEX REPLACE "^.* -- <CMAKE_LINKER>" "<CMAKE_LINKER>"
                CMAKE_${_lang}_${_rule} "${CMAKE_${_lang}_${_rule}}")
        endif()
    endforeach()
endforeach()
