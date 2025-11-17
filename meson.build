project('gst-dolby-parse', 'cpp',
  version : '1.0.0',
  default_options : ['warning_level=1',
                     'buildtype=debugoptimized',
                     'cpp_std=c++14'])

# Dependencies
gst_dep = dependency('gstreamer-1.0', version : '>=1.16')
gst_base_dep = dependency('gstreamer-base-1.0', version : '>=1.16')
gst_pbutils_dep = dependency('gstreamer-pbutils-1.0', version : '>=1.16')
dolby_dep = declare_dependency(
  link_args: ['-ldolby'],
)

# Include directories - now pointing to libFramer subdirectory
inc_dirs = include_directories('libFramer/include')

# libFramer sources (third-party code in libFramer/ subdirectory)
libframer_sources = [
  'libFramer/src/libFramer/AC3Framer.cpp',
  'libFramer/src/libFramer/AC4Framer.cpp',
  'libFramer/src/libFramer/AdtsFramer.cpp',
  'libFramer/src/libFramer/LatmFramer.cpp',
  'libFramer/src/libFramer/LoasFramer.cpp',
  'libFramer/src/libFramer/MATFramer.cpp',
  'libFramer/src/libFramer/PcmFramer.cpp',
  'libFramer/src/libFramer/TransferFramer.cpp',
  'libFramer/src/libFramer/FramerFactory.cpp',
  'libFramer/src/libFramer/ParsingHelpers.cpp'
]

# Plugin sources (our code)
plugin_sources = [
  'src/gstdolbyparse.cpp',
  'src/gstdolbytransform.cpp',
  'src/plugin.cpp'
]

# Compiler arguments for dolby compatibility
# Avoid conflicts with libFramer enum values (ADTS, LOAS, etc.)
compiler_args = [
  '-DHAVE_CONFIG_H',
  '-DAC4TOC_READER_SYMBOL_PREFIX=AC4DEC',
  '-DNDEBUG=1'
  # Note: Removed -DADTS=1, -DLOAS=1 etc. to avoid enum conflicts
]

# Build the plugin
dolbyparse = library('dolbyparse',
  plugin_sources + libframer_sources,
  cpp_args : compiler_args,
  include_directories : [inc_dirs],
  dependencies : [gst_dep, gst_base_dep, dolby_dep],
  install : true,
  install_dir : join_paths(get_option('libdir'), 'gstreamer-1.0'))

# Configuration header
conf_data = configuration_data()
conf_data.set_quoted('PACKAGE', 'gst-dolby-parse')
conf_data.set_quoted('PACKAGE_VERSION', meson.project_version())
conf_data.set_quoted('GST_PACKAGE_NAME', 'GStreamer Dolby Parse Plugin')
conf_data.set_quoted('GST_PACKAGE_ORIGIN', 'https://github.com/dolby')

configure_file(
  output : 'config.h',
  configuration : conf_data
)