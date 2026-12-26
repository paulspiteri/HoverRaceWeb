add_executable(GameSDL
    ClientSession.cpp
    GLObserver.cpp
    SDLGameApp.cpp
    sdlmain.cpp
    GLLevelLoader.cpp
    WebPeerInterface.cpp
    NetworkSession.cpp
    GhostRecorder.cpp
    GhostPlayer.cpp
    EmscriptenInterop.cpp
)

target_link_libraries(GameSDL PRIVATE MainCharacter Model ObjFacTools Util VideoServices ObjFac1 SDL3::SDL3-static sokol glm::glm imgui
)

set(TEXTURE_DIR "${CMAKE_SOURCE_DIR}/Textures")
set(HOVERRACE_HD_SOURCE "${TEXTURE_DIR}/HD" CACHE PATH "Directory of HD replacement PNGs")
set(HD_PACK "${CMAKE_BINARY_DIR}/Assets/ObjFac1.dathd")
set(HD_COPY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/ObjFac1.dathd")
file(GLOB HD_IMAGES CONFIGURE_DEPENDS "${HOVERRACE_HD_SOURCE}/*.png")

# A removed file cannot be a dependency. Track membership as well as PNG edits.
set(HD_INPUTS "${CMAKE_CURRENT_BINARY_DIR}/hd-inputs.txt")
file(CONFIGURE OUTPUT "${HD_INPUTS}" CONTENT "@HD_IMAGES@" @ONLY)
set(HD_OUTPUT)
if(HD_IMAGES)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_custom_command(
        OUTPUT "${HD_PACK}"
        COMMAND Python3::Interpreter "${TEXTURE_DIR}/pack.py"
                --source "${HOVERRACE_HD_SOURCE}" --output "${HD_PACK}"
        DEPENDS "${TEXTURE_DIR}/pack.py" "${TEXTURE_DIR}/manifest.json"
                "${HD_INPUTS}" ${HD_IMAGES}
        COMMENT "Compiling HD textures"
        VERBATIM
    )
    if(EMSCRIPTEN)
        set(HD_OUTPUT "${HD_PACK}")
        target_link_options(GameSDL PRIVATE "--preload-file=${HD_PACK}@ObjFac1.dathd")
        set_property(TARGET GameSDL APPEND PROPERTY LINK_DEPENDS "${HD_PACK}")
    else()
        add_custom_command(
            OUTPUT "${HD_COPY}"
            COMMAND "${CMAKE_COMMAND}" -E copy "${HD_PACK}" "${HD_COPY}"
            DEPENDS "${HD_PACK}"
            VERBATIM
        )
        set(HD_OUTPUT "${HD_COPY}")
    endif()
elseif(EXISTS "${HD_PACK}")
    # Remove a stale generated copy without deleting a manually installed skin.
    if(NOT EMSCRIPTEN AND EXISTS "${HD_COPY}")
        file(SHA256 "${HD_PACK}" pack_hash)
        file(SHA256 "${HD_COPY}" copy_hash)
        if(pack_hash STREQUAL copy_hash)
            file(REMOVE "${HD_COPY}")
        endif()
    endif()
    file(REMOVE "${HD_PACK}")
endif()
add_custom_target(hd_textures DEPENDS ${HD_OUTPUT})
add_dependencies(GameSDL hd_textures)

if(EMSCRIPTEN)
    # NOTE: For debug build, replace -O3 with -sASSERTIONS
    set_target_properties(GameSDL PROPERTIES
        OUTPUT_NAME "hoverrace"
        SUFFIX ".js"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Web/Client/public"
        LINK_FLAGS "-sALLOW_MEMORY_GROWTH=1 -s MIN_WEBGL_VERSION=2 -s USE_WEBGL2=1 -O3 -sNO_DISABLE_EXCEPTION_CATCHING -sMODULARIZE -sEXIT_RUNTIME -sEXPORT_NAME=HoverRace -s EXPORTED_FUNCTIONS=['_main','_Quit','_ChangeWindowSize','_ReceivePeerMessage','_SetPeerStatus','_ConfigureGame','_SetCurrentWeapon','_LoadBestLapGhost','_malloc','_free'] -s EXPORTED_RUNTIME_METHODS=['ccall','HEAPU8']")
    target_link_options(GameSDL PRIVATE
    "--preload-file=${CMAKE_SOURCE_DIR}/Assets/ObjFac1.dat@ObjFac1.dat"
    "--preload-file=${CMAKE_SOURCE_DIR}/Assets/Fonts/Roboto-MediumItalic.ttf@Roboto-MediumItalic.ttf"
    "--preload-file=${CMAKE_SOURCE_DIR}/Assets/Tracks/ClassicH.trk@ClassicH.trk"
    "--preload-file=${CMAKE_SOURCE_DIR}/Assets/Tracks/Steeplechase.trk@Steeplechase.trk"
    "--preload-file=${CMAKE_SOURCE_DIR}/Assets/Tracks/The Alley2.trk@The Alley2.trk"
    "--preload-file=${CMAKE_SOURCE_DIR}/Assets/Tracks/The River.trk@The River.trk"
  )
else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(GameSDL PRIVATE OpenGL::GL)

    file(COPY
        "${CMAKE_SOURCE_DIR}/Assets/ObjFac1.dat"
        "${CMAKE_SOURCE_DIR}/Assets/Fonts/Roboto-MediumItalic.ttf"
        "${CMAKE_SOURCE_DIR}/Assets/Tracks/"
        DESTINATION "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}"
    )

    if(WIN32)
        if(CMAKE_CXX_COMPILER_ID MATCHES "MSVC")
            target_link_options(GameSDL PRIVATE "/subsystem:windows")
        else()
            target_link_options(GameSDL PRIVATE "-mwindows")
        endif()
        set_target_properties(GameSDL PROPERTIES WIN32_EXECUTABLE TRUE)
    endif()
endif()
