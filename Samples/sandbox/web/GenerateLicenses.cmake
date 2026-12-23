#[[
	Generates a page with the licenses of everything included in the web version of the sandbox.

	The license texts are read from the sources that the sandbox was built from, so that they always match. This must run
	after building the sandbox, since Emscripten fetches its ports during compilation. Any license that cannot be found
	results in an error, to avoid publishing the sandbox without it.

	Input variables:
		RMLUI_DIR: The root directory of RmlUi.
		EMSCRIPTEN_DIR: The root directory of Emscripten.
		EMSCRIPTEN_PORTS_DIR: The directory containing the sources of the Emscripten ports.
		OUTPUT_FILE: The path of the generated page.
]]

cmake_minimum_required(VERSION 3.10)

set(contents "")
set(licenses "")

# Starts a new section on the page, optionally with a note to display above its licenses.
function(add_section title url)
	string(MAKE_C_IDENTIFIER "${title}" id)
	string(APPEND contents "\t\t<li><a href=\"#${id}\">${title}</a></li>\n")
	string(APPEND licenses "\t<h2 id=\"${id}\">${title}</h2>\n\t<p><a href=\"${url}\">${url}</a></p>\n")
	if(ARGC GREATER 2)
		string(APPEND licenses "\t<p>${ARGV2}</p>\n")
	endif()
	set(contents "${contents}" PARENT_SCOPE)
	set(licenses "${licenses}" PARENT_SCOPE)
endfunction()

# Adds a license file to the current section, optionally only the part between the given markers. The path can include
# wildcards, which is needed for the ports since their directories are named by version.
function(add_license path_pattern)
	cmake_parse_arguments(ARG "" "FROM;TO" "" ${ARGN})

	file(GLOB paths "${path_pattern}")
	if(NOT paths)
		message(FATAL_ERROR "Could not find the license file '${path_pattern}' included in the web version of the sandbox.")
	endif()
	list(GET paths -1 path)
	file(READ "${path}" text)

	foreach(marker IN ITEMS FROM TO)
		if(DEFINED ARG_${marker})
			string(FIND "${text}" "${ARG_${marker}}" position)
			if(position EQUAL -1)
				message(FATAL_ERROR "Could not find '${ARG_${marker}}' in the license file '${path}'.")
			endif()
			if(marker STREQUAL "FROM")
				string(SUBSTRING "${text}" ${position} -1 text)
			else()
				string(SUBSTRING "${text}" 0 ${position} text)
			endif()
		endif()
	endforeach()

	string(STRIP "${text}" text)
	string(REPLACE "&" "&amp;" text "${text}")
	string(REPLACE "<" "&lt;" text "${text}")
	string(REPLACE ">" "&gt;" text "${text}")
	set(licenses "${licenses}\t<pre>${text}</pre>\n" PARENT_SCOPE)
endfunction()

add_section("RmlUi" "https://github.com/mikke89/RmlUi")
add_license("${RMLUI_DIR}/LICENSE.txt")

add_section("Libraries included with RmlUi" "https://github.com/mikke89/RmlUi")
add_license("${RMLUI_DIR}/Include/RmlUi/Core/Containers/LICENSE.txt")

add_section("Fonts" "https://github.com/mikke89/RmlUi")
add_license("${RMLUI_DIR}/Samples/assets/LICENSE.txt")
add_license("${RMLUI_DIR}/Source/Debugger/LICENSE.txt")

add_section("FreeType" "https://freetype.org" "This software is based in part on the work of the FreeType Team.")
add_license("${EMSCRIPTEN_PORTS_DIR}/freetype/*/LICENSE.TXT")
add_license("${EMSCRIPTEN_PORTS_DIR}/freetype/*/docs/FTL.TXT")
add_license("${EMSCRIPTEN_PORTS_DIR}/freetype/*/src/bdf/README" FROM "License\n*******" TO "Credits\n*******")
add_license("${EMSCRIPTEN_PORTS_DIR}/freetype/*/src/pcf/README" FROM "License\n*******" TO "Credits\n*******")

add_section("SDL" "https://libsdl.org")
add_license("${EMSCRIPTEN_PORTS_DIR}/sdl3/*/LICENSE.txt")
add_license("${EMSCRIPTEN_PORTS_DIR}/sdl3/*/src/video/yuv2rgb/LICENSE")

add_section("zlib" "https://zlib.net")
add_license("${EMSCRIPTEN_PORTS_DIR}/zlib/*/LICENSE")

add_section("Emscripten" "https://emscripten.org")
add_license("${EMSCRIPTEN_DIR}/LICENSE")

add_section("musl" "https://musl.libc.org")
add_license("${EMSCRIPTEN_DIR}/system/lib/libc/musl/COPYRIGHT")

add_section("LLVM runtime libraries" "https://llvm.org")
add_license("${EMSCRIPTEN_DIR}/system/lib/libcxx/LICENSE.TXT")

add_section("MiniLZ4" "https://github.com/pierrec/node-lz4")
add_license("${EMSCRIPTEN_DIR}/third_party/mini-lz4.js" FROM "Copyright" TO "====")

configure_file("${CMAKE_CURRENT_LIST_DIR}/licenses.html.in" "${OUTPUT_FILE}" @ONLY)
