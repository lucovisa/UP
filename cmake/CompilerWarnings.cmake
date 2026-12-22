# Общие флаги предупреждений компилятора для всех целей проекта UP
function(up_enable_warnings target_name)
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target_name} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Werror=return-type
        )
    endif()
endfunction()