cmake_minimum_required(VERSION 3.16)
project(bitfang65_emu C)
set(CMAKE_C_STANDARD 11)

# SDL2-Entwicklerpaket (Visual C++): -DSDL2_DIR=E:/Tools/SDL2-2.32.10
set(SDL2_ROOT "E:/Tools/SDL2-2.32.10" CACHE PATH "SDL2-Entwicklerpaket")

set(CORE core/cpu6502.c core/machine.c chipset/pico.c chipset/font.c)

if(MSVC)
  add_compile_options(/W3 /utf-8 /D_CRT_SECURE_NO_WARNINGS)
endif()

add_executable(cputest tools/cputest.c core/cpu6502.c)

add_executable(bitfang65 main.c ${CORE})
target_include_directories(bitfang65 PRIVATE ${SDL2_ROOT}/include)
target_link_libraries(bitfang65 PRIVATE ${SDL2_ROOT}/lib/x64/SDL2.lib)
add_custom_command(TARGET bitfang65 POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${SDL2_ROOT}/lib/x64/SDL2.dll $<TARGET_FILE_DIR:bitfang65>)

# ohne SDL, nur für automatische Tests
add_executable(bitfang65_headless main.c ${CORE})
target_compile_definitions(bitfang65_headless PRIVATE BF_HEADLESS_ONLY)
