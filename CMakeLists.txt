cmake_minimum_required( VERSION 3.16.3 )
project(SepiaComm C CXX ASM)
include( ExternalProject )

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if( WIN32 )
    # All Windows code is position independent; -fPIC only makes MinGW warn.
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O2 -pthread")
    if( MINGW )
        # The MinGW runtime (libstdc++, libgcc, winpthread) linked in, so the programs run without its DLLs.
        set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static")
    endif()
else()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC -O2 -pthread")
endif()
set(CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR})

set(BUILD_EXAMPLES ON CACHE BOOL "Build examples")
set(BUILD_ROUTER ON CACHE BOOL "Build router")
# The Python module needs Python for the system built for, which a cross-build (e.g. for Windows) does not have.
if( CMAKE_CROSSCOMPILING )
    set(BUILD_PYTHON OFF CACHE BOOL "Build the Python module (pybind11)")
else()
    set(BUILD_PYTHON ON CACHE BOOL "Build the Python module (pybind11)")
endif()

# Found as the system's packages, or as Conan's (conanfile.txt): both give these targets.
find_package(Protobuf REQUIRED)
find_package(flatbuffers CONFIG REQUIRED)
find_package(cppzmq REQUIRED)
find_package(yaml-cpp REQUIRED)
include_directories(${CMAKE_CURRENT_BINARY_DIR})
set( PUBLIC_INCLUDES
    ${CMAKE_SOURCE_DIR}/defs/sepia/comm2/receiver.h
    ${CMAKE_SOURCE_DIR}/defs/sepia/comm2/dispatcher.h
    ${CMAKE_SOURCE_DIR}/defs/sepia/comm2/observer.h
    ${CMAKE_SOURCE_DIR}/defs/sepia/comm2/observerall.h
    ${CMAKE_SOURCE_DIR}/defs/sepia/comm2/observerbase.h
    ${CMAKE_SOURCE_DIR}/defs/sepia/comm2/messagesender.h
    ${CMAKE_SOURCE_DIR}/defs/sepia/comm2/scopedmessagesender.h
    ${CMAKE_SOURCE_DIR}/defs/sepia/comm2/global.h
    ${CMAKE_SOURCE_DIR}/defs/sepia/comm2/qtmessagereceiver.h
    ${CMAKE_SOURCE_DIR}/defs/sepia/comm2/imguimessagereceiver.h
)

add_library( ${PROJECT_NAME} ${SRC_LIST} ${HEADER_FILES} ${PROTO_SRCS} ${PROTO_HDRS}  )
# Sepia::Comm, here and for programs that find the installed SepiaComm with find_package( SepiaComm ).
add_library( Sepia::Comm ALIAS ${PROJECT_NAME} )
set_target_properties( ${PROJECT_NAME} PROPERTIES EXPORT_NAME Comm )
target_include_directories( ${PROJECT_NAME} PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/defs> $<INSTALL_INTERFACE:include> )

target_sources( ${PROJECT_NAME} PRIVATE
    src/global.cpp
    src/messagesender.cpp
    src/receiver.cpp
)
include_directories(defs)
install( FILES ${PUBLIC_INCLUDES} DESTINATION include/sepia/comm2 )

# The public headers use all of them.
find_package( Threads REQUIRED )
target_link_libraries( ${PROJECT_NAME} PUBLIC yaml-cpp::yaml-cpp protobuf::libprotobuf cppzmq flatbuffers::flatbuffers Threads::Threads )
if( UNIX AND NOT APPLE )
    target_link_libraries( ${PROJECT_NAME} PUBLIC rt )
elseif( MINGW )
    # ZeroMQ built with MinGW names its threads with winpthread's pthread_setname_np. As a link option, so the compiler
    # adds winpthread after ZeroMQ (a library here would come before it, and a static link would miss it).
    target_link_options( ${PROJECT_NAME} PUBLIC -pthread )
endif()

if( BUILD_PYTHON )
    set(PYBIND11_FINDPYTHON ON)
    find_package(pybind11 CONFIG REQUIRED)
    pybind11_add_module( sepia_comm MODULE python/pysepia.cpp )
    target_link_libraries( sepia_comm PRIVATE ${PROJECT_NAME} )
    target_include_directories( sepia_comm PRIVATE defs )
endif()

add_subdirectory(examples)
add_subdirectory(router)

install( TARGETS ${PROJECT_NAME} EXPORT SepiaCommTargets ARCHIVE DESTINATION lib LIBRARY DESTINATION lib RUNTIME DESTINATION bin )
# CMake package files: find_package( SepiaComm ) gives Sepia::Comm.
install( EXPORT SepiaCommTargets NAMESPACE Sepia:: DESTINATION lib/cmake/SepiaComm )
include( CMakePackageConfigHelpers )
configure_package_config_file( cmake/SepiaCommConfig.cmake.in ${CMAKE_CURRENT_BINARY_DIR}/SepiaCommConfig.cmake
    INSTALL_DESTINATION lib/cmake/SepiaComm )
install( FILES ${CMAKE_CURRENT_BINARY_DIR}/SepiaCommConfig.cmake DESTINATION lib/cmake/SepiaComm )
install( FILES ${SEPIA_INCLUDES} DESTINATION include/sepia )
