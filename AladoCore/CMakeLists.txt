cmake_minimum_required(VERSION 3.22)
project(AladoCore)

file(GLOB FONTES CONFIGURE_DEPENDS src/*.cpp src/puro/*.cpp src/jogo/*.cpp)
add_library(AladoCore SHARED ${FONTES})
target_include_directories(AladoCore PRIVATE src include terceiros)
# Só start_mod e uninstall_mod ficam visíveis: nada daqui se mistura com o jogo nem com outros mods
set_target_properties(AladoCore PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
target_compile_options(AladoCore PRIVATE -Wall -Wextra -fno-gnu-unique)
target_link_libraries(AladoCore PRIVATE UE4SS)
