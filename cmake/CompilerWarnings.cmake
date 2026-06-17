# cmake/CompilerWarnings.cmake

# 定义set_project_warnings函数, 参数为target,表示要设置警告选项的目标
# target可被用来指定要设置警告选项的目标, 例如可执行文件或库
function(set_project_warnings target)
    # 设置编译器警告选项, 根据不同的编译器使用不同的警告选项
    set(MSVC_WARNINGS
        /W4 /permissive- /w14242 /w14254 /w14263 /w14265 /w14287
        /we4289 /w14296 /w14311 /w14545 /w14546 /w14547 /w14549
        /w14555 /w14619 /w14640 /w14826 /w14905 /w14906 /w14928
    )
    set(CLANG_WARNINGS
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion
        -Wsign-conversion -Wnull-dereference -Wdouble-promotion
        -Wformat=2 -Wimplicit-fallthrough
    )
    set(GCC_WARNINGS ${CLANG_WARNINGS}
        -Wmisleading-indentation -Wduplicated-cond -Wduplicated-branches
        -Wlogical-op -Wuseless-cast
    )
    # 根据编译器类型设置警告选项
    # MSVC使用MSVC_WARNINGS, Clang使用CLANG_WARNINGS, GCC使用GCC_WARNINGS
    # MSVC是CMake内置变量, 当使用MSVC编译器时为真
    # CMAKE_CXX_COMPILER_ID是CMake内置变量, 表示当前使用的C++编译器的标识符
    # STREQUAL是CMake内置运算符, 用于比较字符串是否相等
    if(MSVC)
        set(WARNINGS ${MSVC_WARNINGS})
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        set(WARNINGS ${CLANG_WARNINGS})
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        set(WARNINGS ${GCC_WARNINGS})
    endif()
    # target_compile_options是CMake内置函数, 用于为指定的目标设置编译选项
    # PRIVATE表示这些编译选项仅适用于当前目标, 不会传播到依赖该目标的其他目标
    target_compile_options(${target} PRIVATE ${WARNINGS})
endfunction()

# 一个函数, 三种编译器, 几十条警告, 全项目所有目标共享同一套代码质量标准