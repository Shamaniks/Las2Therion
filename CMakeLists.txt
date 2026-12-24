# Built in-tree: put this folder in CloudCompare/plugins/private/Las2Therion
# (the folder name must match Las2Therion.qrc). Python Runtime is NOT needed at build
# time; it is only needed when the plugin runs.
option(PLUGIN_LAS2THERION "Las2Therion plugin" OFF)

if(PLUGIN_LAS2THERION)
  project(Las2Therion)
  # include(), not add_subdirectory(): AddPlugin looks for Las2Therion.qrc and info.json
  # in the current source folder, which must stay the repository root.
  include(cloudcompare/plugin.cmake)
endif()
