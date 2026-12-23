set(SAMPLE_NAME "sandbox")
set(TARGET_NAME "${RMLUI_SAMPLE_PREFIX}${SAMPLE_NAME}")

if(EMSCRIPTEN AND NOT TARGET SDL3::SDL3)
	# The web version is only supported with SDL 3. The page uses its own canvas element for each sandbox, while SDL 2 only
	# supports a single one with a fixed name.
	message(STATUS "Skipping the sandbox sample, its web version requires SDL 3.")
	return()
endif()

add_executable(${TARGET_NAME} WIN32
	src/main.cpp
	src/SandboxStorage.cpp
	src/SandboxStorage.h
	src/SandboxSystemInterface.h
	src/SandboxWeb.cpp
	src/SandboxWeb.h
	src/SandboxWindow.cpp
	src/SandboxWindow.h
	src/XmlNodeHandlerSandboxMeta.cpp
	src/XmlNodeHandlerSandboxMeta.h
)

set_common_target_options(${TARGET_NAME} EMSCRIPTEN_NO_ASYNCIFY)

target_link_libraries(${TARGET_NAME} PRIVATE rmlui_shell)

if(EMSCRIPTEN)
	# The sandbox is hosted by its own web page instead of the default Emscripten HTML shell. Gather the compiled module
	# and the page files in a separate directory, so that it can be served directly.
	set(web_output_dir "${CMAKE_BINARY_DIR}/sandbox_web")
	set_target_properties(${TARGET_NAME} PROPERTIES SUFFIX ".js" RUNTIME_OUTPUT_DIRECTORY "${web_output_dir}")
	# The page script 'sandbox.js' imports the module and creates its instance.
	target_link_libraries(${TARGET_NAME} PRIVATE
		"-sEXPORT_ES6"
		"-sENVIRONMENT=web"
		"-sSTACK_SIZE=1MB" # Deeply nested documents exceed the default size.
		"-sEXPORTED_FUNCTIONS=_main,_free"
		"-sEXPORTED_RUNTIME_METHODS=UTF8ToString,stringToNewUTF8"
	)
	foreach(web_file IN ITEMS "index.html" "sandbox.js" "sandbox_link.js")
		configure_file("web/${web_file}" "${web_output_dir}/${web_file}" COPYONLY)
	endforeach()

	# Compress the data file, web servers typically only compress known file types.
	target_link_libraries(${TARGET_NAME} PRIVATE "-sLZ4")

	# Generate a page with the licenses of everything included in the files above, so that they can be published together.
	set(licenses_script "${CMAKE_CURRENT_SOURCE_DIR}/web/GenerateLicenses.cmake")
	add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
		COMMAND "${CMAKE_COMMAND}"
			"-DRMLUI_DIR=${PROJECT_SOURCE_DIR}"
			"-DEMSCRIPTEN_DIR=${EMSCRIPTEN_ROOT_PATH}"
			"-DEMSCRIPTEN_PORTS_DIR=${EMSCRIPTEN_SYSROOT}/../ports"
			"-DOUTPUT_FILE=${web_output_dir}/licenses.html"
			-P "${licenses_script}"
		VERBATIM
	)
	set_property(TARGET ${TARGET_NAME} APPEND PROPERTY LINK_DEPENDS
		"${licenses_script}" "${CMAKE_CURRENT_SOURCE_DIR}/web/licenses.html.in"
	)
endif()

install_sample_target(${TARGET_NAME})

if(MSVC)
	# Set UTF-8 on MSVC to properly encode unicode characters.
	target_compile_options(${TARGET_NAME} PRIVATE /utf-8)
endif()
