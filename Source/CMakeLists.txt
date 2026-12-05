if (NOT WIN32)
  set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -Wfatal-errors")
  set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -fno-rtti")
endif()

add_compile_options($<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:GNU>,$<C_COMPILER_ID:GNU>>:-s>)

if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} --no-gnu-unique")
endif()

if (MSVC)
  add_compile_options(/MP /EHsc)
  # Принудительно отключаем vectorcall для всех функций
  add_compile_options(/Gd /d2vectcall-)
  # Отключаем инкрементальную сборку для всех конфигураций
  add_link_options(/INCREMENTAL:NO)
endif()

add_library(NetworkHelperOBJ OBJECT "")
set_target_properties(NetworkHelperOBJ PROPERTIES CXX_VISIBILITY_PRESET hidden C_VISIBILITY_PRESET hidden)
if (WIN32)
  target_compile_definitions(NetworkHelperOBJ PUBLIC NOMINMAX)
endif()

set_target_properties(NetworkHelperOBJ PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_precompile_headers(NetworkHelperOBJ PRIVATE pch.h)
target_include_directories(NetworkHelperOBJ PUBLIC .)
target_include_directories(NetworkHelperOBJ PUBLIC ../Dependencies)

if (NOT WIN32)
  target_link_libraries(NetworkHelperOBJ PRIVATE ${CMAKE_DL_LIBS})
  target_link_options(NetworkHelperOBJ PUBLIC LINKER:--no-undefined)
else()
  target_compile_definitions(NetworkHelperOBJ PRIVATE _USE_MATH_DEFINES)
  target_compile_options(NetworkHelperOBJ PRIVATE /utf-8)
  target_link_libraries(NetworkHelperOBJ PRIVATE ntdll)
  add_subdirectory(Resources/Shaders)
  add_dependencies(NetworkHelperOBJ Shaders)
endif()

add_library(NetworkHelper SHARED Osiris.cpp)
target_link_libraries(NetworkHelper PUBLIC NetworkHelperOBJ)

if (WIN32)
  target_link_options(NetworkHelper PRIVATE /ENTRY:DllEntryPoint /INCREMENTAL:NO)
endif()

target_sources(NetworkHelperOBJ PRIVATE
  Config.cpp
  ConfigStructs.cpp
  EventListener.cpp
  GameData.cpp
  GlobalContext.cpp
  GUI.cpp
  Helpers.cpp
  Hooks.cpp
  imguiCustom.cpp
  InputUtil.cpp
  Netvars.cpp
  Texture.cpp
)

add_subdirectory(CSGO)
add_subdirectory(Hacks)
add_subdirectory(Helpers)
add_subdirectory(Hooks)
add_subdirectory(InventoryChanger)
add_subdirectory(MemorySearch)
add_subdirectory(RetSpoof)
add_subdirectory(AntiDetection)
