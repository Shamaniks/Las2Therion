# CloudCompare plugin build. Included from the root CMakeLists.txt; paths are relative to the root.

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
  cloudcompare/include/CloudData.h
  cloudcompare/include/ExportDialog.h
  cloudcompare/include/ExportJob.h
  cloudcompare/include/Las2TherionPlugin.h
  cloudcompare/include/PythonBridge.h
  cloudcompare/include/SetupDialog.h
  cloudcompare/include/SubsamplingDialog.h
  cloudcompare/include/SubsamplingJob.h
  cloudcompare/src/CloudData.cpp
  cloudcompare/src/ExportDialog.cpp
  cloudcompare/src/ExportJob.cpp
  cloudcompare/src/Las2TherionPlugin.cpp
  cloudcompare/src/PythonBridge.cpp
  cloudcompare/src/SetupDialog.cpp
  cloudcompare/src/SubsamplingDialog.cpp
  cloudcompare/src/SubsamplingJob.cpp)
target_include_directories(${PROJECT_NAME} PRIVATE cloudcompare/include ${LAS2THERION_PYTHON_INCLUDE_DIR})
target_link_libraries(${PROJECT_NAME} ${LAS2THERION_PYTHON_LIBRARY} ${CMAKE_DL_LIBS})
set(LAS2THERION_PACKAGE_DIR "${CMAKE_BINARY_DIR}/Las2Therion-package")
set(LAS2THERION_PYTHON_PACKAGE_DIR "${LAS2THERION_PACKAGE_DIR}/Las2Therion_python")
# Last resort when the packages are not next to the plugin (see pythonPackageDir()).
target_compile_definitions(${PROJECT_NAME} PRIVATE
  LAS2THERION_DEFAULT_PYTHON_DIR="${LAS2THERION_PYTHON_PACKAGE_DIR}")

# A folder that can be copied as it is into CloudCompare's plugins folder:
#   Las2Therion-package/<plugin library>
#   Las2Therion-package/Las2Therion_python/las2therion/*.py               (shared backend)
#   Las2Therion-package/Las2Therion_python/las2therion_cloudcompare/*.py  (plugin glue)
#   Las2Therion-package/Las2Therion_python/{setup.bat,setup_env.ps1,...}
#   Las2Therion-package/{setup.bat,requirements.txt}
set(LAS2THERION_CC_PYTHON "${CMAKE_CURRENT_SOURCE_DIR}/cloudcompare/python")
# A separate target, so that edited Python files are copied even if nothing is relinked.
add_custom_target(Las2TherionPython
  COMMAND ${CMAKE_COMMAND} -E remove_directory "${LAS2THERION_PYTHON_PACKAGE_DIR}"
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          "${CMAKE_CURRENT_SOURCE_DIR}/python/las2therion"
          "${LAS2THERION_PYTHON_PACKAGE_DIR}/las2therion"
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          "${LAS2THERION_CC_PYTHON}/las2therion_cloudcompare"
          "${LAS2THERION_PYTHON_PACKAGE_DIR}/las2therion_cloudcompare"
  # The setup button needs these next to the Python packages in the installed plugin.
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${LAS2THERION_CC_PYTHON}/requirements.txt"
          "${LAS2THERION_CC_PYTHON}/setup.bat"
          "${LAS2THERION_CC_PYTHON}/setup_env.ps1"
          "${LAS2THERION_CC_PYTHON}/setup_probe.py"
          "${LAS2THERION_PYTHON_PACKAGE_DIR}"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${LAS2THERION_CC_PYTHON}/requirements.txt"
          "${LAS2THERION_CC_PYTHON}/setup.bat"
          "${LAS2THERION_PACKAGE_DIR}"
  VERBATIM)
add_dependencies(${PROJECT_NAME} Las2TherionPython)
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${LAS2THERION_PACKAGE_DIR}"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${PROJECT_NAME}>" "${LAS2THERION_PACKAGE_DIR}")
