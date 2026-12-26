cmake_minimum_required(VERSION 3.19.0)

project(retro_soundboard)

# figure out platform defaults for certain things
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
	set(ffmpegIncHint "ffmpeg/build/x86_64/include")
	set(defFFmpegLibHint "ffmpeg/build/x86_64/lib")
else()
	set(ffmpegIncHint "ffmpeg/build/x86/include")
	set(defFFmpegLibHint "ffmpeg/build/x86/lib")
endif()

if (WIN32)
	if(CMAKE_SIZEOF_VOID_P EQUAL 8)
		set(defLibSuffix "_win64.dll")
	else()
		set(defLibSuffix "_win32.dll")
	endif()
	set(defPluginDir "%appdata%/TS3Client")
elseif(APPLE) # untested thanks to MacOS being a pain in the ass to set up in VM
	# mac has no 32 bit variant
	set(defLibSuffix "_mac.so")
	set(defPluginDir "~/.ts3client")
elseif(LINUX)
	if(CMAKE_SIZEOF_VOID_P EQUAL 8)
		set(defLibSuffix "_linux_amd64.so")
	else()
		set(defLibSuffix "_linux_x86.so")
	endif()
	set(defPluginDir "~/.ts3client")
else()
	message(FATAL_ERROR "Unsupported platform")
endif()

set(ffmpegLibHint "${CMAKE_CURRENT_SOURCE_DIR}/${defFFmpegLibHint}" CACHE PATH "directory with static ffmpeg libs")
set(libSuffix ${defLibSuffix} CACHE STRING "output library suffix")

if (CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
  set(CMAKE_INSTALL_PREFIX "${defPluginDir}" CACHE PATH "Install dir, defaults to TS3 users folder" FORCE)
endif()

find_path(ffmpegIncludeDir libavcodec/avcodec.h PATHS ${ffmpegIncHint} NO_DEFAULT_PATH)
find_library(avcodec avcodec PATHS ${ffmpegLibHint} NO_DEFAULT_PATH)
find_library(avformat avformat PATHS ${ffmpegLibHint} NO_DEFAULT_PATH)
find_library(avutil avutil PATHS ${ffmpegLibHint} NO_DEFAULT_PATH)
find_library(swresample swresample PATHS ${ffmpegLibHint} NO_DEFAULT_PATH)

find_package(Qt5 COMPONENTS Core Widgets Gui Network REQUIRED)

# CPP standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Turn on Qt compilation toolchain things
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Find includes in corresponding build directories
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# Turn fPIC on
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# version advance script (generates version.h file)
find_package(Python COMPONENTS Interpreter)
add_custom_target(autogenFiles ALL
	BYPRODUCTS "src/version/version.h" "deploy/package.ini"
	COMMENT "running autogen file script"
	COMMAND ${Python_EXECUTABLE} version.py
	WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

# suppress warning for disabled autogen on generated files
set_property(SOURCE "src/version/version.h" PROPERTY SKIP_AUTOGEN ON)

# actual library definition
include(files.cmake)
add_library(retro_soundboard SHARED ${sources} "src/version/version.h")
target_link_libraries(retro_soundboard Qt5::Core Qt5::Widgets Qt5::Gui Qt5::Network)

target_include_directories(retro_soundboard PUBLIC "pluginsdk/include" ${ffmpegIncludeDir})
set_target_properties(retro_soundboard PROPERTIES
	SUFFIX ${libSuffix}
	RUNTIME_OUTPUT_DIRECTORY_DEBUG debug
	RUNTIME_OUTPUT_DIRECTORY_RELEASE release
)

target_compile_definitions(retro_soundboard PRIVATE
	$<IF:$<CONFIG:Debug>,_DEBUG,NDEBUG>
)

# RPSB_DEBUG gates debug-only features (extra menu item, debug update XML, etc.).
# Leave empty to follow the build type (ON in Debug, OFF otherwise). Set to ON
# explicitly to enable debug features in a Release build.
set(RPSB_DEBUG "" CACHE STRING "Enable RPSB debug features (ON/OFF). Leave empty to follow build type.")

if("${RPSB_DEBUG}" STREQUAL "")
	target_compile_definitions(retro_soundboard PRIVATE $<$<CONFIG:Debug>:RPSB_DEBUG>)
elseif(RPSB_DEBUG)
	target_compile_definitions(retro_soundboard PRIVATE RPSB_DEBUG)
endif()

# Special platform dependent compile options
if (MSVC)
	target_sources(retro_soundboard PRIVATE "src/windows/resource.h" "src/windows/Resource.rc")
	target_link_libraries(retro_soundboard ${avcodec} ${avformat} ${avutil} ${swresample})
	target_link_libraries(retro_soundboard wsock32 ws2_32 secur32 Crypt32 Ncrypt Bcrypt dwmapi) # some windows stuff
	target_compile_options(retro_soundboard PRIVATE /MP) # multiprocessor compiling
	target_compile_options(retro_soundboard PRIVATE $<$<COMPILE_LANGUAGE:CXX,C>:/utf-8>) # sources are UTF-8 (translations with umlauts)
	target_compile_definitions(retro_soundboard PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
else()
	if(APPLE)
		target_compile_definitions(retro_soundboard PRIVATE "MACOS")
	else()
		target_compile_definitions(retro_soundboard PRIVATE "LINUX")
	endif()
	# Compile options that are required to NOT get the "recompile with -fPIC"
	# error when linking the ffmpeg libs. Took me many hours to find this out...
	set_target_properties(retro_soundboard PROPERTIES LINK_FLAGS
		"-Wl,-Bsymbolic -Wl,--whole-archive \
		${avcodec} ${avformat} ${avutil} ${swresample} \
		-Wl,--no-whole-archive"
	)
endif()

install(TARGETS retro_soundboard
	LIBRARY DESTINATION "plugins"
	RUNTIME DESTINATION "plugins"
)
install(DIRECTORY "deploy/" DESTINATION ".")

set(RPSB_MAKE_PLUGIN_FILE OFF CACHE BOOL "Create the ts3_plugin file")

if (${RPSB_MAKE_PLUGIN_FILE})
	set(RPSB_PLUGINFILE_OUTPUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/release" CACHE PATH "Output directory for the final plugin file")

	install(CODE "set(RPSB_PLUGINFILE_OUTPUT_DIR \"${RPSB_PLUGINFILE_OUTPUT_DIR}\")") # forward var
	install(SCRIPT "create-pluginfile.cmake")
endif()
