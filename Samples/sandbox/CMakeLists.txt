set(SAMPLE_NAME "sandbox")
set(TARGET_NAME "${RMLUI_SAMPLE_PREFIX}${SAMPLE_NAME}")

add_executable(${TARGET_NAME} WIN32
	src/main.cpp
	src/SandboxStorage.cpp
	src/SandboxStorage.h
	src/SandboxSystemInterface.h
	src/SandboxWindow.cpp
	src/SandboxWindow.h
	src/XmlNodeHandlerSandboxMeta.cpp
	src/XmlNodeHandlerSandboxMeta.h
)

set_common_target_options(${TARGET_NAME} EMSCRIPTEN_NO_ASYNCIFY)

target_link_libraries(${TARGET_NAME} PRIVATE rmlui_shell)

install_sample_target(${TARGET_NAME})

if(MSVC)
	# Set UTF-8 on MSVC to properly encode unicode characters.
	target_compile_options(${TARGET_NAME} PRIVATE /utf-8)
endif()

if(EMSCRIPTEN)
	# Skip unused 'invader.tga' asset, just to reduce the data file size.
	target_link_libraries(${TARGET_NAME} PRIVATE "--exclude-file ${PROJECT_SOURCE_DIR}/Samples/assets/invader.tga")
endif()
