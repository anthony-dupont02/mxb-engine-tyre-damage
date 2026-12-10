# Cross-compilation Windows x64 avec MinGW-w64 (Ubuntu 24.04 : paquets
# g++-mingw-w64-x86-64-posix et gcc-mingw-w64-x86-64-posix).
# Options choisies pour une compilation REPRODUCTIBLE : le même code donne
# exactement les mêmes fichiers, octet pour octet, sur n'importe quel PC
# avec la même version du compilateur.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_C_COMPILER   x86_64-w64-mingw32-gcc-posix)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++-posix)
set(CMAKE_RC_COMPILER  x86_64-w64-mingw32-windres)
set(CMAKE_FIND_ROOT_PATH /usr/x86_64-w64-mingw32)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

# -ffile-prefix-map : aucun chemin du PC de compilation dans les fichiers.
# --no-insert-timestamp : pas de date de compilation dans l'en-tête PE.
set(_MXB_REPRO "-ffile-prefix-map=${CMAKE_CURRENT_LIST_DIR}/..=.")
set(CMAKE_C_FLAGS_INIT   "-O2 ${_MXB_REPRO}")
set(CMAKE_CXX_FLAGS_INIT "-O2 -Wall -Wextra ${_MXB_REPRO}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-static -static-libgcc -static-libstdc++ -Wl,--no-insert-timestamp -Wl,--build-id=none")
