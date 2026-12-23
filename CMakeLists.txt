# Built in-tree: put this folder in CloudCompare/plugins/private/Las2Therion
# (the folder name must match Las2Therion.qrc). Python Runtime is NOT needed at build
# time; it is only needed when the plugin runs.
option(PLUGIN_LAS2THERION "Las2Therion plugin" OFF)

if(PLUGIN_LAS2THERION)
  project(Las2Therion)

  # Python must be the one Python Runtime loads (same major.minor), because the plugin
  # calls into that interpreter. Either pass both paths, or let CMake find an
  # installation (hint it with -DPython_ROOT_DIR=... or -DPython_EXECUTABLE=...).
  set(LAS2THERION_PYTHON_INCLUDE_DIR "" CACHE PATH "Folder containing Python.h")
  set(LAS2THERION_PYTHON_LIBRARY "" CACHE FILEPATH "libpython3.X.so, or python3XY.lib on Windows")
  set(LAS2THERION_PYTHON_VERSION "" CACHE STRING "Required Python major.minor when auto-detecting, e.g. 3.13")

  if(NOT LAS2THERION_PYTHON_INCLUDE_DIR OR NOT LAS2THERION_PYTHON_LIBRARY)
    find_package(Python ${LAS2THERION_PYTHON_VERSION} REQUIRED COMPONENTS Development.Embed)
    set(LAS2THERION_PYTHON_INCLUDE_DIR "${Python_INCLUDE_DIRS}")
    list(GET Python_LIBRARIES 0 LAS2THERION_PYTHON_LIBRARY)
  endif()
  if(NOT EXISTS "${LAS2THERION_PYTHON_INCLUDE_DIR}/Python.h" OR NOT EXISTS "${LAS2THERION_PYTHON_LIBRARY}")
    message(FATAL_ERROR "Python not found: '${LAS2THERION_PYTHON_INCLUDE_DIR}', '${LAS2THERION_PYTHON_LIBRARY}'")
  endif()
  if(MSVC AND CMAKE_BUILD_TYPE STREQUAL "Debug")
    message(FATAL_ERROR "Build Release or RelWithDebInfo: a Debug build would need python3XY_d.lib.")
  endif()
  message(STATUS "Las2Therion Python: ${LAS2THERION_PYTHON_LIBRARY} (headers ${LAS2THERION_PYTHON_INCLUDE_DIR})")

  AddPlugin(NAME ${PROJECT_NAME})

  target_sources(${PROJECT_NAME} PRIVATE
    include/CloudData.h
    include/ExportDialog.h
    include/ExportJob.h
    include/Las2TherionPlugin.h
    include/PythonBridge.h
    include/SetupDialog.h
    src/CloudData.cpp
    src/ExportDialog.cpp
    src/ExportJob.cpp
    src/Las2TherionPlugin.cpp
    src/PythonBridge.cpp
    src/SetupDialog.cpp)
  target_include_directories(${PROJECT_NAME} PRIVATE include ${LAS2THERION_PYTHON_INCLUDE_DIR})
  target_link_libraries(${PROJECT_NAME} ${LAS2THERION_PYTHON_LIBRARY} ${CMAKE_DL_LIBS})
  # Last resort when the package is not next to the plugin (see pythonPackageDir()).
  target_compile_definitions(${PROJECT_NAME} PRIVATE
    LAS2THERION_DEFAULT_PYTHON_DIR="${CMAKE_CURRENT_SOURCE_DIR}/python")

  # A folder that can be copied as it is into CloudCompare's plugins folder:
  #   Las2Therion-package/<plugin library>
  #   Las2Therion-package/Las2Therion_python/las2therion/*.py
  #   Las2Therion-package/Las2Therion_python/{setup.bat,setup_env.ps1,...}
  #   Las2Therion-package/{setup.bat,requirements.txt}
  set(LAS2THERION_PACKAGE_DIR "${CMAKE_BINARY_DIR}/Las2Therion-package")
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E remove_directory "${LAS2THERION_PACKAGE_DIR}/Las2Therion_python"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${LAS2THERION_PACKAGE_DIR}/Las2Therion_python"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${PROJECT_NAME}>" "${LAS2THERION_PACKAGE_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/python/las2therion"
            "${LAS2THERION_PACKAGE_DIR}/Las2Therion_python/las2therion"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/python/requirements.txt"
            "${LAS2THERION_PACKAGE_DIR}/requirements.txt"
    # The setup button needs these next to the Python package in the installed plugin.
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/python/requirements.txt"
            "${CMAKE_CURRENT_SOURCE_DIR}/python/setup.bat"
            "${CMAKE_CURRENT_SOURCE_DIR}/python/setup_env.ps1"
            "${CMAKE_CURRENT_SOURCE_DIR}/python/setup_probe.py"
            "${LAS2THERION_PACKAGE_DIR}/Las2Therion_python"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/python/setup.bat"
            "${LAS2THERION_PACKAGE_DIR}/setup.bat"
)
endif()
