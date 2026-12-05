cmake_minimum_required(VERSION 3.15)
project(NetworkHelperInjector)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# КРИТИЧЕСКИ ВАЖНО: x86 архитектура
if(MSVC)
    add_compile_options(/arch:IA32)
endif()

add_executable(NetworkHelperInjector
    main.cpp
    ManualMap.cpp
    ManualMap.h
)

# КРИТИЧЕСКИ ВАЖНО: Настройки для правильной компиляции shellcode
if(MSVC)
    target_compile_options(NetworkHelperInjector PRIVATE 
        /GS-        # Отключить security checks
        /Gy         # Function-level linking
        /Oi-        # Отключить intrinsic functions
        /GL-        # Отключить whole program optimization
        /Od         # Отключить оптимизацию
        /RTC-       # Отключить runtime checks
    )
    
    # КРИТИЧЕСКИ ВАЖНО: Отключаем инкрементную линковку!
    target_link_options(NetworkHelperInjector PRIVATE
        /INCREMENTAL:NO
        /OPT:NOREF
    )
endif()

target_link_libraries(NetworkHelperInjector PRIVATE ntdll)
        /INCREMENTAL:NO
        /OPT:NOREF
        /OPT:NOICF
    )
endif()

# Добавляем необходимые библиотеки
target_link_libraries(NetworkHelperInjector PRIVATE
    ntdll
)

# Устанавливаем выходную директорию
set_target_properties(NetworkHelperInjector PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/../Debug"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/../Debug"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/../Release"
)
