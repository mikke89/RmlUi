#[[
	Custom find module for SDL 3 for Emscripten compilation.

	Input variables:
		none
	Output variables:
		SDL3_FOUND

	Resulting targets:
		SDL3::SDL3

	The Emscripten SDK provides SDL 3 as a port, which is fetched and built by the compiler on first use. Note that there
	is no SDL3_image port.

	More info:
	https://emscripten.org/docs/compiling/Building-Projects.html#emscripten-ports
]]

include(FindPackageMessage)

if(NOT TARGET SDL3::SDL3)
	add_library(SDL3::SDL3 INTERFACE IMPORTED)
	target_compile_options(SDL3::SDL3 INTERFACE "-sUSE_SDL=3")
	target_link_libraries(SDL3::SDL3 INTERFACE "-sUSE_SDL=3")

	find_package_message(
		"SDL3"
		"SDL3 has been found as part of the Emscripten SDK."
		"[-sUSE_SDL=3]"
	)
endif()

set(SDL3_FOUND TRUE)
