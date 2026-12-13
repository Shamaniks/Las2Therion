# Built in-tree: place this folder in CloudCompare/plugins/private/Las2Therion
option(PLUGIN_LAS2THERION "Las2Therion plugin" OFF)

if(PLUGIN_LAS2THERION)
  project(Las2Therion)

  # Deliberately no find_package(Python): it may pick a different installation
  # than the one Python Runtime loads. Pass the paths that Runtime was built with.
  set(LAS2THERION_PYTHON_INCLUDE_DIR "" CACHE PATH "Folder containing Python.h")
  set(LAS2THERION_PYTHON_LIBRARY "" CACHE FILEPATH "python313.lib or libpython3.13.so")
  if(NOT EXISTS "${LAS2THERION_PYTHON_INCLUDE_DIR}/Python.h" OR NOT EXISTS "${LAS2THERION_PYTHON_LIBRARY}")
    message(FATAL_ERROR "Set LAS2THERION_PYTHON_INCLUDE_DIR and LAS2THERION_PYTHON_LIBRARY to Python Runtime's Python.")
  endif()

  AddPlugin(NAME ${PROJECT_NAME})

  target_sources(${PROJECT_NAME} PRIVATE
    include/CloudData.h
    include/ExportDialog.h
    include/ExportJob.h
    include/Las2TherionPlugin.h
    include/PythonBridge.h
    src/CloudData.cpp
    src/ExportDialog.cpp
    src/ExportJob.cpp
    src/Las2TherionPlugin.cpp
    src/PythonBridge.cpp)
  target_include_directories(${PROJECT_NAME} PRIVATE include ${LAS2THERION_PYTHON_INCLUDE_DIR})
  target_link_libraries(${PROJECT_NAME} ${LAS2THERION_PYTHON_LIBRARY} ${CMAKE_DL_LIBS})
  # Development default; override at run time with LAS2THERION_PYTHON_DIR.
  target_compile_definitions(${PROJECT_NAME} PRIVATE
    LAS2THERION_DEFAULT_PYTHON_DIR="${CMAKE_CURRENT_SOURCE_DIR}/python")
endif()
